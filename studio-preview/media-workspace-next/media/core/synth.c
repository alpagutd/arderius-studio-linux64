#include "synth.h"
#include "../../core/fileio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
struct ArVoice {uint64_t start,end;double increment,amplitude;uint8_t channel;};
/* Prepared channel controller state at exact sample boundaries. The phase
 * integral makes pitch bend deterministic for random-access offline/PCM. */
struct ArSynthControl {uint64_t at;double integral,ratio,left,right;};
static void le16(unsigned char *p,uint16_t n){p[0]=(unsigned char)n;p[1]=(unsigned char)(n>>8);}
static void le32(unsigned char *p,uint32_t n){le16(p,(uint16_t)n);le16(p+2,(uint16_t)(n>>16));}
void ar_synth_init(ArSynth *s){memset(s,0,sizeof *s);}
void ar_synth_free(ArSynth *s){free(s->voices);for(unsigned i=0;i<16;i++)free(s->channels[i].points);ar_synth_init(s);}
static int cmp(const void *a,const void *b){const ArVoice *x=a,*y=b;return x->start<y->start?-1:x->start>y->start;}
static int synth_supported(AmControl e){return (e.status&0xf0)==0xe0||((e.status&0xf0)==0xb0&&(e.data1==7||e.data1==10||e.data1==11));}
static int prepare_controls(ArSynth *s,const AmMidi *m){
 size_t count[16]={0};for(size_t i=0;i<m->controls.count;i++)if(synth_supported(m->controls.items[i]))count[m->controls.items[i].status&15]++;
 for(unsigned ch=0;ch<16;ch++)if(count[ch]){
   ArSynthChannel *c=s->channels+ch;c->points=calloc(count[ch]+1,sizeof *c->points);if(!c->points)return 0;
   c->count=1;c->points[0]=(ArSynthControl){0,0,1,1,1};
 }
 unsigned volume[16],expression[16],pan[16];for(unsigned ch=0;ch<16;ch++){volume[ch]=expression[ch]=127;pan[ch]=64;}
 for(size_t i=0;i<m->controls.count;i++){
   AmControl e=m->controls.items[i];if(!synth_supported(e))continue;
   unsigned ch=e.status&15;ArSynthChannel *c=s->channels+ch;ArSynthControl old=c->points[c->count-1],next=old;
   if(!am_tick_sample(m,e.tick,s->rate,&next.at)||next.at<old.at)return 0;
   next.integral=old.integral+(double)(next.at-old.at)*old.ratio;
   if((e.status&0xf0)==0xe0){int bend=(int)e.data1+128*(int)e.data2-8192;next.ratio=pow(2.0,(double)bend/(8192.0*6.0));}
   else {if(e.data1==7)volume[ch]=e.data2;else if(e.data1==11)expression[ch]=e.data2;else pan[ch]=e.data2;
     double gain=(double)volume[ch]*expression[ch]/(127.0*127.0);
     next.left=gain*(pan[ch]>64?(127-pan[ch])/63.0:1.0);next.right=gain*(pan[ch]<64?pan[ch]/64.0:1.0);}
   if(next.at==old.at)c->points[c->count-1]=next;else c->points[c->count++]=next;
 }return 1;
}
static size_t control_index(const ArSynthChannel *c,uint64_t at){
 size_t lo=0,hi=c->count;while(lo<hi){size_t mid=lo+(hi-lo)/2;if(c->points[mid].at<=at)lo=mid+1;else hi=mid;}return lo?lo-1:0;
}
static double control_integral(const ArSynthChannel *c,uint64_t at){
 if(!c->count)return (double)at;ArSynthControl p=c->points[control_index(c,at)];return p.integral+(double)(at-p.at)*p.ratio;
}
int ar_synth_prepare(ArSynth *s,const AmMidi *m,uint32_t rate){
 if(!s||!m||rate<8000||rate>96000||m->count>SIZE_MAX/sizeof(ArVoice)||!am_control_valid(&m->controls))return 0;
 ArSynth p={0};p.rate=rate;p.count=m->count;p.voices=p.count?calloc(p.count,sizeof *p.voices):NULL;if(p.count&&!p.voices)return 0;if(!prepare_controls(&p,m)){ar_synth_free(&p);return 0;}
 for(size_t i=0;i<p.count;i++){AmNote n=m->notes[i];ArVoice *v=p.voices+i;
  if(!n.length||n.start>UINT32_MAX-n.length||n.key>127||!n.velocity||n.velocity>127||n.channel>=16||!am_tick_sample(m,n.start,rate,&v->start)||!am_tick_sample(m,n.start+n.length,rate,&v->end)||v->start==UINT64_MAX){ar_synth_free(&p);return 0;}
  if(v->end<=v->start)v->end=v->start+1;if(v->end>p.frames)p.frames=v->end;double hz=440.0*pow(2.0,((int)n.key-69)/12.0);v->channel=n.channel;v->increment=hz/rate;v->amplitude=hz<rate*0.5?32767.0*0.22*n.velocity/127.0:0;
 }
 if(p.count)qsort(p.voices,p.count,sizeof *p.voices,cmp);ar_synth_free(s);*s=p;return 1;
}
static int synth_mix(const ArSynth *s,int channel,uint64_t at,unsigned n,double *out){
 if(!s||!out||!s->rate||n>4096||UINT64_MAX-at<n)return 0;
 uint64_t until=at+n,ramp=s->rate/200;
 for(size_t i=0;i<s->count;i++){const ArVoice *v=s->voices+i;if(v->start>=until)break;if(v->end<=at||(channel>=0&&v->channel!=channel))continue;
  uint64_t start=v->start>at?v->start:at,end=v->end<until?v->end:until;
  const ArSynthChannel *c=&s->channels[v->channel];size_t ci=control_index(c,start);
  ArSynthControl state=c->count?c->points[ci]:(ArSynthControl){0,0,1,1,1};
  /* Derive phase from the absolute voice age and current controller segment.
   * Iterative phase increments depend on block partition and can change a
   * PCM truncation by one LSB at zero crossings. A device period and offline
   * render block must produce the same samples, including after a seek. */
  double voice_integral=c->count?control_integral(c,v->start):0;
  for(uint64_t j=start;j<end;j++){uint64_t age=j-v->start,left=v->end-j-1;double env=age<ramp?(double)age/ramp:1.0;if(left<ramp&&(double)left/ramp<env)env=(double)left/ramp;
   while(ci+1<c->count&&c->points[ci+1].at<=j)state=c->points[++ci];
   double elapsed=state.at<=v->start?(double)age*state.ratio:state.integral-voice_integral+(double)(j-state.at)*state.ratio;
   double phase=elapsed*v->increment;phase-=floor(phase);
   double inc=v->increment*state.ratio,q=inc<.5?sin(6.283185307179586*phase)*env*v->amplitude:0;
   size_t index=(size_t)(j-at)*2;out[index]+=q*state.left;out[index+1]+=q*state.right;}
 }return 1;
}
int ar_synth_mix_channel(const ArSynth *s,unsigned channel,uint64_t at,unsigned n,double *out){
 return channel<16&&synth_mix(s,(int)channel,at,n,out);
}
int ar_synth_mix(const ArSynth *s,uint64_t at,unsigned n,double *out){return synth_mix(s,-1,at,n,out);}
int am_midi_render_wav(const AmMidi *m,const char *path,uint32_t rate){
 if(!path||!*path||strlen(path)>500)return 0;ArSynth s;ar_synth_init(&s);if(!ar_synth_prepare(&s,m,rate))return 0;
 if(s.frames>(UINT32_MAX-36u)/2){ar_synth_free(&s);return 0;}ArFile *f=ar_stage_open(path,0);if(!f){ar_synth_free(&s);return 0;}
 uint32_t bytes=(uint32_t)s.frames*2;unsigned char h[44]={0};memcpy(h,"RIFF",4);le32(h+4,36+bytes);memcpy(h+8,"WAVEfmt ",8);le32(h+16,16);le16(h+20,1);le16(h+22,1);le32(h+24,rate);le32(h+28,rate*2);le16(h+32,2);le16(h+34,16);memcpy(h+36,"data",4);le32(h+40,bytes);
 int ok=ar_fwrite(h,1,44,f)==44;for(uint64_t at=0;ok&&at<s.frames;){unsigned n=s.frames-at>512?512:(unsigned)(s.frames-at);double p[1024]={0};unsigned char b[1024];ok=ar_synth_mix(&s,at,n,p);for(unsigned i=0;i<n;i++){double v=(p[i*2]+p[i*2+1])*.5;if(v>32439)v=32439;if(v< -32439)v=-32439;le16(b+i*2,(uint16_t)(int16_t)v);}if(ok)ok=ar_fwrite(b,1,n*2,f)==n*2;at+=n;}
 ar_synth_free(&s);return ar_stage_finish(f,path,ok,0);
}
