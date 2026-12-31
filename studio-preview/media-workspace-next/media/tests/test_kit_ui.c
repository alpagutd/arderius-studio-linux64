#include "../core/kit.h"
#include <kolibrios/syscall.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
int kit_main(void);
typedef struct {unsigned event,x,y;unsigned long key;} Ev;
static Ev ev[256],cur;static unsigned n,i,draws,pics;
static void click(unsigned x,unsigned y){ev[n++]=(Ev){6,x,y,0};}
static void key(unsigned scan,unsigned ch){ev[n++]=(Ev){2,0,0,(unsigned long)scan<<16|(unsigned long)ch<<8};}
static void type(const char *p){while(*p)key(0,(unsigned char)*p++);}
unsigned long _ksys0(unsigned long call){if(call==SF_WAIT_EVENT){assert(i<n);cur=ev[i++];return cur.event;}if(call==SF_GET_KEY)return cur.key;if(call==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long call,unsigned long a){if(call==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return cur.x<<16|cur.y;if(call==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return 1<<8;return 0;}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)b;(void)c;(void)d;if(a==SF_PUT_IMAGE)pics++;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)b;(void)c;(void)d;(void)e;(void)f;if(a==SF_CREATE_WINDOW)draws++;return 0;}
int main(void){
 click(40,45);type("test.wav");click(94,435);click(400,325);click(345,45);click(145,45);key(60,0);type("ui-kit.wav");click(98,435);
 click(40,45);type("test.arv");click(94,435);click(55,445);click(145,445);click(540,445);click(145,45);key(60,0);type("ui-kit.avi");click(98,435);
 click(40,45);click(210,435);ev[n++]=(Ev){3,0,0,0};
 assert(!kit_main()&&i==n&&draws>10&&pics>0);ArSource s;assert(ar_source_open(&s,AR_AUDIO,"ui-kit.wav")&&s.ticks==24000);ar_source_close(&s);FILE *f=fopen("ui-kit.avi","rb");assert(f);assert(!fseek(f,332,SEEK_SET));unsigned char p[3];assert(fread(p,1,3,f)==3&&p[0]==p[1]&&p[1]==p[2]);fclose(f);puts("PASS: Media Kit GUI open, A/B, export, filter, undo filter and cancel");return 0;}
