#include "session.h"
#include <string.h>
#include <stdlib.h>
int ar_session_load(ArTimeline *t,ArSong *s,const char *path){
 ar_io_clear();ArFile *f=ar_fopen(path,"rb");if(!f)return 0;
 ArTimeline u;ArSong v;ar_timeline_init(&u);ar_song_init(&v);char h[8];
 int ok=ar_fread(h,1,8,f)==8;
 int v2=ok&&!memcmp(h,"ARDMED02",8);
 ok=ok&&(v2||!memcmp(h,"ARDMED01",8))&&ar_timeline_read(&u,f)&&ar_song_read(&v,f);
 if(ok&&v2)ok=ar_fread(u.layout.order,1,sizeof u.layout.order,f)==sizeof u.layout.order&&
    ar_fread(u.layout.names,1,sizeof u.layout.names,f)==sizeof u.layout.names&&ar_tracks_valid(&u.layout);
 ok=ok&&ar_fgetc(f)==EOF&&!ar_ferror(f);
 ar_fclose(f);if(ok){ar_timeline_free(t);*t=u;ar_song_free(s);*s=v;}else{ar_timeline_free(&u);ar_song_free(&v);ar_io_fail("Invalid media workspace project");}return ok;
}
static int check(const char *p,void *ctx){(void)ctx;ArTimeline t;ArSong s;ar_timeline_init(&t);ar_song_init(&s);int ok=ar_session_load(&t,&s,p);ar_timeline_free(&t);ar_song_free(&s);return ok;}
int ar_session_save(const ArTimeline *t,const ArSong *s,const char *path,int replace){
 if(!ar_timeline_valid(t)||!ar_song_valid(s))return 0;ArFile *f=ar_stage_open(path,replace);if(!f)return 0;
 int ok=ar_fwrite("ARDMED02",1,8,f)==8&&ar_timeline_write(t,f)&&ar_song_write(f,s)&&
    ar_fwrite(t->layout.order,1,sizeof t->layout.order,f)==sizeof t->layout.order&&
    ar_fwrite(t->layout.names,1,sizeof t->layout.names,f)==sizeof t->layout.names;
 return ar_stage_finish_checked(f,path,ok,replace,check,NULL);
}
int ar_session_sample(const ArSong *s,uint32_t tick,uint64_t *sample){AmMidi m={0};m.ppqn=s->ppqn;m.tempo=s->tempo;return am_tick_sample(&m,tick,AR_RATE,sample);}
uint32_t ar_session_tick(const ArSong *s,uint64_t sample){
 uint32_t lo=0,hi=UINT32_MAX;while(lo<hi){uint32_t mid=lo+(uint32_t)(((uint64_t)hi-lo+1)/2);uint64_t x;if(ar_session_sample(s,mid,&x)&&x<=sample)lo=mid;else hi=mid-1;}return lo;
}
uint64_t ar_session_duration(const ArTimeline *t,const ArSong *s){uint64_t d=ar_duration(t),m=0;if(ar_session_sample(s,ar_song_duration(s),&m)&&m>d)d=m;return d;}
static int synth_mix(void *ctx,uint64_t at,unsigned n,double *stereo){return ar_synth_mix(ctx,at,n,stereo);}
int ar_session_media(ArMedia *m,ArSynth *synth,const ArTimeline *t,const ArSong *s){
 if(!ar_media_open(m,t))return 0;
 AmMidi notes;am_midi_init(&notes);int ok=ar_song_flatten(&notes,s)&&ar_synth_prepare(synth,&notes,AR_RATE);am_midi_free(&notes);
 if(!ok){ar_media_close(m);return 0;}ar_media_extra(m,synth,synth_mix,ar_session_duration(t,s));return 1;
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
static size_t charge(size_t n,size_t count,size_t unit){
 return count>(SIZE_MAX-n)/unit?SIZE_MAX:n+count*unit;
}
static size_t song_charge(const ArSong *s){
 size_t n=charge(sizeof *s,s->capacity,sizeof(ArPart));
 for(size_t i=0;i<s->count;i++)n=charge(n,s->parts[i].notes.capacity,sizeof(AmNote));
 return n;
}
int ar_session_record_timeline(ArHistory *h,ArSessionTarget *target,ArTimeline *before){
 ArTimeline *alt=malloc(sizeof *alt);
 if(alt){
  size_t a=charge(sizeof *alt,before->cap,sizeof(ArClip)),b=charge(sizeof *alt,target->timeline->cap,sizeof(ArClip));
  *alt=*before;
  if(ar_history_record(h,(ArChange){alt,swap_timeline,drop_timeline,a>b?a:b})){ar_timeline_init(before);return 1;}
  free(alt);
 }
 swap_timeline(target,before,0);ar_timeline_free(before);return 0;
}
int ar_session_record_song(ArHistory *h,ArSessionTarget *target,ArSong *before){
 ArSong *alt=malloc(sizeof *alt);
 if(alt){
  size_t a=song_charge(before),b=song_charge(target->song);
  *alt=*before;
  if(ar_history_record(h,(ArChange){alt,swap_song,drop_song,a>b?a:b})){ar_song_init(before);return 1;}
  free(alt);
 }
 swap_song(target,before,0);ar_song_free(before);return 0;
}
