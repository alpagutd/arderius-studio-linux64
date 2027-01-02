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
void am_midi_init(AmMidi *m){memset(m,0,sizeof *m);m->ppqn=480;m->tempo=500000;}
void am_midi_free(AmMidi *m){if(m){free(m->notes);am_tempo_free(&m->timing);am_meter_free(&m->meter);am_midi_init(m);}}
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
    AmMidi tmp;am_midi_init(&tmp);tmp.ppqn=m->ppqn;tmp.tempo=m->tempo;if(!am_tempo_clone(&tmp.timing,&m->timing)||!am_meter_clone(&tmp.meter,&m->meter,m->ppqn)){am_midi_free(&tmp);return 0;}
    for(size_t i=0;i<m->count;i++){AmNote n=m->notes[i];uint64_t start=((uint64_t)n.start+grid/2)/grid*grid;if(start>UINT32_MAX){am_midi_free(&tmp);return 0;}n.start=(uint32_t)start;if(!am_midi_add(&tmp,n)){am_midi_free(&tmp);return 0;}}
    am_midi_free(m);*m=tmp;return 1;
}
int am_tick_sample(const AmMidi *m,uint32_t tick,uint32_t rate,uint64_t *sample){
 return m&&am_tempo_sample(&m->timing,m->tempo,m->ppqn,tick,rate,sample);
}
static void be32(unsigned char *p,uint32_t v){p[0]=(unsigned char)(v>>24);p[1]=(unsigned char)(v>>16);p[2]=(unsigned char)(v>>8);p[3]=(unsigned char)v;}
static uint32_t getbe(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
typedef struct {uint32_t tick;uint8_t status,key,vel;uint32_t tempo;} Event;
static int cmp(const void *a,const void *b){
    const Event *x=a,*y=b;
    if(x->tick!=y->tick)return x->tick<y->tick?-1:1;
    if(x->status!=y->status){if(x->status==0xff)return -1;if(y->status==0xff)return 1;return x->status<y->status?-1:1;}
    if(x->key!=y->key)return x->key<y->key?-1:1;
    return 0;
}
static unsigned varsize(uint32_t n){if(n>0x0fffffff)return 0;unsigned bytes=1;while((n>>=7))bytes++;return bytes;}
static int writevar(ArFile *f,uint32_t n){
    unsigned char b[4];size_t i=4;if(n>0x0fffffff)return 0;
    b[--i]=(unsigned char)(n&127);while((n>>=7)){b[--i]=(unsigned char)((n&127)|128);}
    return ar_fwrite(b+i,1,4-i,f)==4-i;
}
int am_midi_save(const AmMidi *m,const char *path){
    if(!m||!path||!*path||strlen(path)>500||!m->ppqn||m->ppqn>32767||!m->tempo||m->tempo>0xffffff||!am_tempo_valid(&m->timing)||!am_meter_valid(&m->meter,m->ppqn)||m->count>(SIZE_MAX/sizeof(Event)-m->timing.count-m->meter.count)/2)return 0;
    size_t count=2*m->count+m->timing.count+m->meter.count;
    Event *events=count?malloc(count*sizeof *events):NULL;if(count&&!events)return 0;
    int ok=1;
    for(size_t i=0;i<m->count;i++){
        AmNote n=m->notes[i];if(!valid(n)){ok=0;break;}
        events[2*i]=(Event){n.start,(uint8_t)(0x90|n.channel),n.key,n.velocity,0};
        events[2*i+1]=(Event){n.start+n.length,(uint8_t)(0x80|n.channel),n.key,0,0};
    }
    if(!ok){free(events);return 0;}for(size_t i=0;i<m->timing.count;i++)events[2*m->count+i]=(Event){m->timing.points[i].tick,0xff,0x51,0,m->timing.points[i].tempo};
    for(size_t i=0;i<m->meter.count;i++){AmMeterPoint p=m->meter.points[i];uint32_t packed=(uint32_t)p.numerator<<24|(uint32_t)p.denominator_power<<16|(uint32_t)p.clocks<<8|p.thirtyseconds;events[2*m->count+m->timing.count+i]=(Event){p.tick,0xff,0x58,0,packed};}
    if(count)qsort(events,count,sizeof *events,cmp);
    /* FileIO is intentionally sequential on writers. Precompute SMF chunk size. */
    uint64_t chunk=11;uint32_t last=0;
    for(size_t i=0;i<count;i++){unsigned len=varsize(events[i].tick-last),bytes=events[i].status==0xff?(events[i].key==0x58?7:6):3;if(!len||chunk>UINT32_MAX-len-bytes){free(events);return 0;}chunk+=len+bytes;last=events[i].tick;}
    ArFile *f=ar_stage_open(path,0);if(!f){free(events);return 0;}
    unsigned char hdr[22]={'M','T','h','d',0,0,0,6,0,0,0,1,0,0,'M','T','r','k',0,0,0,0};
    hdr[12]=(unsigned char)(m->ppqn>>8);hdr[13]=(unsigned char)m->ppqn;be32(hdr+18,(uint32_t)chunk);
    unsigned char tempo[]={0,0xff,0x51,3,(unsigned char)(m->tempo>>16),(unsigned char)(m->tempo>>8),(unsigned char)m->tempo};
    ok=ar_fwrite(hdr,1,sizeof hdr,f)==sizeof hdr&&ar_fwrite(tempo,1,sizeof tempo,f)==sizeof tempo;
    uint32_t prev=0;
    for(size_t i=0;ok&&i<count;i++){Event e=events[i];ok=writevar(f,e.tick-prev);if(e.status==0xff&&e.key==0x58){unsigned char msg[]={0xff,0x58,4,(unsigned char)(e.tempo>>24),(unsigned char)(e.tempo>>16),(unsigned char)(e.tempo>>8),(unsigned char)e.tempo};ok=ok&&ar_fwrite(msg,1,7,f)==7;}else if(e.status==0xff){unsigned char msg[]={0xff,0x51,3,(unsigned char)(e.tempo>>16),(unsigned char)(e.tempo>>8),(unsigned char)e.tempo};ok=ok&&ar_fwrite(msg,1,6,f)==6;}else{unsigned char msg[]={e.status,e.key,e.vel};ok=ok&&ar_fwrite(msg,1,3,f)==3;}prev=e.tick;}
    unsigned char end[]={0,0xff,0x2f,0};if(ok)ok=ar_fwrite(end,1,4,f)==4;
    free(events);return ar_stage_finish(f,path,ok,0);
}
/* Format 0 note and tempo events; other performance events still reject. */
static int readbyte(ArFile *f,uint32_t *remaining){if(!*remaining)return -1;int c=ar_fgetc(f);if(c==EOF)return -1;--*remaining;return c;}
static int readvar(ArFile *f,uint32_t *n,uint32_t *remain){
    *n=0;for(unsigned i=0;i<4;i++){int c=readbyte(f,remain);if(c<0)return 0;*n=(*n<<7)|(unsigned)(c&127);if(!(c&128))return 1;}return 0;
}
int am_midi_load(AmMidi *m,const char *path){
    if(!m)return 0;
    ArFile *f=ar_fopen(path,"rb");if(!f)return 0;
    unsigned char h[22];int ok=ar_fread(h,1,22,f)==22&&!memcmp(h,"MThd",4)&&getbe(h+4)==6&&h[8]==0&&h[9]==0&&h[10]==0&&h[11]==1&&!(h[12]&128)&&!memcmp(h+14,"MTrk",4);
    AmMidi t;am_midi_init(&t);uint32_t remain=ok?getbe(h+18):0,tick=0;int running=0,ended=0;
    if(ok){t.ppqn=(uint16_t)((unsigned)h[12]*256+h[13]);ok=t.ppqn!=0;}
    uint32_t starts[16][128]={0};uint8_t active[16][128]={0};
    while(ok&&remain){
        uint32_t d;ok=readvar(f,&d,&remain)&&tick<=UINT32_MAX-d;if(!ok)break;tick+=d;
        int c=readbyte(f,&remain);if(c<0){ok=0;break;}int a=-1;
        if(c<128){if(!running){ok=0;break;}a=c;c=running;}
        if(c==0xff){
            running=0;int type=readbyte(f,&remain);uint32_t len;
            if(type<0||!readvar(f,&len,&remain)||len>remain){ok=0;break;}
            if(type==0x2f){ok=len==0&&remain==0;ended=1;break;}
            if(type==0x51){if(len!=3){ok=0;break;}int x=readbyte(f,&remain),y=readbyte(f,&remain),z=readbyte(f,&remain);if(x<0||y<0||z<0){ok=0;break;}uint32_t tempo=(uint32_t)x<<16|(uint32_t)y<<8|(unsigned)z;if(!tempo){ok=0;break;}if(tick)ok=am_tempo_set(&t.timing,tick,tempo);else t.tempo=tempo;}
            else if(type==0x58){if(len!=4){ok=0;break;}int n=readbyte(f,&remain),d=readbyte(f,&remain),cl=readbyte(f,&remain),ts=readbyte(f,&remain);if(n<1||d<0||cl<0||ts<0){ok=0;break;}ok=am_meter_set(&t.meter,t.ppqn,(AmMeterPoint){tick,(uint8_t)n,(uint8_t)d,(uint8_t)cl,(uint8_t)ts});}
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
                active[channel][key]=0;ok=am_midi_add(&t,(AmNote){start,tick-start,(uint8_t)key,v,(uint8_t)channel});
            }
        }else ok=0;
    }
    for(size_t i=0;i<16;i++)for(size_t j=0;j<128;j++)if(active[i][j])ok=0;
    if(!ended||ar_ferror(f)||ar_fgetc(f)!=EOF)ok=0;
    ar_fclose(f);if(ok){am_midi_free(m);*m=t;}else am_midi_free(&t);return ok;
}
