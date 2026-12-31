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
 /* Workspace dropdown on start: Spreadsheet */
 CLICK(100,35),CLICK(100,84),
 KEY(0,'7'),KEY(28,13),KEY(77,0),KEY(72,0),KEY(0,'='),KEY(0,'A'),KEY(0,'1'),KEY(0,'*'),KEY(0,'3'),KEY(28,13),
 CLICK(250,60),SAVE,
 /* Sheet workspace dropdown: Word */
 CLICK(320,35),CLICK(320,62),
 KEY(0,'H'),KEY(0,'i'),KEY(75,0),
 /* Dirty mode switch must not discard the document on first click. */
 CLICK(270,35),CLICK(270,106),KEY(1,0),KEY(0,'!'),
 CLICK(170,60),SAVE,
 /* Word workspace dropdown: DTP */
 CLICK(270,35),CLICK(270,106),CLICK(290,60),KEY(0,'D'),KEY(1,0),CLICK(232,60),SAVE,
 /* DTP -> open worksheet. sorted: document.arp, studio.arp, worksheet.arp */
 CLICK(166,60),CLICK(160,210),SAVE,
 CLICK(220,160),KEY(0,'9'),KEY(28,13),CLICK(250,60),
 /* Sheet -> open word */
 CLICK(180,60),CLICK(160,168),SAVE,
 KEY(0,'W'),CLICK(170,60),
 /* Word -> open DTP */
 CLICK(100,60),CLICK(160,190),SAVE,
 {3,0,0,0}
};
static size_t cursor;static Ev ev;static unsigned word_draw,sheet_draw,dtp_draw,workspace_draw,word_text;
unsigned long _ksys0(unsigned long n){if(n==SF_WAIT_EVENT){if(cursor>=sizeof events/sizeof*events){fprintf(stderr,"Unexpected wait after event %lu\n",(unsigned long)cursor);assert(0);}ev=events[cursor++];return ev.event;}if(n==SF_GET_KEY)return ev.key;if(n==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long n,unsigned long a){if(n==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return (unsigned long)ev.x<<16|(unsigned)ev.y;if(n==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return 1<<8;return 0;}
unsigned long _ksys2(unsigned long n,unsigned long a,unsigned long b){(void)n;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long n,unsigned long a,unsigned long b,unsigned long c){(void)n;(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys4(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)n;(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys5(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)d;if(n==SF_DRAW_TEXT&&c&&e){const char *s=(const char*)c;if(e>=14&&!memcmp(s,"WORD PROCESSOR",14))word_draw++;if(e==11&&!memcmp(s,"SPREADSHEET",11))sheet_draw++;if(e>=11&&!memcmp(s,"PAGE DESIGN",11))dtp_draw++;if(e==9&&!memcmp(s,"Workspace",9))workspace_draw++;if(e==4&&!memcmp(s,"WH!i",4))word_text++;}return 0;}
int main(void){assert(!office_main());assert(cursor==sizeof events/sizeof*events);assert(workspace_draw&&word_draw&&sheet_draw&&dtp_draw&&word_text);
 PageDoc d;page_init(&d);assert(page_load(&d,"worksheet.arp"));assert(d.mode==AR_MODE_SHEET&&d.count==0);assert(sheet_value(&d.data.sheet,0,1).number==21);assert(sheet_value(&d.data.sheet,0,2).number==9);
 assert(page_load(&d,"document.arp"));assert(d.mode==AR_MODE_WORD&&!strcmp(page_text(&d,page_word(&d)),"WH!i"));
 assert(page_load(&d,"studio.arp"));assert(d.mode==AR_MODE_DTP&&d.count==1&&!strcmp(page_text(&d,d.frames),"D"));page_free(&d);puts("PASS: startup dropdown creates separate workspaces; actual sheet and word editing; save and reopen restore all three modes");return 0;}
