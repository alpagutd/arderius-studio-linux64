#define _POSIX_C_SOURCE 200809L
#include "audio_playback.h"
#include <dlfcn.h>
#include <pthread.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Linux ALSA public PCM ABI. Resolve lazily so no ALSA headers, dev package or
   desktop daemon is mandatory. All PCM calls are made by the worker. */
typedef struct _snd_pcm Pcm;
typedef void (*AlsaErrorHandler)(const char *,int,const char *,int,const char *,...);
static pthread_mutex_t device_lock=PTHREAD_MUTEX_INITIALIZER;
/* ALSA has a process-global diagnostic callback. The one playback worker
   reports errors in the UI rather than letting ALSA overwrite the terminal. */
static void quiet_alsa(const char *file,int line,const char *fn,int err,const char *fmt,...){(void)file;(void)line;(void)fn;(void)err;(void)fmt;}
typedef struct {
    void *lib;
    int (*open)(Pcm **,const char *,int,int);
    int (*set_params)(Pcm *,int,int,unsigned,unsigned,int,unsigned);
    int (*get_params)(Pcm *,unsigned long *,unsigned long *);
    int (*format_value)(const char *);
    long (*writei)(Pcm *,const void *,unsigned long);
    int (*wait)(Pcm *,int);
    int (*delay)(Pcm *,long *);
    int (*prepare)(Pcm *);
    int (*drain)(Pcm *);
    int (*drop)(Pcm *);
    int (*close)(Pcm *);
    const char *(*strerror)(int);
    int (*error_handler)(AlsaErrorHandler);
} Alsa;
#define AR_PLAY_QUEUE_BLOCKS 4u
typedef struct {unsigned n;int16_t samples[AR_BLOCK*2];ArMixMeters meters;} RenderBlock;
struct ArPlayback {
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    RenderBlock queue[AR_PLAY_QUEUE_BLOCKS];
    unsigned head,count,block;
    int render_done,render_failed;
    char render_error[160];
    ArTimeline timeline;
    ArSong song;
    ArMixer mixer;
    unsigned tm,ts,sm,ss,latency;
    int stop;
    uint64_t start,begin,end;int loop;
    char *device;
    void *insert_ctx;void (*insert_prepare)(void *);ArInsertProcess insert_process;
    ArPlaybackStatus status;
};
static int load_alsa(Alsa *a){
    a->lib=dlopen("libasound.so.2",RTLD_NOW|RTLD_LOCAL);
    if(!a->lib)return 0;
#define SYM(name) do { *(void **)(&a->name)=dlsym(a->lib,"snd_pcm_" #name); if(!a->name)goto failed; }while(0)
    SYM(open);SYM(set_params);SYM(get_params);SYM(writei);SYM(wait);SYM(delay);
    SYM(prepare);SYM(drain);SYM(drop);SYM(close);
#undef SYM
    *(void **)(&a->format_value)=dlsym(a->lib,"snd_pcm_format_value");
    *(void **)(&a->strerror)=dlsym(a->lib,"snd_strerror");
    *(void **)(&a->error_handler)=dlsym(a->lib,"snd_lib_error_set_handler");
    if(a->format_value&&a->strerror&&a->error_handler)return 1;
failed: dlclose(a->lib);a->lib=NULL;return 0;
}
static unsigned uframes(unsigned long n){return n>UINT_MAX?UINT_MAX:(unsigned)n;}
static void publish_state(ArPlayback *p,int state,const char *error){
    pthread_mutex_lock(&p->lock);p->status.state=state;
    if(error)snprintf(p->status.error,sizeof p->status.error,"%s",error);
    p->status.sequence++;pthread_mutex_unlock(&p->lock);
}
static int stopping(ArPlayback *p){
    pthread_mutex_lock(&p->lock);int stop=p->stop;pthread_mutex_unlock(&p->lock);return stop;
}
static void controls(ArPlayback *p,ArMedia *m){
    pthread_mutex_lock(&p->lock);
    p->timeline.mixer=p->mixer;p->timeline.mute=p->tm;p->timeline.solo=p->ts;
    m->midi_mute=p->sm;m->midi_solo=p->ss;
    pthread_mutex_unlock(&p->lock);
}
static uint64_t range_position(const ArPlayback *p,uint64_t frames){
    uint64_t first=p->end-p->start;if(!p->loop)return frames>=first?p->end:p->start+frames;
    return frames<first?p->start+frames:p->begin+(frames-first)%(p->end-p->begin);
}
static void stats(ArPlayback *p,Alsa *a,Pcm *pcm,uint64_t written,const ArMixMeters *meters){
    long delay=0;int known=a->delay(pcm,&delay)>=0;
    uint64_t q=known&&delay>0?(uint64_t)delay:0;
    if(q>written)q=written;
    pthread_mutex_lock(&p->lock);
    p->status.delay_known=known;
    p->status.delay_frames=known&&delay>0?uframes((unsigned long)delay):0;
    p->status.submitted=range_position(p,written);p->status.position=range_position(p,written-q);
    p->status.frames_written=written;
    uint64_t heard=written-q,first=p->end-p->start;
    p->status.loop_count=p->loop&&heard>=first?1+(heard-first)/(p->end-p->begin):0;
    if(meters)p->status.meters=*meters;
    p->status.sequence++;
    pthread_mutex_unlock(&p->lock);
}
static void error_alsa(ArPlayback *p,Alsa *a,const char *op,int rc){
    char text[160];snprintf(text,sizeof text,"%s: %s",op,a->strerror(rc));publish_state(p,AR_PLAY_ERROR,text);
}
static void nap(void){const struct timespec dt={0,5000000};nanosleep(&dt,NULL);}
/* Producer: exclusive owner of files, synth and effect context. The PCM
 * consumer never seeks, decodes, mixes or calls plugin IPC. Tail is only
 * published after a complete render; head/count are protected by lock. */
