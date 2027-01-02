#define _XOPEN_SOURCE 700
#include "word.h"
#include "../typography.h"
#include "../../../studio-preview/media-workspace-next/core/fileio.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include <unistd.h>
Frame *ar_word_frame(ArWordSession *s){
    if(s->doc.mode!=AR_MODE_DTP)return page_word(&s->doc);
    Frame *f=page_find(&s->doc,s->dtp_selected);
    Frame *root=f&&f->kind==F_TEXT&&f->page==s->dtp_page?page_find(&s->doc,f->text_root):NULL;return page_frame_editable(&s->doc,f)&&page_frame_editable(&s->doc,root)?root:NULL;
}
static Frame *current(ArWordSession *s){return ar_word_frame(s);}
const char *ar_word_text(ArWordSession *s){Frame *f=current(s);return f?page_text(&s->doc,f):"";}
int ar_word_init(ArWordSession *s){return ar_office_init(s,AR_MODE_WORD);}
void ar_word_free(ArWordSession *s){ar_office_free(s);}
int ar_word_new(ArWordSession *s,int discard){return ar_office_new(s,AR_MODE_WORD,discard);}
int ar_word_open(ArWordSession *s,const char *path,int discard){return ar_office_open(s,path,AR_MODE_WORD,discard);}
int ar_word_save(ArWordSession *s,const char *path,int replace){return page_word(&s->doc)&&ar_office_save(s,path,replace);}
void ar_word_clear_pending(ArWordSession *s){s->pending_font[0]=0;s->pending_point=0;}
void ar_word_select(ArWordSession *s,size_t pos,int extend){
    const char *text=ar_word_text(s);size_t n=strlen(text);if(pos>n)pos=n;
    while(pos&&((unsigned char)text[pos]&0xc0)==0x80)--pos;
    if(pos!=s->cursor||extend)ar_word_clear_pending(s);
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
    if(n&&(s->pending_font[0]||s->pending_point)){
        ArRich r={0};ArFormat p={0};
        int ok=ar_rich_clone(&r,&f->rich)&&ar_rich_splice(&r,a,b-a,n);
        if(s->pending_font[0]){p.mask|=AR_R_FONT;ok=ok&&ar_rich_font_intern(&r,s->pending_font,&p.font);}
        if(s->pending_point){p.mask|=AR_R_SIZE;p.size=s->pending_point;}
        ok=ok&&ar_rich_apply(&r,a,a+n,p,0)&&change_text_with_rich(&s->doc,&s->history,f->id,a,b-a,text,n,&r);
        ar_rich_free(&r);if(!ok)return 0;
    }else if(!change_text_range(&s->doc,&s->history,f->id,a,b-a,text,n))return 0;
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
    if(paragraph)ar_paragraph_range(frame_text(f),&a,&b);
    if(a==b)return 0;
    if(!change_format(&s->doc,&s->history,f->id,a,b,patch,clear))return 0;
    s->dirty=1;return 1;
}
int ar_word_preset(ArWordSession *s,ArParagraphPreset preset){
 Frame *f=current(s);if(!f||!ar_type_available()||!change_paragraph_preset(&s->doc,&s->history,f->id,ar_word_start(s),ar_word_end(s),preset))return 0;
 ar_word_clear_pending(s);s->dirty=1;return 1;
}
int ar_word_font(ArWordSession *s,const char *name){
    Frame *f=current(s);size_t a=ar_word_start(s),b=ar_word_end(s);
    if(!f||!ar_font_name_valid(name)||strlen(name)>=sizeof s->pending_font)return 0;
    if(a==b){strcpy(s->pending_font,name);return 1;}
    if(!change_font(&s->doc,&s->history,f->id,a,b,name))return 0;
    s->pending_font[0]=0;s->dirty=1;return 1;
}
int ar_word_size(ArWordSession *s,unsigned point){
    if(!current(s)||point<4||point>144)return 0;
    if(ar_word_start(s)==ar_word_end(s)){s->pending_point=point;return 1;}
    if(!ar_word_format(s,(ArFormat){.mask=AR_R_SIZE,.size=point},0,0))return 0;
    s->pending_point=0;return 1;
}
static ArFormat current_format(ArWordSession *s){
    Frame *f=current(s);if(!f)return (ArFormat){0};
    size_t n=strlen(frame_text(f)),at=ar_word_start(s);if(at>=n&&n)at=n-1;
    return ar_rich_at(&f->rich,at);
}
const char *ar_word_current_font(ArWordSession *s){
    if(s->pending_font[0])return s->pending_font;
    Frame *f=current(s);ArFormat p=current_format(s);
    if(f&&(p.mask&AR_R_FONT))return ar_rich_font_name(&f->rich,p.font);
    const char *name=getenv("ARDERIUS_TEXT_FONT");return name&&*name?name:"Sans";
}
unsigned ar_word_current_size(ArWordSession *s){
    if(s->pending_point)return s->pending_point;
    ArFormat p=current_format(s);if(p.mask&AR_R_SIZE)return p.size;
    Frame *f=current(s);if(!f)return 14;
    ArPaperGeometry g;double scale=page_paper_geometry(s->doc.mode,s->doc.layout,&g)?g.point_scale:1.;
    return (unsigned)lround(13.*f->style.scale/scale);
}
int ar_word_undo(ArWordSession *s,int redo){
    if(!ar_office_undo(s,redo))return 0;
    ar_word_clear_pending(s);ar_word_select(s,s->cursor,0);s->dirty=1;return 1;
}
int ar_word_layout(ArWordSession *s,ArOfficeLayout layout){if(s->doc.mode!=AR_MODE_WORD||!change_layout(&s->doc,&s->history,layout))return 0;s->dirty=1;return 1;}
int ar_word_pdf(ArWordSession *s,const char *path){return page_word(&s->doc)&&ar_office_pdf(s,path);}
