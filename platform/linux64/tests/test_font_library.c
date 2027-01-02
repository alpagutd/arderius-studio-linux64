#include "typography.h"
#include "page.h"
#include "changes.h"
#include "export.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static void path_to(char *p,size_t cap,const char *dir,const char *name){assert(snprintf(p,cap,"%s/%s",dir,name)<(int)cap);}
int main(int argc,char **argv){
 assert(argc==4);PageDoc d,t;page_init(&d);page_init(&t);assert(page_new(&d,AR_MODE_WORD));ArHistory h;ar_history_init(&h,4u*1024u*1024u);
 Frame *f=page_word(&d);assert(page_set_text(&d,f->id,"Example typeface"));
 assert(change_font(&d,&h,f->id,0,7,"Arderius Missing Test Family"));assert(change_font(&d,&h,f->id,8,16,"Another Named Font"));
 assert(!change_font(&d,&h,f->id,0,7,"bad\nname"));
 assert(!strcmp(ar_rich_font_name(&f->rich,ar_rich_at(&f->rich,0).font),"Arderius Missing Test Family"));
 assert(ar_history_undo(&h,&d));assert(!ar_rich_at(&f->rich,8).mask);assert(ar_history_redo(&h,&d));
 ArRich clip={0};uint32_t id;assert(ar_rich_font_intern(&clip,"Another Named Font",&id));ArFormat q=ar_rich_at(&f->rich,0);
 assert(ar_rich_font_remap(&clip,&f->rich,&q)&&q.font!=ar_rich_at(&f->rich,0).font);assert(ar_rich_apply(&clip,0,7,q,0));assert(!strcmp(ar_rich_font_name(&clip,q.font),"Arderius Missing Test Family"));ar_rich_free(&clip);
 char path[1024];path_to(path,sizeof path,argv[1],"named.arp");assert(page_save(&d,path));assert(page_load(&t,path));assert(ar_rich_equal(&page_word(&t)->rich,&f->rich));
 FILE *fp=fopen(path,"rb+");char magic[8];assert(fp&&fread(magic,1,8,fp)==8&&!memcmp(magic,"ARDPG07\n",8));assert(!fseek(fp,-4,SEEK_END));unsigned char bad[]={255,255,255,255};assert(fwrite(bad,1,4,fp)==4&&!fclose(fp));assert(!page_load(&t,path));assert(ar_rich_equal(&page_word(&t)->rich,&f->rich));
 if(ar_type_available()){
  ArFontList list={0};assert(ar_font_list(&list)&&list.count);printf("System font families: %zu\n",list.count);assert(ar_font_match("École Serif","éCOLE")&&ar_font_match("Noto Serif","SERIF")&&!ar_font_match("Sans","serif"));
  const char *name=list.names[0];for(size_t i=0;i<list.count;i++)if(!ar_font_match(list.names[i],"sans")&&!ar_font_match(list.names[i],"serif")&&!ar_font_match(list.names[i],"monospace")){name=list.names[i];break;}
  assert(change_font(&d,&h,f->id,8,16,name));ar_font_list_free(&list);
  ArTypeLayout a={0};assert(ar_type_build_rich(&a,frame_text(f),0,400,f->style,4,&f->rich,1.));unsigned long gen=a.font_generation;
  if(ar_font_library_available()){
   char *lib=ar_font_library_path();assert(lib);assert(ar_font_import(argv[2]));const char *base=strrchr(argv[2],'/');path_to(path,sizeof path,lib,base?base+1:argv[2]);struct stat st;assert(!stat(path,&st)&&st.st_size>0);assert(!ar_font_import(argv[2]));
   size_t added,skipped;assert(ar_font_import_folder(argv[3],&added,&skipped)&&added==1&&skipped==1);
   assert(ar_font_list(&list)&&list.count);ar_font_list_free(&list);assert(ar_type_build_rich(&a,frame_text(f),0,400,f->style,4,&f->rich,1.)&&a.font_generation!=gen);free(lib);
   puts("PASS: real Fontconfig import, duplicate protection, folder validation and live cache refresh");
  }else {assert(!ar_font_import(argv[2]));puts("PASS: optional font import backend safely unavailable");}
  ar_type_free(&a);path_to(path,sizeof path,argv[1],"named.pdf");assert(page_pdf(&d,path));
 }else {assert(!ar_font_library_available());assert(!ar_font_import(argv[2]));}
 ar_history_clear(&h);page_free(&t);page_free(&d);puts("PASS: arbitrary font name persistence, remapping, undo/redo, invalid document isolation and fallback");return 0;
}
