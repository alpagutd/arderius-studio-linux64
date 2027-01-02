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
    if(argc==3&&!strcmp(argv[1],"--font-index")){
        ArFontList l={0};assert(ar_font_list(&l));int found=0;
        for(size_t i=0;i<l.count;i++)if(!strcmp(l.names[i],argv[2])){printf("%zu\n",i);found=1;break;}
        ar_font_list_free(&l);return found?0:1;
    }
    if(argc==3&&!strcmp(argv[1],"--check-format")){
        PageDoc d;page_init(&d);assert(page_load(&d,argv[2]));Frame *f=page_word(&d);assert(f);
        ArFormat p=ar_rich_at(&f->rich,0);
        assert((p.mask&AR_R_BOLD)&&p.bold&&(p.mask&AR_R_SIZE)&&p.size==22&&(p.mask&AR_R_FONT)&&!strcmp(ar_rich_font_name(&f->rich,p.font),"DejaVu Serif"));
        page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--fixture")){
        PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_WORD));Frame *f=page_word(&d);
        assert(page_set_text(&d,f->id,"Word document\n"));assert(page_save(&d,argv[2]));page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--check")){
        PageDoc d;page_init(&d);assert(page_load(&d,argv[2]));Frame *f=page_word(&d);assert(f&&strstr(frame_text(f),"Hello"));
        ArFormat p=ar_rich_at(&f->rich,0);assert((p.mask&AR_R_BOLD)&&p.bold);page_free(&d);return 0;
    }
    char tmp[]="/tmp/ard-word-test.XXXXXX";assert(mkdtemp(tmp));assert(!chdir(tmp));
    ArWordSession w;assert(ar_word_init(&w));
    /* Font and size can be selected before typing an empty document, and
       typing is a single undoable edit with both exact attributes. */
    assert(ar_word_font(&w,"DejaVu Serif")&&ar_word_size(&w,22));
    assert(!w.dirty&&!strcmp(ar_word_current_font(&w),"DejaVu Serif")&&ar_word_current_size(&w)==22);
    assert(ar_word_replace(&w,"First",5)&&ar_word_replace(&w," text",5));
    Frame *styled=page_word(&w.doc);ArFormat first=ar_rich_at(&styled->rich,0),last=ar_rich_at(&styled->rich,9);
    assert(first.size==22&&last.size==22&&!strcmp(ar_rich_font_name(&styled->rich,first.font),"DejaVu Serif")&&last.font==first.font);
    assert(ar_word_undo(&w,0)&&ar_word_undo(&w,0)&&!*ar_word_text(&w));
    assert(ar_word_undo(&w,1)&&ar_word_undo(&w,1)&&!strcmp(ar_word_text(&w),"First text"));
    assert(ar_word_new(&w,1)&&!w.pending_point&&!w.pending_font[0]);
    assert(ar_word_replace(&w,"Hello dünya\nSecond paragraph",strlen("Hello dünya\nSecond paragraph")));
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
    if(ar_type_available()){
        size_t second=strlen("Hello dünya\n");ar_word_select(&w,second+2,0);
        assert(ar_word_preset(&w,AR_P_QUOTE));
        ArFormat quote=ar_rich_at(&page_word(&w.doc)->rich,second);
        assert(quote.indent==18&&quote.italic&&quote.size==12&&quote.after==8);
        assert(ar_rich_at(&page_word(&w.doc)->rich,0).size==18);
        assert(ar_word_undo(&w,0)&&!(ar_rich_at(&page_word(&w.doc)->rich,second).mask&AR_R_INDENT));
        assert(ar_word_undo(&w,1)&&ar_rich_at(&page_word(&w.doc)->rich,second).indent==18);
        assert(ar_word_pdf(&w,"rich.pdf"));pdf_check("rich.pdf");
    }
    else assert(!getenv("ARDERIUS_REQUIRE_TYPOGRAPHY"));
    assert(ar_word_save(&w,"word.arp",1));
    PageDoc other;page_init(&other);assert(page_new(&other,AR_MODE_SHEET));assert(page_save(&other,"sheet.arp"));page_free(&other);
    assert(!ar_word_open(&w,"sheet.arp",0));assert(strstr(ar_word_text(&w),"dünya"));
    page_init(&other);assert(page_load(&other,"word.arp"));assert(page_word(&other)->rich.count);page_free(&other);
    ArOfficeLayout paper=w.doc.layout;paper.paper=AR_PAPER_A5;
    assert(ar_word_layout(&w,paper)&&ar_word_save(&w,"a5.arp",0)&&ar_word_open(&w,"a5.arp",0));
    assert(w.doc.layout.paper==AR_PAPER_A5&&page_word(&w.doc)->rich.count);
    ArFormat saved=ar_rich_at(&page_word(&w.doc)->rich,0);assert(saved.size==18&&!strcmp(ar_rich_font_name(&page_word(&w.doc)->rich,saved.font),"DejaVu Serif"));
    assert(ar_word_pdf(&w,"a5.pdf"));pdf_check("a5.pdf");unlink("a5.arp");unlink("a5.pdf");
    ar_word_free(&w);unlink("plain.pdf");unlink("rich.pdf");unlink("word.arp");unlink("word.arp.bak");unlink("word.arp.bak.1");unlink("word.arp.bak.2");unlink("sheet.arp");assert(!chdir("/"));rmdir(tmp);
    puts("PASS: shared Office ARP word document, rich format and font, UTF-8 edit, history, safe save, PDF and non-word isolation");
}
