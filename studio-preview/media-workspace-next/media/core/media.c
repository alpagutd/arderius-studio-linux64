#include "../../core/fileio.h"
#include "media.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static unsigned le16(const unsigned char *p){return p[0]|(unsigned)p[1]<<8;}
static int readn(ArFile *f,void *p,size_t n){return ar_fread(p,1,n,f)==n;}
#ifndef AR_LINUX_FFMPEG
static int writeb(ArFile *f,const void *p,size_t n){return ar_fwrite(p,1,n,f)==n;}
static int w32(ArFile *f,uint32_t x){unsigned char b[4]={x,x>>8,x>>16,x>>24};return writeb(f,b,4);}
static int w16(ArFile *f,unsigned x){unsigned char b[2]={x,x>>8};return writeb(f,b,2);}
static int tag(ArFile *f,const char *s){return writeb(f,s,4);}
#endif
static int seekpos(ArFile *f,uint64_t p){return p<=LONG_MAX&&ar_fseek(f,(long)p,SEEK_SET)==0;}
static int filesize(ArFile *f,uint64_t *size){if(ar_fseek(f,0,SEEK_END))return 0;long v=ar_ftell(f);if(v<0||ar_fseek(f,0,SEEK_SET))return 0;*size=(uint64_t)v;return 1;}
int ar_source_open(ArSource *s,unsigned kind,const char *path){
 ar_io_clear();
 memset(s,0,sizeof *s);s->file=ar_fopen(path,"rb");if(!s->file)return 0;ArFile *f=s->file;uint64_t size;
 unsigned char b[24];if(!filesize(f,&size))goto bad;
 if(kind==AR_VIDEO){if(!readn(f,b,16)||memcmp(b,"ARDV01\0\0",8)||le32(b+8)!=AR_VW||le32(b+12)!=AR_VH||size<=16||(size-16)%AR_VBYTES)goto bad;
  s->offset=16;s->ticks=(size-16)/AR_VBYTES*AR_VSTEP;}
 else if(kind==AR_AUDIO){if(!readn(f,b,12)||memcmp(b,"RIFF",4)||memcmp(b+8,"WAVE",4))goto bad;uint64_t end=(uint64_t)le32(b+4)+8;if(end>size||end<12)goto bad;
  uint64_t pos=12;unsigned channels=0;uint32_t databytes=0;long dataoffset=0;
  while(pos+8<=end){if(!seekpos(f,pos)||!readn(f,b,8))goto bad;uint32_t n=le32(b+4);uint64_t body=pos+8,next=body+n+(n&1u);if(next>end)goto bad;
   if(!memcmp(b,"fmt ",4)){if(n<16||!readn(f,b,16)||le16(b)!=1||(le16(b+2)!=1&&le16(b+2)!=2)||le32(b+4)!=AR_RATE||le16(b+14)!=16||le16(b+12)!=2*le16(b+2)||le32(b+8)!=AR_RATE*2*le16(b+2))goto bad;channels=le16(b+2);}
   else if(!memcmp(b,"data",4)&&!dataoffset){if(body>LONG_MAX)goto bad;dataoffset=(long)body;databytes=n;}
   pos=next;
  }
  if(!channels||!dataoffset||!databytes||databytes%(channels*2))goto bad;s->channels=channels;s->offset=dataoffset;s->ticks=databytes/(channels*2);
 }else goto bad;s->kind=kind;return 1;
 bad:ar_source_close(s);return 0;
}
void ar_source_close(ArSource *s){if(s->file)ar_fclose(s->file);memset(s,0,sizeof *s);}
int ar_source_audio(ArSource *s,uint64_t at,unsigned n,int16_t *out){if(!s->file||s->kind!=AR_AUDIO||n>AR_BLOCK||at>s->ticks||n>s->ticks-at)return 0;unsigned char b[AR_BLOCK*4];unsigned ch=s->channels;if(!seekpos(s->file,(uint64_t)s->offset+at*ch*2)||!readn(s->file,b,n*ch*2))return 0;for(unsigned i=0;i<n;i++){out[i*2]=(int16_t)le16(b+i*ch*2);out[i*2+1]=ch==2?(int16_t)le16(b+i*4+2):out[i*2];}return 1;}
int ar_source_video(ArSource *s,uint64_t at,unsigned char *bgr){return s->file&&s->kind==AR_VIDEO&&at<s->ticks&&seekpos(s->file,(uint64_t)s->offset+at/AR_VSTEP*AR_VBYTES)&&readn(s->file,bgr,AR_VBYTES);}
/* Coefficients are prepared once. No per-sample allocation or I/O;
 * stereo-linked compression avoids image shift. A discontinuous seek or
 * loop wrap resets these short-memory processors; a split block does not. */
