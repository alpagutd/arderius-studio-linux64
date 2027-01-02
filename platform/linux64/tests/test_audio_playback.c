#define _POSIX_C_SOURCE 200809L
#include "../audio_playback.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
typedef struct {unsigned prepares,blocks;} InsertTest;
static void prepared(void *ctx){((InsertTest *)ctx)->prepares++;}
static int half_master(void *ctx,unsigned id,uint64_t at,unsigned n,double *lane){
    (void)at;InsertTest *x=ctx;if(id==AR_MIX_MASTER){x->blocks++;for(unsigned j=0;j<n*2;j++)lane[j]*=.5;}return 1;
}
static ArPlaybackStatus await(ArPlayback *p){
    ArPlaybackStatus st={0};
    for(unsigned i=0;i<500;i++){
        ar_play_status(p,&st);
        if(st.state>=AR_PLAY_STOPPED)return st;
        const struct timespec ts={0,10000000};nanosleep(&ts,NULL);
    }
    fprintf(stderr,"PCM worker did not finish\n");abort();
}
int main(void){
    /* Real ALSA file plugin, routed to its real null PCM: no soundcard or
       listener required. The output bytes must equal the shared renderer. */
    FILE *cfg=fopen("alsa-test.conf","w");assert(cfg);
    assert(fputs("pcm.null { type null }\npcm.capture { type file slave.pcm \"null\" file \"captured.raw\" format \"raw\" }\n",cfg)>=0&&!fclose(cfg));
    char cwd[4096],path[4200];assert(getcwd(cwd,sizeof cwd));
    snprintf(path,sizeof path,"%s/alsa-test.conf",cwd);assert(!setenv("ALSA_CONFIG_PATH",path,1));
    ArTimeline t;ArSong s;ArMedia m={0};ArSynth synth;
    ar_timeline_init(&t);ar_song_init(&s);ar_synth_init(&synth);
    unsigned id=ar_add(&t,AR_AUDIO,0,0,2400,"test.wav");assert(id);
    assert(ar_mixer_set(&t.mixer,1,65,25,50));
    assert(ar_mixer_set(&t.mixer,AR_MIX_RETURN,50,0,0));
    assert(ar_mixer_set(&t.mixer,AR_MIX_MASTER,80,0,0));
    assert(ar_session_media_audio(&m,&synth,&t,&s));
    int16_t ref[2400*2];for(unsigned off=0;off<2400;){unsigned n=2400-off>AR_BLOCK?AR_BLOCK:2400-off;assert(ar_mix(&m,off,n,ref+off*2));off+=n;}
    ar_media_close(&m);ar_synth_free(&synth);
    ArPlayback *p=ar_play_start(&t,&s,0,"capture",40);assert(p);
    /* Editing the caller's model cannot invalidate the worker snapshot. */
    assert(ar_remove(&t,id));
    ArPlaybackStatus st=await(p);if(st.state!=AR_PLAY_FINISHED)fprintf(stderr,"ALSA error: %s\n",st.error);
    assert(st.state==AR_PLAY_FINISHED&&st.submitted==2400&&st.position==2400&&st.period_frames>0&&st.buffer_frames>0);
    assert(st.frames_rendered==2400&&st.frames_written==2400&&st.render_queue_capacity<=4*AR_BLOCK&&st.render_queue_peak>0&&st.render_queue_peak<=st.render_queue_capacity&&st.render_queue_frames==0);
    assert(st.cache.bytes>0&&st.cache.bytes<=AR_PCM_CACHE_BUDGET&&st.cache.misses==1&&st.cache.hits>0);

    ar_play_free(p);
    FILE *raw=fopen("captured.raw","rb");assert(raw);
    int16_t out[2400*2];assert(fread(out,1,sizeof out,raw)==sizeof out&&fgetc(raw)==EOF);
    assert(!fclose(raw)&&!memcmp(out,ref,sizeof out));
    puts("PASS: real ALSA file PCM, bit-exact shared mixer, asynchronous snapshot isolation and negotiated latency");
    assert(ar_add(&t,AR_AUDIO,0,0,2400,"test.wav"));
    assert(!ar_play_start_range(&t,&s,600,700,1800,1,"capture",40));
    assert(!ar_play_start_range(&t,&s,600,0,2401,0,"capture",40));
    assert(!unlink("captured.raw"));
    p=ar_play_start_range(&t,&s,600,0,1800,0,"capture",40);assert(p);st=await(p);
    assert(st.state==AR_PLAY_FINISHED&&st.position==1800&&st.submitted==1800&&st.end==1800);ar_play_free(p);
    raw=fopen("captured.raw","rb");assert(raw);assert(fread(out,4,1200,raw)==1200&&fgetc(raw)==EOF&&!fclose(raw));
    assert(!memcmp(out,ref+600*2,1200*4));
    assert(!unlink("captured.raw"));
    p=ar_play_start_range(&t,&s,630,600,900,1,"capture",40);assert(p);
    for(unsigned n=0;n<500;n++){
        struct stat sb;if(stat("captured.raw",&sb)==0&&sb.st_size>=870*4)break;
        const struct timespec ts={0,1000000};nanosleep(&ts,NULL);
    }
    ar_play_stop(p);st=await(p);assert(st.state==AR_PLAY_STOPPED&&st.position>=600&&st.position<900);ar_play_free(p);
    raw=fopen("captured.raw","rb");assert(raw&&fread(out,4,870,raw)==870&&!fclose(raw));
    assert(!memcmp(out,ref+630*2,270*4)&&!memcmp(out+270*2,ref+600*2,300*4)&&!memcmp(out+570*2,ref+600*2,300*4));
    puts("PASS: bounded sample range and exact repeating PCM across loop boundaries");
    assert(st.frames_written>=870&&st.loop_count>=2);
    assert(st.frames_rendered>=st.frames_written&&st.render_queue_peak<=st.render_queue_capacity&&st.cache.misses==1&&st.cache.hits>0);
    assert(!unlink("captured.raw"));
    InsertTest dry={0},wet={0};int16_t wet_ref[300*2];
    assert(ar_session_media_audio(&m,&synth,&t,&s));ar_media_insert(&m,&dry,half_master);
    assert(ar_mix(&m,600,300,wet_ref));ar_media_close(&m);ar_synth_free(&synth);
    ArPlayRange range={600,600,900,1};p=ar_play_start_range_insert(&t,&s,&range,"capture",40,&wet,prepared,half_master);assert(p);
    for(unsigned n=0;n<500;n++){struct stat sb;if(stat("captured.raw",&sb)==0&&sb.st_size>=900*4)break;const struct timespec ts={0,1000000};nanosleep(&ts,NULL);}
    ar_play_stop(p);st=await(p);ar_play_free(p);
    assert(st.state==AR_PLAY_STOPPED&&st.loop_count>=3&&wet.prepares==1&&wet.blocks>=3);
    raw=fopen("captured.raw","rb");assert(raw&&fread(out,4,900,raw)==900&&!fclose(raw));
    for(unsigned i=0;i<3;i++)assert(!memcmp(out+i*600,wet_ref,300*4));
    puts("PASS: single prepared persistent insert context across exact range loops");

    p=ar_play_start(&t,&s,0,"ard-nonexistent-pcm",40);assert(p);st=await(p);
    assert(st.state==AR_PLAY_ERROR&&st.error[0]);ar_play_free(p);
    assert(!ar_play_start(&t,&s,2400,"null",40));
    /* A long timeline with no large allocation. Stop before it renders. */
    assert(ar_add(&t,AR_VIDEO,1,0,AR_RATE*3600ULL,"placeholder"));
    p=ar_play_start(&t,&s,0,"null",40);assert(p);ar_play_stop(p);st=await(p);
    assert(st.state==AR_PLAY_STOPPED);ar_play_free(p);
    /* Failure on the render side must wake the waiting PCM consumer. */
    ar_timeline_free(&t);ar_timeline_init(&t);assert(ar_add(&t,AR_AUDIO,0,0,480,"missing-source.wav"));
    p=ar_play_start(&t,&s,0,"null",40);assert(p);st=await(p);assert(st.state==AR_PLAY_ERROR&&st.error[0]);ar_play_free(p);
    ar_timeline_free(&t);ar_timeline_init(&t);assert(ar_add(&t,AR_AUDIO,0,0,2400,"test.wav"));
    for(unsigned i=0;i<3;i++){
        p=ar_play_start_range(&t,&s,0,0,2400,1,"null",40);assert(p);
        const struct timespec ts={0,2000000};nanosleep(&ts,NULL);
        ar_play_stop(p);st=await(p);assert(st.state==AR_PLAY_STOPPED);ar_play_free(p);
    }
    assert(!unlink("captured.raw"));
    assert(ar_auto_set(&t.automation,1,AR_AUTO_GAIN,0,0,AR_AUTO_LINEAR)&&ar_auto_set(&t.automation,1,AR_AUTO_GAIN,1200,100,AR_AUTO_STEP));
    assert(ar_session_media_audio(&m,&synth,&t,&s));
    for(unsigned off=0;off<2400;){unsigned n=2400-off>AR_BLOCK?AR_BLOCK:2400-off;assert(ar_mix(&m,off,n,ref+off*2));off+=n;}
    ar_media_close(&m);ar_synth_free(&synth);p=ar_play_start(&t,&s,0,"capture",40);assert(p);st=await(p);assert(st.state==AR_PLAY_FINISHED);ar_play_free(p);
    raw=fopen("captured.raw","rb");assert(raw&&fread(out,4,2400,raw)==2400&&fgetc(raw)==EOF&&!fclose(raw)&&!memcmp(out,ref,sizeof ref));
    assert(out[0]==0&&out[1200*2]==1000);
    puts("PASS: real ALSA render of sample-accurate mixer automation is byte-exact");
    assert(!unlink("captured.raw"));
    assert(ar_stock_edit(&t.stock,1,"80 5000 0 0 0 0")&&ar_stock_edit(&t.stock,AR_MIX_MASTER,"0 0 36 4 1 50"));
    assert(ar_session_media_audio(&m,&synth,&t,&s));
    for(unsigned off=0;off<2400;){unsigned n=2400-off>AR_BLOCK?AR_BLOCK:2400-off;assert(ar_mix(&m,off,n,ref+off*2));off+=n;}
    ar_media_close(&m);ar_synth_free(&synth);p=ar_play_start(&t,&s,0,"capture",40);assert(p);st=await(p);assert(st.state==AR_PLAY_FINISHED);ar_play_free(p);
    raw=fopen("captured.raw","rb");assert(raw&&fread(out,4,2400,raw)==2400&&fgetc(raw)==EOF&&!fclose(raw)&&!memcmp(out,ref,sizeof ref));
    puts("PASS: real ALSA stock DSP + automation byte-exact offline/live");
    ar_timeline_free(&t);ar_song_free(&s);
    puts("PASS: device/render failure isolation, end guard, repeated queue stop and worker cleanup");
    return 0;
}
