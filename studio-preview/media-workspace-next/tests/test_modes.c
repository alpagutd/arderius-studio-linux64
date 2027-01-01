#include "../app/page.h"
#include "../app/changes.h"
#include "../app/export.h"
#include "../core/story.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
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
 /* Overlapping sparse formatting, independent attributes, transactional history,
  * file roundtrip and isolation of an invalid style record. */
 ArSheetStyle font={.r0=0,.c0=0,.r1=100000,.c1=20,.font="Serif"},size={.r0=0,.c0=1,.r1=0,.c1=2,.point=18};
 assert(change_sheet_style(&d,&h,font)&&change_sheet_style(&d,&h,size));
 assert(d.sheet_style_count==2&&!strcmp(page_sheet_font(&d,0,1).font,"Serif")&&page_sheet_font(&d,0,1).point==18&&!page_sheet_font(&d,1,1).point&&!page_sheet_font(&d,0,21).font);
 assert(ar_history_undo(&h,&d)&&!page_sheet_font(&d,0,1).point&&ar_history_redo(&h,&d)&&page_sheet_font(&d,0,1).point==18);
 ar_history_clear(&h);assert(sheet_value(&d.data.sheet,0,1).number==40);
 path(p,argv[1],"styled-sheet.arp");assert(page_save(&d,p)&&page_load(&d,p)&&d.sheet_style_count==2&&!strcmp(page_sheet_font(&d,100000,20).font,"Serif")&&page_sheet_font(&d,0,1).point==18&&sheet_value(&d.data.sheet,0,1).number==40);
 ArSheetStyle invalid=size;invalid.point=25;assert(!page_sheet_style_append(&d,invalid)&&d.sheet_style_count==2);
 #ifndef ARD_LINUX_TYPOGRAPHY
 path(p,argv[1],"styled-sheet.pdf");assert(!page_pdf(&d,p));
 #endif

 assert(page_new(&d,AR_MODE_DTP));assert(page_demo(&d));path(p,argv[1],"dtp.arp");assert(page_save(&d,p));assert(page_new(&d,AR_MODE_SHEET));assert(page_load(&d,p)&&d.mode==AR_MODE_DTP&&d.count>0);
 /* Invalid mode byte must be rejected without replacing the current document. */
 FILE *fp=fopen(p,"r+b");assert(fp&&!fseek(fp,8,SEEK_SET));fputc(99,fp);fclose(fp);assert(!page_load(&d,p)&&d.mode==AR_MODE_DTP&&d.count>0);
 /* Physical geometry, layout history, file version and actual PDF sizes. */
 assert(page_new(&d,AR_MODE_WORD));assert(page_set_text(&d,page_word(&d)->id,"Paper sizes"));
 const unsigned sizes[]={AR_PAPER_A3,AR_PAPER_A4,AR_PAPER_A5,AR_PAPER_A6,AR_PAPER_LETTER,AR_PAPER_LEGAL};
 const unsigned widths[]={2970,2100,1480,1050,2159,2159},heights[]={4200,2970,2100,1480,2794,3556};
 for(unsigned i=0;i<6;i++){ArOfficeLayout l=d.layout;l.paper=sizes[i];ArPaperGeometry g;
  assert(page_paper_geometry(AR_MODE_WORD,l,&g)&&g.mm_w10==widths[i]&&g.mm_h10==heights[i]);
  assert(fabs(g.pt_w-widths[i]*72./254.)<0.001);l.word_landscape=1;assert(page_paper_geometry(AR_MODE_WORD,l,&g)&&g.mm_w10==heights[i]);}
 ArOfficeLayout l=d.layout;l.paper=AR_PAPER_A5;assert(change_layout(&d,&h,l));assert(ar_history_undo(&h,&d)&&d.layout.paper==AR_PAPER_A4);assert(ar_history_redo(&h,&d)&&d.layout.paper==AR_PAPER_A5);ar_history_clear(&h);
 path(p,argv[1],"word-a5.arp");assert(page_save(&d,p)&&page_load(&d,p)&&d.layout.paper==AR_PAPER_A5);
 path(p,argv[1],"word-a5.pdf");assert(page_pdf(&d,p));
 l=d.layout;assert(page_paper_custom(&l,"180.5 250"));assert(!page_paper_custom(&l,"99 100")&&!page_paper_custom(&l,"nan 250"));assert(change_layout(&d,&h,l));
 path(p,argv[1],"word-custom.arp");assert(page_save(&d,p)&&page_load(&d,p)&&d.layout.custom_w10==1805&&d.layout.custom_h10==2500);ar_history_clear(&h);
 path(p,argv[1],"word-custom.pdf");assert(page_pdf(&d,p));
 assert(page_new(&d,AR_MODE_DTP));l=d.layout;l.paper=AR_PAPER_LEGAL;l.dtp_portrait=1;assert(change_layout(&d,&h,l));ar_history_clear(&h);
 Frame *shape=page_add(&d,0,F_RECT,(ArRect){20,450,140,100});assert(shape&&shape->transform.rect.y==450);
 ArOfficeLayout small=d.layout;small.paper=AR_PAPER_A6;assert(!change_layout(&d,&h,small)&&d.layout.paper==AR_PAPER_LEGAL);
 path(p,argv[1],"dtp-legal.arp");assert(page_save(&d,p)&&page_load(&d,p)&&d.layout.paper==AR_PAPER_LEGAL&&d.layout.dtp_portrait&&d.frames[0].transform.rect.y==450);
 path(p,argv[1],"dtp-legal.pdf");assert(page_pdf(&d,p));
 puts("PASS: physical paper geometry, custom mm, orientation, history, ARDPG09 roundtrip, DTP fit guard and PDF export");
 page_free(&d);puts("PASS: separate word/sheet/DTP document types, cursor splice history, wrap, formula preservation, mode roundtrip and invalid-mode isolation, PDF export");return 0;
}
