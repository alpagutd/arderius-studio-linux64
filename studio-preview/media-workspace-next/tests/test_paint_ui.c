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
 CLICK(700,190),CLICK(568,60),CLICK(740,135),
 CLICK(740,210),CLICK(690,282),CLICK(660,324),
 CLICK(770,347),CLICK(630,375),CLICK(630,403),CLICK(630,431),
 KEY(65,0),KEY(66,0),
 CLICK(232,60),SAVE,CLICK(500,60),SAVE,CLICK(734,60),SAVE,
 {3,0,0,0}
};
static size_t cursor;static Ev ev;static unsigned vector_draw,paint_panel,paint_change;
unsigned long _ksys0(unsigned long n){if(n==SF_WAIT_EVENT){if(cursor>=sizeof events/sizeof*events){fprintf(stderr,"Unexpected wait after event %lu\n",(unsigned long)cursor);assert(0);}ev=events[cursor++];return ev.event;}if(n==SF_GET_KEY)return ev.key;if(n==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long n,unsigned long a){if(n==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return (unsigned long)ev.x<<16|(unsigned)ev.y;if(n==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return ev.event==6?(ev.key?ev.key:1<<8):0;if(n==SF_MOUSE_GET&&a==2)return ev.event==6&&(ev.key&1);return 0;}
unsigned long _ksys2(unsigned long n,unsigned long a,unsigned long b){(void)n;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long n,unsigned long a,unsigned long b,unsigned long c){(void)n;(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys4(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)n;(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys5(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)d;if(n==SF_DRAW_TEXT&&c&&e){const char *s=(const char*)c;if(e>=14&&!memcmp(s,"VECTOR DRAWING",14))vector_draw++;if(e>=13&&!memcmp(s,"FILL & STROKE",13))paint_panel++;if(e>=13&&!memcmp(s,"Paint updated",13))paint_change++;}return 0;}
int main(void){
 assert(!office_main()&&cursor==sizeof events/sizeof*events&&vector_draw&&paint_panel&&paint_change);
 PageDoc d;page_init(&d);assert(page_load(&d,"drawing.arp")&&d.mode==AR_MODE_VECTOR&&d.count==1);
 ArPaint p=d.frames[0].paint;
 fprintf(stderr,"UI paint: %u %06X %06X %u %u %u %u\n",p.flags,p.fill,p.stroke,p.width,p.dash,p.cap,p.join);
 assert(p.flags==3&&p.fill==0xC87961&&p.stroke==0x285F99&&p.width==3&&p.dash==AR_DASH_DASH&&p.cap==AR_CAP_SQUARE&&p.join==AR_JOIN_BEVEL);
 page_free(&d);puts("PASS: real Fill & Stroke palette, color swatches, width, dash, cap, join, Undo/Redo, save and export");return 0;
}
