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
 CLICK(700,190),
 /* Draw an open three-anchor path with a genuine cubic turn. */
 CLICK(30,278),CLICK(160,220),PRESS(290,180),PRESS(320,180),RELEASE(320,180),CLICK(430,265),KEY(28,13),
 /* Node tool -> Tab selects first anchor -> Split Next via palette. */
 CLICK(30,312),KEY(15,9),CLICK(630,333),
 /* Set the new anchor to symmetric; delete it, then restore it. */
 CLICK(630,295),CLICK(730,333),KEY(65,0),
 /* All nodes then Clear are live selection controls. */
 CLICK(630,240),CLICK(730,240),
 CLICK(232,60),SAVE,CLICK(500,60),SAVE,
 {3,0,0,0}
};
static size_t cursor;static Ev ev;static unsigned vector_draw,split_seen,symmetric_seen,deleted_seen,all_seen;
unsigned long _ksys0(unsigned long n){if(n==SF_WAIT_EVENT){if(cursor>=sizeof events/sizeof*events){fprintf(stderr,"Unexpected wait after event %lu\n",(unsigned long)cursor);assert(0);}ev=events[cursor++];return ev.event;}if(n==SF_GET_KEY)return ev.key;if(n==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long n,unsigned long a){if(n==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return (unsigned long)ev.x<<16|(unsigned)ev.y;if(n==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return ev.event==6?(ev.key?ev.key:1<<8):0;if(n==SF_MOUSE_GET&&a==2)return ev.event==6&&(ev.key&1);return 0;}
unsigned long _ksys2(unsigned long n,unsigned long a,unsigned long b){(void)n;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long n,unsigned long a,unsigned long b,unsigned long c){(void)n;(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys4(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)n;(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys5(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)d;if(n==SF_DRAW_TEXT&&c&&e){const char *s=(const char*)c;if(e>=14&&!memcmp(s,"VECTOR DRAWING",14))vector_draw++;if(e>=13&&!memcmp(s,"Segment split",13))split_seen++;
 if(e>=15&&!memcmp(s,"Symmetric nodes",15))symmetric_seen++;
 if(e>=12&&!memcmp(s,"Node deleted",12))deleted_seen++;
 if(e>=19&&!memcmp(s,"Selected anchors: 4",19))all_seen++;}return 0;}
int main(void){
 assert(!office_main()&&cursor==sizeof events/sizeof*events&&vector_draw&&split_seen&&symmetric_seen&&deleted_seen&&all_seen);
 PageDoc d;page_init(&d);assert(page_load(&d,"drawing.arp")&&d.mode==AR_MODE_VECTOR&&d.count==1);
 Frame *f=d.frames;assert(f->kind==F_PATH&&f->path.count==4&&f->path.items[1].node==AR_NODE_SYMMETRIC);
 page_free(&d);puts("PASS: real Node Tool palette Split, Symmetric, Delete, Undo, All/Clear and ARP persistence");return 0;
}
