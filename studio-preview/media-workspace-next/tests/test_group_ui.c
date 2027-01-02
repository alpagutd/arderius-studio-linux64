/* Actual menu, keyboard, mouse, document picker and mode restoration dispatch. */
#include "../app/page.h"
#include <kolibrios/syscall.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
int office_main(void);
typedef struct {int event,x,y;unsigned long key;} Ev;
#define CLICK(x,y) {6,x,y,0}
#define PRESS(x,y) {6,x,y,1}
#define RELEASE(x,y) {6,x,y,1UL<<16}
#define KEY(scan,ch) {2,0,0,((unsigned long)(scan)<<16)|((unsigned long)(ch)<<8)}
#define SAVE CLICK(100,452)
static Ev events[]={
 CLICK(700,190),CLICK(568,60),CLICK(642,60),
 /* Arrange -> Select All -> Group -> move -> Enter children -> Escape. */
 CLICK(740,110),CLICK(705,302),CLICK(622,462),
 KEY(77,0),CLICK(622,489),KEY(1,0),
 /* Save native and SVG. */
 CLICK(232,60),SAVE,CLICK(500,60),SAVE,
 {3,0,0,0}
};
static size_t cursor;static Ev ev;static unsigned vector_draw;
unsigned long _ksys0(unsigned long n){if(n==SF_WAIT_EVENT){if(cursor>=sizeof events/sizeof*events){fprintf(stderr,"Unexpected wait after event %lu\n",(unsigned long)cursor);assert(0);}ev=events[cursor++];return ev.event;}if(n==SF_GET_KEY)return ev.key;if(n==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long n,unsigned long a){if(n==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return (unsigned long)ev.x<<16|(unsigned)ev.y;if(n==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return ev.event==6?(ev.key?ev.key:1<<8):0;if(n==SF_MOUSE_GET&&a==2)return ev.event==6&&(ev.key&1);return 0;}
unsigned long _ksys2(unsigned long n,unsigned long a,unsigned long b){(void)n;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long n,unsigned long a,unsigned long b,unsigned long c){(void)n;(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys4(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)n;(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys5(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)d;if(n==SF_DRAW_TEXT&&c&&e){const char *s=(const char*)c;if(e>=14&&!memcmp(s,"VECTOR DRAWING",14))vector_draw++;}return 0;}
int main(void){
 assert(!office_main()&&cursor==sizeof events/sizeof*events&&vector_draw);
 PageDoc d;page_init(&d);assert(page_load(&d,"drawing.arp")&&d.mode==AR_MODE_VECTOR&&d.count==2);
 assert(d.group_count==1&&d.frames[0].parent==d.groups[0].id&&d.frames[1].parent==d.groups[0].id);
 FILE *f=fopen("drawing.svg","rb");assert(f);char b[4096];size_t n=fread(b,1,sizeof b-1,f);b[n]=0;fclose(f);assert(strstr(b,"<g id=\"group-")&&strstr(b,"</g>"));
 page_free(&d);puts("PASS: actual X11-style group palette, multi-selection, move, scope, ARP and SVG");return 0;
}
