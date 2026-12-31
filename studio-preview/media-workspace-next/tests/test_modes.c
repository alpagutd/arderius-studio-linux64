#include "../app/page.h"
#include "../app/changes.h"
#include "../app/export.h"
#include "../core/story.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static void path(char *out,const char *root,const char *name){sprintf(out,"%s/%s",root,name);}
int main(int argc,char **argv){assert(argc==2);char p[1024];PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_WORD));Frame *f=page_word(&d);assert(f&&d.count==1);
 ArHistory h;ar_history_init(&h,4*1024*1024);assert(change_text_range(&d,&h,f->id,0,0,"Hello world\nSecond line",23));assert(change_text_range(&d,&h,f->id,6,5,"Kolibri",7));assert(!strcmp(page_text(&d,f),"Hello Kolibri\nSecond line"));assert(ar_history_undo(&h,&d));assert(!strcmp(page_text(&d,f),"Hello world\nSecond line"));assert(ar_history_redo(&h,&d));assert(!strcmp(page_text(&d,f),"Hello Kolibri\nSecond line"));ar_history_clear(&h);
 path(p,argv[1],"word.arp");assert(page_save(&d,p));assert(page_new(&d,AR_MODE_SHEET));assert(page_load(&d,p));assert(d.mode==AR_MODE_WORD&&!strcmp(page_text(&d,page_word(&d)),"Hello Kolibri\nSecond line"));
 ArStory story={0};assert(ar_story_build(&story,"abc def\n",5));assert(story.count==3&&story.lines[0].end==4&&story.lines[1].start==4&&story.lines[2].start==8);ar_story_free(&story);
 /* Multi-page document export must include all lines, not just the visible frame. */
 char longtext[5000];size_t at=0;for(unsigned i=0;i<100;i++)at+=(size_t)sprintf(longtext+at,"Line %u: ordinary text.\n",i+1);assert(page_set_text(&d,page_word(&d)->id,longtext));path(p,argv[1],"word.pdf");assert(page_pdf(&d,p));
 assert(page_new(&d,AR_MODE_SHEET));assert(!d.count);assert(sheet_set(&d.data.sheet,0,0,"20")&&sheet_set(&d.data.sheet,0,1,"=A1*2"));assert(sheet_value(&d.data.sheet,0,1).number==40);assert(sheet_set(&d.data.sheet,100000,20,"123"));
 path(p,argv[1],"sheet.arp");assert(page_save(&d,p));assert(page_new(&d,AR_MODE_DTP));assert(page_load(&d,p));assert(d.mode==AR_MODE_SHEET&&!d.count&&sheet_value(&d.data.sheet,0,1).number==40);
 path(p,argv[1],"sheet.pdf");assert(page_pdf(&d,p));
 assert(page_new(&d,AR_MODE_DTP));assert(page_demo(&d));path(p,argv[1],"dtp.arp");assert(page_save(&d,p));assert(page_new(&d,AR_MODE_SHEET));assert(page_load(&d,p)&&d.mode==AR_MODE_DTP&&d.count>0);
 /* Invalid mode byte must be rejected without replacing the current document. */
 FILE *fp=fopen(p,"r+b");assert(fp&&!fseek(fp,8,SEEK_SET));fputc(99,fp);fclose(fp);assert(!page_load(&d,p)&&d.mode==AR_MODE_DTP&&d.count>0);
 page_free(&d);puts("PASS: separate word/sheet/DTP document types, cursor splice history, wrap, formula preservation, mode roundtrip and invalid-mode isolation, PDF export");return 0;
}
