#include "analysis.h"
#include <string.h>
#include <math.h>
void ar_audio_stats_init(ArAudioStats *s){memset(s,0,sizeof *s);}
int ar_audio_stats_push(ArAudioStats *s,const int16_t *p,unsigned n){
 if(!s||(!p&&n)||UINT64_MAX-s->frames<n||n>AR_BLOCK)return 0;
 for(unsigned i=0;i<n;i++)for(unsigned c=0;c<2;c++){
  int v=p[2*i+c];unsigned a=(unsigned)(v<0?-v:v);if(a>s->peak[c])s->peak[c]=a;
  if(v==32767||v==-32768)s->clipped[c]++;s->sumsq[c]+=(double)v*v;
 }s->frames+=n;return 1;
}
double ar_audio_rms(const ArAudioStats *s,unsigned c){return s&&c<2&&s->frames?sqrt(s->sumsq[c]/(double)s->frames):0;}
static int range(ArSource *s,uint64_t from,uint64_t n){return s&&s->file&&s->kind==AR_AUDIO&&n&&from<=s->ticks&&n<=s->ticks-from;}
int ar_audio_scan(ArSource *s,uint64_t from,uint64_t count,ArAudioStats *out){
 if(!out||!range(s,from,count))return 0;ArAudioStats r;ar_audio_stats_init(&r);
 int16_t buf[AR_BLOCK*2];while(count){unsigned n=count>AR_BLOCK?AR_BLOCK:(unsigned)count;
 if(!ar_source_audio(s,from,n,buf)||!ar_audio_stats_push(&r,buf,n))return 0;
 from+=n;count-=n;}*out=r;return 1;
}
int ar_audio_wave(ArSource *s,uint64_t from,uint64_t count,unsigned bins,unsigned limit,int *peaks){
 if(!range(s,from,count)||!bins||bins>4096||!limit||limit>AR_BLOCK||!peaks)return 0;
 int16_t buf[AR_BLOCK*2];for(unsigned i=0;i<bins;i++){
  uint64_t offset=count/bins*i+(count%bins*i)/bins;
  uint64_t end=count/bins*(i+1)+(count%bins*(i+1))/bins;
  uint64_t len=end-offset;if(!len&&offset<count)len=1;
  unsigned n=(unsigned)(len>limit?limit:len);int peak=0;
  if(n&&!ar_source_audio(s,from+offset,n,buf))return 0;
  for(unsigned j=0;j<n*2;j++){int v=buf[j];if(v<0)v=-v;if(v>peak)peak=v;}peaks[i]=peak;
 }return 1;
}
