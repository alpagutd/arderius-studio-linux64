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
static int stock_config_valid(ArStockFx c){
 return (!c.hp||(c.hp>=20&&c.hp<=12000))&&(!c.lp||(c.lp>=40&&c.lp<=20000))&&
   (!c.hp||!c.lp||c.hp<c.lp)&&c.bypass<=1&&
   (c.threshold?(c.threshold<=60&&c.ratio>=2&&c.ratio<=20&&c.attack>=1&&c.attack<=100&&c.release>=5&&c.release<=250):
               (!c.ratio&&!c.attack&&!c.release));
}
int ar_stock_active(ArStockFx c){return !c.bypass&&(c.hp||c.lp||c.threshold);}
int ar_stock_count(const ArStockRack *r){
 int n=0;for(unsigned i=0;i<AR_MIX_STRIPS;i++){ArStockFx c=r->strip[i];if(c.hp||c.lp||c.threshold||c.bypass)n++;}return n;
}
int ar_stock_valid(const ArStockRack *r){
 if(!r)return 0;for(unsigned i=0;i<AR_MIX_STRIPS;i++)if(!stock_config_valid(r->strip[i]))return 0;return 1;
}
int ar_stock_edit(ArStockRack *r,unsigned id,const char *text){
 if(!r||!id||id>AR_MIX_STRIPS||!text)return 0;
 ArStockFx c=r->strip[id-1];unsigned v[6]={0};
 if(!strcmp(text,"OFF"))c=(ArStockFx){0};
 else if(!strcmp(text,"BYPASS"))c.bypass=1;
 else if(!strcmp(text,"ON"))c.bypass=0;
 else{
   /* Exactly six unsigned integers; no overflow, signs or trailing tokens. */
   for(unsigned i=0;i<6;i++){
     while(*text==' '||*text=='\t')text++;
     if(*text<'0'||*text>'9')return 0;
     while(*text>='0'&&*text<='9'){if(v[i]>2000)return 0;v[i]=10*v[i]+(unsigned)(*text++-'0');}
     if(i<5&&*text!=' '&&*text!='\t')return 0;
   }
   while(*text==' '||*text=='\t')text++;if(*text)return 0;
   if(v[0]>12000||v[1]>20000||v[2]>60||v[3]>20||v[4]>100||v[5]>250)return 0;
   c=(ArStockFx){(uint16_t)v[0],(uint16_t)v[1],(uint8_t)v[2],(uint8_t)v[3],(uint8_t)v[4],(uint8_t)v[5],0};
 }
 if(!stock_config_valid(c))return 0;r->strip[id-1]=c;return 1;
}
static int auto_parameter(unsigned strip,unsigned param){
 return strip>=1&&strip<=AR_MIX_STRIPS&&param<=AR_AUTO_SEND&&!(param==AR_AUTO_SEND&&strip>AR_LANES);
}
static int auto_point_valid(ArAutoPoint p){
 if(!auto_parameter(p.strip,p.param)||p.at>MAXTIME||p.mode>AR_AUTO_LINEAR)return 0;
 return p.param==AR_AUTO_GAIN?p.value>=0&&p.value<=200:p.param==AR_AUTO_PAN?p.value>=-100&&p.value<=100:p.value>=0&&p.value<=100;
}
static int auto_cmp(const ArAutoPoint *p,unsigned strip,unsigned param,uint64_t at){
 if(p->strip!=strip)return p->strip<strip?-1:1;
 if(p->param!=param)return p->param<param?-1:1;
 return p->at<at?-1:p->at>at?1:0;
}
static size_t auto_lower(const ArAutomation *a,unsigned strip,unsigned param,uint64_t at){
 size_t lo=0,hi=a->count;while(lo<hi){size_t m=lo+(hi-lo)/2;if(auto_cmp(a->points+m,strip,param,at)<0)lo=m+1;else hi=m;}return lo;
}
int ar_auto_valid(const ArAutomation *a){
 if(!a||a->count>a->cap||a->cap>AR_AUTO_LIMIT||(a->cap&&!a->points))return 0;
 for(size_t i=0;i<a->count;i++){
  ArAutoPoint p=a->points[i];if(!auto_point_valid(p)||(i&&auto_cmp(a->points+i-1,p.strip,p.param,p.at)>=0))return 0;
 }return 1;
}
int ar_auto_set(ArAutomation *a,unsigned strip,ArAutoParam param,uint64_t at,int value,ArAutoMode mode){
 if(!a||!auto_parameter(strip,param)||value< -100||value>200||mode<AR_AUTO_STEP||mode>AR_AUTO_LINEAR)return 0;
 ArAutoPoint p={at,(int16_t)value,(uint8_t)strip,(uint8_t)param,(uint8_t)mode};if(!auto_point_valid(p))return 0;
 size_t i=auto_lower(a,strip,param,at);
 if(i<a->count&&!auto_cmp(a->points+i,strip,param,at)){a->points[i]=p;return 1;}
 if(a->count>=AR_AUTO_LIMIT)return 0;
 if(a->count==a->cap){size_t cap=a->cap?a->cap*2:8;if(cap>AR_AUTO_LIMIT)cap=AR_AUTO_LIMIT;ArAutoPoint *v=realloc(a->points,cap*sizeof *v);if(!v)return 0;a->points=v;a->cap=cap;}
 memmove(a->points+i+1,a->points+i,(a->count-i)*sizeof *a->points);a->points[i]=p;a->count++;return 1;
}
int ar_auto_remove(ArAutomation *a,unsigned strip,ArAutoParam param,uint64_t at){
 if(!a||!auto_parameter(strip,param))return 0;size_t i=auto_lower(a,strip,param,at);
 if(i>=a->count||auto_cmp(a->points+i,strip,param,at))return 0;
 memmove(a->points+i,a->points+i+1,(a->count-i-1)*sizeof *a->points);a->count--;if(!a->count){free(a->points);memset(a,0,sizeof *a);}return 1;
}
static void auto_lane(const ArAutomation *a,unsigned strip,ArAutoParam param,size_t *lo,size_t *hi){
 *lo=auto_lower(a,strip,param,0);*hi=auto_lower(a,strip,(unsigned)param+1,0);
}
int ar_auto_clear(ArAutomation *a,unsigned strip,ArAutoParam param){
 if(!a||!auto_parameter(strip,param))return 0;size_t lo,hi;auto_lane(a,strip,param,&lo,&hi);
 if(lo==hi)return 0;memmove(a->points+lo,a->points+hi,(a->count-hi)*sizeof *a->points);a->count-=hi-lo;if(!a->count){free(a->points);memset(a,0,sizeof *a);}return 1;
}
size_t ar_auto_count(const ArAutomation *a,unsigned strip,ArAutoParam param){
 if(!a||!auto_parameter(strip,param))return 0;size_t lo,hi;auto_lane(a,strip,param,&lo,&hi);return hi-lo;
}
void ar_auto_cursor(ArAutoCursor *c,const ArAutomation *a,unsigned strip,ArAutoParam param,uint64_t at,double manual){
 *c=(ArAutoCursor){NULL,0,0,manual};if(!a||!a->count||!auto_parameter(strip,param))return;
 size_t lo,hi;auto_lane(a,strip,param,&lo,&hi);if(lo==hi)return;
 size_t next=auto_lower(a,strip,param,at);c->points=a->points+lo;c->count=hi-lo;c->next=next-lo;
}
double ar_auto_next(ArAutoCursor *c,uint64_t at){
 while(c->next<c->count&&c->points[c->next].at<=at)c->next++;
 if(!c->next)return c->manual;const ArAutoPoint *p=c->points+c->next-1;
 if(p->mode==AR_AUTO_LINEAR&&c->next<c->count){
  const ArAutoPoint *q=p+1;return p->value+(q->value-p->value)*((double)(at-p->at)/(double)(q->at-p->at));
 }return p->value;
}
double ar_auto_value(const ArAutomation *a,unsigned strip,ArAutoParam param,uint64_t at,double manual){
 ArAutoCursor c;ar_auto_cursor(&c,a,strip,param,at,manual);return ar_auto_next(&c,at);
}
static int auto_param_text(const char *s,ArAutoParam *p){
 if(!strcmp(s,"G")||!strcmp(s,"GAIN"))*p=AR_AUTO_GAIN;
 else if(!strcmp(s,"P")||!strcmp(s,"PAN"))*p=AR_AUTO_PAN;
 else if(!strcmp(s,"S")||!strcmp(s,"SEND"))*p=AR_AUTO_SEND;
 else return 0;return 1;
}
int ar_auto_parse_sample(const char *text,uint64_t *out){
 if(!text||!*text||!out)return 0;uint64_t n=0;for(;*text;text++){if(*text<'0'||*text>'9')return 0;unsigned d=(unsigned)(*text-'0');if(n>(MAXTIME-d)/10)return 0;n=n*10+d;}*out=n;return 1;
}
int ar_auto_edit_text(ArAutomation *a,unsigned strip,uint64_t at,const char *text){
 if(!a||!text)return 0;char token[3][16];unsigned n=0;
 while(*text){while(*text==' '||*text=='\t')text++;if(!*text)break;if(n==3)return 0;size_t k=0;
  while(*text&&*text!=' '&&*text!='\t'){if(k+1>=sizeof token[0])return 0;token[n][k++]=*text++;}token[n++][k]=0;
 }
 ArAutoParam p;
 if(n==2&&auto_param_text(token[1],&p)){
  if(!strcmp(token[0],"DEL"))return ar_auto_remove(a,strip,p,at);
  if(!strcmp(token[0],"CLEAR"))return ar_auto_clear(a,strip,p);
 }
 if(n!=3||!auto_param_text(token[0],&p))return 0;
 const char *v=token[1];int sign=1,number=0;if(*v=='-'){sign=-1;v++;}if(!*v)return 0;
 for(;*v;v++){if(*v<'0'||*v>'9'||number>20)return 0;number=number*10+*v-'0';if(number>200)return 0;}
 ArAutoMode mode;if(!strcmp(token[2],"L")||!strcmp(token[2],"LINEAR"))mode=AR_AUTO_LINEAR;
 else if(!strcmp(token[2],"S")||!strcmp(token[2],"STEP"))mode=AR_AUTO_STEP;else return 0;
 return ar_auto_set(a,strip,p,at,sign*number,mode);
}
void ar_timeline_init(ArTimeline *t){memset(t,0,sizeof *t);t->next=1;ar_tracks_init(&t->layout);ar_mixer_init(&t->mixer);}
void ar_timeline_free(ArTimeline *t){free(t->clips);free(t->automation.points);ar_timeline_init(t);}
static int grow(ArTimeline *t){if(t->count<t->cap)return 1;size_t n=t->cap?t->cap*2:16;if(n<t->cap||n>SIZE_MAX/sizeof(ArClip))return 0;ArClip *p=realloc(t->clips,n*sizeof *p);if(!p)return 0;t->clips=p;t->cap=n;return 1;}
int ar_timeline_clone(ArTimeline *out,const ArTimeline *t){
 ArTimeline n=*t;n.clips=NULL;n.cap=t->count;n.automation.points=NULL;n.automation.cap=t->automation.count;
 if(n.cap){if(n.cap>SIZE_MAX/sizeof(ArClip))return 0;n.clips=malloc(n.cap*sizeof(ArClip));if(!n.clips)return 0;memcpy(n.clips,t->clips,n.cap*sizeof(ArClip));}
 if(n.automation.cap){n.automation.points=malloc(n.automation.cap*sizeof(ArAutoPoint));if(!n.automation.points){free(n.clips);return 0;}memcpy(n.automation.points,t->automation.points,n.automation.cap*sizeof(ArAutoPoint));}
 ar_timeline_free(out);*out=n;return 1;
}
size_t ar_timeline_memory(const ArTimeline *t){
 size_t n=sizeof *t;if(t->cap>(SIZE_MAX-n)/sizeof(ArClip))return SIZE_MAX;n+=t->cap*sizeof(ArClip);
 return t->automation.cap>(SIZE_MAX-n)/sizeof(ArAutoPoint)?SIZE_MAX:n+t->automation.cap*sizeof(ArAutoPoint);
}
ArClip *ar_clip(ArTimeline *t,uint32_t id){for(size_t i=0;i<t->count;i++)if(t->clips[i].id==id)return &t->clips[i];return NULL;}
static int validclip(const ArClip *c){return c->id&&(c->kind==AR_AUDIO||c->kind==AR_VIDEO)&&c->track<AR_TRACKS&&c->len&&c->start<=MAXTIME&&c->in<=MAXTIME&&c->len<=MAXTIME-c->start&&c->len<=MAXTIME-c->in&&c->gain>=0&&c->gain<=200&&c->pan>=-100&&c->pan<=100&&c->fadein<=c->len&&c->fadeout<=c->len&&c->path[0]&&memchr(c->path,0,AR_PATH);}
int ar_timeline_valid(const ArTimeline *t){if(!ar_tracks_valid(&t->layout)||!ar_mixer_valid(&t->mixer)||!ar_auto_valid(&t->automation)||!ar_stock_valid(&t->stock)||!t->next||t->count>t->cap||(t->mute|t->solo)&~255u)return 0;for(size_t i=0;i<t->count;i++){const ArClip *c=t->clips+i;if(!validclip(c)||c->id>=t->next)return 0;for(size_t j=0;j<i;j++)if(t->clips[j].id==c->id)return 0;}return 1;}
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
/* ARDMED05: fixed explicit little-endian strip fields (no padding). */
int ar_stock_write(const ArStockRack *r,ArFile *f){
 if(!ar_stock_valid(r))return 0;
 for(unsigned i=0;i<AR_MIX_STRIPS;i++){ArStockFx c=r->strip[i];
  unsigned char b[9]={c.hp,c.hp>>8,c.lp,c.lp>>8,c.threshold,c.ratio,c.attack,c.release,c.bypass};
  if(ar_fwrite(b,1,sizeof b,f)!=sizeof b)return 0;
 }return 1;
}
int ar_stock_read(ArStockRack *r,ArFile *f){
 ArStockRack n={0};for(unsigned i=0;i<AR_MIX_STRIPS;i++){
  unsigned char b[9];if(ar_fread(b,1,sizeof b,f)!=sizeof b)return 0;
  n.strip[i]=(ArStockFx){(uint16_t)(b[0]|b[1]<<8),(uint16_t)(b[2]|b[3]<<8),b[4],b[5],b[6],b[7],b[8]};
 }if(!ar_stock_valid(&n))return 0;*r=n;return 1;
}
/* ARDMED04 appends this little-endian automation table after mixer values. */
int ar_auto_write(const ArAutomation *a,ArFile *f){
 if(!ar_auto_valid(a)||!w32(f,(uint32_t)a->count))return 0;
 for(size_t i=0;i<a->count;i++){ArAutoPoint p=a->points[i];if(!w64(f,p.at)||!w32(f,p.strip)||!w32(f,p.param)||!w32(f,(uint32_t)(p.value+100))||!w32(f,p.mode))return 0;}
 return 1;
}
int ar_auto_read(ArAutomation *a,ArFile *f){
 uint32_t count;if(!a||!r32(f,&count)||count>AR_AUTO_LIMIT)return 0;
 ArAutomation n={0};if(count){n.points=calloc(count,sizeof *n.points);if(!n.points)return 0;n.cap=count;}
 for(uint32_t i=0;i<count;i++){uint64_t at;uint32_t strip,param,value,mode;
  if(!r64(f,&at)||!r32(f,&strip)||!r32(f,&param)||!r32(f,&value)||!r32(f,&mode)||strip>AR_MIX_STRIPS||param>AR_AUTO_SEND||value>300||mode>AR_AUTO_LINEAR){free(n.points);return 0;}
  n.points[n.count++]=(ArAutoPoint){at,(int16_t)((int)value-100),(uint8_t)strip,(uint8_t)param,(uint8_t)mode};
 }
 if(!ar_auto_valid(&n)){free(n.points);return 0;}free(a->points);*a=n;return 1;
}
int ar_timeline_write(const ArTimeline *t,ArFile *f){if(!ar_timeline_valid(t)||t->count>UINT32_MAX)return 0;if(ar_fwrite("ARDTL01\0",1,8,f)!=8||!w32(f,(uint32_t)t->count)||!w32(f,t->next)||!w32(f,t->mute)||!w32(f,t->solo))return 0;for(size_t i=0;i<t->count;i++){const ArClip *c=t->clips+i;uint32_t n=(uint32_t)strlen(c->path);if(!w32(f,c->id)||!w32(f,c->kind)||!w32(f,c->track)||!w64(f,c->start)||!w64(f,c->in)||!w64(f,c->len)||!w32(f,(uint32_t)c->gain)||!w32(f,(uint32_t)(c->pan+100))||!w64(f,c->fadein)||!w64(f,c->fadeout)||!w32(f,n)||ar_fwrite(c->path,1,n,f)!=n)return 0;}return 1;}
int ar_save(const ArTimeline *t,const char *path){if(t->automation.count||ar_stock_count(&t->stock)){ar_io_fail("Automation and stock effects require a shared .arm project");return 0;}ArFile *f=ar_stage_open(path,1);if(!f)return 0;return ar_stage_finish(f,path,ar_timeline_write(t,f),1);}
int ar_timeline_read(ArTimeline *out,ArFile *f){if(!out||!f)return 0;ArTimeline t;ar_timeline_init(&t);char magic[8];uint32_t count;int ok=ar_fread(magic,1,8,f)==8&&!memcmp(magic,"ARDTL01\0",8)&&r32(f,&count)&&r32(f,&t.next)&&r32(f,&t.mute)&&r32(f,&t.solo);if(ok){for(uint32_t i=0;i<count;i++){ArClip c={0};uint32_t gain,pan,n;if(!r32(f,&c.id)||!r32(f,&c.kind)||!r32(f,&c.track)||!r64(f,&c.start)||!r64(f,&c.in)||!r64(f,&c.len)||!r32(f,&gain)||!r32(f,&pan)||gain>200||pan>200||!r64(f,&c.fadein)||!r64(f,&c.fadeout)||!r32(f,&n)||!n||n>=AR_PATH||ar_fread(c.path,1,n,f)!=n||memchr(c.path,0,n)||!grow(&t)){ok=0;break;}c.gain=(int)gain;c.pan=(int)pan-100;if(!validclip(&c)){ok=0;break;}t.clips[t.count++]=c;}}if(ok)ok=!ar_ferror(f)&&ar_timeline_valid(&t);if(ok){ar_timeline_free(out);*out=t;}else ar_timeline_free(&t);return ok;}
int ar_load(ArTimeline *out,const char *path){ar_io_clear();ArFile *f=ar_fopen(path,"rb");if(!f)return 0;ArTimeline t;ar_timeline_init(&t);int ok=ar_timeline_read(&t,f)&&ar_fgetc(f)==EOF&&!ar_ferror(f);ar_fclose(f);if(ok){ar_timeline_free(out);*out=t;}else ar_timeline_free(&t);return ok;}
typedef struct {ArTimeline before,after;} Change;
static void drop(void *v){Change *c=v;ar_timeline_free(&c->before);ar_timeline_free(&c->after);free(c);}
static int apply(void *ctx,void *v,int forward){Change *c=v;return ar_timeline_clone(ctx,forward?&c->after:&c->before);}
int ar_record(ArHistory *h,ArTimeline *t,ArTimeline *before){Change *c=malloc(sizeof *c);if(!c)goto bad;ar_timeline_init(&c->after);c->before=*before;ar_timeline_init(before);size_t a=ar_timeline_memory(t),b=ar_timeline_memory(&c->before);if(a>SIZE_MAX-b||!ar_timeline_clone(&c->after,t)||!ar_history_record(h,(ArChange){c,apply,drop,a+b})){ar_timeline_free(t);*t=c->before;ar_timeline_init(&c->before);drop(c);return 0;}return 1;
bad:ar_timeline_free(t);*t=*before;ar_timeline_init(before);return 0;}
