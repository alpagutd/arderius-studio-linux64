/* Blank-page regression: actual GUI flags, menus, mouse drag and path picker. */
#include "../app/page.h"
#include "../core/dropmenu.h"
#include "../core/filebrowse.h"
#include <kolibrios/syscall.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
int office_main(void);
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
typedef struct {int event,x,y;unsigned long key,mouse;} Ev;
#define CLICK(x,y) {6,x,y,0,256}
#define DOWN(x,y) {6,x,y,0,257}
#define DRAG(x,y) {6,x,y,0,1}
#define UP(x,y) {6,x,y,0,65536}
#define HOVER(x,y) {6,x,y,0,0}
#define KEY(scan,ch) {2,0,0,((unsigned long)(scan)<<16)|((unsigned long)(ch)<<8),0}
/* File > New, Insert > Text Frame, direct typing on blank page, draw another frame.
   Open the picture chooser, enter actual folder and select the file, then Save / Open. */
static Ev events[]={CLICK(500,200),CLICK(25,35),HOVER(25,62),CLICK(25,62),CLICK(200,35),CLICK(200,62),
 KEY(0,'H'),KEY(0,'e'),KEY(0,'l'),KEY(0,'l'),KEY(0,'o'),KEY(1,0),
 CLICK(200,35),CLICK(200,84),DOWN(250,250),DRAG(445,340),UP(445,340),KEY(0,'B'),KEY(1,0),
 CLICK(495,60),CLICK(160,168),CLICK(160,168),CLICK(100,452),
 CLICK(232,60),CLICK(100,452),CLICK(166,60),CLICK(160,168),CLICK(100,452),{3,0,0,0,0}};
static size_t cursor;static Ev ev;static unsigned placeholder,handles,menu_items,bmp_runs;
unsigned long _ksys0(unsigned long n){if(n==SF_WAIT_EVENT){assert(cursor<COUNT(events));ev=events[cursor++];return ev.event;}if(n==SF_GET_KEY)return ev.key;if(n==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long n,unsigned long a){if(n==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return (unsigned long)ev.x<<16|(unsigned)ev.y;if(n==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return ev.mouse;return 0;}
unsigned long _ksys2(unsigned long n,unsigned long a,unsigned long b){(void)n;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long n,unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;if(n==SF_PUT_IMAGE)bmp_runs++;return 0;}
unsigned long _ksys4(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)d;if(n==SF_DRAW_RECT&&(a&65535)==6&&(b&65535)==6&&c==0x227C78)handles++;return 0;}
unsigned long _ksys5(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)d;if(n==SF_DRAW_TEXT&&c){const char *p=(const char *)c;if(e==14&&!memcmp(p,"Type text / F2",14))placeholder++;if(e==18&&!memcmp(p,"Draw Text Frame...",18))menu_items++;}return 0;}
int main(void){
 assert(!mkdir("pics",0700));unsigned char bmp[70]={0};bmp[0]='B';bmp[1]='M';bmp[2]=70;bmp[10]=54;bmp[14]=40;bmp[18]=2;bmp[22]=2;bmp[26]=1;bmp[28]=24;bmp[34]=16;FILE *f=fopen("pics/sample.bmp","wb");assert(f);assert(fwrite(bmp,1,sizeof bmp,f)==sizeof bmp);fclose(f);
 assert(!office_main());assert(cursor==COUNT(events)&&placeholder&&handles&&menu_items&&bmp_runs);
 PageDoc d;page_init(&d);/* Picker remembers pics folder, saving there. */assert(page_load(&d,"pics/studio.arp"));assert(d.count==3&&d.page_count==1);assert(!strcmp(page_text(&d,&d.frames[0]),"Hello"));assert(!strcmp(page_text(&d,&d.frames[1]),"B"));ArRect r=d.frames[1].transform.rect;assert(r.x==240&&r.y==156&&r.w==195&&r.h==90);assert(d.frames[2].kind==F_IMAGE&&d.frames[2].image.w==2);page_free(&d);puts("PASS: blank document, visible text placeholder and handles, direct typing, menu draw frame, folder navigation, BMP import, save and reopen");return 0;}
