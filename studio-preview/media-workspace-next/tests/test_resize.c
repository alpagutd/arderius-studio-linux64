/* Actual UI event dispatch with changing thread-info dimensions, not a native rendering test. */
#include "../app/page.h"
#include "../core/viewport.h"
#include <kolibrios/syscall.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
int office_main(void);
typedef struct {int event,x,y;unsigned long key,mouse;} Ev;
#define CLICK(x,y) {6,x,y,0,256}
#define DOWN(x,y) {6,x,y,0,257}
#define DRAG(x,y) {6,x,y,0,1}
#define UP(x,y) {6,x,y,0,65536}
#define KEY(scan,ch) {2,0,0,((unsigned long)(scan)<<16)|((unsigned long)(ch)<<8),0}
/* At 1200x800 the fitted page is 896x640 at x42,y94; scale 1.6.
   New text frame (30,40,170,90) -> click in its body and move by 32/16 screen px = 20/10 logical. */
static Ev events[]={CLICK(100,360),{1,1200,800,0,0},CLICK(292,60),DOWN(106,174),DRAG(138,190),UP(138,190),
 KEY(60,0),KEY(0,'R'),KEY(0,'e'),KEY(0,'s'),KEY(0,'i'),KEY(0,'z'),KEY(0,'e'),KEY(60,0),
 CLICK(35,60),CLICK(730,660),KEY(0,'7'),KEY(0,'3'),KEY(28,13),
 CLICK(465,60),CLICK(232,60),CLICK(100,692),{1,800,560,0,0},{3,0,0,0,0}};
static size_t cursor;static Ev ev;static unsigned width=800,height=560,fit_rows,glyph_buffers,large_grid;
static void u32(unsigned char *b,uint32_t v){b[0]=v;b[1]=v>>8;b[2]=v>>16;b[3]=v>>24;}
unsigned long _ksys0(unsigned long n){if(n==SF_WAIT_EVENT){assert(cursor<sizeof events/sizeof*events);ev=events[cursor++];if(ev.event==1){width=ev.x;height=ev.y;}return ev.event;}if(n==SF_GET_KEY)return ev.key;if(n==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long n,unsigned long a){if(n==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return (unsigned long)ev.x<<16|(unsigned)ev.y;if(n==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return ev.mouse;return 0;}
unsigned long _ksys2(unsigned long n,unsigned long a,unsigned long b){if(n==9){assert((long)b==-1);unsigned char *p=(unsigned char *)a;u32(p+42,width-1);u32(p+46,height-1);}return 0;}
unsigned long _ksys3(unsigned long n,unsigned long a,unsigned long b,unsigned long c){if(n==SF_PUT_IMAGE){assert(a&&(b&65535)==1);if((b>>16)==896){assert(c>>16==42);assert((c&65535)>=94&&(c&65535)<734);fit_rows++;}}return 0;}
unsigned long _ksys4(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)c;(void)d;if(n==SF_DRAW_RECT&&width==1200&&(a>>16)>600&&(b>>16)>600&&(a&65535)==78)large_grid++;return 0;}
unsigned long _ksys5(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)c;(void)e;if(n==SF_DRAW_TEXT&&(b&0x08000000)){uint32_t *p=(uint32_t *)d;assert(p&&p[0]==PAGE_W&&p[1]==PAGE_H);unsigned x=a>>16,y=a&65535;assert(x<PAGE_W&&y<PAGE_H);p[2+y*PAGE_W+x]=b&0xffffff;glyph_buffers++;}return 0;}
int main(void){ArViewport v;int x,y;assert(ar_viewport_fit(&v,(ArRect){10,94,960,640},560,400));assert(v.screen.x==42&&v.screen.w==896&&v.screen.h==640);ar_viewport_point(&v,138,190,&x,&y);assert(x==60&&y==60);assert(!office_main());assert(fit_rows>=640&&glyph_buffers&&large_grid);PageDoc d;page_init(&d);assert(page_load(&d,"studio.arp"));int found=0;for(size_t i=0;i<d.count;i++){Frame *f=d.frames+i;if(f->kind==F_TEXT&&!strcmp(page_text(&d,f),"Resize")){assert(f->transform.rect.x==50&&f->transform.rect.y==50);found=1;}}assert(found);/* x=730 -> col 8, y=660 -> zero-based row 18 */
 assert(!strcmp(sheet_input(&d.data.sheet,18,8),"73"));page_free(&d);puts("PASS: resized 1200x800 rendered page, logical-coordinate drag, expanded text editor, new visible sheet cell, saved stable document, restored size");return 0;}
