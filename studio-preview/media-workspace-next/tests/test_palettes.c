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
#define KEY(scan,ch) {2,0,0,((unsigned long)(scan)<<16)|((unsigned long)(ch)<<8)}
#define SAVE CLICK(100,452)
static Ev events[]={
 /* Word: direct typing, clipboard, formatting, page layout. */
 CLICK(100,35),CLICK(100,62),
 KEY(0,'H'),KEY(0,'i'),CLICK(250,94),CLICK(90,94),KEY(79,0),CLICK(166,94),
 CLICK(590,60),CLICK(340,94),CLICK(700,174),CLICK(700,232),
 CLICK(700,150),CLICK(410,174),CLICK(450,398),
 CLICK(170,60),SAVE,CLICK(734,60),SAVE,
 CLICK(520,35),CLICK(520,106),CLICK(520,35),CLICK(520,106),
 /* Worksheet: live formula and saved grid layout. */
 CLICK(270,35),CLICK(270,84),
 KEY(0,'2'),KEY(28,13),KEY(0,'3'),KEY(28,13),CLICK(425,60),
 CLICK(700,182),CLICK(700,232),CLICK(650,263),
 CLICK(315,60),CLICK(370,60),
 CLICK(250,60),SAVE,
 CLICK(480,35),CLICK(480,106),CLICK(480,35),CLICK(480,106),
 /* Page design: create two objects, reorder layer stack, save. */
 CLICK(320,35),CLICK(320,106),CLICK(290,60),KEY(0,'T'),KEY(1,0),
 CLICK(560,60),CLICK(620,110),CLICK(630,184),CLICK(700,391),
 /* Object menu > Named Layers; enter real commands in the dialog. */
 CLICK(265,35),CLICK(270,126),
 KEY(0,'a'),KEY(0,'d'),KEY(0,'d'),KEY(0,' '),KEY(0,'A'),KEY(0,'r'),KEY(0,'t'),KEY(28,13),
 KEY(0,'a'),KEY(0,'s'),KEY(0,'s'),KEY(0,'i'),KEY(0,'g'),KEY(0,'n'),KEY(0,' '),KEY(0,'1'),KEY(0,' '),KEY(0,'2'),KEY(28,13),
 KEY(0,'f'),KEY(0,'l'),KEY(0,'a'),KEY(0,'g'),KEY(0,'s'),KEY(0,' '),KEY(0,'1'),KEY(0,' '),KEY(0,'1'),KEY(0,' '),KEY(0,'0'),KEY(0,' '),KEY(0,'0'),KEY(28,13),KEY(1,0),
 /* Window > Toggle Toolbox, create a rectangle from the new tool palette. */
 CLICK(545,35),CLICK(545,84),CLICK(30,246),CLICK(300,200),
 /* Enter and leave Focus Mode; then reset normal workspace. */
 CLICK(545,35),CLICK(545,106),CLICK(545,35),CLICK(545,106),
 CLICK(545,35),CLICK(545,128),
 CLICK(232,60),SAVE,
 {3,0,0,0}
};
static size_t cursor;static Ev ev;static unsigned word_draw,sheet_draw,dtp_draw,focus_draw,restore_draw,reset_draw;
unsigned long _ksys0(unsigned long n){if(n==SF_WAIT_EVENT){if(cursor>=sizeof events/sizeof*events){fprintf(stderr,"Unexpected wait after event %lu\n",(unsigned long)cursor);assert(0);}ev=events[cursor++];return ev.event;}if(n==SF_GET_KEY)return ev.key;if(n==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long n,unsigned long a){if(n==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return (unsigned long)ev.x<<16|(unsigned)ev.y;if(n==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return 1<<8;return 0;}
unsigned long _ksys2(unsigned long n,unsigned long a,unsigned long b){(void)n;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long n,unsigned long a,unsigned long b,unsigned long c){(void)n;(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys4(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)n;(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys5(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)d;if(n==SF_DRAW_TEXT&&c&&e){const char *s=(const char*)c;if(e==11&&!memcmp(s,"PAGE LAYOUT",11))word_draw++;if(e==12&&!memcmp(s,"TABLE LAYOUT",12))sheet_draw++;if(e==6&&!memcmp(s,"Layers",6))dtp_draw++;if(e>=11&&!memcmp(s,"Focus mode:",11))focus_draw++;if(e>=19&&!memcmp(s,"Workspace restored.",19))restore_draw++;if(e>=27&&!memcmp(s,"Default workspace restored.",27))reset_draw++;}return 0;}
int main(void){
 assert(!office_main());assert(cursor==sizeof events/sizeof*events);assert(word_draw&&sheet_draw&&dtp_draw);assert(focus_draw>=3&&restore_draw>=3&&reset_draw);
 PageDoc d;page_init(&d);
 assert(page_load(&d,"document.arp"));assert(d.mode==AR_MODE_WORD);
 Frame *f=page_word(&d);assert(f);assert(!strcmp(page_text(&d,f),"HiHi"));
 assert(f->style.bold&&f->style.align==AR_TEXT_RIGHT);
 assert(d.layout.word_landscape==1&&d.layout.word_margin==45&&d.layout.paper==AR_PAPER_A5);
 assert(page_load(&d,"worksheet.arp"));assert(d.mode==AR_MODE_SHEET);
 assert(!strcmp(sheet_input(&d.data.sheet,2,0),"=SUM(A1:A2)"));
 assert(sheet_value(&d.data.sheet,2,0).number==5);
 assert(d.layout.sheet_width==88&&d.layout.sheet_height==32&&d.layout.sheet_grid==0);
 assert(page_load(&d,"studio.arp"));assert(d.mode==AR_MODE_DTP&&d.count==3);
 assert(d.frames[0].kind==F_RECT&&d.frames[1].kind==F_TEXT);assert(page_find(&d,3)&&page_find(&d,3)->kind==F_RECT);
 assert(page_layers_count(&d)==2&&!strcmp(page_layer_info(&d,1)->name,"Art")&&page_find(&d,2)->layer==1);assert(page_frame_visible(&d,page_find(&d,2),0)&&!page_frame_visible(&d,page_find(&d,2),1));
 page_free(&d);puts("PASS: distinct Word/Sheet/DTP palettes, clipboard, page layout/PDF, live Sum formula, table layout undo/redo, persistent layer order, real Toolbox placement, focus and reset commands");return 0;
}
