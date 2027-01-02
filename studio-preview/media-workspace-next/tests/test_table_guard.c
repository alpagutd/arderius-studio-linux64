/* Run the actual DTP and workspace event handlers through syscall mocks. */
#include "../app/page.h"
#include <kolibrios/syscall.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
int office_main(void);
typedef struct {int event,x,y;unsigned long key,mouse;} Ev;
#define CLICK(x,y) {6,x,y,0,256}
#define DOWN(x,y) {6,x,y,0,257}
#define DRAG(x,y) {6,x,y,0,1}
#define UP(x,y) {6,x,y,0,65536}
#define KEY(scan,ch) {2,0,0,((unsigned long)(scan)<<16)|((unsigned long)(ch)<<8),0}
#define SAVE_PICKER CLICK(100,452)
#define SAVE_CONFIRM CLICK(250,326)
#define DISCARD_CONFIRM CLICK(400,326)
#define CANCEL_CONFIRM CLICK(550,326)
#define DTP_TO_SHEET CLICK(465,35),CLICK(450,84)
#define DTP_TO_WORD CLICK(465,35),CLICK(450,62)
static Ev events[]={
 CLICK(500,200),CLICK(365,60), /* New blank DTP and table. A1 automatically focused. */
 KEY(0,'1'),KEY(0,'2'),KEY(15,9), /* A1=12, Tab B1 */
 KEY(0,'='),KEY(0,'A'),KEY(0,'1'),KEY(0,'*'),KEY(0,'2'),KEY(28,13),
 CLICK(65,175),KEY(0,'5'),KEY(28,13),KEY(65,0),KEY(66,0), /* A2=5 plus undo/redo */
 CLICK(125,155),KEY(60,0),KEY(14,8),KEY(0,'3'),KEY(28,13), /* B1 raw formula =A1*3 */
 CLICK(125,155),KEY(60,0),KEY(0,'9'),KEY(1,0), /* Cancel formula change. */
 CLICK(35,60),CLICK(68,160),KEY(0,'1'),KEY(0,'5'),KEY(28,13),CLICK(465,60), /* Shared sheet data update */
 /* Move frame by border without changing its values. */
 DOWN(40,150),DRAG(60,160),UP(60,160),
 DTP_TO_WORD,CANCEL_CONFIRM, /* Keep editing DTP. */
 CLICK(145,185),KEY(0,'Z'), /* B2 typed but not yet committed */
 DTP_TO_SHEET,SAVE_CONFIRM,KEY(1,0), /* Cancel Save As, stay in DTP. */
 DTP_TO_SHEET,SAVE_CONFIRM,SAVE_PICKER, /* Save DTP then switch. */
 KEY(0,'9'),KEY(28,13),CLICK(320,35),CLICK(320,62),DISCARD_CONFIRM, /* New sheet discarded. */
 KEY(0,'H'),CLICK(270,35),CLICK(270,106),SAVE_CONFIRM,SAVE_PICKER, /* Word saved; new DTP. */
 CLICK(166,60),CLICK(150,190),SAVE_PICKER, /* Reopen saved DTP. */
 CLICK(82,165),KEY(0,'2'),KEY(0,'0'),KEY(28,13), /* A1=20 at moved frame. */
 DTP_TO_WORD,{1,1234,0,0,0},SAVE_CONFIRM, /* Simulated failed save: .new already exists. */
 CANCEL_CONFIRM,{1,1235,0,0,0}, /* Remain in DTP; remove test blocker. */
 DTP_TO_WORD,SAVE_CONFIRM, /* Existing-path save then switch. */
 KEY(0,'Q'),{3,0,0,0,0},DISCARD_CONFIRM /* Confirm dirty exit and discard. */
};
static size_t cursor;static Ev ev;static unsigned confirm_drawn,formula_displayed,table_edit,word_seen,sheet_seen,formula_after_shared_update,save_failed,cell_border;
unsigned long _ksys0(unsigned long n){
 if(n==SF_WAIT_EVENT){if(cursor>=sizeof events/sizeof*events){fprintf(stderr,"Unexpected wait after %lu events\n",(unsigned long)cursor);assert(0);}ev=events[cursor++];
 if(ev.event==1&&ev.x==1234){FILE *f=fopen("studio.arp.new","wb");assert(f);fputs("recovery data",f);fclose(f);}
 if(ev.event==1&&ev.x==1235)assert(!remove("studio.arp.new"));
 return ev.event;}
 if(n==SF_GET_KEY)return ev.key;if(n==SF_GET_BUTTON)return 1<<8;return 0;
}
unsigned long _ksys1(unsigned long n,unsigned long a){if(n==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return (unsigned long)ev.x<<16|(unsigned)ev.y;if(n==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return ev.mouse;return 0;}
unsigned long _ksys2(unsigned long n,unsigned long a,unsigned long b){(void)n;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long n,unsigned long a,unsigned long b,unsigned long c){(void)n;(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys4(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)d;if(n==SF_DRAW_RECT&&c==0x227C78&&(a&65535)==60&&(b&65535)==1)cell_border++;return 0;}
unsigned long _ksys5(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){
 (void)a;(void)b;(void)d;if(n==SF_DRAW_TEXT&&c&&e){const char *s=(const char*)c;
 if(e==15&&!memcmp(s,"Unsaved changes",15))confirm_drawn++;
 if(e==5&&!memcmp(s,"=A1*3",5))formula_displayed++;
 if(e>=10&&!memcmp(s,"TABLE EDIT",10))table_edit++;
 if(e==11&&!memcmp(s,"SPREADSHEET",11))sheet_seen++;
 if(e>=14&&!memcmp(s,"WORD PROCESSOR",14))word_seen++;
 if(e==2&&!memcmp(s,"45",2))formula_after_shared_update++;
 if(e>=12&&!memcmp(s,"Save failed.",12))save_failed++;
 }return 0;
}
int main(void){
 Frame f={0};f.kind=F_TABLE;f.row=9;f.col=7;f.transform.rect=(ArRect){30,50,305,172};ArRect cell;uint32_t row,col;
 assert(page_table_hit(&f,30+61+5,50+21+5,&row,&col)&&row==10&&col==8);
 assert(page_table_rect(&f,row,col,&cell)&&cell.x==91&&cell.y==71&&cell.w==61&&cell.h==21);
 assert(!page_table_hit(&f,335,100,&row,&col));f.row=SHEET_ROWS-1;f.col=SHEET_COLS-1;assert(!page_table_hit(&f,95,56,&row,&col));
 assert(!office_main());assert(cursor==sizeof events/sizeof*events);
 fprintf(stderr,"draws: confirmation=%u formula=%u table=%u sheet=%u word=%u value=%u savefail=%u cell=%u\n",confirm_drawn,formula_displayed,table_edit,sheet_seen,word_seen,formula_after_shared_update,save_failed,cell_border);
 assert(confirm_drawn>=7&&formula_displayed&&table_edit&&sheet_seen&&word_seen&&formula_after_shared_update&&save_failed&&cell_border);
 PageDoc doc;page_init(&doc);assert(page_load(&doc,"studio.arp")&&doc.mode==AR_MODE_DTP&&doc.count==1);Frame *t=doc.frames;assert(t->kind==F_TABLE&&t->transform.rect.x==50&&t->transform.rect.y==60);assert(sheet_value(&doc.data.sheet,0,0).number==20&&sheet_value(&doc.data.sheet,0,1).number==60);assert(!strcmp(sheet_input(&doc.data.sheet,0,1),"=A1*3"));assert(sheet_value(&doc.data.sheet,1,0).number==5&&!strcmp(sheet_input(&doc.data.sheet,1,1),"Z"));
 assert(page_load(&doc,"document.arp")&&doc.mode==AR_MODE_WORD&&!strcmp(page_text(&doc,page_word(&doc)),"H"));FILE *fp=fopen("worksheet.arp","rb");assert(!fp);page_free(&doc);
 puts("PASS: DTP editable cells, raw formulas, live worksheet values, undo/redo, frame move, Save/Discard/Cancel, cancelled Save As and failed-save isolation, automatic switch only after successful save");return 0;
}
