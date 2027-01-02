#include "song.h"
#include "../../core/fileio.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>
static int reserve(ArSong *s){
    if(s->count<s->capacity)return 1;
    size_t n=s->capacity?s->capacity*2:8;if(n<s->capacity||n>SIZE_MAX/sizeof *s->parts)return 0;
    ArPart *p=realloc(s->parts,n*sizeof *p);if(!p)return 0;s->parts=p;s->capacity=n;return 1;
}
void ar_song_init(ArSong *s){memset(s,0,sizeof *s);s->next=1;s->ppqn=480;s->tempo=500000;}
static ArPattern *pattern_new(uint32_t id){
    ArPattern *p=calloc(1,sizeof *p);if(p){p->id=id;p->refs=1;am_midi_init(&p->notes);}return p;
}
static void pattern_drop(ArPattern *p){if(p&&!--p->refs){am_midi_free(&p->notes);free(p);}}
void ar_song_free(ArSong *s){for(size_t i=0;i<s->count;i++)pattern_drop(s->parts[i].pattern);free(s->parts);am_tempo_free(&s->timing);am_meter_free(&s->meter);am_control_free(&s->controls);ar_song_init(s);}
static int control_number(const char *text,unsigned limit,unsigned *out){
    if(!*text)return 0;unsigned n=0;for(;*text;text++){if(*text<'0'||*text>'9')return 0;unsigned d=(unsigned)(*text-'0');if(n>limit/10||(n==limit/10&&d>limit%10))return 0;n=n*10+d;}*out=n;return 1;
}
int ar_song_control_text(ArSong *s,unsigned channel,uint32_t tick,const char *text){
    if(!s||channel>=16||!text)return 0;
    char tokens[3][16];unsigned count=0,a,b;
    while(*text){
        while(*text==' '||*text=='\t')text++;if(!*text)break;if(count==3)return 0;
        size_t n=0;while(*text&&*text!=' '&&*text!='\t'){if(n+1>=sizeof tokens[0])return 0;tokens[count][n++]=*text++;}tokens[count++][n]=0;
    }
    if(count==3&&!strcmp(tokens[0],"CC")&&control_number(tokens[1],127,&a)&&control_number(tokens[2],127,&b))
        return am_control_set(&s->controls,(AmControl){tick,(uint8_t)(0xb0|channel),(uint8_t)a,(uint8_t)b});
    if(count==2&&!strcmp(tokens[0],"PC")&&control_number(tokens[1],127,&a))
        return am_control_set(&s->controls,(AmControl){tick,(uint8_t)(0xc0|channel),(uint8_t)a,0});
    if(count==2&&!strcmp(tokens[0],"BEND")&&control_number(tokens[1],16383,&a))
        return am_control_set(&s->controls,(AmControl){tick,(uint8_t)(0xe0|channel),(uint8_t)(a&127),(uint8_t)(a>>7)});
    if(count==3&&!strcmp(tokens[0],"DEL")&&!strcmp(tokens[1],"CC")&&control_number(tokens[2],127,&a))
        return am_control_remove(&s->controls,tick,(uint8_t)(0xb0|channel),(uint8_t)a);
    if(count==2&&!strcmp(tokens[0],"DEL")){
        if(!strcmp(tokens[1],"PC"))return am_control_remove(&s->controls,tick,(uint8_t)(0xc0|channel),0);
        if(!strcmp(tokens[1],"BEND"))return am_control_remove(&s->controls,tick,(uint8_t)(0xe0|channel),0);
    }return 0;
}
int ar_song_meter_at(const ArSong *s,uint32_t tick,AmMeterPos *out){return s&&am_meter_position(&s->meter,s->ppqn,tick,out);}
uint32_t ar_song_bar_snap(const ArSong *s,uint32_t tick,int nearest){AmMeterPos p;if(!ar_song_meter_at(s,tick,&p))return tick;return nearest&&p.end<=UINT32_MAX&&tick-p.start>=p.end-tick?(uint32_t)p.end:(uint32_t)p.start;}
int ar_song_meter_set(ArSong *s,uint32_t tick,unsigned numerator,unsigned denominator){
 if(!s||!numerator||numerator>255||!denominator||denominator>32||(denominator&(denominator-1)))return 0;
 unsigned power=0;while((1u<<power)<denominator)power++;
 return am_meter_set(&s->meter,s->ppqn,(AmMeterPoint){tick,(uint8_t)numerator,(uint8_t)power,24,8});
}
int ar_song_meter_cycle(ArSong *s,uint32_t tick){
 static const unsigned presets[][2]={{4,4},{3,4},{6,8},{2,4},{5,4},{7,8}};
 AmMeterPos p;if(!ar_song_meter_at(s,tick,&p))return 0;size_t index=0,n=sizeof presets/sizeof presets[0];
 for(size_t i=0;i<n;i++)if(presets[i][0]==p.numerator&&presets[i][1]==(1u<<p.denominator_power)){index=(i+1)%n;break;}
 for(size_t i=0;i<n;i++){size_t k=(index+i)%n;if(ar_song_meter_set(s,(uint32_t)p.start,presets[k][0],presets[k][1]))return 1;}return 0;
}
int ar_song_meter_remove(ArSong *s,uint32_t tick){return s&&am_meter_remove(&s->meter,s->ppqn,tick);}
uint32_t ar_song_tempo_at(const ArSong *s,uint32_t tick){return s?am_tempo_at(&s->timing,s->tempo,tick):0;}
int ar_song_tempo_set(ArSong *s,uint32_t tick,uint32_t tempo){if(!s||!tempo||tempo>0xffffff)return 0;if(!tick){s->tempo=tempo;return 1;}return am_tempo_set(&s->timing,tick,tempo);}
int ar_song_tempo_adjust(ArSong *s,uint32_t tick,int delta_bpm){uint32_t t=ar_song_tempo_at(s,tick);if(!t)return 0;int64_t bpm=(int64_t)60000000u/t+delta_bpm;if(bpm<20)bpm=20;if(bpm>300)bpm=300;return ar_song_tempo_set(s,tick,60000000u/(uint32_t)bpm);}
int ar_song_tempo_remove(ArSong *s,uint32_t tick){return s&&am_tempo_remove(&s->timing,tick);}
ArPart *ar_part(ArSong *s,uint32_t id){for(size_t i=0;i<s->count;i++)if(s->parts[i].id==id)return s->parts+i;return NULL;}
static int overlaps(const ArSong *s,uint32_t skip,unsigned track,uint32_t start,uint32_t len){
    for(size_t i=0;i<s->count;i++){const ArPart *p=s->parts+i;if(p->id!=skip&&p->track==track&&start<p->start+p->length&&p->start<start+len)return 1;}return 0;
}
static int note_valid(AmNote n,uint32_t length){return n.channel==0&&n.key<128&&n.velocity&&n.velocity<128&&n.length&&n.start<length&&n.length<=length-n.start;}
int ar_song_valid(const ArSong *s){
    if(!s||!s->next||!s->ppqn||s->ppqn>32767||!s->tempo||s->tempo>0xffffff||(s->mute|s->solo)>>16||!am_tempo_valid(&s->timing)||!am_meter_valid(&s->meter,s->ppqn)||!am_control_valid(&s->controls))return 0;
    for(size_t i=0;i<s->count;i++){const ArPart *p=s->parts+i;
        if(!p->pattern||!p->pattern->id||p->pattern->id>=s->next||!p->pattern->refs||p->pattern->notes.timing.count||p->pattern->notes.meter.count||p->pattern->notes.controls.count||!p->id||p->id>=s->next||p->track>=AR_MIDI_TRACKS||!p->length||p->start>UINT32_MAX-p->length||overlaps(s,p->id,p->track,p->start,p->length))return 0;
        size_t refs=0;int first=1;
        for(size_t j=0;j<s->count;j++){
            const ArPart *q=s->parts+j;
            if(j<i&&q->id==p->id)return 0;
            if(q->pattern==p->pattern){if(q->length!=p->length)return 0;refs++;if(j<i)first=0;}
            else if(q->pattern&&q->pattern->id==p->pattern->id)return 0;
        }
        if(refs!=p->pattern->refs)return 0;
        if(!first)continue;
        for(size_t j=0;j<p->pattern->notes.count;j++){AmNote n=p->pattern->notes.notes[j];if(!note_valid(n,p->length))return 0;
            for(size_t k=0;k<j;k++){AmNote b=p->pattern->notes.notes[k];if(n.key==b.key&&n.start<b.start+b.length&&b.start<n.start+n.length)return 0;}}
    }return 1;
}
static int clone_notes(AmMidi *d,const AmMidi *s){
    am_midi_init(d);d->ppqn=s->ppqn;d->tempo=s->tempo;
    if(!s->count)return 1;if(s->count>SIZE_MAX/sizeof *s->notes)return 0;
    d->notes=malloc(s->count*sizeof *s->notes);if(!d->notes)return 0;
    memcpy(d->notes,s->notes,s->count*sizeof *s->notes);d->count=d->capacity=s->count;return 1;
}
int ar_song_clone(ArSong *out,const ArSong *s){
    ArSong t;ar_song_init(&t);t.next=s->next;t.ppqn=s->ppqn;t.tempo=s->tempo;t.mute=s->mute;t.solo=s->solo;if(!am_tempo_clone(&t.timing,&s->timing)||!am_meter_clone(&t.meter,&s->meter,s->ppqn)||!am_control_clone(&t.controls,&s->controls)){ar_song_free(&t);return 0;}
    for(size_t i=0;i<s->count;i++){
        if(!reserve(&t)){ar_song_free(&t);return 0;}ArPart p=s->parts[i];p.pattern=NULL;
        for(size_t j=0;j<i;j++)if(s->parts[j].pattern==s->parts[i].pattern){p.pattern=t.parts[j].pattern;p.pattern->refs++;break;}
        if(!p.pattern){
            p.pattern=pattern_new(s->parts[i].pattern->id);
            if(!p.pattern||!clone_notes(&p.pattern->notes,&s->parts[i].pattern->notes)){pattern_drop(p.pattern);ar_song_free(&t);return 0;}
        }t.parts[t.count++]=p;
    }
    ar_song_free(out);*out=t;return 1;
}
uint32_t ar_song_add(ArSong *s,unsigned track,uint32_t start,uint32_t len){
    if(!s||track>=AR_MIDI_TRACKS||!len||start>UINT32_MAX-len||!s->next||s->next==UINT32_MAX||overlaps(s,0,track,start,len)||!reserve(s))return 0;
    ArPart p={0};p.pattern=pattern_new(s->next);if(!p.pattern)return 0;p.id=s->next++;p.track=track;p.start=start;p.length=len;s->parts[s->count++]=p;return p.id;
}
int ar_song_remove(ArSong *s,uint32_t id){
    for(size_t i=0;i<s->count;i++)if(s->parts[i].id==id){pattern_drop(s->parts[i].pattern);memmove(s->parts+i,s->parts+i+1,(s->count-i-1)*sizeof *s->parts);s->count--;return 1;}return 0;
}
int ar_song_move(ArSong *s,uint32_t id,unsigned track,uint32_t start){ArPart *p=ar_part(s,id);if(!p||track>=AR_MIDI_TRACKS||start>UINT32_MAX-p->length||overlaps(s,id,track,start,p->length))return 0;p->track=track;p->start=start;return 1;}
uint32_t ar_song_duplicate(ArSong *s,uint32_t id,unsigned track,uint32_t start){
    ArPart *p=ar_part(s,id);if(!p)return 0;AmMidi n;if(!clone_notes(&n,&p->pattern->notes))return 0;uint32_t len=p->length,newid=ar_song_add(s,track,start,len);if(!newid){am_midi_free(&n);return 0;}
    ArPart *q=ar_part(s,newid);am_midi_free(&q->pattern->notes);q->pattern->notes=n;return newid;
}
uint32_t ar_song_link_duplicate(ArSong *s,uint32_t id,unsigned track,uint32_t start){
    ArPart *p=ar_part(s,id);if(!p||p->pattern->refs==SIZE_MAX)return 0;
    ArPattern *pattern=p->pattern;uint32_t len=p->length,newid=ar_song_add(s,track,start,len);if(!newid)return 0;
    ArPart *q=ar_part(s,newid);pattern_drop(q->pattern);q->pattern=pattern;pattern->refs++;return newid;
}
int ar_song_unlink(ArSong *s,uint32_t id){
    ArPart *p=ar_part(s,id);if(!p||p->pattern->refs<2||s->next==UINT32_MAX)return 0;
    ArPattern *copy=pattern_new(s->next);
    if(!copy||!clone_notes(&copy->notes,&p->pattern->notes)){pattern_drop(copy);return 0;}
    pattern_drop(p->pattern);p->pattern=copy;s->next++;return 1;
}
int ar_song_resize(ArSong *s,uint32_t id,uint32_t len){ArPart *p=ar_part(s,id);if(!p||(p->pattern->refs>1&&len!=p->length)||!len||p->start>UINT32_MAX-len||overlaps(s,id,p->track,p->start,len))return 0;for(size_t i=0;i<p->pattern->notes.count;i++)if(!note_valid(p->pattern->notes.notes[i],len))return 0;p->length=len;return 1;}
int ar_song_note(ArSong *s,uint32_t id,AmNote n){ArPart *p=ar_part(s,id);return p&&note_valid(n,p->length)&&am_midi_add(&p->pattern->notes,n);}
size_t ar_song_note_at(const ArSong *s,uint32_t id,uint32_t tick,unsigned key){
    if(!s||key>=128)return SIZE_MAX;
    for(size_t i=0;i<s->count;i++)if(s->parts[i].id==id){
        const AmMidi *m=&s->parts[i].pattern->notes;
        for(size_t j=0;j<m->count;j++){
            AmNote n=m->notes[j];
            if(n.key==key&&tick>=n.start&&tick-n.start<n.length)return j;
        }
        break;
    }
    return SIZE_MAX;
}
int ar_song_note_update(ArSong *s,uint32_t id,size_t index,AmNote n){
    ArPart *p=ar_part(s,id);
    if(!p||index>=p->pattern->notes.count||!note_valid(n,p->length))return 0;
    for(size_t i=0;i<p->pattern->notes.count;i++)if(i!=index){
        AmNote b=p->pattern->notes.notes[i];
        if(n.key==b.key&&n.start<b.start+b.length&&b.start<n.start+n.length)return 0;
    }
    p->pattern->notes.notes[index]=n;
    return 1;
}
int ar_song_note_remove(ArSong *s,uint32_t id,size_t index){
    ArPart *p=ar_part(s,id);return p&&am_midi_remove(&p->pattern->notes,index);
}
static int step_bounds(const ArPart *p,unsigned division,unsigned step,uint32_t *a,uint32_t *z){
    if(!p||!division||division>64||step>=division||p->length<division)return 0;
    *a=(uint32_t)((uint64_t)p->length*step/division);
    *z=(uint32_t)((uint64_t)p->length*(step+1u)/division);
    return 1;
}
static int step_state(const ArPart *p,unsigned key,unsigned division,unsigned step,size_t *index){
    uint32_t a,z;if(key>=128||!step_bounds(p,division,step,&a,&z))return AR_STEP_INVALID;
    for(size_t i=0;i<p->pattern->notes.count;i++){
        AmNote n=p->pattern->notes.notes[i];
        if(n.key!=key||n.start>=z||n.start+n.length<=a)continue;
        if(n.start==a&&n.length==z-a){if(index)*index=i;return AR_STEP_ON;}
        return AR_STEP_OCCUPIED;
    }return AR_STEP_EMPTY;
}
int ar_song_step_state(const ArSong *s,uint32_t id,unsigned key,unsigned division,unsigned step){
    if(s)for(size_t i=0;i<s->count;i++)if(s->parts[i].id==id)return step_state(s->parts+i,key,division,step,NULL);
    return AR_STEP_INVALID;
}
int ar_song_step_toggle(ArSong *s,uint32_t id,unsigned key,unsigned division,unsigned step,unsigned velocity){
    ArPart *p=s?ar_part(s,id):NULL;size_t index=0;uint32_t a,z;
    if(!velocity||velocity>127)return 0;
    int state=step_state(p,key,division,step,&index);
    if(state==AR_STEP_ON)return ar_song_note_remove(s,id,index);
    if(state!=AR_STEP_EMPTY||!step_bounds(p,division,step,&a,&z))return 0;
    return ar_song_note(s,id,(AmNote){a,z-a,(uint8_t)key,(uint8_t)velocity,0});
}
int ar_song_transform_notes(ArSong *s,uint32_t id,const size_t *indices,size_t count,
                            int64_t tick_delta,int pitch_delta,int64_t length_delta,int velocity_delta){
    ArPart *p=s?ar_part(s,id):NULL;
    if(!p||!p->pattern->notes.count||tick_delta<-(int64_t)UINT32_MAX||tick_delta>UINT32_MAX||
       length_delta<-(int64_t)UINT32_MAX||length_delta>UINT32_MAX||pitch_delta < -127||pitch_delta>127)return 0;
    if(!indices)count=p->pattern->notes.count;
    if(!count||count>p->pattern->notes.count)return 0;
    AmMidi m;if(!clone_notes(&m,&p->pattern->notes))return 0;
    int ok=1;
    for(size_t j=0;j<count&&ok;j++){
        size_t i=indices?indices[j]:j;if(i>=m.count){ok=0;break;}
        if(indices)for(size_t k=0;k<j;k++)if(indices[k]==i){ok=0;break;}
        if(!ok)break;
        AmNote n=m.notes[i];int64_t start=(int64_t)n.start+tick_delta,len=(int64_t)n.length+length_delta;
        int pitch=(int)n.key+pitch_delta;int64_t vel=(int64_t)n.velocity+velocity_delta;
        if(start<0||start>=p->length||len<1||len>p->length-start||pitch<0||pitch>127){ok=0;break;}
        n.start=(uint32_t)start;n.length=(uint32_t)len;n.key=(uint8_t)pitch;
        n.velocity=(uint8_t)(vel<1?1:vel>127?127:vel);m.notes[i]=n;
    }
    for(size_t i=0;i<m.count&&ok;i++)for(size_t j=0;j<i;j++){
        AmNote a=m.notes[i],b=m.notes[j];
        if(a.key==b.key&&a.start<b.start+b.length&&b.start<a.start+a.length){ok=0;break;}
    }
    if(!ok){am_midi_free(&m);return 0;}
    am_midi_free(&p->pattern->notes);p->pattern->notes=m;return 1;
}
static size_t selection_at(const ArNoteSelection *s,size_t index){
    size_t lo=0,hi=s->count;while(lo<hi){size_t mid=lo+(hi-lo)/2;if(s->items[mid]<index)lo=mid+1;else hi=mid;}return lo;
}
int ar_note_selection_has(const ArNoteSelection *s,size_t index){
    if(!s)return 0;size_t i=selection_at(s,index);return i<s->count&&s->items[i]==index;
}
void ar_note_selection_clear(ArNoteSelection *s){if(s)s->count=0;}
void ar_note_selection_free(ArNoteSelection *s){if(s){free(s->items);memset(s,0,sizeof *s);}}
int ar_note_selection_toggle(ArNoteSelection *s,size_t index,size_t note_count){
    if(!s||index>=note_count)return 0;size_t i=selection_at(s,index);
    if(i<s->count&&s->items[i]==index){memmove(s->items+i,s->items+i+1,(s->count-i-1)*sizeof *s->items);s->count--;return 1;}
    if(s->count==s->capacity){
        size_t n=s->capacity?s->capacity*2:8;if(n<s->capacity||n>SIZE_MAX/sizeof *s->items)return 0;
        size_t *v=realloc(s->items,n*sizeof *v);if(!v)return 0;s->items=v;s->capacity=n;
    }
    memmove(s->items+i+1,s->items+i,(s->count-i)*sizeof *s->items);s->items[i]=index;s->count++;return 1;
}
int ar_song_quantize_selected(ArSong *s,uint32_t id,const size_t *indices,size_t count,uint32_t grid,unsigned swing){
    ArPart *p=s?ar_part(s,id):NULL;
    if(!p||!indices||!count||count>p->pattern->notes.count||!grid||swing>49)return 0;
    AmMidi m;if(!clone_notes(&m,&p->pattern->notes))return 0;int ok=1;
    for(size_t j=0;j<count&&ok;j++){
        size_t i=indices[j];if(i>=m.count){ok=0;break;}
        for(size_t k=0;k<j;k++)if(indices[k]==i){ok=0;break;}if(!ok)break;
        AmNote n=m.notes[i];uint64_t subdivision=((uint64_t)n.start+grid/2)/grid;
        uint64_t start=subdivision*grid+(subdivision&1u?(uint64_t)grid*swing/100u:0);
        if(start>=p->length||n.length>p->length-start){ok=0;break;}
        n.start=(uint32_t)start;m.notes[i]=n;
    }
    for(size_t i=0;i<m.count&&ok;i++)for(size_t j=0;j<i;j++){
        AmNote a=m.notes[i],b=m.notes[j];if(a.key==b.key&&a.start<b.start+b.length&&b.start<a.start+a.length){ok=0;break;}
    }
    if(!ok){am_midi_free(&m);return 0;}am_midi_free(&p->pattern->notes);p->pattern->notes=m;return 1;
}
int ar_song_quantize(ArSong *s,uint32_t id,uint32_t grid){ArPart *p=ar_part(s,id);if(!p)return 0;AmMidi n;if(!clone_notes(&n,&p->pattern->notes))return 0;if(!am_midi_quantize(&n,grid)){am_midi_free(&n);return 0;}for(size_t i=0;i<n.count;i++)if(!note_valid(n.notes[i],p->length)){am_midi_free(&n);return 0;}am_midi_free(&p->pattern->notes);p->pattern->notes=n;return 1;}
uint32_t ar_song_duration(const ArSong *s){uint32_t end=0;for(size_t i=0;i<s->count;i++){uint32_t n=s->parts[i].start+s->parts[i].length;if(n>end)end=n;}if(s->controls.count&&s->controls.items[s->controls.count-1].tick>end)end=s->controls.items[s->controls.count-1].tick;return end;}
int ar_song_flatten(AmMidi *out,const ArSong *s){
    if(!ar_song_valid(s))return 0;AmMidi m;am_midi_init(&m);m.ppqn=s->ppqn;m.tempo=s->tempo;if(!am_tempo_clone(&m.timing,&s->timing)||!am_meter_clone(&m.meter,&s->meter,s->ppqn)){am_midi_free(&m);return 0;}
    for(size_t i=0;i<s->count;i++){const ArPart *p=s->parts+i;unsigned bit=1u<<p->track;if((s->mute&bit)||(s->solo&&!(s->solo&bit)))continue;
        for(size_t j=0;j<p->pattern->notes.count;j++){AmNote n=p->pattern->notes.notes[j];n.start+=p->start;n.channel=(uint8_t)p->track;if(!am_midi_add(&m,n)){am_midi_free(&m);return 0;}}}
    for(size_t i=0;i<s->controls.count;i++){AmControl e=s->controls.items[i];unsigned bit=1u<<(e.status&15);if((s->mute&bit)||(s->solo&&!(s->solo&bit)))continue;if(!am_control_add(&m.controls,e)){am_midi_free(&m);return 0;}}
    am_midi_free(out);*out=m;return 1;
}
int ar_song_import_midi(ArSong *out,const char *path){
    AmMidi m;am_midi_init(&m);if(!am_midi_load(&m,path))return 0;ArSong s;ar_song_init(&s);s.ppqn=m.ppqn;s.tempo=m.tempo;int ok=am_tempo_clone(&s.timing,&m.timing)&&am_meter_clone(&s.meter,&m.meter,m.ppqn)&&am_control_clone(&s.controls,&m.controls);
    for(unsigned tr=0;tr<AR_MIDI_TRACKS&&ok;tr++){uint32_t end=0;for(size_t i=0;i<m.count;i++)if(m.notes[i].channel==tr&&m.notes[i].start+m.notes[i].length>end)end=m.notes[i].start+m.notes[i].length;
        if(!end)continue;AmMeterPos mp;uint64_t rounded=end;if(ar_song_meter_at(&s,end-1,&mp)&&mp.end<=UINT32_MAX)rounded=mp.end;
        uint32_t id=ar_song_add(&s,tr,0,rounded<=UINT32_MAX?(uint32_t)rounded:end);if(!id){ok=0;break;}
        for(size_t i=0;i<m.count&&ok;i++){AmNote n=m.notes[i];if(n.channel==tr){n.channel=0;ok=ar_song_note(&s,id,n);}}}
    am_midi_free(&m);if(ok){ar_song_free(out);*out=s;}else ar_song_free(&s);return ok;
}
static int w32(ArFile *f,uint32_t x){unsigned char b[]={x,x>>8,x>>16,x>>24};return ar_fwrite(b,1,4,f)==4;}
static int r32(ArFile *f,uint32_t *x){unsigned char b[4];if(ar_fread(b,1,4,f)!=4)return 0;*x=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;return 1;}
static int first_pattern(const ArSong *s,size_t i){
    for(size_t j=0;j<i;j++)if(s->parts[j].pattern==s->parts[i].pattern)return 0;
    return 1;
}
int ar_song_write(ArFile *f,const ArSong *s){
    if(!ar_song_valid(s)||s->count>UINT32_MAX)return 0;
    int v5=0;for(size_t i=0;i<s->count;i++)if(s->parts[i].pattern->id!=s->parts[i].id||s->parts[i].pattern->refs>1){v5=1;break;}
    if(ar_fwrite(v5?"ARDMID05":s->controls.count?"ARDMID04":s->meter.count?"ARDMID03":s->timing.count?"ARDMID02":"ARDMID01",1,8,f)!=8||!w32(f,s->ppqn)||!w32(f,s->tempo)||!w32(f,s->next)||!w32(f,s->mute)||!w32(f,s->solo)||!w32(f,(uint32_t)s->count))return 0;
    if(v5||s->timing.count||s->meter.count||s->controls.count){if(!w32(f,(uint32_t)s->timing.count))return 0;for(size_t i=0;i<s->timing.count;i++)if(!w32(f,s->timing.points[i].tick)||!w32(f,s->timing.points[i].tempo))return 0;}
    if(v5||s->meter.count||s->controls.count){if(!w32(f,(uint32_t)s->meter.count))return 0;for(size_t i=0;i<s->meter.count;i++){AmMeterPoint p=s->meter.points[i];uint32_t data=(uint32_t)p.numerator<<24|(uint32_t)p.denominator_power<<16|(uint32_t)p.clocks<<8|p.thirtyseconds;if(!w32(f,p.tick)||!w32(f,data))return 0;}}
    if(v5||s->controls.count){if(!w32(f,(uint32_t)s->controls.count))return 0;for(size_t i=0;i<s->controls.count;i++){AmControl e=s->controls.items[i];uint32_t data=(uint32_t)e.status<<16|(uint32_t)e.data1<<8|e.data2;if(!w32(f,e.tick)||!w32(f,data))return 0;}}
    for(size_t i=0;i<s->count;i++){
        const ArPart *p=s->parts+i;const AmMidi *m=&p->pattern->notes;
        size_t nc=(!v5||first_pattern(s,i))?m->count:0;
        if(nc>UINT32_MAX||!w32(f,p->id)||!w32(f,p->track)||!w32(f,p->start)||!w32(f,p->length)||(v5&&!w32(f,p->pattern->id))||!w32(f,(uint32_t)nc))return 0;
        for(size_t j=0;j<nc;j++){AmNote n=m->notes[j];if(!w32(f,n.start)||!w32(f,n.length)||!w32(f,n.key)||!w32(f,n.velocity))return 0;}
    }return 1;
}
int ar_song_read(ArSong *out,ArFile *f){
    if(!out||!f)return 0;ArSong s;ar_song_init(&s);char magic[8];uint32_t ppqn=0,count=0;
    int ok=ar_fread(magic,1,8,f)==8;int v5=ok&&!memcmp(magic,"ARDMID05",8),v4=ok&&!memcmp(magic,"ARDMID04",8),v3=ok&&!memcmp(magic,"ARDMID03",8),v2=ok&&!memcmp(magic,"ARDMID02",8);ok=ok&&(v5||v4||v3||v2||!memcmp(magic,"ARDMID01",8))&&r32(f,&ppqn)&&ppqn&&ppqn<=32767&&r32(f,&s.tempo)&&r32(f,&s.next)&&r32(f,&s.mute)&&r32(f,&s.solo)&&r32(f,&count);
    s.ppqn=(uint16_t)ppqn;
    if(ok&&(v2||v3||v4||v5)){uint32_t n=0,last=0;ok=r32(f,&n)&&(v3||v4||v5||n)&&n<=AM_TEMPO_LIMIT;
        for(uint32_t i=0;ok&&i<n;i++){uint32_t tick,tempo;ok=r32(f,&tick)&&r32(f,&tempo)&&tick>last&&am_tempo_set(&s.timing,tick,tempo);if(ok)last=tick;}}
    if(ok&&(v3||v4||v5)){uint32_t n=0,last=0;ok=r32(f,&n)&&(v4||v5||n)&&n<=AM_TEMPO_LIMIT;
        for(uint32_t i=0;ok&&i<n;i++){uint32_t tick,data;ok=r32(f,&tick)&&r32(f,&data)&&(!i||tick>last)&&am_meter_set(&s.meter,s.ppqn,(AmMeterPoint){tick,(uint8_t)(data>>24),(uint8_t)(data>>16),(uint8_t)(data>>8),(uint8_t)data});if(ok)last=tick;}}
    if(ok&&(v4||v5)){uint32_t n=0,last=0;ok=r32(f,&n)&&(v5||n)&&n<=AM_CONTROL_LIMIT;
        for(uint32_t i=0;ok&&i<n;i++){uint32_t tick,data;ok=r32(f,&tick)&&r32(f,&data)&&data<=0xffffff&&(!i||tick>=last)&&am_control_add(&s.controls,(AmControl){tick,(uint8_t)(data>>16),(uint8_t)(data>>8),(uint8_t)data});if(ok)last=tick;}}
    for(uint32_t i=0;ok&&i<count;i++){
        ArPart p={0};uint32_t nc=0,pid=0;
        ok=r32(f,&p.id)&&r32(f,&p.track)&&r32(f,&p.start)&&r32(f,&p.length)&&(!v5||r32(f,&pid))&&r32(f,&nc)&&reserve(&s);
        if(!v5)pid=p.id;
        if(ok&&v5)for(size_t j=0;j<s.count;j++)if(s.parts[j].pattern->id==pid){
            if(nc||p.length!=s.parts[j].length){ok=0;break;}
            p.pattern=s.parts[j].pattern;p.pattern->refs++;break;
        }
        if(ok&&!p.pattern){p.pattern=pattern_new(pid);ok=p.pattern!=NULL;}
        for(uint32_t j=0;ok&&j<nc;j++){
            uint32_t start,len,key,vel;ok=r32(f,&start)&&r32(f,&len)&&r32(f,&key)&&key<128&&r32(f,&vel)&&vel>0&&vel<128;
            if(ok){AmNote n={start,len,(uint8_t)key,(uint8_t)vel,0};ok=note_valid(n,p.length)&&am_midi_add(&p.pattern->notes,n);}
        }
        if(ok)s.parts[s.count++]=p;else pattern_drop(p.pattern);
    }
    if(ok)ok=!ar_ferror(f)&&ar_song_valid(&s);
    if(ok){ar_song_free(out);*out=s;}else{ar_song_free(&s);ar_io_fail("Invalid or unsupported MIDI project");}return ok;
}
int ar_song_load(ArSong *out,const char *path){ar_io_clear();ArFile *f=ar_fopen(path,"rb");if(!f)return 0;ArSong s;ar_song_init(&s);int ok=ar_song_read(&s,f)&&ar_fgetc(f)==EOF&&!ar_ferror(f);ar_fclose(f);if(ok){ar_song_free(out);*out=s;}else ar_song_free(&s);return ok;}
static int validate_save(const char *p,void *ctx){(void)ctx;ArSong s;ar_song_init(&s);int ok=ar_song_load(&s,p);ar_song_free(&s);return ok;}
int ar_song_save(const ArSong *s,const char *path,int replace){ArFile *f=ar_stage_open(path,replace);if(!f)return 0;return ar_stage_finish_checked(f,path,ar_song_write(f,s),replace,validate_save,NULL);}
typedef struct {ArSong before,after;} Change;
static void drop(void *p){Change *c=p;ar_song_free(&c->before);ar_song_free(&c->after);free(c);}
static int apply(void *ctx,void *p,int forward){Change *c=p;return ar_song_clone(ctx,forward?&c->after:&c->before);}
static size_t song_charge(size_t n,size_t count,size_t unit){return count>(SIZE_MAX-n)/unit?SIZE_MAX:n+count*unit;}
size_t ar_song_memory(const ArSong *s){
    size_t n=song_charge(sizeof *s,s->capacity,sizeof(ArPart));
    n=song_charge(n,s->timing.capacity,sizeof(AmTempoPoint));n=song_charge(n,s->meter.capacity,sizeof(AmMeterPoint));n=song_charge(n,s->controls.capacity,sizeof(AmControl));
    for(size_t i=0;i<s->count;i++)if(first_pattern(s,i)){
        n=song_charge(n,1,sizeof(ArPattern));n=song_charge(n,s->parts[i].pattern->notes.capacity,sizeof(AmNote));
    }return n;
}
int ar_song_record(ArHistory *h,ArSong *s,ArSong *before){
    Change *c=malloc(sizeof *c);if(!c)goto rollback;ar_song_init(&c->after);c->before=*before;ar_song_init(before);
    size_t a=ar_song_memory(s),b=ar_song_memory(&c->before);
    if(a>SIZE_MAX-b||!ar_song_clone(&c->after,s)||!ar_history_record(h,(ArChange){c,apply,drop,a+b})){ar_song_free(s);*s=c->before;ar_song_init(&c->before);drop(c);return 0;}return 1;
rollback:ar_song_free(s);*s=*before;ar_song_init(before);return 0;
}
