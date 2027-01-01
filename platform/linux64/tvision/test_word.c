#define _XOPEN_SOURCE 700
#include "word.h"
#include "../typography.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static void pdf_check(const char *path){FILE *f=fopen(path,"rb");assert(f);char b[6]={0};assert(fread(b,1,5,f)==5&&!strcmp(b,"%PDF-"));fclose(f);}
int main(int argc,char **argv){
    if(argc==3&&!strcmp(argv[1],"--fixture")){
        PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_WORD));Frame *f=page_word(&d);
        assert(page_set_text(&d,f->id,"Word document\n"));assert(page_save(&d,argv[2]));page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--check")){
        PageDoc d;page_init(&d);assert(page_load(&d,argv[2]));Frame *f=page_word(&d);assert(f&&strstr(f->text,"Hello"));
        ArFormat p=ar_rich_at(&f->rich,0);assert((p.mask&AR_R_BOLD)&&p.bold);page_free(&d);return 0;
    }
    char tmp[]="/tmp/ard-word-test.XXXXXX";assert(mkdtemp(tmp));assert(!chdir(tmp));
    ArWordSession w;assert(ar_word_init(&w));assert(ar_word_replace(&w,"Hello dünya\nSecond paragraph",strlen("Hello dünya\nSecond paragraph")));
    assert(!ar_word_new(&w,0));assert(ar_word_save(&w,"word.arp",0));assert(!ar_word_save(&w,"word.arp",0));
    assert(ar_word_pdf(&w,"plain.pdf"));pdf_check("plain.pdf");assert(!ar_word_pdf(&w,"plain.pdf"));
    ar_word_select(&w,0,0);ar_word_select(&w,5,1);assert(ar_word_format(&w,(ArFormat){.mask=AR_R_BOLD,.bold=1},0,0));
    assert(ar_word_font(&w,"DejaVu Serif"));assert(ar_word_format(&w,(ArFormat){.mask=AR_R_SIZE,.size=18},0,0));
    assert(ar_word_undo(&w,0));assert(ar_word_undo(&w,1));assert(ar_word_save(&w,"word.arp",1));
    assert(ar_word_open(&w,"word.arp",0));assert(page_word(&w.doc)->rich.count);
    const char *text=ar_word_text(&w);assert(strstr(text,"dünya"));
    ar_word_select(&w,strlen("Hello dü"),0);assert(ar_word_erase(&w,1));assert(strstr(ar_word_text(&w),"Hello dnya"));
    assert(ar_word_undo(&w,0));assert(strstr(ar_word_text(&w),"dünya"));
    assert(!ar_word_replace(&w,"\xc3",1)); // no broken UTF-8
    if(ar_type_available()){assert(ar_word_pdf(&w,"rich.pdf"));pdf_check("rich.pdf");}
    else assert(!getenv("ARDERIUS_REQUIRE_TYPOGRAPHY"));
    assert(ar_word_save(&w,"word.arp",1));
    PageDoc other;page_init(&other);assert(page_new(&other,AR_MODE_SHEET));assert(page_save(&other,"sheet.arp"));page_free(&other);
    assert(!ar_word_open(&w,"sheet.arp",0));assert(strstr(ar_word_text(&w),"dünya"));
    page_init(&other);assert(page_load(&other,"word.arp"));assert(page_word(&other)->rich.count);page_free(&other);
    ar_word_free(&w);unlink("plain.pdf");unlink("rich.pdf");unlink("word.arp");unlink("word.arp.bak");unlink("word.arp.bak.1");unlink("word.arp.bak.2");unlink("sheet.arp");assert(!chdir("/"));rmdir(tmp);
    puts("PASS: shared Office ARP word document, rich format and font, UTF-8 edit, history, safe save, PDF and non-word isolation");
}
