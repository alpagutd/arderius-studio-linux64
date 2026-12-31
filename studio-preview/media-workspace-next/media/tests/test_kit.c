#include "../core/kit.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
int main(void){
 ArKitInfo i;assert(ar_kit_info("test.wav",&i)&&i.kind==AR_AUDIO&&i.channels==1&&i.rate==48000&&i.ticks==48000);
 assert(ar_kit_info("test.arv",&i)&&i.kind==AR_VIDEO&&i.width==160&&i.height==90&&i.fps==10&&i.units==10);
 ArSource s;assert(ar_source_open(&s,AR_AUDIO,"test.wav"));ArAudioStats stats;assert(ar_audio_scan(&s,0,s.ticks,&stats));assert(stats.frames==48000&&stats.peak[0]==20000&&stats.peak[1]==20000&&!stats.clipped[0]);assert(fabs(ar_audio_rms(&stats,0)-sqrt((47999.0*1000000+400000000)/48000))<0.0001);
 int peaks[4];assert(ar_audio_wave(&s,0,8,4,2,peaks)&&peaks[0]==1000&&peaks[3]==1000);assert(!ar_audio_wave(&s,48000,1,4,2,peaks));ar_source_close(&s);
 int16_t pcm[]={-32768,32767,0,10};ar_audio_stats_init(&stats);assert(ar_audio_stats_push(&stats,pcm,2)&&stats.peak[0]==32768&&stats.clipped[0]==1&&stats.clipped[1]==1);
 puts("PASS: common PCM metadata, exact block peak/RMS/full-scale, bounded waveform bins and range rejection");
 assert(ar_kit_export("test.wav","kit-cut.wav",AR_AUDIO,599,602,NULL));assert(!ar_kit_export("test.wav","kit-cut.wav",AR_AUDIO,0,1,NULL));assert(ar_source_open(&s,AR_AUDIO,"kit-cut.wav")&&s.channels==2&&s.ticks==3);int16_t out[6];assert(ar_source_audio(&s,0,3,out)&&out[0]==1000&&out[2]==20000&&out[5]==1000);ar_source_close(&s);
 assert(!ar_kit_export("test.wav","bad-cut.wav",AR_AUDIO,0,48001,NULL));assert(!ar_fs_exists("bad-cut.wav"));
 ArFrameFx fx={0};assert(ar_fx_add(&fx,AR_FX_GRAY,0)&&ar_fx_add(&fx,AR_FX_BRIGHTNESS,30)&&ar_fx_add(&fx,AR_FX_FLIP_X,0));
 unsigned char image[6]={10,20,30,40,50,60};assert(ar_fx_apply(&fx,image,2,1,6));assert(image[0]==82&&image[1]==82&&image[2]==82&&image[3]==52);assert(!ar_fx_apply(&fx,image,2,1,5));
 assert(!ar_fx_add(&fx,AR_FX_BRIGHTNESS,256));ArFrameFx bad={.count=17};assert(!ar_fx_apply(&bad,image,2,1,6));assert(!ar_kit_export("test.arv","invalid.avi",AR_VIDEO,1,4800,&fx));assert(!ar_fs_exists("invalid.avi"));
 ArTimeline t;ar_timeline_init(&t);uint32_t id=ar_add(&t,AR_VIDEO,0,0,4800,"test.arv");assert(id);ar_clip(&t,id)->in=4800;ArMedia m;assert(ar_media_open(&m,&t));unsigned char bgr[AR_VBYTES],raw[AR_VBYTES];assert(ar_frame(&m,0,raw));assert(ar_frame_filtered(&m,0,bgr,&fx));assert(raw[0]!=bgr[0]&&bgr[0]==bgr[1]);ar_media_close(&m);ar_timeline_free(&t);
 assert(ar_kit_export("test.arv","kit-fx.avi",AR_VIDEO,4800,9600,&fx));FILE *f=fopen("kit-fx.avi","rb");assert(f);assert(!fseek(f,324,SEEK_SET));char header[4];assert(fread(header,1,4,f)==4&&!memcmp(header,"00db",4));assert(!fseek(f,4,SEEK_CUR));unsigned char pixel[3];assert(fread(pixel,1,3,f)==3);assert(!memcmp(pixel,bgr+(AR_VH-1)*AR_VW*3,3));fclose(f);
 assert(ar_source_open(&s,AR_VIDEO,"test.arv")&&ar_source_video(&s,4800,raw)&&raw[0]==20&&raw[2]==235);ar_source_close(&s);
 puts("PASS: filtered frame preview equals real AVI pixel, original unchanged, no overwrite, WAV range export");
 AmMidi midi;am_midi_init(&midi);assert(am_midi_add(&midi,(AmNote){0,120,60,80,3}));assert(am_midi_save(&midi,"kit.mid"));am_midi_free(&midi);
 assert(ar_kit_info("kit.mid",&i)&&i.kind==AR_KIT_MIDI&&i.notes==1&&i.channel_mask==8&&i.units==120);assert(ar_kit_midi_wav("kit.mid","kit-render.wav"));assert(ar_source_open(&s,AR_AUDIO,"kit-render.wav")&&s.channels==1);ar_source_close(&s);
 puts("PASS: shared note-only MIDI inspection and offline WAV rendering");return 0;
}
