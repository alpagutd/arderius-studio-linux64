#include "midi.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include "../../core/fileio.h"
static size_t tempo_lower(const AmTempoMap *m,uint32_t tick){
 size_t lo=0,hi=m->count;while(lo<hi){size_t mid=lo+(hi-lo)/2;if(m->points[mid].tick<tick)lo=mid+1;else hi=mid;}return lo;
}
void am_tempo_free(AmTempoMap *m){if(m){free(m->points);memset(m,0,sizeof *m);}}
int am_tempo_valid(const AmTempoMap *m){
 if(!m||m->count>m->capacity||m->capacity>AM_TEMPO_LIMIT||(m->capacity&&!m->points))return 0;
 for(size_t i=0;i<m->count;i++){AmTempoPoint p=m->points[i];if(!p.tick||!p.tempo||p.tempo>0xffffff||(i&&p.tick<=m->points[i-1].tick))return 0;}return 1;
}
int am_tempo_clone(AmTempoMap *out,const AmTempoMap *m){
 if(!out||!am_tempo_valid(m))return 0;AmTempoMap n={0};
 if(m->count){n.points=malloc(m->count*sizeof *n.points);if(!n.points)return 0;memcpy(n.points,m->points,m->count*sizeof *n.points);n.count=n.capacity=m->count;}
 am_tempo_free(out);*out=n;return 1;
}
int am_tempo_set(AmTempoMap *m,uint32_t tick,uint32_t tempo){
 if(!am_tempo_valid(m)||!tick||!tempo||tempo>0xffffff)return 0;
 size_t i=tempo_lower(m,tick);if(i<m->count&&m->points[i].tick==tick){m->points[i].tempo=tempo;return 1;}
 if(m->count>=AM_TEMPO_LIMIT)return 0;
 if(m->count==m->capacity){size_t cap=m->capacity?m->capacity*2:8;if(cap>AM_TEMPO_LIMIT)cap=AM_TEMPO_LIMIT;AmTempoPoint *p=realloc(m->points,cap*sizeof *p);if(!p)return 0;m->points=p;m->capacity=cap;}
 memmove(m->points+i+1,m->points+i,(m->count-i)*sizeof *m->points);m->points[i]=(AmTempoPoint){tick,tempo};m->count++;return 1;
}
int am_tempo_has(const AmTempoMap *m,uint32_t tick){if(!m||!tick)return 0;size_t i=tempo_lower(m,tick);return i<m->count&&m->points[i].tick==tick;}
int am_tempo_remove(AmTempoMap *m,uint32_t tick){if(!am_tempo_valid(m)||!am_tempo_has(m,tick))return 0;size_t i=tempo_lower(m,tick);memmove(m->points+i,m->points+i+1,(m->count-i-1)*sizeof *m->points);m->count--;return 1;}
uint32_t am_tempo_at(const AmTempoMap *m,uint32_t initial,uint32_t tick){
 if(!m)return initial;size_t i=tempo_lower(m,tick);if(i<m->count&&m->points[i].tick==tick)return m->points[i].tempo;return i?m->points[i-1].tempo:initial;
}
int am_tempo_sample(const AmTempoMap *m,uint32_t initial,uint16_t ppqn,uint32_t tick,uint32_t rate,uint64_t *sample){
 if(!am_tempo_valid(m)||!initial||initial>0xffffff||!ppqn||!rate||!sample)return 0;
 /* Sum segment numerators before division. The total is bounded by
  * UINT32_MAX * 0xffffff < 2^56: no cumulative rounding at tempo changes. */
 uint64_t numerator=0;uint32_t last=0,tempo=initial;
 for(size_t i=0;i<m->count&&m->points[i].tick<tick;i++){AmTempoPoint p=m->points[i];numerator+=(uint64_t)(p.tick-last)*tempo;last=p.tick;tempo=p.tempo;}
 numerator+=(uint64_t)(tick-last)*tempo;
 uint64_t den=(uint64_t)ppqn*1000000u,q=numerator/den,r=numerator%den;
 if(r&&rate>UINT64_MAX/r)return 0;uint64_t frac=r*rate/den;
 if(q>(UINT64_MAX-frac)/rate)return 0;*sample=q*rate+frac;return 1;
}
static size_t meter_lower(const AmMeterMap *m,uint32_t tick){size_t lo=0,hi=m->count;while(lo<hi){size_t mid=lo+(hi-lo)/2;if(m->points[mid].tick<tick)lo=mid+1;else hi=mid;}return lo;}
static uint32_t meter_beat(uint16_t ppqn,AmMeterPoint p){
 if(!ppqn||!p.numerator||p.denominator_power>5)return 0;unsigned denominator=1u<<p.denominator_power;uint32_t four=(uint32_t)ppqn*4;
 return four%denominator?0:four/denominator;
}
void am_meter_free(AmMeterMap *m){if(m){free(m->points);memset(m,0,sizeof *m);}}
int am_meter_valid(const AmMeterMap *m,uint16_t ppqn){
 if(!m||!ppqn||m->count>m->capacity||m->capacity>AM_TEMPO_LIMIT||(m->capacity&&!m->points))return 0;
 for(size_t i=0;i<m->count;i++)if(!meter_beat(ppqn,m->points[i])||(i&&m->points[i].tick<=m->points[i-1].tick))return 0;return 1;
}
int am_meter_clone(AmMeterMap *out,const AmMeterMap *m,uint16_t ppqn){
 if(!out||!am_meter_valid(m,ppqn))return 0;AmMeterMap n={0};
 if(m->count){n.points=malloc(m->count*sizeof *n.points);if(!n.points)return 0;memcpy(n.points,m->points,m->count*sizeof *n.points);n.count=n.capacity=m->count;}
 am_meter_free(out);*out=n;return 1;
}
int am_meter_set(AmMeterMap *m,uint16_t ppqn,AmMeterPoint point){
 if(!am_meter_valid(m,ppqn)||!meter_beat(ppqn,point))return 0;
 size_t i=meter_lower(m,point.tick);if(i<m->count&&m->points[i].tick==point.tick){m->points[i]=point;return 1;}
 if(m->count>=AM_TEMPO_LIMIT)return 0;
 if(m->count==m->capacity){size_t cap=m->capacity?m->capacity*2:8;if(cap>AM_TEMPO_LIMIT)cap=AM_TEMPO_LIMIT;AmMeterPoint *p=realloc(m->points,cap*sizeof *p);if(!p)return 0;m->points=p;m->capacity=cap;}
 memmove(m->points+i+1,m->points+i,(m->count-i)*sizeof *m->points);m->points[i]=point;m->count++;return 1;
}
int am_meter_has(const AmMeterMap *m,uint32_t tick){if(!m)return 0;size_t i=meter_lower(m,tick);return i<m->count&&m->points[i].tick==tick;}
int am_meter_remove(AmMeterMap *m,uint16_t ppqn,uint32_t tick){if(!am_meter_valid(m,ppqn)||!am_meter_has(m,tick))return 0;size_t i=meter_lower(m,tick);memmove(m->points+i,m->points+i+1,(m->count-i-1)*sizeof *m->points);m->count--;return 1;}
int am_meter_position(const AmMeterMap *m,uint16_t ppqn,uint32_t tick,AmMeterPos *out){
 if(!out||!am_meter_valid(m,ppqn))return 0;
 AmMeterPoint p={0,4,2,24,8};uint64_t bars=0;size_t i=0;
 for(;i<m->count&&m->points[i].tick<=tick;i++){
   uint64_t len=(uint64_t)meter_beat(ppqn,p)*p.numerator,d=(uint64_t)m->points[i].tick-p.tick;
   bars+=(d+len-1)/len;p=m->points[i];
 }
 uint32_t beat=meter_beat(ppqn,p);uint64_t len=(uint64_t)beat*p.numerator,d=(uint64_t)tick-p.tick;
 uint64_t start=(uint64_t)p.tick+d/len*len,end=start+len;
 if(i<m->count&&end>m->points[i].tick)end=m->points[i].tick;
 *out=(AmMeterPos){bars+d/len,start,end,beat,(uint32_t)((tick-start)/beat),p.numerator,p.denominator_power};return 1;
}
static int control_value(AmControl e){
 unsigned type=e.status&0xf0;return e.data1<128&&e.data2<128&&(type==0xb0||type==0xe0||(type==0xc0&&!e.data2));
}
static size_t control_bound(const AmControlList *l,uint32_t tick,int upper){
 size_t lo=0,hi=l->count;while(lo<hi){size_t mid=lo+(hi-lo)/2;uint32_t t=l->items[mid].tick;if(t<tick||(upper&&t==tick))lo=mid+1;else hi=mid;}return lo;
}
static int control_shape(const AmControlList *l){return l&&l->count<=l->capacity&&l->capacity<=AM_CONTROL_LIMIT&&(!l->capacity||l->items);}
void am_control_free(AmControlList *l){if(l){free(l->items);memset(l,0,sizeof *l);}}
int am_control_valid(const AmControlList *l){
 if(!control_shape(l))return 0;
 for(size_t i=0;i<l->count;i++)if(!control_value(l->items[i])||(i&&l->items[i].tick<l->items[i-1].tick))return 0;return 1;
}
int am_control_clone(AmControlList *out,const AmControlList *l){
 if(!out||!am_control_valid(l))return 0;AmControlList n={0};
 if(l->count){n.items=malloc(l->count*sizeof *n.items);if(!n.items)return 0;memcpy(n.items,l->items,l->count*sizeof *n.items);n.count=n.capacity=l->count;}
 am_control_free(out);*out=n;return 1;
}
int am_control_add(AmControlList *l,AmControl e){
 if(!control_shape(l)||!control_value(e)||l->count>=AM_CONTROL_LIMIT)return 0;
 size_t pos=control_bound(l,e.tick,1);
 if(l->count==l->capacity){size_t cap=l->capacity?l->capacity*2:16;if(cap>AM_CONTROL_LIMIT)cap=AM_CONTROL_LIMIT;AmControl *p=realloc(l->items,cap*sizeof *p);if(!p)return 0;l->items=p;l->capacity=cap;}
 memmove(l->items+pos+1,l->items+pos,(l->count-pos)*sizeof *l->items);l->items[pos]=e;l->count++;return 1;
}
static int same_control(AmControl a,AmControl b){return a.status==b.status&&((a.status&0xf0)!=0xb0||a.data1==b.data1);}
int am_control_set(AmControlList *l,AmControl e){
 if(!am_control_valid(l)||!control_value(e))return 0;
 size_t i=control_bound(l,e.tick,1);while(i&&l->items[i-1].tick==e.tick){--i;if(same_control(l->items[i],e)){l->items[i]=e;return 1;}}return am_control_add(l,e);
}
int am_control_remove(AmControlList *l,uint32_t tick,uint8_t status,uint8_t controller){
 AmControl e={tick,status,controller,0};if(!am_control_valid(l)||!control_value(e))return 0;
 size_t a=control_bound(l,tick,0),end=control_bound(l,tick,1),out=a;
 for(size_t i=a;i<end;i++)if(!same_control(l->items[i],e))l->items[out++]=l->items[i];
 if(out==end)return 0;memmove(l->items+out,l->items+end,(l->count-end)*sizeof *l->items);l->count-=end-out;return 1;
}
void am_midi_init(AmMidi *m){memset(m,0,sizeof *m);m->ppqn=480;m->tempo=500000;}
void am_midi_free(AmMidi *m){if(m){free(m->notes);am_tempo_free(&m->timing);am_meter_free(&m->meter);am_control_free(&m->controls);am_midi_init(m);}}
static int valid(AmNote n){return n.length&&n.start<=UINT32_MAX-n.length&&n.key<128&&n.velocity>0&&n.velocity<128&&n.channel<16;}
static int intersects(AmNote a,AmNote b){return a.channel==b.channel&&a.key==b.key&&a.start<b.start+b.length&&b.start<a.start+a.length;}
int am_midi_add(AmMidi *m,AmNote n){
    if(!m||!valid(n))return 0;
    for(size_t i=0;i<m->count;i++)if(intersects(n,m->notes[i]))return 0;
    if(m->count==m->capacity){size_t cap=m->capacity?m->capacity*2:16;if(cap<m->capacity||cap>SIZE_MAX/sizeof n)return 0;AmNote *p=realloc(m->notes,cap*sizeof n);if(!p)return 0;m->notes=p;m->capacity=cap;}
    m->notes[m->count++]=n;return 1;
}
int am_midi_remove(AmMidi *m,size_t i){if(!m||i>=m->count)return 0;memmove(m->notes+i,m->notes+i+1,(m->count-i-1)*sizeof *m->notes);m->count--;return 1;}
int am_midi_quantize(AmMidi *m,uint32_t grid){
    if(!m||!grid)return 0;
    AmMidi tmp;am_midi_init(&tmp);tmp.ppqn=m->ppqn;tmp.tempo=m->tempo;if(!am_tempo_clone(&tmp.timing,&m->timing)||!am_meter_clone(&tmp.meter,&m->meter,m->ppqn)||!am_control_clone(&tmp.controls,&m->controls)){am_midi_free(&tmp);return 0;}
    for(size_t i=0;i<m->count;i++){AmNote n=m->notes[i];uint64_t start=((uint64_t)n.start+grid/2)/grid*grid;if(start>UINT32_MAX){am_midi_free(&tmp);return 0;}n.start=(uint32_t)start;if(!am_midi_add(&tmp,n)){am_midi_free(&tmp);return 0;}}
    am_midi_free(m);*m=tmp;return 1;
}
int am_tick_sample(const AmMidi *m,uint32_t tick,uint32_t rate,uint64_t *sample){
 return m&&am_tempo_sample(&m->timing,m->tempo,m->ppqn,tick,rate,sample);
}
static void be32(unsigned char *p,uint32_t v){p[0]=(unsigned char)(v>>24);p[1]=(unsigned char)(v>>16);p[2]=(unsigned char)(v>>8);p[3]=(unsigned char)v;}
static uint32_t getbe(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
typedef struct {uint32_t tick;uint8_t status,key,vel;uint32_t tempo,order;} Event;
static unsigned event_rank(Event e){return e.status==0xff?0:(e.status&0xf0)==0x80?1:(e.status&0xf0)==0x90?3:2;}
static int cmp(const void *a,const void *b){
    const Event *x=a,*y=b;
    if(x->tick!=y->tick)return x->tick<y->tick?-1:1;
    unsigned rx=event_rank(*x),ry=event_rank(*y);if(rx!=ry)return rx<ry?-1:1;if(rx==2)return x->order<y->order?-1:x->order>y->order;
    if(x->status!=y->status)return x->status<y->status?-1:1;
    if(x->key!=y->key)return x->key<y->key?-1:1;
    return 0;
}
static unsigned varsize(uint32_t n){if(n>0x0fffffff)return 0;unsigned bytes=1;while((n>>=7))bytes++;return bytes;}
static int writevar(ArFile *f,uint32_t n){
    unsigned char b[4];size_t i=4;if(n>0x0fffffff)return 0;
    b[--i]=(unsigned char)(n&127);while((n>>=7)){b[--i]=(unsigned char)((n&127)|128);}
    return ar_fwrite(b+i,1,4-i,f)==4-i;
}
/* One sorted event table, at most 16 channel passes. A conductor track
 * owns all tempo/signature events. No duplication of samples or notes. */
static int event_track(Event e,int track){
 return track==-2||(track==-1?e.status==0xff:e.status!=0xff&&(e.status&15)==track);
}
static int write_track(ArFile *f,const AmMidi *m,const Event *events,size_t count,int track){
 int conductor=track<0;uint64_t chunk=conductor?11:4;uint32_t last=0;
 for(size_t i=0;i<count;i++)if(event_track(events[i],track)){
   unsigned len=varsize(events[i].tick-last),bytes=events[i].status==0xff?(events[i].key==0x58?7:6):(events[i].status&0xf0)==0xc0?2:3;
   if(!len||chunk>UINT32_MAX-len-bytes)return 0;chunk+=len+bytes;last=events[i].tick;
 }
 unsigned char hdr[8]={'M','T','r','k',0,0,0,0};be32(hdr+4,(uint32_t)chunk);
 int ok=ar_fwrite(hdr,1,sizeof hdr,f)==sizeof hdr;
 if(conductor){unsigned char tempo[]={0,0xff,0x51,3,(unsigned char)(m->tempo>>16),(unsigned char)(m->tempo>>8),(unsigned char)m->tempo};ok=ok&&ar_fwrite(tempo,1,sizeof tempo,f)==sizeof tempo;}
 uint32_t prev=0;
 for(size_t i=0;ok&&i<count;i++)if(event_track(events[i],track)){
   Event e=events[i];ok=writevar(f,e.tick-prev);
   if(e.status==0xff&&e.key==0x58){unsigned char msg[]={0xff,0x58,4,(unsigned char)(e.tempo>>24),(unsigned char)(e.tempo>>16),(unsigned char)(e.tempo>>8),(unsigned char)e.tempo};ok=ok&&ar_fwrite(msg,1,7,f)==7;}
   else if(e.status==0xff){unsigned char msg[]={0xff,0x51,3,(unsigned char)(e.tempo>>16),(unsigned char)(e.tempo>>8),(unsigned char)e.tempo};ok=ok&&ar_fwrite(msg,1,6,f)==6;}
   else{unsigned char msg[]={e.status,e.key,e.vel};size_t bytes=(e.status&0xf0)==0xc0?2:3;ok=ok&&ar_fwrite(msg,1,bytes,f)==bytes;}prev=e.tick;
 }
 unsigned char end[]={0,0xff,0x2f,0};return ok&&ar_fwrite(end,1,4,f)==4;
}
int am_midi_save_format(const AmMidi *m,const char *path,unsigned format){
 if(format>1||!m||!path||!*path||strlen(path)>500||!m->ppqn||m->ppqn>32767||!m->tempo||m->tempo>0xffffff||!am_tempo_valid(&m->timing)||!am_meter_valid(&m->meter,m->ppqn)||!am_control_valid(&m->controls)||m->timing.count+m->meter.count+m->controls.count>SIZE_MAX/sizeof(Event)||m->count>(SIZE_MAX/sizeof(Event)-m->timing.count-m->meter.count-m->controls.count)/2)return 0;
 size_t count=2*m->count+m->timing.count+m->meter.count+m->controls.count;
 Event *events=count?malloc(count*sizeof *events):NULL;if(count&&!events)return 0;
 unsigned channels=0;
 for(size_t i=0;i<m->count;i++){
   AmNote n=m->notes[i];if(!valid(n)){free(events);return 0;}channels|=1u<<n.channel;
   events[2*i]=(Event){n.start,(uint8_t)(0x90|n.channel),n.key,n.velocity,0,0};
   events[2*i+1]=(Event){n.start+n.length,(uint8_t)(0x80|n.channel),n.key,0,0,0};
 }
 for(size_t i=0;i<m->timing.count;i++)events[2*m->count+i]=(Event){m->timing.points[i].tick,0xff,0x51,0,m->timing.points[i].tempo,0};
 for(size_t i=0;i<m->meter.count;i++){AmMeterPoint p=m->meter.points[i];uint32_t packed=(uint32_t)p.numerator<<24|(uint32_t)p.denominator_power<<16|(uint32_t)p.clocks<<8|p.thirtyseconds;events[2*m->count+m->timing.count+i]=(Event){p.tick,0xff,0x58,0,packed,0};}
 for(size_t i=0;i<m->controls.count;i++){AmControl e=m->controls.items[i];channels|=1u<<(e.status&15);events[2*m->count+m->timing.count+m->meter.count+i]=(Event){e.tick,e.status,e.data1,e.data2,0,(uint32_t)i};}
 if(count)qsort(events,count,sizeof *events,cmp);
 unsigned tracks=1;if(format)for(unsigned i=0;i<16;i++)if(channels&(1u<<i))tracks++;
 ArFile *f=ar_stage_open(path,0);if(!f){free(events);return 0;}
 unsigned char hdr[14]={'M','T','h','d',0,0,0,6,0,(unsigned char)format,0,(unsigned char)tracks,(unsigned char)(m->ppqn>>8),(unsigned char)m->ppqn};
 int ok=ar_fwrite(hdr,1,sizeof hdr,f)==sizeof hdr&&write_track(f,m,events,count,format?-1:-2);
 if(format)for(unsigned i=0;ok&&i<16;i++)if(channels&(1u<<i))ok=write_track(f,m,events,count,(int)i);
 free(events);return ar_stage_finish(f,path,ok,0);
}
int am_midi_save(const AmMidi *m,const char *path){return am_midi_save_format(m,path,0);}
/* Format 0 and synchronous format 1. The model deliberately merges tracks
 * by channel, rejecting ambiguous overlapping pitches and unsupported events. */
static int readbyte(ArFile *f,uint32_t *remaining){if(!*remaining)return -1;int c=ar_fgetc(f);if(c==EOF)return -1;--*remaining;return c;}
static int readvar(ArFile *f,uint32_t *n,uint32_t *remain){
    *n=0;for(unsigned i=0;i<4;i++){int c=readbyte(f,remain);if(c<0)return 0;*n=(*n<<7)|(unsigned)(c&127);if(!(c&128))return 1;}return 0;
}
static int tempo_import(AmMidi *t,uint32_t tick,uint32_t tempo,int strict,int *initial_seen){
 if(!tick){if(strict&&*initial_seen&&t->tempo!=tempo)return 0;t->tempo=tempo;*initial_seen=1;return 1;}
 if(strict&&am_tempo_has(&t->timing,tick)&&am_tempo_at(&t->timing,t->tempo,tick)!=tempo)return 0;
 return am_tempo_set(&t->timing,tick,tempo);
}
static int meter_import(AmMidi *t,AmMeterPoint p,int strict){
 if(strict&&am_meter_has(&t->meter,p.tick)){
   size_t i=meter_lower(&t->meter,p.tick);AmMeterPoint old=t->meter.points[i];
   if(old.numerator!=p.numerator||old.denominator_power!=p.denominator_power||old.clocks!=p.clocks||old.thirtyseconds!=p.thirtyseconds)return 0;
 }
 return am_meter_set(&t->meter,t->ppqn,p);
}
static int read_track(ArFile *f,AmMidi *t,uint32_t remain,int strict,int *initial_seen){
 int ok=1,running=0,ended=0;uint32_t tick=0;
    uint32_t starts[16][128]={0};uint8_t active[16][128]={0};
    while(ok&&remain){
        uint32_t d;ok=readvar(f,&d,&remain)&&tick<=UINT32_MAX-d;if(!ok)break;tick+=d;
        int c=readbyte(f,&remain);if(c<0){ok=0;break;}int a=-1;
        if(c<128){if(!running){ok=0;break;}a=c;c=running;}
        if(c==0xff){
            running=0;int type=readbyte(f,&remain);uint32_t len;
            if(type<0||!readvar(f,&len,&remain)||len>remain){ok=0;break;}
            if(type==0x2f){ok=len==0&&remain==0;ended=1;break;}
            if(type==0x51){if(len!=3){ok=0;break;}int x=readbyte(f,&remain),y=readbyte(f,&remain),z=readbyte(f,&remain);if(x<0||y<0||z<0){ok=0;break;}uint32_t tempo=(uint32_t)x<<16|(uint32_t)y<<8|(unsigned)z;if(!tempo){ok=0;break;}ok=tempo_import(t,tick,tempo,strict,initial_seen);}
            else if(type==0x58){if(len!=4){ok=0;break;}int n=readbyte(f,&remain),d=readbyte(f,&remain),cl=readbyte(f,&remain),ts=readbyte(f,&remain);if(n<1||d<0||cl<0||ts<0){ok=0;break;}ok=meter_import(t,(AmMeterPoint){tick,(uint8_t)n,(uint8_t)d,(uint8_t)cl,(uint8_t)ts},strict);}
            else { /* Track name and nonmusical metadata only; reject other performance data. */
                if(type!=0x03&&type!=0x01&&type!=0x02&&type!=0x59){ok=0;break;}
                for(uint32_t i=0;i<len;i++)if(readbyte(f,&remain)<0){ok=0;break;}
            }
        }else if((c&0xf0)==0x80||(c&0xf0)==0x90){
            running=c;int channel=c&15,key=a<0?readbyte(f,&remain):a,vel=readbyte(f,&remain);
            if(key<0||key>127||vel<0||vel>127){ok=0;break;}
            if((c&0xf0)==0x90&&vel){
                if(active[channel][key]){ok=0;break;}
                active[channel][key]=(uint8_t)vel;starts[channel][key]=tick;
            }else{uint8_t v=active[channel][key];uint32_t start=starts[channel][key];if(!v||tick<=start){ok=0;break;}
                active[channel][key]=0;ok=am_midi_add(t,(AmNote){start,tick-start,(uint8_t)key,v,(uint8_t)channel});
            }
        }else if((c&0xf0)==0xb0||(c&0xf0)==0xc0||(c&0xf0)==0xe0){
            running=c;int data1=a<0?readbyte(f,&remain):a,data2=(c&0xf0)==0xc0?0:readbyte(f,&remain);
            if(data1<0||data1>127||data2<0||data2>127){ok=0;break;}
            ok=am_control_add(&t->controls,(AmControl){tick,(uint8_t)c,(uint8_t)data1,(uint8_t)data2});
        }else ok=0;
    }
    for(size_t i=0;i<16;i++)for(size_t j=0;j<128;j++)if(active[i][j])ok=0;
    return ok&&ended&&!remain&&!ar_ferror(f);
}
int am_midi_load(AmMidi *m,const char *path){
 if(!m)return 0;ArFile *f=ar_fopen(path,"rb");if(!f)return 0;
 unsigned char h[14];int ok=ar_fread(h,1,sizeof h,f)==sizeof h&&!memcmp(h,"MThd",4)&&getbe(h+4)==6&&h[8]==0&&h[9]<=1&&!(h[12]&128);
 AmMidi t;am_midi_init(&t);unsigned format=0,tracks=0;int initial_seen=0;
 if(ok){format=h[9];tracks=(unsigned)h[10]*256+h[11];t.ppqn=(uint16_t)((unsigned)h[12]*256+h[13]);ok=t.ppqn&&tracks&&tracks<=1024&&(format||tracks==1);}
 for(unsigned tr=0;ok&&tr<tracks;tr++){unsigned char chunk[8];ok=ar_fread(chunk,1,8,f)==8&&!memcmp(chunk,"MTrk",4);if(ok)ok=read_track(f,&t,getbe(chunk+4),format!=0,&initial_seen);}
 ok=ok&&!ar_ferror(f)&&ar_fgetc(f)==EOF&&!ar_ferror(f);
 ar_fclose(f);if(ok){am_midi_free(m);*m=t;}else am_midi_free(&t);return ok;
}