typedef struct {double hp,lp,threshold,slope,attack,release,hist_hp[2],hist_lp[2],envelope;uint64_t next;int started;} StockState;
struct ArStockRuntime {StockState strip[AR_MIX_STRIPS];};
static double filter_alpha(double hz){return 1-exp(-6.283185307179586*hz/AR_RATE);}
static int stock_prepare(ArMedia *m,const ArTimeline *t){
 if(!ar_stock_count(&t->stock))return 1;
 m->stock=calloc(1,sizeof *m->stock);if(!m->stock)return 0;
 for(unsigned i=0;i<AR_MIX_STRIPS;i++){
  ArStockFx c=t->stock.strip[i];StockState *s=m->stock->strip+i;if(!ar_stock_active(c))continue;
  if(c.hp)s->hp=filter_alpha(c.hp);if(c.lp)s->lp=filter_alpha(c.lp);
  if(c.threshold){s->threshold=32768*pow(10,-c.threshold/20.0);s->slope=1.0/c.ratio-1;
   s->attack=1-exp(-1000.0/(c.attack*AR_RATE));s->release=1-exp(-1000.0/(c.release*AR_RATE));}
 }return 1;
}
static void stock_process(ArMedia *m,unsigned id,uint64_t at,unsigned n,double *lane){
 if(!m->stock||!ar_stock_active(m->timeline->stock.strip[id-1])||!n)return;
 StockState *s=m->stock->strip+id-1;
 if(!s->started||at!=s->next){memset(s->hist_hp,0,sizeof s->hist_hp);memset(s->hist_lp,0,sizeof s->hist_lp);s->envelope=0;}
 s->started=1;s->next=at+n;
 for(unsigned i=0;i<n;i++){
  for(unsigned ch=0;ch<2;ch++){double x=lane[2*i+ch];
   if(s->hp){s->hist_hp[ch]+=s->hp*(x-s->hist_hp[ch]);x-=s->hist_hp[ch];}
   if(s->lp){s->hist_lp[ch]+=s->lp*(x-s->hist_lp[ch]);x=s->hist_lp[ch];}
   lane[2*i+ch]=x;
  }
  if(s->threshold){double peak=fmax(fabs(lane[2*i]),fabs(lane[2*i+1]));
   s->envelope+=(peak>s->envelope?s->attack:s->release)*(peak-s->envelope);
   if(s->envelope>s->threshold){double gain=pow(s->envelope/s->threshold,s->slope);lane[2*i]*=gain;lane[2*i+1]*=gain;}
  }
 }
}
static int media_open(ArMedia *m,const ArTimeline *t,int audioOnly){memset(m,0,sizeof *m);if(!ar_timeline_valid(t))return 0;m->timeline=t;m->count=t->count;if(!stock_prepare(m,t))return 0;if(!m->count)return 1;m->sources=calloc(m->count,sizeof *m->sources);if(!m->sources){ar_media_close(m);return 0;}for(size_t i=0;i<m->count;i++){const ArClip *c=t->clips+i;if(audioOnly&&c->kind==AR_VIDEO)continue;if(!ar_source_open(&m->sources[i],c->kind,c->path)||c->in>m->sources[i].ticks||c->len>m->sources[i].ticks-c->in){ar_media_close(m);return 0;}}return 1;}
int ar_media_open(ArMedia *m,const ArTimeline *t){return media_open(m,t,0);}
int ar_media_open_audio(ArMedia *m,const ArTimeline *t){return media_open(m,t,1);}
/* Small LRU of decoded stereo PCM pages; indexed by source and absolute
 * source frame. Allocated once per playback, released with its media.
 * Page fetches still use the canonical file ABI, no shared file handles. */
