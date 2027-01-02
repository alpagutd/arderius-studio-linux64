#include "../core/media.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
static void w32(FILE *f,unsigned x){unsigned char b[]={x,x>>8,x>>16,x>>24};assert(fwrite(b,1,4,f)==4);}
static void w16(FILE *f,unsigned x){unsigned char b[]={x,x>>8};assert(fwrite(b,1,2,f)==2);}
static void tag(FILE *f,const char *s){assert(fwrite(s,1,4,f)==4);}
static void fixture(void){/* Non-musical constant sample and impulse fixtures only. */
 FILE *f=fopen("test.wav","wb");assert(f);unsigned n=AR_RATE;tag(f,"RIFF");w32(f,36+n*2);tag(f,"WAVE");tag(f,"fmt ");w32(f,16);w16(f,1);w16(f,1);w32(f,AR_RATE);w32(f,AR_RATE*2);w16(f,2);w16(f,16);tag(f,"data");w32(f,n*2);for(unsigned i=0;i<n;i++)w16(f,i==600?20000:1000);assert(!fclose(f));
 f=fopen("test.arv","wb");assert(f);assert(fwrite("ARDV01\0\0",1,8,f)==8);w32(f,AR_VW);w32(f,AR_VH);unsigned char buf[AR_VBYTES];for(int i=0;i<10;i++){for(int p=0;p<AR_VBYTES;p+=3){buf[p]=i*20;buf[p+1]=p%255;buf[p+2]=255-i*20;}assert(fwrite(buf,1,sizeof buf,f)==sizeof buf);}assert(!fclose(f));}
int main(void){fixture();ArTimeline t,b;ar_timeline_init(&t);ar_timeline_init(&b);ArHistory h;ar_history_init(&h,1024*1024);
 uint32_t a=ar_add(&t,AR_AUDIO,0,0,AR_RATE,"test.wav"),v=ar_add(&t,AR_VIDEO,1,0,AR_RATE,"test.arv");assert(a&&v);assert(ar_timeline_clone(&b,&t));uint32_t split=ar_split(&t,a,24000);assert(split&&ar_clip(&t,split)->in==24000&&ar_clip(&t,a)->len==24000);assert(ar_record(&h,&t,&b));assert(ar_history_undo(&h,&t)&&t.count==2);assert(ar_history_redo(&h,&t)&&t.count==3);assert(ar_move(&t,split,2,24000));assert(ar_trim(&t,split,100,24000));assert(ar_clip(&t,split)->in==24100);assert(ar_duration(&t)==AR_RATE);assert(ar_save(&t,"test.atl"));assert(ar_load(&t,"test.atl"));assert(t.count==3&&ar_clip(&t,split)->track==2);FILE *f=fopen("bad.atl","wb");assert(f);tag(f,"abcd");fclose(f);assert(!ar_load(&t,"bad.atl")&&t.count==3);puts("PASS: shared timeline, split / move / trim, undo / redo, transactional project I/O");
 ArMedia m;int16_t out[AR_BLOCK*2];unsigned char img[AR_VBYTES];assert(ar_media_open(&m,&t));assert(ar_mix(&m,0,AR_BLOCK,out)&&out[0]==1000&&out[1200]==20000&&out[1201]==20000);assert(ar_frame(&m,AR_VSTEP,img)&&img[0]==20&&img[2]==235);ar_media_close(&m);
 ar_clip(&t,a)->gain=200;ar_clip(&t,a)->pan=100;assert(ar_media_open(&m,&t));assert(ar_mix(&m,600,1,out)&&out[0]==0&&out[1]==32767);ar_media_close(&m);ar_clip(&t,a)->gain=100;ar_clip(&t,a)->pan=0;ar_clip(&t,a)->fadein=100;ar_clip(&t,a)->fadeout=100;assert(ar_media_open(&m,&t));assert(ar_mix(&m,0,1,out)&&out[0]==0);assert(ar_mix(&m,23999,1,out)&&out[0]==0);ar_media_close(&m);
 t.mute=1;assert(ar_media_open(&m,&t));assert(ar_mix(&m,100,1,out)&&out[0]==0);ar_media_close(&m);t.mute=0;t.solo=2;assert(ar_media_open(&m,&t));assert(ar_mix(&m,100,1,out)&&out[0]==0);ar_media_close(&m);t.solo=0;
 assert(ar_media_open(&m,&t));assert(ar_export_wav(&m,"mix.wav"));assert(ar_export_avi(&m,"video.avi"));assert(!ar_export_wav(&m,"mix.wav"));ar_media_close(&m);ArSource s;assert(ar_source_open(&s,AR_AUDIO,"mix.wav")&&s.channels==2&&s.ticks==AR_RATE);assert(ar_source_audio(&s,600,1,out)&&out[0]==20000);ar_source_close(&s);puts("PASS: disk-streamed PCM mix, gain, pan, fades, mute/solo, video frame, actual WAV and AVI output");
 /* Optional bounded cache preserves exact output across pages, clips,
    backward seeks, and repeated loop-sized reads. */
 ArMedia direct,cached;assert(ar_media_open_audio(&direct,&t)&&ar_media_open_audio(&cached,&t));
 assert(!ar_media_cache_enable(&cached,1)&&ar_media_cache_enable(&cached,65536));
 int16_t ref[AR_BLOCK*2];uint64_t positions[]={0,600,4090,4096,8000,23990,24000,28000,600,0};
 for(size_t i=0;i<sizeof positions/sizeof positions[0];i++){
   assert(ar_mix(&direct,positions[i],127,ref)&&ar_mix(&cached,positions[i],127,out)&&!memcmp(ref,out,127*4));
 }
 ArPcmCacheStats cache={0};ar_media_cache_stats(&cached,&cache);assert(cache.bytes>0&&cache.bytes<=65536&&cache.hits&&cache.misses&&cache.source_frames);
 ar_media_close(&direct);ar_media_close(&cached);ar_media_cache_stats(&cached,&cache);assert(!cache.bytes);
 puts("PASS: bounded decoded PCM cache, parity across page boundaries, repeated reads and backward seeks");
 /* Missing assets fail cleanly; timeline remains valid. */
 strcpy(ar_clip(&t,v)->path,"notfound.arv");assert(!ar_media_open(&m,&t));assert(ar_timeline_valid(&t));ar_history_clear(&h);ar_timeline_free(&t);ar_timeline_free(&b);puts("PASS: missing asset isolation");return 0;}
