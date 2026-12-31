#include "../core/session.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
int main(void){
 ArTimeline t,u;ArSong s,v;ArSynth synth;ar_timeline_init(&t);ar_timeline_init(&u);ar_song_init(&s);ar_song_init(&v);ar_synth_init(&synth);
 assert(ar_add(&t,AR_AUDIO,0,0,AR_RATE,"test.wav"));assert(ar_add(&t,AR_VIDEO,1,0,AR_RATE,"test.arv"));
 uint32_t id=ar_song_add(&s,0,0,1920);assert(id&&ar_song_note(&s,id,(AmNote){0,480,60,100,0}));
 assert(ar_session_save(&t,&s,"combined.arm",0));assert(!ar_session_save(&t,&s,"combined.arm",0));assert(ar_session_load(&u,&v,"combined.arm")&&u.count==2&&v.count==1&&ar_part(&v,id)->notes.count==1);
 FILE *f=fopen("invalid.arm","wb");assert(f);fputs("ARDMED01",f);fclose(f);assert(!ar_session_load(&u,&v,"invalid.arm")&&u.count==2&&v.count==1);
 uint64_t p;assert(ar_session_sample(&s,480,&p)&&p==24000&&ar_session_tick(&s,p)==480);assert(ar_session_duration(&t,&s)==96000);
 ArMedia m;assert(ar_session_media(&m,&synth,&t,&s));int16_t mix[64];assert(ar_mix(&m,1000,32,mix));int changed=0;for(int i=0;i<64;i++)if(mix[i]!=1000)changed=1;assert(changed);assert(ar_mix(&m,60000,32,mix)&&mix[0]==0);
 assert(ar_export_wav(&m,"combined.wav")&&ar_export_avi(&m,"combined.avi"));ar_media_close(&m);ArSource src;assert(ar_source_open(&src,AR_AUDIO,"combined.wav")&&src.ticks==96000);assert(ar_source_audio(&src,1000,32,mix));ar_source_close(&src);
 s.mute=1;assert(ar_session_media(&m,&synth,&t,&s)&&ar_mix(&m,1000,32,mix));for(int j=0;j<64;j++)assert(mix[j]==1000);ar_media_close(&m);
 assert(ar_session_save(&t,&s,"combined.arm",1));assert(ar_session_load(&u,&v,"combined.arm")&&v.mute==1);
 assert(ar_save(&t,"legacy.atl")&&ar_load(&u,"legacy.atl"));assert(ar_song_save(&s,"legacy.ams",0)&&ar_song_load(&v,"legacy.ams"));
 assert(!ar_session_load(&u,&v,"legacy.atl")&&u.count==2&&v.count==1);
 ar_timeline_free(&t);ar_timeline_free(&u);ar_song_free(&s);ar_song_free(&v);ar_synth_free(&synth);
 puts("PASS: single atomic session file, legacy format compatibility, corrupted-file isolation, sample/tick conversion, direct MIDI+PCM mix in WAV/AVI, no intermediate WAV and MIDI mute");
 return 0;
}
