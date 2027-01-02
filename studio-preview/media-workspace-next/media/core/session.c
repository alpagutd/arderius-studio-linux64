#include "session.h"
#include <string.h>
#include <stdlib.h>
int ar_session_load(ArTimeline *t,ArSong *s,const char *path){
 ar_io_clear();ArFile *f=ar_fopen(path,"rb");if(!f)return 0;
 ArTimeline u;ArSong v;ar_timeline_init(&u);ar_song_init(&v);char h[8];
 int ok=ar_fread(h,1,8,f)==8;
 int v5=ok&&!memcmp(h,"ARDMED05",8);
 int v4=v5||(ok&&!memcmp(h,"ARDMED04",8));
 int v3=ok&&!memcmp(h,"ARDMED03",8);
 int v2=ok&&!memcmp(h,"ARDMED02",8);
 ok=ok&&(v4||v3||v2||!memcmp(h,"ARDMED01",8))&&ar_timeline_read(&u,f)&&ar_song_read(&v,f);
 if(ok&&(v2||v3||v4))ok=ar_fread(u.layout.order,1,sizeof u.layout.order,f)==sizeof u.layout.order&&
    ar_fread(u.layout.names,1,sizeof u.layout.names,f)==sizeof u.layout.names&&ar_tracks_valid(&u.layout);
 if(ok&&(v3||v4))for(unsigned i=1;i<=AR_MIX_STRIPS;i++){
   unsigned char b[3];if(ar_fread(b,1,3,f)!=3||!ar_mixer_set(&u.mixer,i,b[0],(int)b[1]-100,b[2])){ok=0;break;}
 }
 if(ok&&v4)ok=ar_auto_read(&u.automation,f);
 if(ok&&v5)ok=ar_stock_read(&u.stock,f);
 ok=ok&&ar_fgetc(f)==EOF&&!ar_ferror(f);
 ar_fclose(f);if(ok){ar_timeline_free(t);*t=u;ar_song_free(s);*s=v;}else{ar_timeline_free(&u);ar_song_free(&v);ar_io_fail("Invalid media workspace project");}return ok;
}
static int check(const char *p,void *ctx){(void)ctx;ArTimeline t;ArSong s;ar_timeline_init(&t);ar_song_init(&s);int ok=ar_session_load(&t,&s,p);ar_timeline_free(&t);ar_song_free(&s);return ok;}
int ar_session_save(const ArTimeline *t,const ArSong *s,const char *path,int replace){
 if(!ar_timeline_valid(t)||!ar_song_valid(s))return 0;ArFile *f=ar_stage_open(path,replace);if(!f)return 0;
 int stock=ar_stock_count(&t->stock);
 int ok=ar_fwrite(stock?"ARDMED05":t->automation.count?"ARDMED04":"ARDMED03",1,8,f)==8&&ar_timeline_write(t,f)&&ar_song_write(f,s)&&
    ar_fwrite(t->layout.order,1,sizeof t->layout.order,f)==sizeof t->layout.order&&
    ar_fwrite(t->layout.names,1,sizeof t->layout.names,f)==sizeof t->layout.names;
 for(unsigned i=0;ok&&i<AR_MIX_STRIPS;i++){
   ArMixStrip c=t->mixer.strip[i];unsigned char b[3]={c.gain,(unsigned char)(c.pan+100),c.send};ok=ar_fwrite(b,1,3,f)==3;
 }
 if(ok&&(stock||t->automation.count))ok=ar_auto_write(&t->automation,f);
 if(ok&&stock)ok=ar_stock_write(&t->stock,f);
 return ar_stage_finish_checked(f,path,ok,replace,check,NULL);
}
int ar_session_sample(const ArSong *s,uint32_t tick,uint64_t *sample){return s&&am_tempo_sample(&s->timing,s->tempo,s->ppqn,tick,AR_RATE,sample);}
uint32_t ar_session_tick(const ArSong *s,uint64_t sample){
 uint32_t lo=0,hi=UINT32_MAX;while(lo<hi){uint32_t mid=lo+(uint32_t)(((uint64_t)hi-lo+1)/2);uint64_t x;if(ar_session_sample(s,mid,&x)&&x<=sample)lo=mid;else hi=mid-1;}return lo;
}
uint64_t ar_session_duration(const ArTimeline *t,const ArSong *s){uint64_t d=ar_duration(t),m=0;if(ar_session_sample(s,ar_song_duration(s),&m)&&m>d)d=m;return d;}
int ar_session_play_range(const ArTimeline *t,const ArSong *s,uint64_t cursor,const ArLoopSpec *spec,ArPlayRange *out){
 if(!t||!s||!out)return 0;
 uint64_t total=ar_session_duration(t,s),begin=0,end=total;
 ArLoopKind kind=spec?spec->kind:AR_LOOP_NONE;
 switch(kind){
 case AR_LOOP_NONE:case AR_LOOP_SESSION:break;
 case AR_LOOP_MIDI:if(!ar_session_sample(s,ar_song_duration(s),&end))return 0;break;
 case AR_LOOP_PART:{
   const ArPart *part=NULL;for(size_t i=0;i<s->count;i++)if(s->parts[i].id==spec->id){part=s->parts+i;break;}
   if(!part||part->start>UINT32_MAX-part->length||!ar_session_sample(s,part->start,&begin)||!ar_session_sample(s,part->start+part->length,&end))return 0;
   break;
 }
 case AR_LOOP_CLIP:{
   const ArClip *clip=NULL;for(size_t i=0;i<t->count;i++)if(t->clips[i].id==spec->id){clip=t->clips+i;break;}
   if(!clip||clip->start>UINT64_MAX-clip->len)return 0;begin=clip->start;end=clip->start+clip->len;break;
 }
 case AR_LOOP_CUSTOM:begin=spec->begin;end=spec->end;break;
 default:return 0;
 }
 if(begin>=end||end>total)return 0;
 if(cursor<begin||cursor>=end)cursor=begin;
 *out=(ArPlayRange){cursor,begin,end,kind!=AR_LOOP_NONE};return 1;
}
static int synth_channel(void *ctx,unsigned track,uint64_t at,unsigned n,double *stereo){return ar_synth_mix_channel(ctx,track,at,n,stereo);}
int ar_session_prepare_synth(ArSynth *synth,const ArSong *s){
 if(!ar_song_valid(s))return 0;
 ArSong raw=*s;raw.mute=raw.solo=0;
 AmMidi notes;am_midi_init(&notes);int ok=ar_song_flatten(&notes,&raw)&&ar_synth_prepare(synth,&notes,AR_RATE);am_midi_free(&notes);return ok;
}
void ar_session_attach_synth(ArMedia *m,ArSynth *synth,const ArTimeline *t,const ArSong *s){
 ar_media_midi(m,synth,synth_channel,s->mute,s->solo,ar_session_duration(t,s));
}
int ar_session_media(ArMedia *m,ArSynth *synth,const ArTimeline *t,const ArSong *s){
 if(!ar_media_open(m,t))return 0;
 if(!ar_session_prepare_synth(synth,s)){ar_media_close(m);return 0;}
 ar_session_attach_synth(m,synth,t,s);return 1;
}

