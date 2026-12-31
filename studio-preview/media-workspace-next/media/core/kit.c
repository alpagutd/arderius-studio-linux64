#include "kit.h"
#include "synth.h"
#include <string.h>
int ar_kit_info(const char *path,ArKitInfo *out){
 if(!path||!out)return 0;ArKitInfo r={0};ArSource s;
 if(ar_source_open(&s,AR_AUDIO,path)){r.kind=AR_AUDIO;r.channels=s.channels;r.rate=AR_RATE;r.ticks=r.units=s.ticks;ar_source_close(&s);}
 else if(ar_source_open(&s,AR_VIDEO,path)){r.kind=AR_VIDEO;r.width=AR_VW;r.height=AR_VH;r.fps=AR_RATE/AR_VSTEP;r.ticks=s.ticks;r.units=s.ticks/AR_VSTEP;ar_source_close(&s);}
 else {AmMidi m;am_midi_init(&m);if(!am_midi_load(&m,path))return 0;r.kind=AR_KIT_MIDI;r.ppqn=m.ppqn;r.tempo=m.tempo;r.notes=m.count;
 for(size_t i=0;i<m.count;i++){AmNote n=m.notes[i];uint32_t end=n.start+n.length;if(end>r.units)r.units=end;r.channel_mask|=1u<<n.channel;}
 int ok=am_tick_sample(&m,(uint32_t)r.units,AR_RATE,&r.ticks);am_midi_free(&m);if(!ok)return 0;}
 *out=r;return 1;
}
int ar_kit_export(const char *input,const char *output,unsigned kind,uint64_t from,uint64_t to,const ArFrameFx *fx){
 if(!input||!output||!strcmp(input,output)||from>=to||strlen(input)>=AR_PATH||!ar_fx_valid(fx))return 0;
 if(kind!=AR_AUDIO&&kind!=AR_VIDEO)return 0;
 if(kind==AR_VIDEO&&(from%AR_VSTEP||to%AR_VSTEP))return 0;
 if(kind==AR_AUDIO&&fx&&fx->count)return 0;
 ArTimeline t;ar_timeline_init(&t);uint32_t id=ar_add(&t,kind,0,0,to-from,input);
 if(!id){ar_timeline_free(&t);return 0;}ar_clip(&t,id)->in=from;
 ArMedia m;int ok=ar_media_open(&m,&t);if(ok){ok=kind==AR_AUDIO?ar_export_wav(&m,output):ar_export_avi_filtered(&m,output,fx);ar_media_close(&m);}
 ar_timeline_free(&t);return ok;
}
int ar_kit_midi_wav(const char *input,const char *output){
 if(!input||!output||!strcmp(input,output))return 0;AmMidi m;am_midi_init(&m);int ok=am_midi_load(&m,input)&&am_midi_render_wav(&m,output,AR_RATE);am_midi_free(&m);return ok;
}