#define AR_PCM_PAGE 4096u
#define AR_PCM_CACHE_MAX 16u
typedef struct {size_t source;uint64_t from,stamp;unsigned n;int16_t pcm[AR_PCM_PAGE*2];} ArPcmPage;
struct ArPcmCache {size_t count;uint64_t clock;ArPcmCacheStats stats;ArPcmPage pages[];};
int ar_media_cache_enable(ArMedia *m,size_t budget){
 if(!m||m->pcm_cache||!m->sources||budget<sizeof(ArPcmCache)+sizeof(ArPcmPage))return 0;
 size_t audio=0;for(size_t i=0;i<m->count;i++)if(m->sources[i].kind==AR_AUDIO&&audio<AR_PCM_CACHE_MAX)audio++;
 if(!audio)return 0;size_t count=(budget-sizeof(ArPcmCache))/sizeof(ArPcmPage);
 if(count>AR_PCM_CACHE_MAX)count=AR_PCM_CACHE_MAX;if(count>audio*2)count=audio*2;
 size_t bytes=sizeof(ArPcmCache)+count*sizeof(ArPcmPage);
 ArPcmCache *c=calloc(1,bytes);if(!c)return 0;c->count=count;c->stats.bytes=bytes;m->pcm_cache=c;return 1;
}
void ar_media_cache_stats(const ArMedia *m,ArPcmCacheStats *out){
 if(out){if(m&&m->pcm_cache)*out=m->pcm_cache->stats;else memset(out,0,sizeof *out);}
}
static int media_audio(ArMedia *m,size_t source,uint64_t at,unsigned n,int16_t *out){
 ArSource *s=m->sources+source;ArPcmCache *c=m->pcm_cache;
 if(!c)return ar_source_audio(s,at,n,out);
 if(!s->file||s->kind!=AR_AUDIO||at>s->ticks||n>s->ticks-at||n>AR_BLOCK)return 0;
 while(n){
  uint64_t from=at/AR_PCM_PAGE*AR_PCM_PAGE;ArPcmPage *page=NULL,*old=c->pages;
  for(size_t i=0;i<c->count;i++){ArPcmPage *p=c->pages+i;
   if(p->n&&p->source==source&&p->from==from){page=p;break;}
   if(!p->n||p->stamp<old->stamp)old=p;
  }
  if(page)c->stats.hits++;
  else{
   page=old;page->n=0;c->stats.misses++;
   unsigned len=s->ticks-from<AR_PCM_PAGE?(unsigned)(s->ticks-from):AR_PCM_PAGE;
   for(unsigned off=0;off<len;){unsigned k=len-off>AR_BLOCK?AR_BLOCK:len-off;
    if(!ar_source_audio(s,from+off,k,page->pcm+off*2))return 0;off+=k;}
   page->source=source;page->from=from;page->n=len;c->stats.source_frames+=len;
  }
  page->stamp=++c->clock;
  unsigned off=(unsigned)(at-from),take=page->n-off;if(take>n)take=n;
  memcpy(out,page->pcm+off*2,take*2*sizeof *out);out+=take*2;at+=take;n-=take;
 }
 return 1;
}
void ar_media_close(ArMedia *m){free(m->stock);free(m->pcm_cache);if(m->sources){for(size_t i=0;i<m->count;i++)ar_source_close(m->sources+i);free(m->sources);}memset(m,0,sizeof *m);}
void ar_media_extra(ArMedia *m,void *ctx,ArExtraMix mix,uint64_t duration){m->extra=ctx;m->extra_mix=mix;m->extra_duration=duration;}
uint64_t ar_media_duration(const ArMedia *m){uint64_t n=ar_duration(m->timeline);return n<m->extra_duration?m->extra_duration:n;}
static int16_t clamp(double x){return x>32767?32767:x< -32768?-32768:(int16_t)x;}
void ar_media_midi(ArMedia *m,void *ctx,ArMidiChannelMix mix,unsigned mute,unsigned solo,uint64_t duration){
 m->midi_ctx=ctx;m->midi_mix=mix;m->midi_mute=mute;m->midi_solo=solo;m->extra_duration=duration;
}
void ar_media_insert(ArMedia *m,void *ctx,ArInsertProcess process){m->insert_ctx=ctx;m->insert=process;}
static int audio_channel(ArMedia *m,unsigned track,uint64_t at,unsigned n,double *lane){
 int16_t data[AR_BLOCK*2];
 for(size_t i=0;i<m->count;i++){
  const ArClip *c=m->timeline->clips+i;if(c->kind!=AR_AUDIO||c->track!=track)continue;
  uint64_t a=at>c->start?at:c->start,b=at+n<c->start+c->len?at+n:c->start+c->len;if(a>=b)continue;
  unsigned count=(unsigned)(b-a),dest=(unsigned)(a-at);uint64_t off=a-c->start;
  if(!media_audio(m,i,c->in+off,count,data))return 0;
  double gl=c->gain/100.0*(c->pan>0?(100-c->pan)/100.0:1),gr=c->gain/100.0*(c->pan<0?(100+c->pan)/100.0:1);
  for(unsigned k=0;k<count;k++){uint64_t p=off+k;double f=1;if(c->fadein&&p<c->fadein)f=(double)p/c->fadein;if(c->fadeout&&c->len-1-p<c->fadeout){double q=(double)(c->len-1-p)/c->fadeout;if(q<f)f=q;}lane[2*(dest+k)]+=data[2*k]*gl*f;lane[2*(dest+k)+1]+=data[2*k+1]*gr*f;}
 }
 return 1;
}
static void bus_gain(double *lane,unsigned n,const ArTimeline *t,unsigned id,uint64_t at){
 ArMixStrip c=t->mixer.strip[id-1];ArAutoCursor gain,pan;
 ar_auto_cursor(&gain,&t->automation,id,AR_AUTO_GAIN,at,c.gain);ar_auto_cursor(&pan,&t->automation,id,AR_AUTO_PAN,at,c.pan);
 if(!gain.count&&!pan.count){
  double l=c.gain/100.0*(c.pan>0?(100-c.pan)/100.0:1),r=c.gain/100.0*(c.pan<0?(100+c.pan)/100.0:1);
  for(unsigned i=0;i<n;i++){lane[i*2]*=l;lane[i*2+1]*=r;}return;
 }
 for(unsigned i=0;i<n;i++){
  double g=ar_auto_next(&gain,at+i)/100.0,p=ar_auto_next(&pan,at+i);
  lane[i*2]*=g*(p>0?(100-p)/100.0:1);lane[i*2+1]*=g*(p<0?(100+p)/100.0:1);
 }
}
static void bus_meter(ArMixMeters *meters,unsigned id,const double *lane,unsigned n){
 if(!meters)return;
 for(unsigned i=0;i<n*2;i++){double q=lane[i]<0?-lane[i]:lane[i];if(q>meters->peak[id-1][i%2])meters->peak[id-1][i%2]=q;}
}
static int insert(ArMedia *m,unsigned id,uint64_t at,unsigned n,double *lane){
 stock_process(m,id,at,n,lane);
 if(!m->insert)return 1;
 if(!m->insert(m->insert_ctx,id,at,n,lane))return 0;
 for(unsigned i=0;i<n*2;i++)if(!isfinite(lane[i]))return 0;
 return 1;
}
int ar_mix_levels(ArMedia *m,uint64_t at,unsigned n,int16_t *out,ArMixMeters *meters){
 if(!m||!m->timeline||!out||n>AR_BLOCK||UINT64_MAX-at<n)return 0;
 if(meters)memset(meters,0,sizeof *meters);
 double master[AR_BLOCK*2]={0},aux[AR_BLOCK*2]={0},lane[AR_BLOCK*2];
 const ArTimeline *t=m->timeline;
 int anySolo=t->solo||(m->midi_mix&&m->midi_solo);
 for(unsigned id=1;id<=AR_LANES;id++){
  ArLaneKind kind;unsigned slot;if(!ar_track_route(id,&kind,&slot))return 0;
  int audio=kind==AR_LANE_AUDIO;unsigned mute=audio?t->mute:m->midi_mute,solo=audio?t->solo:m->midi_solo;
  if((!audio&&!m->midi_mix)||(mute&(1u<<slot))||(anySolo&&!(solo&(1u<<slot))))continue;
  memset(lane,0,n*2*sizeof *lane);
  if(audio?!audio_channel(m,slot,at,n,lane):!m->midi_mix(m->midi_ctx,slot,at,n,lane))return 0;
  if(!insert(m,id,at,n,lane))return 0;
  bus_gain(lane,n,t,id,at);bus_meter(meters,id,lane,n);
  ArAutoCursor send;unsigned manual=t->mixer.strip[id-1].send;ar_auto_cursor(&send,&t->automation,id,AR_AUTO_SEND,at,manual);
  if(!send.count){double v=manual/100.0;for(unsigned k=0;k<n*2;k++){master[k]+=lane[k];aux[k]+=lane[k]*v;}}
  else for(unsigned i=0;i<n;i++){double v=ar_auto_next(&send,at+i)/100.0;for(unsigned j=0;j<2;j++){unsigned k=2*i+j;master[k]+=lane[k];aux[k]+=lane[k]*v;}}
 }
 if(!insert(m,AR_MIX_RETURN,at,n,aux))return 0;
 bus_gain(aux,n,t,AR_MIX_RETURN,at);bus_meter(meters,AR_MIX_RETURN,aux,n);
 for(unsigned k=0;k<n*2;k++)master[k]+=aux[k];
 if(m->extra_mix&&!m->extra_mix(m->extra,at,n,master))return 0;
 if(!insert(m,AR_MIX_MASTER,at,n,master))return 0;
 bus_gain(master,n,t,AR_MIX_MASTER,at);bus_meter(meters,AR_MIX_MASTER,master,n);
 for(unsigned i=0;i<n*2;i++)out[i]=clamp(master[i]);return 1;
}
int ar_mix(ArMedia *m,uint64_t at,unsigned n,int16_t *out){return ar_mix_levels(m,at,n,out,NULL);}
int ar_frame(ArMedia *m,uint64_t at,unsigned char *bgr){if(!m->timeline)return 0;size_t best=SIZE_MAX;for(size_t i=0;i<m->count;i++){const ArClip *c=m->timeline->clips+i;if(c->kind==AR_VIDEO&&ar_audible(m->timeline,c->track)&&at>=c->start&&at-c->start<c->len&&(best==SIZE_MAX||c->track>=m->timeline->clips[best].track))best=i;}if(best==SIZE_MAX){memset(bgr,0,AR_VBYTES);return 1;}const ArClip *c=m->timeline->clips+best;return ar_source_video(m->sources+best,c->in+at-c->start,bgr);}
int ar_frame_filtered(ArMedia *m,uint64_t at,unsigned char *bgr,const ArFrameFx *fx){return ar_fx_valid(fx)&&ar_frame(m,at,bgr)&&ar_fx_apply(fx,bgr,AR_VW,AR_VH,AR_VBYTES);}
#ifdef AR_LINUX_FFMPEG
/* Implemented by the Linux platform backend, not the common timeline. */
int ar_linux_ffmpeg_export(ArMedia *,const char *,int,const ArFrameFx *);
int ar_export_wav(ArMedia *m,const char *path){return ar_linux_ffmpeg_export(m,path,0,NULL);}
int ar_export_avi_filtered(ArMedia *m,const char *path,const ArFrameFx *fx){return ar_linux_ffmpeg_export(m,path,1,fx);}
#else
static int audio_bytes(ArFile *f,const int16_t *p,unsigned n){unsigned char b[AR_BLOCK*4];for(unsigned i=0;i<n*2;i++){unsigned v=(uint16_t)p[i];b[i*2]=v;b[i*2+1]=v>>8;}return writeb(f,b,n*4);}
static int stream_audio(ArMedia *m,ArFile *f,uint64_t at,uint64_t n){int16_t p[AR_BLOCK*2];while(n){unsigned k=n>AR_BLOCK?AR_BLOCK:(unsigned)n;if(!ar_mix(m,at,k,p)||!audio_bytes(f,p,k))return 0;at+=k;n-=k;}return 1;}
static ArFile *newout(const char *path){return ar_stage_open(path,0);}
static int finish(ArFile *f,const char *path,int ok){return ar_stage_finish(f,path,ok,0);}
static int wavfmt(ArFile *f){return w16(f,1)&&w16(f,2)&&w32(f,AR_RATE)&&w32(f,AR_RATE*4)&&w16(f,4)&&w16(f,16);}
int ar_export_wav(ArMedia *m,const char *path){uint64_t n=ar_media_duration(m);if(!n||n>((uint64_t)LONG_MAX-44)/4||n>(UINT32_MAX-36u)/4)return 0;ArFile *f=newout(path);if(!f)return 0;uint32_t bytes=(uint32_t)(n*4);int ok=tag(f,"RIFF")&&w32(f,36+bytes)&&tag(f,"WAVE")&&tag(f,"fmt ")&&w32(f,16)&&wavfmt(f)&&tag(f,"data")&&w32(f,bytes)&&stream_audio(m,f,0,n);return finish(f,path,ok);}
/* AVI 1.0, DIB 24-bit bottom-up + PCM stereo. Fixed block sizes allow
   streaming index generation without holding frame data or index in memory. */
