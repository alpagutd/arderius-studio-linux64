#define _GNU_SOURCE
#include "typography.h"
#include "page.h"
#include "export.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
static int selected;
static void range(void *ctx,int x,int w){(void)ctx;assert(x>=0&&w>0);selected+=w;}
static int native_loaded(void){void *p=dlopen("libpangocairo-1.0.so.0",RTLD_NOLOAD|RTLD_LAZY);if(p){dlclose(p);return 1;}return 0;}
int main(int argc,char **argv){
 assert(argc==2);char path[1024];PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_WORD));Frame *f=page_word(&d);assert(f);assert(page_set_text(&d,f->id,"Basic document."));
 assert(!native_loaded());
 if(!ar_type_available()){
  assert(getenv("ARDERIUS_DISABLE_TYPOGRAPHY")||getenv("ARD_TEST_MISSING_PANGO")||!getenv("CI"));
  snprintf(path,sizeof path,"%s/fallback.pdf",argv[1]);assert(page_pdf(&d,path));assert(page_new(&d,AR_MODE_SHEET));assert(sheet_set(&d.data.sheet,0,0,"=2+3")&&sheet_value(&d.data.sheet,0,0).number==5);page_free(&d);puts("PASS: portable Word PDF and spreadsheet formulas when typography unavailable");return 0;
 }
 assert(native_loaded());
 ArTypeLayout a={0};ArTextStyle s={0x24343D,1,0,AR_TEXT_LEFT};
 assert(ar_type_build(&a,"WWW iii",400,s,4));assert(a.story.count==1);
 int wide=ar_type_x(&a,0,3),narrow=ar_type_x(&a,0,7)-ar_type_x(&a,0,4);assert(wide>narrow);
 assert(ar_type_hit(&a,0,ar_type_x(&a,0,4))==4);assert(ar_type_x(&a,0,7)>wide);
 ar_type_selection(&a,0,0,3,range,NULL);assert(selected>=wide-1);
 s.align=AR_TEXT_RIGHT;assert(ar_type_build(&a,"WWW iii",400,s,4));assert(ar_type_x(&a,0,0)>300);assert(ar_type_hit(&a,0,ar_type_x(&a,0,4))==4);
 s.align=AR_TEXT_LEFT;const char *txt="Caf\xc3\xa9 \xc4\xb0stanbul\nWide WWW and narrow iii, wrapping words.\n";
 assert(ar_type_build(&a,txt,100,s,4));assert(a.story.count>2);
 for(size_t i=0;i<a.story.count;i++){ArStoryLine l=a.story.lines[i];assert(l.start<=l.end&&l.end<=l.next);assert(i+1==a.story.count||l.next==a.story.lines[i+1].start);assert(l.start==strlen(txt)||((unsigned char)txt[l.start]&0xc0)!=0x80);}
 assert(a.story.lines[a.story.count-1].start==strlen(txt));assert(ar_type_next(txt,3)==5&&ar_type_prev(txt,5)==3);
 uint32_t buf[400*40];for(size_t i=0;i<400*40;i++)buf[i]=0xffffff;
 ar_type_paint_buffer(buf,400,40,&a,0,0,0);int ink=0;for(size_t i=0;i<400*40;i++)if((buf[i]&0xffffff)!=0xffffff)ink++;assert(ink>0);ar_type_free(&a);
 assert(page_set_text(&d,f->id,"Caf\xc3\xa9 \xc4\xb0stanbul\nWord processor font embedding."));
 snprintf(path,sizeof path,"%s/word.pdf",argv[1]);assert(page_pdf(&d,path));assert(!page_pdf(&d,path));
 assert(page_new(&d,AR_MODE_DTP));d.page_count=2;
 Frame *first=page_add(&d,0,F_TEXT,(ArRect){10,10,115,34});assert(first);uint32_t id=first->id;
 Frame *second=page_add(&d,1,F_TEXT,(ArRect){10,10,520,150});assert(second);uint32_t next=second->id;
 assert(page_set_text(&d,id,"Caf\xc3\xa9 \xc4\xb0stanbul and linked text continues on the second page."));assert(page_link(&d,id,next));
 size_t start,rows,off;int over;
 assert(page_type_frame(&d,page_find(&d,id),&a,&start,&rows,&over));assert(start==0&&rows>0&&rows<a.story.count&&!over);off=a.story.lines[rows-1].next;ar_type_free(&a);
 assert(page_type_frame(&d,page_find(&d,next),&a,&start,&rows,&over));assert(start==off&&!over&&rows);ar_type_free(&a);
 Frame *picture=page_add(&d,1,F_IMAGE,(ArRect){350,180,100,100});assert(picture);
 picture->image.w=picture->image.h=2;picture->image.bgr=malloc(12);assert(picture->image.bgr);memset(picture->image.bgr,0x99,12);picture->transform.angle=45;picture->transform.flip=1;
 Frame *vector=page_add(&d,1,F_ELLIPSE,(ArRect){100,150,100,30});assert(vector);
 snprintf(path,sizeof path,"%s/dtp.pdf",argv[1]);assert(page_pdf(&d,path));
 assert(page_new(&d,AR_MODE_SHEET));assert(sheet_set(&d.data.sheet,0,0,"Caf\xc3\xa9"));assert(sheet_set(&d.data.sheet,1,0,"=2+3"));assert(sheet_value(&d.data.sheet,1,0).number==5);
 assert(page_sheet_style_append(&d,(ArSheetStyle){.r0=0,.c0=0,.r1=2,.c1=1,.font="DejaVu Serif"}));assert(page_sheet_style_append(&d,(ArSheetStyle){.r0=0,.c0=0,.r1=2,.c1=1,.point=14}));assert(page_sheet_font(&d,0,0).point==14&&!strcmp(page_sheet_font(&d,1,1).font,"DejaVu Serif"));
 snprintf(path,sizeof path,"%s/sheet.pdf",argv[1]);assert(page_pdf(&d,path));page_free(&d);
 puts("PASS: real Pango glyph metrics, alignment, hit testing, UTF-8 ranges, raster paint, linked frames, vector PDF and no-overwrite");return 0;
}