static void render_end(ArPlayback *p,const char *error){
    pthread_mutex_lock(&p->lock);
    p->render_done=1;p->render_failed=error!=NULL;
    if(error)snprintf(p->render_error,sizeof p->render_error,"%s",error);
    pthread_cond_broadcast(&p->wake);pthread_mutex_unlock(&p->lock);
}
static unsigned elapsed_us(struct timespec a,struct timespec b){
    int64_t sec=(int64_t)b.tv_sec-a.tv_sec;
    int64_t ns=(int64_t)b.tv_nsec-a.tv_nsec;
    if(sec<0||sec>UINT_MAX/1000000u)return sec<0?0:UINT_MAX;
    int64_t us=sec*1000000+ns/1000;
    return us<0?0:us>UINT_MAX?UINT_MAX:(unsigned)us;
}
static void *render_run(void *arg){
    ArPlayback *p=arg;ArMedia media={0};ArSynth synth;ar_synth_init(&synth);
    const char *error=NULL;uint64_t at=p->start;
    if(stopping(p))goto done;
    if(!ar_session_media_audio(&media,&synth,&p->timeline,&p->song)){error="Cannot open or prepare audio/MIDI sources";goto done;}
    if(p->end>ar_media_duration(&media)){error="Playback range exceeds prepared media";goto done;}
    ar_media_cache_enable(&media,AR_PCM_CACHE_BUDGET);
    if(p->insert_prepare)p->insert_prepare(p->insert_ctx);
    if(p->insert_process)ar_media_insert(&media,p->insert_ctx,p->insert_process);
    while(at<p->end){
        pthread_mutex_lock(&p->lock);
        while(p->count==AR_PLAY_QUEUE_BLOCKS&&!p->stop)pthread_cond_wait(&p->wake,&p->lock);
        if(p->stop){pthread_mutex_unlock(&p->lock);break;}
        unsigned tail=(p->head+p->count)%AR_PLAY_QUEUE_BLOCKS;
        pthread_mutex_unlock(&p->lock);
        RenderBlock *b=&p->queue[tail];b->n=p->end-at<p->block?(unsigned)(p->end-at):p->block;
        struct timespec t0={0},t1={0};int timed=clock_gettime(CLOCK_MONOTONIC,&t0)==0;
        controls(p,&media);
        if(!ar_mix_levels(&media,at,b->n,b->samples,&b->meters)){error="PCM render failed (source changed or missing)";break;}
        unsigned us=timed&&clock_gettime(CLOCK_MONOTONIC,&t1)==0?elapsed_us(t0,t1):0;
        /* Consumer may move head while this free tail is rendered, but
           (head+count)%capacity is unchanged until producer publishes. */
        pthread_mutex_lock(&p->lock);
        if(p->stop){pthread_mutex_unlock(&p->lock);break;}
        p->count++;p->status.render_queue_frames+=b->n;
        if(p->status.render_queue_frames>p->status.render_queue_peak)p->status.render_queue_peak=p->status.render_queue_frames;
        p->status.frames_rendered+=b->n;if(us>p->status.render_max_us)p->status.render_max_us=us;
        ar_media_cache_stats(&media,&p->status.cache);p->status.sequence++;
        at+=b->n;if(p->loop&&at==p->end)at=p->begin;
        pthread_cond_broadcast(&p->wake);pthread_mutex_unlock(&p->lock);
    }
done:
    ar_media_close(&media);ar_synth_free(&synth);render_end(p,error);return NULL;
}
/* PCM consumer. A bounded two-block startup prefill avoids sending the first
 * period before sources are ready. Four queued blocks max, plus one local
 * in-flight copy. No allocation, disk I/O or insert processing in this loop. */
