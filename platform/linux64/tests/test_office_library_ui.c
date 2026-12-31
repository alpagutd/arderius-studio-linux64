/* Exercise actual Office command handlers and document model with no X server.
   System codecs and spelling are real; only drawing syscalls are stubbed. */
#define main office_entry
#include "../../../studio-preview/media-workspace-next/app/main.c"
#undef main
#include <assert.h>
#include <dlfcn.h>
unsigned long _ksys0(unsigned long a){(void)a;return 0;}
unsigned long _ksys1(unsigned long a,unsigned long b){(void)a;(void)b;return 0;}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
int main(int argc,char **argv) {
 assert(argc==2);
 ar_history_init(&history,4u*1024u*1024u);
 page_init(&model);
 assert(page_new(&model,AR_MODE_WORD));has_doc=1;mode_refresh();
 Frame *f=page_word(&model);assert(f);
 assert(page_set_text(&model,f->id,"the speling and hello"));
 ArSpellMatch m;
 if(ar_spell_next("hello",0,"en_US",&m)==0){
    assert(ar_spell_next("the speling and hello",0,"en_US",&m)==1);
    char expected[180];snprintf(expected,sizeof expected,"the %s and hello",m.suggestion);
    run_menu(M_WORD_SPELL);
    assert(word_lo()==4&&word_hi()==11&&word_selecting&&!dirty);
    run_menu(M_WORD_SPELL_REPLACE);
    assert(dirty&&!strcmp(page_text(&model,f),expected));
    run_menu(M_UNDO);
    assert(!strcmp(page_text(&model,f),"the speling and hello"));
    run_menu(M_REDO);
    assert(!strcmp(page_text(&model,f),expected));
    puts("PASS: Office Tools spelling selection, replacement, undo and redo");
 }
 word_reset();barrier();page_free(&model);page_init(&model);
 assert(page_new(&model,AR_MODE_DTP));mode_refresh();
 assert(ar_file_has_suffix("a.PNG",picker_suffix(1))&&ar_file_has_suffix("a.jpeg",picker_suffix(1)));
 assert(!ar_file_has_suffix("a.doc",picker_suffix(1)));
 void *gdk=dlopen("libgdk_pixbuf-2.0.so.0",RTLD_NOW|RTLD_LOCAL);
 if(gdk){
    dlclose(gdk);
    char path[1024];uint32_t id;
    snprintf(path,sizeof path,"%s/alpha.png",argv[1]);
    assert(page_import_image(&model,0,path,&id)&&model.count==1);
    f=page_find(&model,id);assert(f&&f->image.w==2&&f->image.bgr[2]==255);
    snprintf(path,sizeof path,"%s/decoded.arp",argv[1]);
    assert(page_save(&model,path));
    assert(page_load(&model,path));f=page_find(&model,id);
    assert(f&&f->image.w==2&&f->image.bgr[2]==255);
    snprintf(path,sizeof path,"%s/bad.png",argv[1]);
    assert(!page_import_image(&model,0,path,NULL)&&model.count==1);
    puts("PASS: Office DTP image picker filter, embedded PNG and document roundtrip");
 }
 page_free(&model);barrier();word_reset();return 0;
}