int ar_session_media_audio(ArMedia *m,ArSynth *synth,const ArTimeline *t,const ArSong *s){
 if(!ar_media_open_audio(m,t))return 0;
 if(!ar_session_prepare_synth(synth,s)){ar_media_close(m);return 0;}
 ar_session_attach_synth(m,synth,t,s);return 1;
}

/* Swap snapshots on undo/redo: one retained model per edit, no allocation
   while restoring an edit. Charge the larger version to the soft budget. */
static int swap_timeline(void *ctx,void *payload,int forward){
 (void)forward;ArSessionTarget *target=ctx;ArTimeline *alt=payload;
 ArTimeline t=*target->timeline;*target->timeline=*alt;*alt=t;return 1;
}
static int swap_song(void *ctx,void *payload,int forward){
 (void)forward;ArSessionTarget *target=ctx;ArSong *alt=payload;
 ArSong s=*target->song;*target->song=*alt;*alt=s;return 1;
}
static void drop_timeline(void *p){ar_timeline_free(p);free(p);}
static void drop_song(void *p){ar_song_free(p);free(p);}
int ar_session_record_timeline(ArHistory *h,ArSessionTarget *target,ArTimeline *before){
 ArTimeline *alt=malloc(sizeof *alt);
 if(alt){
  size_t a=ar_timeline_memory(before),b=ar_timeline_memory(target->timeline);
  *alt=*before;
  if(ar_history_record(h,(ArChange){alt,swap_timeline,drop_timeline,a>b?a:b})){ar_timeline_init(before);return 1;}
  free(alt);
 }
 swap_timeline(target,before,0);ar_timeline_free(before);return 0;
}
int ar_session_record_song(ArHistory *h,ArSessionTarget *target,ArSong *before){
 ArSong *alt=malloc(sizeof *alt);
 if(alt){
  size_t a=ar_song_memory(before),b=ar_song_memory(target->song);
  *alt=*before;
  if(ar_history_record(h,(ArChange){alt,swap_song,drop_song,a>b?a:b})){ar_song_init(before);return 1;}
  free(alt);
 }
 swap_song(target,before,0);ar_song_free(before);return 0;
}