static void *run(void *arg){
    ArPlayback *p=arg;Alsa a={0};Pcm *pcm=NULL;pthread_t renderer;
    int rc,drained=0,locked=0,quiet=0,render_started=0;uint64_t written=0;
    if(pthread_mutex_trylock(&device_lock)){publish_state(p,AR_PLAY_ERROR,"Another PCM playback session is active");goto done;}
    locked=1;
    if(!load_alsa(&a)){publish_state(p,AR_PLAY_ERROR,"Optional ALSA runtime (libasound.so.2) is unavailable");goto done;}
    quiet=a.error_handler(quiet_alsa)>=0;
    if(stopping(p))goto stopped;
    rc=a.open(&pcm,p->device,0,1);
    if(rc<0){error_alsa(p,&a,"ALSA device",rc);goto done;}
    rc=a.set_params(pcm,a.format_value("S16_LE"),3,2,AR_RATE,1,p->latency*1000);
    if(rc<0){error_alsa(p,&a,"ALSA setup",rc);goto done;}
    unsigned long buffer=0,period=0;
    rc=a.get_params(pcm,&buffer,&period);
    if(rc<0||!period){publish_state(p,AR_PLAY_ERROR,"ALSA period configuration unavailable");goto done;}
    p->block=period>AR_BLOCK?AR_BLOCK:(unsigned)period;
    pthread_mutex_lock(&p->lock);
    p->status.buffer_frames=uframes(buffer);p->status.period_frames=uframes(period);
    p->status.render_queue_capacity=p->block*AR_PLAY_QUEUE_BLOCKS;
    pthread_mutex_unlock(&p->lock);
    if(pthread_create(&renderer,NULL,render_run,p)){publish_state(p,AR_PLAY_ERROR,"Cannot start render worker");goto done;}
    render_started=1;
    pthread_mutex_lock(&p->lock);
    while(p->count<2&&!p->render_done&&!p->stop)pthread_cond_wait(&p->wake,&p->lock);
    int stop=p->stop;pthread_mutex_unlock(&p->lock);if(stop)goto stopped;
    publish_state(p,AR_PLAY_RUNNING,NULL);
    for(;;){
        RenderBlock b;
        pthread_mutex_lock(&p->lock);
        if(!p->count&&!p->render_done&&!p->stop&&written&&p->status.render_starvations<UINT_MAX){p->status.render_starvations++;p->status.sequence++;}
        while(!p->count&&!p->render_done&&!p->stop)pthread_cond_wait(&p->wake,&p->lock);
        if(p->stop){pthread_mutex_unlock(&p->lock);goto stopped;}
        if(p->render_failed){char error[160];snprintf(error,sizeof error,"%s",p->render_error);pthread_mutex_unlock(&p->lock);publish_state(p,AR_PLAY_ERROR,error);goto done;}
        if(!p->count){pthread_mutex_unlock(&p->lock);break;}
        b=p->queue[p->head];p->head=(p->head+1)%AR_PLAY_QUEUE_BLOCKS;p->count--;
        p->status.render_queue_frames-=b.n;pthread_cond_broadcast(&p->wake);pthread_mutex_unlock(&p->lock);
        unsigned sent=0,n=b.n;
        while(sent<n&&!stopping(p)){
            long got=a.writei(pcm,b.samples+sent*2,n-sent);
            if(got>0){if((unsigned long)got>n-sent){publish_state(p,AR_PLAY_ERROR,"Invalid PCM write count");goto done;}sent+=(unsigned)got;stats(p,&a,pcm,written+sent,&b.meters);}
            else if(got==0||got==-EAGAIN){rc=a.wait(pcm,20);if(rc<0&&rc!=-EINTR&&rc!=-EPIPE&&rc!=-ESTRPIPE){error_alsa(p,&a,"ALSA wait",rc);goto done;}if(rc==0)nap();}
            else if(got==-EINTR)continue;
            else if(got==-EPIPE||got==-ESTRPIPE){
                pthread_mutex_lock(&p->lock);if(p->status.xruns<UINT_MAX)p->status.xruns++;pthread_mutex_unlock(&p->lock);
                rc=a.prepare(pcm);if(rc<0){error_alsa(p,&a,"ALSA recovery",rc);goto done;}
            }else{error_alsa(p,&a,"ALSA write",(int)got);goto done;}
        }
        written+=sent;if(stopping(p))goto stopped;
    }
    publish_state(p,AR_PLAY_DRAINING,NULL);
    for(;;){
        if(stopping(p))goto stopped;
        rc=a.drain(pcm);
        if(rc==0){drained=1;break;}
        if(rc!=-EAGAIN&&rc!=-EINTR){error_alsa(p,&a,"ALSA drain",rc);goto done;}
        stats(p,&a,pcm,written,NULL);nap();
    }
    pthread_mutex_lock(&p->lock);
    p->status.position=p->status.submitted=range_position(p,written);p->status.delay_frames=0;p->status.delay_known=1;
    memset(&p->status.meters,0,sizeof p->status.meters);
    pthread_mutex_unlock(&p->lock);
    publish_state(p,AR_PLAY_FINISHED,NULL);goto done;
stopped:
    publish_state(p,AR_PLAY_STOPPED,NULL);
done:
    if(pcm){if(!drained)a.drop(pcm);a.close(pcm);}
    if(render_started){
        pthread_mutex_lock(&p->lock);p->stop=1;pthread_cond_broadcast(&p->wake);pthread_mutex_unlock(&p->lock);
        pthread_join(renderer,NULL);
    }
    pthread_mutex_lock(&p->lock);p->count=0;p->status.render_queue_frames=0;pthread_mutex_unlock(&p->lock);
    if(quiet)a.error_handler(NULL);
    if(a.lib)dlclose(a.lib);
    if(locked)pthread_mutex_unlock(&device_lock);
    return NULL;
}
static ArPlayback *play_start(const ArTimeline *t,const ArSong *s,uint64_t start,uint64_t begin,uint64_t end,int loop,const char *device,unsigned latency_ms,void *ctx,void (*prepare)(void *),ArInsertProcess process){
    if(!t||!s||!ar_timeline_valid(t)||!ar_song_valid(s)||latency_ms<10||latency_ms>500||begin>start||start>=end||end>ar_session_duration(t,s))return NULL;
    ArPlayback *p=calloc(1,sizeof *p);if(!p)return NULL;
    ar_timeline_init(&p->timeline);ar_song_init(&p->song);
    int locked=pthread_mutex_init(&p->lock,NULL)==0;int ready=locked&&pthread_cond_init(&p->wake,NULL)==0;
    p->device=strdup(device&&*device?device:"default");
    p->insert_ctx=ctx;p->insert_prepare=prepare;p->insert_process=process;
    p->start=start;p->begin=begin;p->end=end;p->loop=!!loop;p->latency=latency_ms;p->mixer=t->mixer;p->tm=t->mute;p->ts=t->solo;p->sm=s->mute;p->ss=s->solo;
    p->status.state=AR_PLAY_STARTING;p->status.position=p->status.submitted=start;p->status.end=end;p->status.sequence=1;
    if(ready&&p->device&&ar_timeline_clone(&p->timeline,t)&&ar_song_clone(&p->song,s)&&pthread_create(&p->thread,NULL,run,p)==0)return p;
    ar_timeline_free(&p->timeline);ar_song_free(&p->song);if(ready)pthread_cond_destroy(&p->wake);if(locked)pthread_mutex_destroy(&p->lock);free(p->device);free(p);return NULL;
}
ArPlayback *ar_play_start_insert(const ArTimeline *t,const ArSong *s,uint64_t start,const char *device,unsigned latency_ms,void *ctx,void (*prepare)(void *),ArInsertProcess process){
    if(!t||!s||!ar_timeline_valid(t)||!ar_song_valid(s))return NULL;
    return play_start(t,s,start,0,ar_session_duration(t,s),0,device,latency_ms,ctx,prepare,process);
}
ArPlayback *ar_play_start_range_insert(const ArTimeline *t,const ArSong *s,const ArPlayRange *r,const char *device,unsigned latency_ms,void *ctx,void (*prepare)(void *),ArInsertProcess process){
    if(!r)return NULL;return play_start(t,s,r->start,r->begin,r->end,r->loop,device,latency_ms,ctx,prepare,process);
}
ArPlayback *ar_play_start_range(const ArTimeline *t,const ArSong *s,uint64_t start,uint64_t begin,uint64_t end,int loop,const char *device,unsigned latency_ms){
    return play_start(t,s,start,begin,end,loop,device,latency_ms,NULL,NULL,NULL);
}
ArPlayback *ar_play_start(const ArTimeline *t,const ArSong *s,uint64_t start,const char *device,unsigned latency_ms){
    return ar_play_start_insert(t,s,start,device,latency_ms,NULL,NULL,NULL);
}
void ar_play_update(ArPlayback *p,const ArTimeline *t,const ArSong *s){
    if(!p||!t||!s||!ar_mixer_valid(&t->mixer))return;
    pthread_mutex_lock(&p->lock);p->mixer=t->mixer;p->tm=t->mute;p->ts=t->solo;p->sm=s->mute;p->ss=s->solo;pthread_mutex_unlock(&p->lock);
}
void ar_play_status(ArPlayback *p,ArPlaybackStatus *s){
    if(!p||!s)return;
    pthread_mutex_lock(&p->lock);*s=p->status;pthread_mutex_unlock(&p->lock);
}
void ar_play_stop(ArPlayback *p){
    if(!p)return;
    pthread_mutex_lock(&p->lock);p->stop=1;pthread_cond_broadcast(&p->wake);pthread_mutex_unlock(&p->lock);
}
void ar_play_free(ArPlayback *p){
    if(!p)return;
    ar_play_stop(p);pthread_join(p->thread,NULL);
    pthread_cond_destroy(&p->wake);pthread_mutex_destroy(&p->lock);ar_timeline_free(&p->timeline);ar_song_free(&p->song);free(p->device);free(p);
}
