#include "../core/session.h"
#include <kolibrios/syscall.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
int media_main(void);
typedef struct{unsigned event,x,y;unsigned long key;unsigned dbl;} Ev;
static Ev ev[512],cur;static unsigned n,i,draws,pics,pool,seen_lane;
static void click(unsigned x,unsigned y){ev[n++]=(Ev){6,x,y+30,0,0};}
static void dbl(unsigned x,unsigned y){ev[n++]=(Ev){6,x,y+30,0,1};}
static void key(unsigned scan,unsigned ch){ev[n++]=(Ev){2,0,0,(unsigned long)scan<<16|(unsigned long)ch<<8,0};}
static void type(const char *p){while(*p)key(0,(unsigned char)*p++);key(28,13);}
unsigned long _ksys0(unsigned long c){if(c==SF_WAIT_EVENT){assert(i<n);cur=ev[i++];return cur.event;}if(c==SF_GET_KEY)return cur.key;if(c==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long c,unsigned long a){if(c==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return cur.x<<16|cur.y;if(c==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return (1<<8)|(cur.dbl?(1<<24):0);return 0;}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)b;(void)c;(void)d;if(a==SF_PUT_IMAGE)pics++;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)b;(void)c;(void)e;if(a==SF_CREATE_WINDOW)draws++;if(a==SF_DRAW_TEXT&&f==20&&!memcmp((const char*)d,"PROJECT CLIP SOURCES",20))pool++;if(a==SF_DRAW_TEXT&&f==8&&!memcmp((const char*)d,"MIDI BUS",8))seen_lane++;return 0;}
int main(void){
 /* MIDI part and one user-entered note, then switch Audio and Video views. */
 click(40,110);dbl(130,170);click(150,150);click(50,110);
 click(40,17);click(180,45);type("test.wav");
 click(170,17);click(250,45);type("test.arv");
 click(450,17);click(430,110); /* Media Kit selects first imported asset */
 click(430,133);click(35,437); /* select ARV and Gray */
 click(170,17);click(130,45);key(60,0);type("ui-session.arm");
 click(615,45);key(60,0);type("ui-session.avi");
 click(40,45); /* New, saved so no prompt */
 click(85,45);type("ui-session.arm");click(300,17);click(390,45);key(60,0);type("ui-song.wav");
 ev[n++]=(Ev){3,0,0,0,0};
 assert(!media_main()&&i==n&&draws>10&&pics>0&&pool>0&&seen_lane>0);
 ArTimeline t;ArSong s;ar_timeline_init(&t);ar_song_init(&s);assert(ar_session_load(&t,&s,"ui-session.arm")&&t.count>=2&&s.count==1&&s.parts[0].pattern->notes.count==1);ar_timeline_free(&t);ar_song_free(&s);
 ArSource src;assert(ar_source_open(&src,AR_AUDIO,"ui-song.wav"));ar_source_close(&src);FILE *f=fopen("ui-session.avi","rb");assert(f);fclose(f);puts("PASS: unified UI tabs, MIDI note, shared Audio/Video import, pool, save, reset/reopen, combined AVI and MIDI WAV outputs");return 0;
}
