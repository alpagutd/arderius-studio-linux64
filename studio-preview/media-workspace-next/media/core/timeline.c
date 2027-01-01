#include "../../core/fileio.h"
#include "timeline.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
/* Portable project format: fixed little-endian records; no native structs on disk. */
static const uint64_t MAXTIME=UINT64_C(48000)*60*60*24*7;
unsigned ar_track_id(ArLaneKind kind,unsigned slot){
    if(kind==AR_LANE_AUDIO&&slot<AR_TRACKS)return slot+1;
    if(kind==AR_LANE_MIDI&&slot<AR_MIDI_TRACKS)return AR_TRACKS+slot+1;
    return 0;
}
int ar_track_route(unsigned id,ArLaneKind *kind,unsigned *slot){
    if(!id||id>AR_LANES)return 0;
    if(kind)*kind=id<=AR_TRACKS?AR_LANE_AUDIO:AR_LANE_MIDI;
    if(slot)*slot=id<=AR_TRACKS?id-1:id-AR_TRACKS-1;
    return 1;
}
void ar_tracks_init(ArTrackLayout *l){
    memset(l,0,sizeof *l);
    unsigned n=0;
    for(unsigned i=0;i<AR_MIDI_TRACKS;i++){
        if(i<AR_TRACKS)l->order[n++]=(uint8_t)ar_track_id(AR_LANE_AUDIO,i);
        l->order[n++]=(uint8_t)ar_track_id(AR_LANE_MIDI,i);
    }
    for(unsigned id=1;id<=AR_LANES;id++){
        ArLaneKind k;unsigned slot;
        if(ar_track_route(id,&k,&slot))
            snprintf(l->names[id-1],AR_TRACK_NAME,"%s %02u",k==AR_LANE_AUDIO?"Audio":"MIDI",slot+1);
    }
}
static int valid_name(const char *name){
    if(!name||!*name)return 0;
    for(unsigned i=0;i<AR_TRACK_NAME;i++){
        unsigned char c=(unsigned char)name[i];
        if(!c)return 1;
        if(c<32||c==127)return 0;
    }
    return 0;
}
int ar_tracks_valid(const ArTrackLayout *l){
    if(!l)return 0;
    uint32_t seen=0;
    for(unsigned i=0;i<AR_LANES;i++){
        unsigned id=l->order[i];
        if(!id||id>AR_LANES||(seen&(1u<<(id-1)))||!valid_name(l->names[i]))return 0;
        seen|=1u<<(id-1);
    }
    return 1;
}
int ar_track_position(const ArTrackLayout *l,unsigned id){
    if(!l||!id||id>AR_LANES)return -1;
    for(unsigned i=0;i<AR_LANES;i++)if(l->order[i]==id)return (int)i;
    return -1;
}
int ar_track_reorder(ArTrackLayout *l,unsigned id,unsigned position){
    int old=ar_track_position(l,id);
    if(old<0||position>=AR_LANES||!ar_tracks_valid(l))return 0;
    unsigned from=(unsigned)old;
    if(from<position)memmove(l->order+from,l->order+from+1,position-from);
    else if(from>position)memmove(l->order+position+1,l->order+position,from-position);
    l->order[position]=(uint8_t)id;
    return 1;
}
int ar_track_rename(ArTrackLayout *l,unsigned id,const char *name){
    if(!l||!ar_track_route(id,NULL,NULL)||!valid_name(name))return 0;
    char copy[AR_TRACK_NAME]={0};
    memcpy(copy,name,strlen(name));memcpy(l->names[id-1],copy,sizeof copy);
    return 1;
}
void ar_mixer_init(ArMixer *m){
    memset(m,0,sizeof *m);for(unsigned i=0;i<AR_MIX_STRIPS;i++)m->strip[i].gain=100;
}
int ar_mixer_valid(const ArMixer *m){
    if(!m)return 0;
    for(unsigned i=0;i<AR_MIX_STRIPS;i++){
        ArMixStrip c=m->strip[i];
        if(c.gain>200||c.pan< -100||c.pan>100||c.send>100||(i>=AR_LANES&&c.send))return 0;
    }
    return 1;
}
int ar_mixer_set(ArMixer *m,unsigned id,int gain,int pan,int send){
    if(!m||!id||id>AR_MIX_STRIPS||gain<0||gain>200||pan< -100||pan>100||send<0||send>100||(id>AR_LANES&&send))return 0;
    m->strip[id-1]=(ArMixStrip){(uint8_t)gain,(int8_t)pan,(uint8_t)send};return 1;
}
void ar_timeline_init(ArTimeline *t){memset(t,0,sizeof *t);t->next=1;ar_tracks_init(&t->layout);ar_mixer_init(&t->mixer);}
void ar_timeline_free(ArTimeline *t){free(t->clips);ar_timeline_init(t);}
static int grow(ArTimeline *t){if(t->count<t->cap)return 1;size_t n=t->cap?t->cap*2:16;if(n<t->cap||n>SIZE_MAX/sizeof(ArClip))return 0;ArClip *p=realloc(t->clips,n*sizeof *p);if(!p)return 0;t->clips=p;t->cap=n;return 1;}
int ar_timeline_clone(ArTimeline *out,const ArTimeline *t){ArTimeline n=*t;n.clips=NULL;n.cap=t->count;if(n.cap){if(n.cap>SIZE_MAX/sizeof(ArClip))return 0;n.clips=malloc(n.cap*sizeof(ArClip));if(!n.clips)return 0;memcpy(n.clips,t->clips,n.cap*sizeof(ArClip));}ar_timeline_free(out);*out=n;return 1;}
ArClip *ar_clip(ArTimeline *t,uint32_t id){for(size_t i=0;i<t->count;i++)if(t->clips[i].id==id)return &t->clips[i];return NULL;}
static int validclip(const ArClip *c){return c->id&&(c->kind==AR_AUDIO||c->kind==AR_VIDEO)&&c->track<AR_TRACKS&&c->len&&c->start<=MAXTIME&&c->in<=MAXTIME&&c->len<=MAXTIME-c->start&&c->len<=MAXTIME-c->in&&c->gain>=0&&c->gain<=200&&c->pan>=-100&&c->pan<=100&&c->fadein<=c->len&&c->fadeout<=c->len&&c->path[0]&&memchr(c->path,0,AR_PATH);}
int ar_timeline_valid(const ArTimeline *t){if(!ar_tracks_valid(&t->layout)||!ar_mixer_valid(&t->mixer)||!t->next||t->count>t->cap||(t->mute|t->solo)&~255u)return 0;for(size_t i=0;i<t->count;i++){const ArClip *c=t->clips+i;if(!validclip(c)||c->id>=t->next)return 0;for(size_t j=0;j<i;j++)if(t->clips[j].id==c->id)return 0;}return 1;}
uint32_t ar_add(ArTimeline *t,unsigned kind,unsigned track,uint64_t start,uint64_t len,const char *path){if(!path||strlen(path)>=AR_PATH||t->next==UINT32_MAX)return 0;ArClip c={0};c.id=t->next;c.kind=kind;c.track=track;c.start=start;c.len=len;c.gain=100;strcpy(c.path,path);if(!validclip(&c)||!grow(t))return 0;t->clips[t->count++]=c;t->next++;return c.id;}
int ar_remove(ArTimeline *t,uint32_t id){ArClip *c=ar_clip(t,id);if(!c)return 0;size_t i=(size_t)(c-t->clips);memmove(c,c+1,(t->count-i-1)*sizeof *c);t->count--;return 1;}
uint32_t ar_split(ArTimeline *t,uint32_t id,uint64_t at){ArClip *c=ar_clip(t,id);if(!c||at<=c->start||at>=c->start+c->len||t->next==UINT32_MAX)return 0;ArClip a=*c,b=*c;uint64_t part=at-a.start;b.id=t->next;b.start=at;b.in+=part;b.len-=part;a.len=part;
 /* Split preserves source alignment; edge fades are clamped to each clip. */
 a.fadein=a.fadein<a.len?a.fadein:a.len;a.fadeout=0;b.fadein=0;b.fadeout=b.fadeout<b.len?b.fadeout:b.len;
 if(!grow(t))return 0;*ar_clip(t,id)=a;t->clips[t->count++]=b;t->next++;return b.id;}
