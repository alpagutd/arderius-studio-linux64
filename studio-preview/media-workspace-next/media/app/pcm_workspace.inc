/* Linux64 adapter to the same ALSA worker used by the terminal DAW.
   The portable builds retain the existing silent preview clock. */
#ifdef ARD_LINUX_PCM
#include "audio_playback.h"
static ArPlayback *pcm_worker;
static ArPlaybackStatus pcm_status;
static uint32_t pcm_last_refresh;
static char pcm_device[240]="default";
static unsigned pcm_latency=40;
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
static int pcm_toggle(int midi){
    if(pcm_worker){pcm_stop();msg("PCM playback stopped.");return 1;}
    uint64_t begin=0,end=session_end(),start=cursor;int loop=midi&&midi_loop;
    if(midi&&!ar_session_sample(&song,mcursor,&start)){msg("Invalid MIDI playhead.");return 1;}
    if(loop){
        ArPart *p=ar_part(&song,mpart);
        if(p){
            if(!ar_session_sample(&song,p->start,&begin)||!ar_session_sample(&song,p->start+p->length,&end)){msg("Invalid loop range.");return 1;}
        }else if(!ar_session_sample(&song,ar_song_duration(&song),&end)){msg("Invalid loop range.");return 1;}
    }
    if(end<=begin){msg("Add media or MIDI notes first.");return 1;}
    if(start<begin||start>=end)start=begin;
    pcm_worker=ar_play_start_range(&tl,&song,start,begin,end,loop,pcm_device,pcm_latency);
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
static int pcm_active(void){return 0;}
static int pcm_supported(void){return 0;}
static void pcm_stop(void){playing=midi_playing=0;}
static void pcm_view(void){}
static void pcm_init(void){}
static int pcm_toggle(int midi){(void)midi;return 0;}
static int pcm_poll(void){return 0;}
static int pcm_peaks(unsigned peak[2]){(void)peak;return 0;}
static void pcm_config_open(void){}
static void pcm_config_apply(void){}
static void pcm_config_draw(void){}
#endif
