#include "typography.h"
#include "page.h"
#include "changes.h"
#include "export.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static void path_to(char *p,size_t cap,const char *dir,const char *name){snprintf(p,cap,"%s/%s",dir,name);}
static void expect_format(const Frame *f,size_t pos,unsigned mask,unsigned size){
 ArFormat q=ar_rich_at(&f->rich,pos);assert((q.mask&mask)==mask);if(size)assert(q.size==size);
}
int main(int argc,char **argv){
 assert(argc==2);PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_WORD));ArHistory h;ar_history_init(&h,4u*1024u*1024u);
 Frame *f=page_word(&d);uint32_t id=f->id;const char *text="Title\nCaf\xc3\xa9 print\nBody text remains small.";
 assert(page_set_text(&d,id,text));
 assert(change_format(&d,&h,id,0,5,(ArFormat){.mask=AR_R_FONT|AR_R_SIZE|AR_R_BOLD,.font=1,.size=32,.bold=1},0));
 assert(change_format(&d,&h,id,6,11,(ArFormat){.mask=AR_R_ITALIC|AR_R_UNDER|AR_R_COLOR,.italic=1,.under=1,.color=0x285f99},0));
 assert(change_format(&d,&h,id,6,17,(ArFormat){.mask=AR_R_ALIGN|AR_R_SPACE|AR_R_AFTER,.align=2,.space=6,.after=10},0));
 expect_format(f,0,AR_R_FONT|AR_R_SIZE,32);assert(!ar_rich_at(&f->rich,5).mask);
 expect_format(f,6,AR_R_ITALIC|AR_R_ALIGN,0);assert(ar_rich_at(&f->rich,6).align==2);
 assert(!change_format(&d,&h,id,10,11,(ArFormat){.mask=AR_R_BOLD,.bold=1},0)); /* byte inside é */
 assert(ar_rich_valid(&f->rich,frame_text(f)));
 ArRich initial={0};assert(ar_rich_clone(&initial,&f->rich));
 assert(change_text_range(&d,&h,id,1,2,"XYZZ",4));expect_format(f,1,AR_R_SIZE,32);expect_format(f,8,AR_R_ITALIC,0);
 assert(ar_history_undo(&h,&d));assert(!strcmp(frame_text(f),text)&&ar_rich_equal(&initial,&f->rich));
 assert(ar_history_redo(&h,&d));assert(ar_history_undo(&h,&d));
 assert(change_text_range(&d,&h,id,0,6,"",0));assert(ar_rich_at(&f->rich,0).italic);assert(ar_history_undo(&h,&d));assert(ar_rich_equal(&initial,&f->rich));
 assert(change_format(&d,&h,id,0,5,(ArFormat){0},AR_R_CHAR));assert(!ar_rich_at(&f->rich,0).mask);assert(ar_history_undo(&h,&d));assert(ar_rich_equal(&initial,&f->rich));
 char path[1024];path_to(path,sizeof path,argv[1],"rich.arp");assert(page_save(&d,path));PageDoc loaded;page_init(&loaded);assert(page_load(&loaded,path));assert(!strcmp(frame_text(page_word(&loaded)),text)&&ar_rich_equal(&page_word(&loaded)->rich,&initial));
 FILE *fp=fopen(path,"rb+");assert(fp);char magic[8];assert(fread(magic,1,8,fp)==8&&!memcmp(magic,"ARDPG06\n",8));
 /* Corrupt final serialized field; loader must leave current document intact. */
 assert(!fseek(fp,-4,SEEK_END));unsigned char bad[]={255,255,255,255};assert(fwrite(bad,1,4,fp)==4);assert(!fclose(fp));assert(!page_load(&loaded,path));assert(ar_rich_equal(&page_word(&loaded)->rich,&initial));page_free(&loaded);
 if(ar_type_available()){
  ArTypeLayout a={0};assert(ar_type_build_rich(&a,frame_text(f),0,400,f->style,4,&f->rich,1.0));
  assert(a.story.count==3);assert(ar_type_line_height(&a,0)>ar_type_line_height(&a,2));assert(ar_type_line_y(&a,0,1)==ar_type_line_height(&a,0));
  assert(ar_type_x(&a,1,6)>300);assert(ar_type_hit(&a,1,ar_type_x(&a,1,8))==8);
  assert(ar_type_hit(&a,2,ar_type_x(&a,2,18))==18);assert(ar_type_fit(&a,0,ar_type_line_height(&a,0))==1);
  assert(ar_type_pages(&a,ar_type_line_height(&a,0)+ar_type_line_height(&a,1))==2);ar_type_free(&a);
  path_to(path,sizeof path,argv[1],"rich.pdf");assert(page_pdf(&d,path));
 }else{path_to(path,sizeof path,argv[1],"no-rich.pdf");assert(!page_pdf(&d,path));}
 ar_rich_free(&initial);ar_history_clear(&h);assert(page_new(&d,AR_MODE_DTP));d.page_count=2;
 Frame *first=page_add(&d,0,F_TEXT,(ArRect){10,10,240,45});assert(first);id=first->id;
 Frame *second=page_add(&d,1,F_TEXT,(ArRect){10,10,530,190});assert(second);uint32_t next=second->id;
 const char *linked="Heading\nSecond page continuation.";
 assert(page_set_text(&d,id,linked));assert(page_link(&d,id,next));
 assert(change_format(&d,&h,next,0,7,(ArFormat){.mask=AR_R_SIZE|AR_R_BOLD,.size=24,.bold=1},0));
 assert(change_format(&d,&h,next,8,strlen(linked),(ArFormat){.mask=AR_R_ITALIC|AR_R_FONT,.italic=1,.font=2},0));
 if(ar_type_available()){ArTypeLayout a={0};size_t start,rows;int over;assert(page_type_frame(&d,page_find(&d,id),&a,&start,&rows,&over)&&start==0&&rows==1);size_t off=a.story.lines[0].next;assert(off==8);ar_type_free(&a);assert(page_type_frame(&d,page_find(&d,next),&a,&start,&rows,&over)&&start==off&&rows==1&&!over);ar_type_free(&a);path_to(path,sizeof path,argv[1],"rich-dtp.pdf");assert(page_pdf(&d,path));}
 ar_history_clear(&h);assert(page_delete(&d,id));assert(!strcmp(frame_text(page_find(&d,next)),linked));expect_format(page_find(&d,next),0,AR_R_SIZE,24);page_free(&d);
 puts("PASS: sparse character and paragraph runs, UTF-8 boundary protection, transactional ARDPG06 roundtrip, undo/redo, linked story ownership, native PDF and fallback protection");return 0;
}