int ar_move(ArTimeline *t,uint32_t id,unsigned track,uint64_t start){ArClip *c=ar_clip(t,id);if(!c||track>=AR_TRACKS||start>MAXTIME-c->len)return 0;c->track=track;c->start=start;return 1;}
int ar_clip_audio(ArTimeline *t,uint32_t id,int gain,int pan,uint64_t fadein,uint64_t fadeout){
 ArClip *c=ar_clip(t,id);if(!c||c->kind!=AR_AUDIO||gain<0||gain>200||pan< -100||pan>100||fadein>c->len||fadeout>c->len)return 0;
 c->gain=gain;c->pan=pan;c->fadein=fadein;c->fadeout=fadeout;return 1;
}
int ar_trim(ArTimeline *t,uint32_t id,uint64_t from,uint64_t to){ArClip *c=ar_clip(t,id);if(!c||from>=to||to>c->len)return 0;c->in+=from;c->start+=from;c->len=to-from;if(c->fadein>c->len)c->fadein=c->len;if(c->fadeout>c->len)c->fadeout=c->len;return 1;}
uint64_t ar_duration(const ArTimeline *t){uint64_t n=0;for(size_t i=0;i<t->count;i++)if(t->clips[i].start+t->clips[i].len>n)n=t->clips[i].start+t->clips[i].len;return n;}
int ar_audible(const ArTimeline *t,unsigned track){return track<AR_TRACKS&&!(t->mute&(1u<<track))&&(!t->solo||(t->solo&(1u<<track)));}
static int w32(ArFile *f,uint32_t v){unsigned char b[4]={v,v>>8,v>>16,v>>24};return ar_fwrite(b,1,4,f)==4;}
static int w64(ArFile *f,uint64_t v){return w32(f,(uint32_t)v)&&w32(f,(uint32_t)(v>>32));}
static int r32(ArFile *f,uint32_t *v){unsigned char b[4];if(ar_fread(b,1,4,f)!=4)return 0;*v=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;return 1;}
static int r64(ArFile *f,uint64_t *v){uint32_t a,b;if(!r32(f,&a)||!r32(f,&b))return 0;*v=(uint64_t)b<<32|a;return 1;}
int ar_timeline_write(const ArTimeline *t,ArFile *f){if(!ar_timeline_valid(t)||t->count>UINT32_MAX)return 0;if(ar_fwrite("ARDTL01\0",1,8,f)!=8||!w32(f,(uint32_t)t->count)||!w32(f,t->next)||!w32(f,t->mute)||!w32(f,t->solo))return 0;for(size_t i=0;i<t->count;i++){const ArClip *c=t->clips+i;uint32_t n=(uint32_t)strlen(c->path);if(!w32(f,c->id)||!w32(f,c->kind)||!w32(f,c->track)||!w64(f,c->start)||!w64(f,c->in)||!w64(f,c->len)||!w32(f,(uint32_t)c->gain)||!w32(f,(uint32_t)(c->pan+100))||!w64(f,c->fadein)||!w64(f,c->fadeout)||!w32(f,n)||ar_fwrite(c->path,1,n,f)!=n)return 0;}return 1;}
int ar_save(const ArTimeline *t,const char *path){ArFile *f=ar_stage_open(path,1);if(!f)return 0;return ar_stage_finish(f,path,ar_timeline_write(t,f),1);}
int ar_timeline_read(ArTimeline *out,ArFile *f){if(!out||!f)return 0;ArTimeline t;ar_timeline_init(&t);char magic[8];uint32_t count;int ok=ar_fread(magic,1,8,f)==8&&!memcmp(magic,"ARDTL01\0",8)&&r32(f,&count)&&r32(f,&t.next)&&r32(f,&t.mute)&&r32(f,&t.solo);if(ok){for(uint32_t i=0;i<count;i++){ArClip c={0};uint32_t gain,pan,n;if(!r32(f,&c.id)||!r32(f,&c.kind)||!r32(f,&c.track)||!r64(f,&c.start)||!r64(f,&c.in)||!r64(f,&c.len)||!r32(f,&gain)||!r32(f,&pan)||gain>200||pan>200||!r64(f,&c.fadein)||!r64(f,&c.fadeout)||!r32(f,&n)||!n||n>=AR_PATH||ar_fread(c.path,1,n,f)!=n||memchr(c.path,0,n)||!grow(&t)){ok=0;break;}c.gain=(int)gain;c.pan=(int)pan-100;if(!validclip(&c)){ok=0;break;}t.clips[t.count++]=c;}}if(ok)ok=!ar_ferror(f)&&ar_timeline_valid(&t);if(ok){ar_timeline_free(out);*out=t;}else ar_timeline_free(&t);return ok;}
int ar_load(ArTimeline *out,const char *path){ar_io_clear();ArFile *f=ar_fopen(path,"rb");if(!f)return 0;ArTimeline t;ar_timeline_init(&t);int ok=ar_timeline_read(&t,f)&&ar_fgetc(f)==EOF&&!ar_ferror(f);ar_fclose(f);if(ok){ar_timeline_free(out);*out=t;}else ar_timeline_free(&t);return ok;}
typedef struct {ArTimeline before,after;} Change;
static void drop(void *v){Change *c=v;ar_timeline_free(&c->before);ar_timeline_free(&c->after);free(c);}
static int apply(void *ctx,void *v,int forward){Change *c=v;return ar_timeline_clone(ctx,forward?&c->after:&c->before);}
int ar_record(ArHistory *h,ArTimeline *t,ArTimeline *before){Change *c=malloc(sizeof *c);if(!c)goto bad;ar_timeline_init(&c->after);c->before=*before;ar_timeline_init(before);if(!ar_timeline_clone(&c->after,t)||!ar_history_record(h,(ArChange){c,apply,drop,sizeof *c+(t->count+c->before.count)*sizeof(ArClip)})){ar_timeline_free(t);*t=c->before;ar_timeline_init(&c->before);drop(c);return 0;}return 1;
bad:ar_timeline_free(t);*t=*before;ar_timeline_init(before);return 0;}
