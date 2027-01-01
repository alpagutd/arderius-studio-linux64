#include "synth.h"
#include "../../core/fileio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
struct ArVoice {uint64_t start,end;double increment,amplitude;uint8_t channel;};
static void le16(unsigned char *p,uint16_t n){p[0]=(unsigned char)n;p[1]=(unsigned char)(n>>8);}
static void le32(unsigned char *p,uint32_t n){le16(p,(uint16_t)n);le16(p+2,(uint16_t)(n>>16));}
void ar_synth_init(ArSynth *s){memset(s,0,sizeof *s);}
void ar_synth_free(ArSynth *s){free(s->voices);ar_synth_init(s);}
static int cmp(const void *a,const void *b){const ArVoice *x=a,*y=b;return x->start<y->start?-1:x->start>y->start;}
int ar_synth_prepare(ArSynth *s,const AmMidi *m,uint32_t rate){
 if(!s||!m||rate<8000||rate>96000||m->count>SIZE_MAX/sizeof(ArVoice))return 0;
 ArSynth p={0};p.rate=rate;p.count=m->count;p.voices=p.count?calloc(p.count,sizeof *p.voices):NULL;if(p.count&&!p.voices)return 0;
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
  uint64_t start=v->start>at?v->start:at,end=v->end<until?v->end:until;double phase=(double)(start-v->start)*v->increment;phase-=floor(phase);
  for(uint64_t j=start;j<end;j++){uint64_t age=j-v->start,left=v->end-j-1;double env=age<ramp?(double)age/ramp:1.0;if(left<ramp&&(double)left/ramp<env)env=(double)left/ramp;
   double q=sin(6.283185307179586*phase)*env*v->amplitude;size_t index=(size_t)(j-at)*2;out[index]+=q;out[index+1]+=q;phase+=v->increment;phase-=floor(phase);}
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
 int ok=ar_fwrite(h,1,44,f)==44;for(uint64_t at=0;ok&&at<s.frames;){unsigned n=s.frames-at>512?512:(unsigned)(s.frames-at);double p[1024]={0};unsigned char b[1024];ok=ar_synth_mix(&s,at,n,p);for(unsigned i=0;i<n;i++){double v=p[i*2];if(v>32439)v=32439;if(v< -32439)v=-32439;le16(b+i*2,(uint16_t)(int16_t)v);}if(ok)ok=ar_fwrite(b,1,n*2,f)==n*2;at+=n;}
 ar_synth_free(&s);return ar_stage_finish(f,path,ok,0);
}
