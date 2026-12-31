#include "../core/kit.h"
#include <stdio.h>
#include <string.h>
#ifdef AR_LINUX_SOUNDFONTS
#include "soundfonts.h"
#endif
static int number(const char *s,uint64_t *out){uint64_t n=0;if(!s||!*s)return 0;while(*s){unsigned d=(unsigned char)*s++-'0';if(d>9||n>(UINT64_MAX-d)/10)return 0;n=n*10+d;}*out=n;return 1;}
int main(int argc,char **argv){
#ifdef AR_LINUX_SOUNDFONTS
 if(argc==2&&!strcmp(argv[1],"soundfonts")){
    ArSoundFonts fonts={0};if(!ar_soundfonts_scan(&fonts))return 1;
    for(size_t n=0;n<fonts.count;n++)puts(fonts.paths[n]);
    ar_soundfonts_free(&fonts);return 0;
 }
#endif
 if(argc<3){
#ifdef AR_LINUX_SOUNDFONTS
 puts("ardmedia soundfonts");
#endif
 puts("ardmedia info FILE | scan WAV | cut INPUT OUTPUT FROM TO | gray INPUT.arv OUTPUT.avi FROM TO | midi-wav INPUT OUTPUT\nFROM/TO: 48000 Hz ticks, end exclusive; ARV frame-aligned. New output only.");return 2;}
 ArKitInfo i;if(!ar_kit_info(argv[2],&i)){fputs("Unsupported or damaged media\n",stderr);return 1;}
 if(argc==3&&!strcmp(argv[1],"info")){printf("kind=%u ticks=%llu units=%llu channels=%u rate=%u width=%u height=%u fps=%u notes=%llu ppqn=%u tempo=%u channel_mask=%04x\n",i.kind,(unsigned long long)i.ticks,(unsigned long long)i.units,i.channels,i.rate,i.width,i.height,i.fps,(unsigned long long)i.notes,i.ppqn,i.tempo,i.channel_mask);return 0;}
 if(argc==3&&!strcmp(argv[1],"scan")&&i.kind==AR_AUDIO){ArSource s;ArAudioStats stats;if(!ar_source_open(&s,AR_AUDIO,argv[2]))return 1;int ok=ar_audio_scan(&s,0,s.ticks,&stats);ar_source_close(&s);if(!ok)return 1;printf("frames=%llu peak=%u/%u rms=%.2f/%.2f full_scale=%llu/%llu\n",(unsigned long long)stats.frames,stats.peak[0],stats.peak[1],ar_audio_rms(&stats,0),ar_audio_rms(&stats,1),(unsigned long long)stats.clipped[0],(unsigned long long)stats.clipped[1]);return 0;}
 if(argc==4&&!strcmp(argv[1],"midi-wav")&&i.kind==AR_KIT_MIDI)return !ar_kit_midi_wav(argv[2],argv[3]);
 uint64_t a,b;if(argc==6&&number(argv[4],&a)&&number(argv[5],&b)){ArFrameFx fx={0};if(!strcmp(argv[1],"gray")&&i.kind==AR_VIDEO)ar_fx_add(&fx,AR_FX_GRAY,0);else if(strcmp(argv[1],"cut"))return 2;return !ar_kit_export(argv[2],argv[3],i.kind,a,b,&fx);}
 return 2;
}