#define ABYTES (AR_VSTEP*4)
#define CHUNK (8+AR_VBYTES+8+ABYTES)
static int strhdr(ArFile *f,int video,uint32_t frames){return tag(f,"strh")&&w32(f,56)&&tag(f,video?"vids":"auds")&&tag(f,video?"DIB ":"\0\0\0\0")&&w32(f,0)&&w16(f,0)&&w16(f,0)&&w32(f,0)&&w32(f,video?1:4)&&w32(f,video?10:AR_RATE*4)&&w32(f,0)&&w32(f,video?frames:frames*AR_VSTEP)&&w32(f,video?AR_VBYTES:ABYTES)&&w32(f,UINT32_MAX)&&w32(f,video?0:4)&&w16(f,0)&&w16(f,0)&&w16(f,video?AR_VW:0)&&w16(f,video?AR_VH:0);}
int ar_export_avi_filtered(ArMedia *m,const char *path,const ArFrameFx *fx){
 if(!ar_fx_valid(fx))return 0;
 uint64_t n=ar_media_duration(m);uint64_t frames=(n+AR_VSTEP-1)/AR_VSTEP;uint64_t total=332+frames*(CHUNK+32u);if(!frames||total>UINT32_MAX||total>LONG_MAX)return 0;uint32_t k=(uint32_t)frames;
 ArFile *f=newout(path);if(!f)return 0;unsigned char *buf=malloc(AR_VBYTES);if(!buf)return finish(f,path,0);
 int ok=tag(f,"RIFF")&&w32(f,(uint32_t)total-8)&&tag(f,"AVI ")&&tag(f,"LIST")&&w32(f,292)&&tag(f,"hdrl")&&tag(f,"avih")&&w32(f,56)&&w32(f,100000)&&w32(f,CHUNK*10)&&w32(f,0)&&w32(f,16)&&w32(f,k)&&w32(f,0)&&w32(f,2)&&w32(f,AR_VBYTES)&&w32(f,AR_VW)&&w32(f,AR_VH)&&w32(f,0)&&w32(f,0)&&w32(f,0)&&w32(f,0);
 ok=ok&&tag(f,"LIST")&&w32(f,116)&&tag(f,"strl")&&strhdr(f,1,k)&&tag(f,"strf")&&w32(f,40)&&w32(f,40)&&w32(f,AR_VW)&&w32(f,AR_VH)&&w16(f,1)&&w16(f,24)&&w32(f,0)&&w32(f,AR_VBYTES)&&w32(f,0)&&w32(f,0)&&w32(f,0)&&w32(f,0);
 ok=ok&&tag(f,"LIST")&&w32(f,92)&&tag(f,"strl")&&strhdr(f,0,k)&&tag(f,"strf")&&w32(f,16)&&wavfmt(f);
 ok=ok&&tag(f,"LIST")&&w32(f,4+k*CHUNK)&&tag(f,"movi");
 for(uint32_t i=0;ok&&i<k;i++){uint64_t at=(uint64_t)i*AR_VSTEP;ok=ar_frame_filtered(m,at,buf,fx)&&tag(f,"00db")&&w32(f,AR_VBYTES);for(int y=AR_VH-1;ok&&y>=0;y--)ok=writeb(f,buf+y*AR_VW*3,AR_VW*3);ok=ok&&tag(f,"01wb")&&w32(f,ABYTES)&&stream_audio(m,f,at,AR_VSTEP);}
 ok=ok&&tag(f,"idx1")&&w32(f,k*32);for(uint32_t i=0;ok&&i<k;i++){uint32_t pos=4+i*CHUNK;ok=tag(f,"00db")&&w32(f,16)&&w32(f,pos)&&w32(f,AR_VBYTES)&&tag(f,"01wb")&&w32(f,16)&&w32(f,pos+8+AR_VBYTES)&&w32(f,ABYTES);}
 free(buf);return finish(f,path,ok);
}

#endif

int ar_export_avi(ArMedia *m,const char *path){return ar_export_avi_filtered(m,path,NULL);}
