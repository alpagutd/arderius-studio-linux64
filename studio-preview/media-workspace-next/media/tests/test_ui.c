#include "../core/media.h"
#include <kolibrios/syscall.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#ifndef AR_VIDEO_APP
#define AR_VIDEO_APP 0
#endif
int media_main(void);
typedef struct {unsigned event,x,y;unsigned long key;} Ev;
static Ev events[256],cur;static unsigned n,i,draws,pics;
static void click(unsigned x,unsigned y){events[n++]=(Ev){6,x,y,0};}
static void key(unsigned scan,unsigned ch){events[n++]=(Ev){2,0,0,(unsigned long)scan<<16|(unsigned long)ch<<8};}
static void type(const char *p){while(*p)key(0,(unsigned char)*p++);key(28,13);}
unsigned long _ksys0(unsigned long call){if(call==SF_WAIT_EVENT){assert(i<n);cur=events[i++];return cur.event;}if(call==SF_GET_KEY)return cur.key;if(call==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long call,unsigned long a){if(call==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return cur.x<<16|cur.y;if(call==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return 1<<8;return 0;}
unsigned long _ksys2(unsigned long call,unsigned long a,unsigned long b){(void)call;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long call,unsigned long a,unsigned long b,unsigned long c){(void)c;if(call==SF_PUT_IMAGE){assert(a&&b>>16&&(b&65535)==1);pics++;}return 0;}
unsigned long _ksys4(unsigned long call,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)call;(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys5(unsigned long call,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;if(call==SF_CREATE_WINDOW)draws++;return 0;}
int main(void){
 if(!AR_VIDEO_APP)click(25,45);/* MIDI-first DAW: Audio switches to existing montage. */
 click(180,45);type("test.wav");click(166,322);click(385,45);/* split at 0.5s */click(480,45);click(540,45);/* undo/redo */
 click(180,322);click(450,244);/* gain on second clip */if(AR_VIDEO_APP){click(119,348);key(71,0);click(250,45);type("test.arv");}
 click(130,45);key(60,0);type(AR_VIDEO_APP?"ui-video.atl":"ui-audio.atl");
 click(615,45);key(60,0);type(AR_VIDEO_APP?"ui-video.avi":"ui-audio.wav");events[n++]=(Ev){3,0,0,0};
 assert(!media_main()&&i==n&&draws>10);if(AR_VIDEO_APP)assert(pics>0);ArTimeline t;ar_timeline_init(&t);assert(ar_load(&t,AR_VIDEO_APP?"ui-video.atl":"ui-audio.atl"));assert(t.count==(AR_VIDEO_APP?4u:2u));assert(t.clips[1].gain==110);ar_timeline_free(&t);FILE *f=fopen(AR_VIDEO_APP?"ui-video.avi":"ui-audio.wav","rb");assert(f);char b[4];assert(fread(b,1,4,f)==4&&!memcmp(b,"RIFF",4));fclose(f);puts(AR_VIDEO_APP?"PASS: video UI event dispatch, import, split, history, save, AVI export":"PASS: DAW UI event dispatch, import, split, history, gain, save, WAV export");return 0;}
