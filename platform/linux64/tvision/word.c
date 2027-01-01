#define _XOPEN_SOURCE 700
#include "word.h"
#include "../typography.h"
#include "../../../studio-preview/media-workspace-next/core/fileio.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static Frame *current(ArWordSession *s){return page_word(&s->doc);}
const char *ar_word_text(ArWordSession *s){Frame *f=current(s);return f?page_text(&s->doc,f):"";}
static void reset(ArWordSession *s){ar_history_clear(&s->history);s->cursor=s->anchor=0;s->selecting=s->dirty=0;}
int ar_word_init(ArWordSession *s){memset(s,0,sizeof *s);page_init(&s->doc);ar_history_init(&s->history,4u*1024u*1024u);return page_new(&s->doc,AR_MODE_WORD);}
void ar_word_free(ArWordSession *s){ar_history_clear(&s->history);page_free(&s->doc);}
int ar_word_new(ArWordSession *s,int discard){if((s->dirty&&!discard)||!page_new(&s->doc,AR_MODE_WORD))return 0;reset(s);s->path[0]=0;return 1;}
int ar_word_open(ArWordSession *s,const char *path,int discard){
    struct stat st;
    if((s->dirty&&!discard)||!path||stat(path,&st)||!S_ISREG(st.st_mode))return 0;
    char *abs=realpath(path,NULL);
    if(!abs||strlen(abs)>=sizeof s->path){free(abs);return 0;}
    PageDoc next;page_init(&next);
    if(!page_load(&next,abs)||!page_word(&next)){page_free(&next);free(abs);return 0;}
    page_free(&s->doc);s->doc=next;reset(s);strcpy(s->path,abs);free(abs);return 1;
}
int ar_word_save(ArWordSession *s,const char *path,int replace){
    if(!path||!*path||!current(s)||strlen(path)>=sizeof s->path)return 0;
    char copy[sizeof s->path];strcpy(copy,path);
    char *slash=strrchr(copy,'/');const char *name=slash?slash+1:copy;
    if(!*name||!strcmp(name,".")||!strcmp(name,".."))return 0;
    if(slash)*slash=0;
    char *dir=realpath(slash?(*copy?copy:"/"):".",NULL);if(!dir)return 0;
    char full[sizeof s->path];int n=snprintf(full,sizeof full,"%s%s%s",dir,!strcmp(dir,"/")?"":"/",name);free(dir);
    if(n<0||(size_t)n>=sizeof full)return 0;
    struct stat st;if(!lstat(full,&st)&&(!S_ISREG(st.st_mode)||!replace))return 0;
    if(!page_save(&s->doc,full))return 0;strcpy(s->path,full);s->dirty=0;return 1;
}
void ar_word_select(ArWordSession *s,size_t pos,int extend){
    const char *text=ar_word_text(s);size_t n=strlen(text);if(pos>n)pos=n;
    while(pos&&((unsigned char)text[pos]&0xc0)==0x80)--pos;
    if(extend){if(!s->selecting){s->anchor=s->cursor;s->selecting=1;}}
    else{s->selecting=0;s->anchor=pos;}
    s->cursor=pos;
}
size_t ar_word_start(const ArWordSession *s){return s->selecting&&s->anchor<s->cursor?s->anchor:s->cursor;}
size_t ar_word_end(const ArWordSession *s){return s->selecting&&s->anchor>s->cursor?s->anchor:s->cursor;}
/* Validate complete UTF-8 sequences, preserving normal document newlines/tabs.
   Terminal control characters never enter the document via the editor. */
static int valid_text(const char *text,size_t n){
    if(!text&&n)return 0;
    for(size_t i=0;i<n;){
        unsigned c=(unsigned char)text[i++],count=0,min=0;
        if(c<128){if(c<32&&c!='\n'&&c!='\t')return 0;if(c==127)return 0;continue;}
        if(c>=0xc2&&c<=0xdf){c&=31;count=1;min=0x80;}
        else if(c>=0xe0&&c<=0xef){c&=15;count=2;min=0x800;}
        else if(c>=0xf0&&c<=0xf4){c&=7;count=3;min=0x10000;}
        else return 0;
        if(count>n-i)return 0;
        while(count--){unsigned x=(unsigned char)text[i++];if((x&0xc0)!=0x80)return 0;c=(c<<6)|(x&63);}
        if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff)||(c>=0x80&&c<=0x9f))return 0;
    }
    return 1;
}
static int replace_range(ArWordSession *s,size_t a,size_t b,const char *text,size_t n){
    Frame *f=current(s);if(!f||b<a||!valid_text(text,n))return 0;
    if(!change_text_range(&s->doc,&s->history,f->id,a,b-a,text,n))return 0;
    ar_word_select(s,a+n,0);if(b>a||n)s->dirty=1;return 1;
}
int ar_word_replace(ArWordSession *s,const char *text,size_t n){return replace_range(s,ar_word_start(s),ar_word_end(s),text,n);}
int ar_word_erase(ArWordSession *s,int backward){
    size_t a=ar_word_start(s),b=ar_word_end(s);const char *text=ar_word_text(s);
    if(a==b){if(backward)a=ar_type_prev(text,a);else b=ar_type_next(text,b);}
    return a<b&&replace_range(s,a,b,"",0);
}
int ar_word_format(ArWordSession *s,ArFormat patch,unsigned clear,int paragraph){
    Frame *f=current(s);size_t a=ar_word_start(s),b=ar_word_end(s);if(!f)return 0;
    if(paragraph)ar_paragraph_range(f->text,&a,&b);
    if(a==b)return 0;
    if(!change_format(&s->doc,&s->history,f->id,a,b,patch,clear))return 0;
    s->dirty=1;return 1;
}
int ar_word_font(ArWordSession *s,const char *name){
    Frame *f=current(s);size_t a=ar_word_start(s),b=ar_word_end(s);
    if(!f||a==b||!change_font(&s->doc,&s->history,f->id,a,b,name))return 0;
    s->dirty=1;return 1;
}
int ar_word_undo(ArWordSession *s,int redo){
    if(!(redo?ar_history_redo(&s->history,&s->doc):ar_history_undo(&s->history,&s->doc)))return 0;
    ar_word_select(s,s->cursor,0);s->dirty=1;return 1;
}
int ar_word_layout(ArWordSession *s,ArOfficeLayout layout){if(!change_layout(&s->doc,&s->history,layout))return 0;s->dirty=1;return 1;}
int ar_word_pdf(ArWordSession *s,const char *path){return path&&*path&&!ar_fs_exists(path)&&page_pdf(&s->doc,path);}
