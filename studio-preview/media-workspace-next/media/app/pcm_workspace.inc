/* Linux64 adapter to the same ALSA worker used by the terminal DAW.
   The portable builds retain the existing silent preview clock. */
#ifdef ARD_LINUX_PCM
#include "audio_playback.h"
static ArPlayback *pcm_worker;
static ArPlaybackStatus pcm_status;
static uint32_t pcm_last_refresh;
static char pcm_device[240]="default";
static unsigned pcm_latency=40;
static ArLoopSpec pcm_loop;static uint64_t pcm_loop_a;static int pcm_marked_a;
static int pcm_active(void){return pcm_worker!=NULL;}
static int pcm_supported(void){return 1;}
static void pcm_sync(void){
    cursor=pcm_status.position;mcursor=ar_session_tick(&song,cursor);mplay_cursor=mcursor;
    reveal();
    if(!piano){uint64_t x=ar_timeview_reveal(mview(0),mcursor);mscroll=x>UINT32_MAX?UINT32_MAX:(uint32_t)x;}
}
static void pcm_view(void){playing=pcm_worker&&!midi_mode;midi_playing=pcm_worker&&midi_mode;}
static void pcm_stop(void){
    if(pcm_worker){
        ar_play_stop(pcm_worker);ar_play_status(pcm_worker,&pcm_status);pcm_sync();
        ar_play_free(pcm_worker);pcm_worker=NULL;memset(&pcm_status,0,sizeof pcm_status);
    }playing=midi_playing=0;
}
static int pcm_ms(const char *value,unsigned *out){
    unsigned ms=0,n=0;if(!value||!*value)return 0;
    for(;*value;value++){if(*value<'0'||*value>'9'||++n>3)return 0;ms=ms*10u+(unsigned)(*value-'0');}
    if(ms<10||ms>500)return 0;*out=ms;return 1;
}
static void pcm_init(void){
    const char *d=getenv("ARDERIUS_AUDIO_DEVICE"),*l=getenv("ARDERIUS_AUDIO_LATENCY_MS");
    if(d&&*d&&strlen(d)<sizeof pcm_device)snprintf(pcm_device,sizeof pcm_device,"%s",d);
    if(l)pcm_ms(l,&pcm_latency);
}
static void pcm_loop_reset(void){memset(&pcm_loop,0,sizeof pcm_loop);pcm_marked_a=0;midi_loop=0;}
static int pcm_loop_range(uint64_t *begin,uint64_t *end){
    ArPlayRange r;if(pcm_loop.kind==AR_LOOP_NONE||!ar_session_play_range(&tl,&song,cursor,&pcm_loop,&r))return 0;
    *begin=r.begin;*end=r.end;return 1;
}
static void pcm_loop_command(int command){
    if(pcm_active())pcm_stop();
    if(command==PCM_LOOP_OFF||(command==PCM_LOOP_MIDI_TOGGLE&&pcm_loop.kind!=AR_LOOP_NONE)){pcm_loop_reset();msg("Loop off.");return;}
    uint64_t pos=cursor;if(midi_mode&&!ar_session_sample(&song,mcursor,&pos)){msg("Invalid loop cursor.");return;}
    ArLoopSpec spec={0};ArPlayRange range;
    if(command==PCM_LOOP_A){pcm_loop_a=pos;pcm_marked_a=1;msg("Loop A set. Move cursor and set B.");return;}
    if(command==PCM_LOOP_B){
        if(!pcm_marked_a||pos<=pcm_loop_a){msg("Loop B must be after A.");return;}
        spec.kind=AR_LOOP_CUSTOM;spec.begin=pcm_loop_a;spec.end=pos;
    }else if(command==PCM_LOOP_WHOLE)spec.kind=AR_LOOP_SESSION;
    else if(command==PCM_LOOP_MIDI_TOGGLE){spec.kind=ar_part(&song,mpart)?AR_LOOP_PART:AR_LOOP_MIDI;spec.id=mpart;}
    else if(command==PCM_LOOP_ASSET){
        ArPart *p=midi_mode?ar_part(&song,mpart):NULL;ArClip *c=midi_mode?NULL:sel();
        if(p){spec.kind=AR_LOOP_PART;spec.id=p->id;}
        else if(c){spec.kind=AR_LOOP_CLIP;spec.id=c->id;}
        else{msg("Select a MIDI part or clip first.");return;}
    }else return;
    if(!ar_session_play_range(&tl,&song,pos,&spec,&range)){msg("Loop range invalid or outside session.");return;}
    pcm_loop=spec;midi_loop=1;pcm_marked_a=0;
    char label[100];snprintf(label,sizeof label,"Loop enabled: %.3f - %.3f s",range.begin/(double)AR_RATE,range.end/(double)AR_RATE);msg(label);
}
static int pcm_toggle(int midi){
    if(pcm_worker){pcm_stop();msg("PCM playback stopped.");return 1;}
    uint64_t start=cursor;ArPlayRange range;
    if(midi&&!ar_session_sample(&song,mcursor,&start)){msg("Invalid MIDI playhead.");return 1;}
    if(!ar_session_play_range(&tl,&song,start,&pcm_loop,&range)){msg("Invalid or empty playback range.");return 1;}
    pcm_worker=ar_play_start_range_insert(&tl,&song,&range,pcm_device,pcm_latency,NULL,NULL,NULL);
    if(!pcm_worker){msg("Cannot start PCM worker: range or memory.");return 1;}
    ar_play_status(pcm_worker,&pcm_status);pcm_sync();pcm_view();pcm_last_refresh=(uint32_t)_ksys1(26,9);
    msg("Starting ALSA PCM. Arrangement edits apply on restart.");return 1;
}
static int pcm_poll(void){
    if(!pcm_worker)return 0;ar_play_update(pcm_worker,&tl,&song);
    ArPlaybackStatus st={0};ar_play_status(pcm_worker,&st);
    if(st.state>=AR_PLAY_STOPPED){
        pcm_status=st;pcm_sync();ar_play_free(pcm_worker);pcm_worker=NULL;pcm_view();
        if(st.state==AR_PLAY_ERROR)msg(st.error);
        else{char b[100];snprintf(b,sizeof b,"%s | XRUN %u",st.state==AR_PLAY_FINISHED?"Playback complete":"Playback stopped",st.xruns);msg(b);}
        memset(&pcm_status,0,sizeof pcm_status);return 1;
    }
    pcm_view();uint32_t now=(uint32_t)_ksys1(26,9);if(now-pcm_last_refresh<5||st.sequence==pcm_status.sequence)return 0;
    pcm_last_refresh=now;pcm_status=st;pcm_sync();
    char b[150];if(st.state==AR_PLAY_STARTING)snprintf(b,sizeof b,"Starting ALSA PCM...");
    else if(st.delay_known)snprintf(b,sizeof b,"%s | Queue %.1fms | Buf %.1fms | XRUN %u",st.state==AR_PLAY_DRAINING?"DRAIN":"ALSA PLAY",st.delay_frames*1000.0/AR_RATE,st.buffer_frames*1000.0/AR_RATE,st.xruns);
    else snprintf(b,sizeof b,"ALSA PLAY | Queue unknown | Buf %.1fms | XRUN %u",st.buffer_frames*1000.0/AR_RATE,st.xruns);
    {size_t n=strlen(b);snprintf(b+n,sizeof b-n," | R %u/%u | Starve %u",st.render_queue_frames,st.render_queue_capacity,st.render_starvations);}
    if(st.loop_count){size_t n=strlen(b);snprintf(b+n,sizeof b-n," | Loop %llu",(unsigned long long)st.loop_count);}
    msg(b);return 1;
}
static int pcm_peaks(unsigned peak[2]){
    if(!pcm_worker)return 0;
    for(unsigned i=0;i<2;i++){double n=pcm_status.meters.peak[AR_MIX_MASTER-1][i];peak[i]=n>=32767?32767:n<=0?0:(unsigned)n;}return 1;
}
static void pcm_config_open(void){
    pcm_stop();modal=17;snprintf(input,sizeof input,"%s %u",pcm_device,pcm_latency);msg("Enter ALSA device and requested latency (10..500 ms).");
}
static void pcm_config_apply(void){
    char device[240],value[16],tail;unsigned ms;
    if(sscanf(input,"%239s %15s %c",device,value,&tail)!=2||!pcm_ms(value,&ms)){msg("Expected device and latency: default 40");return;}
    snprintf(pcm_device,sizeof pcm_device,"%s",device);pcm_latency=ms;modal=0;msg("ALSA device configured for next playback.");
}
static void pcm_config_draw(void){
    rect(50,90,700,410,INK);rect(52,92,696,406,WHITE);rect(52,92,696,25,PANEL);
    txt(63,96,INK,"ALSA PCM OUTPUT");txt(62,127,MUTED,"Device and requested latency (ms), separated by a space.");
    txt(62,150,MUTED,"Examples: default 40 | hw:0,0 20 | plughw:0,0 40");
    txt(62,175,MUTED,"Negotiated buffer and queue delay appear while playing.");
    rect(62,383,676,30,PANEL);text(70,389,INK,input,82);
    button(62,442,110,"Apply",1);button(178,442,100,"Cancel",0);text(66,476,WARNING,status,83);
}
#else
static void pcm_loop_reset(void){midi_loop=0;}
static void pcm_loop_command(int command){if(command==PCM_LOOP_MIDI_TOGGLE)midi_loop=!midi_loop;else if(command==PCM_LOOP_OFF)midi_loop=0;msg(midi_loop?"MIDI loop enabled.":"MIDI loop disabled.");}
static int pcm_loop_range(uint64_t *begin,uint64_t *end){(void)begin;(void)end;return 0;}
static int pcm_active(void){return 0;}
static int pcm_supported(void){return 0;}
static void pcm_stop(void){playing=midi_playing=0;}
static void pcm_view(void){}
static void pcm_init(void){}
static int pcm_toggle(int midi){(void)midi;return 0;}
static int pcm_poll(void){return 0;}
static int pcm_peaks(unsigned peak[2]){(void)peak;return 0;}
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
static void pcm_config_open(void){}
#endif
static void pcm_config_apply(void){}
static void pcm_config_draw(void){}
#endif
