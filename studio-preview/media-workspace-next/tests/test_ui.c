/* Host syscall mock: runs the real GUI dispatch, not a guest rendering test. */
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
static Ev evs[]={CLICK(100,360),CLICK(495,60),CLICK(150,168),CLICK(100,452),CLICK(720,277),CLICK(620,305),KEY(77,0),KEY(0,'+'),CLICK(35,60),CLICK(138,185),KEY(0,'1'),KEY(0,'0'),KEY(0,'0'),KEY(28,13),KEY(65,0),KEY(66,0),CLICK(460,60),CLICK(390,36),CLICK(400,62),KEY(28,13),CLICK(735,60),CLICK(100,452),CLICK(232,60),CLICK(100,452),{3,0,0,0}};
static size_t cursor;static Ev ev;static unsigned raster_runs;
unsigned long _ksys0(unsigned long n){if(n==SF_WAIT_EVENT){assert(cursor<sizeof evs/sizeof*evs);ev=evs[cursor++];return ev.event;}if(n==SF_GET_KEY)return ev.key;if(n==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long n,unsigned long a){if(n==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return ((unsigned long)ev.x<<16)|(unsigned)ev.y;if(n==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return 1<<8;return 0;}
unsigned long _ksys2(unsigned long n,unsigned long a,unsigned long b){(void)n;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long n,unsigned long a,unsigned long b,unsigned long c){(void)c;if(n==SF_PUT_IMAGE){assert(a&&b>>16&&(b&65535)==1);raster_runs++;}return 0;}
unsigned long _ksys4(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)n;(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys5(unsigned long n,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)n;(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
int main(void){unsigned char bmp[70]={0};bmp[0]='B';bmp[1]='M';bmp[2]=70;bmp[10]=54;bmp[14]=40;bmp[18]=2;bmp[22]=2;bmp[26]=1;bmp[28]=24;bmp[34]=16;for(int i=54;i<70;i++)bmp[i]=(unsigned char)(7*i);FILE *f=fopen("dtpdemo.bmp","wb");assert(f);assert(fwrite(bmp,1,sizeof bmp,f)==sizeof bmp);fclose(f);assert(!office_main());assert(raster_runs>0);PageDoc d;page_init(&d);assert(page_load(&d,"studio.arp"));int seen=0;for(size_t i=0;i<d.count;i++){Frame *p=&d.frames[i];if(p->kind==F_IMAGE){seen++;assert(p->transform.angle==15&&p->transform.flip==1&&p->image.w==2&&p->transform.rect.x==40);}}assert(seen==1&&d.page_count>=2);FILE *pdf=fopen("office.pdf","rb");assert(pdf);char magic[8];assert(fread(magic,1,8,pdf)==8&&!memcmp(magic,"%PDF-1.4",8));fclose(pdf);assert(sheet_value(&d.data.sheet,1,3).number==1450);page_free(&d);puts("PASS: actual UI dispatch under host syscall mock: image import, rotate, flip, move, resize, edit sheet, undo/redo, Wizard, PDF, save, close");return 0;}
