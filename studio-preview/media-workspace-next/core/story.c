#include "story.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
/* Original and append-only buffers are referenced by byte ranges. The flat
 * view is a compatibility cache for layout/export, not the editable store. */
typedef struct {size_t offset,len;unsigned source;} Piece;
struct ArPieceText {
 char *original,*added,*flat;
 size_t used,add_cap,flat_cap,length,count,piece_cap,original_len;
 Piece *pieces;
 int dirty;
};
static int piece_reserve(char **p,size_t *cap,size_t need){
 if(need<=*cap)return 1;size_t n=*cap?*cap:64;
 while(n<need){if(n>SIZE_MAX/2){n=need;break;}n*=2;}
 char *q=realloc(*p,n);if(!q)return 0;*p=q;*cap=n;return 1;
}
void ar_piece_free(ArPieceText *t){if(t){free(t->original);free(t->added);free(t->flat);free(t->pieces);free(t);}}
ArPieceText *ar_piece_create(const char *s){
 if(!s)return NULL;size_t n=strlen(s);ArPieceText *t=calloc(1,sizeof *t);if(!t)return NULL;
 t->original=malloc(n+1);t->pieces=malloc(sizeof *t->pieces);
 if(!t->original||!t->pieces){ar_piece_free(t);return NULL;}
 memcpy(t->original,s,n+1);t->length=n;t->original_len=n;t->piece_cap=1;
 if(n){t->pieces[0]=(Piece){0,n,0};t->count=1;}t->dirty=1;return t;
}
const char *ar_piece_view(ArPieceText *t){
 if(!t)return "";if(!t->flat)return t->original;if(t->dirty){size_t pos=0;for(size_t i=0;i<t->count;i++){Piece q=t->pieces[i];memcpy(t->flat+pos,(q.source?t->added:t->original)+q.offset,q.len);pos+=q.len;}t->flat[pos]=0;t->dirty=0;}return t->flat;
}
size_t ar_piece_length(const ArPieceText *t){return t?t->length:0;}
size_t ar_piece_count(const ArPieceText *t){return t?t->count:0;}
size_t ar_piece_bytes(const ArPieceText *t){return t?sizeof *t+t->original_len+1+t->add_cap+t->flat_cap+t->piece_cap*sizeof(Piece):0;}
static void piece_push(Piece *v,size_t *n,Piece p){
 if(!p.len)return;
 if(*n&&v[*n-1].source==p.source&&v[*n-1].offset+v[*n-1].len==p.offset)v[*n-1].len+=p.len;
 else v[(*n)++]=p;
}
static void piece_slice(ArPieceText *t,Piece *v,size_t *n,size_t a,size_t b){
 size_t pos=0;for(size_t i=0;i<t->count&&pos<b;i++){Piece q=t->pieces[i];size_t end=pos+q.len;
  if(end>a){size_t lo=a>pos?a-pos:0,hi=b<end?b-pos:q.len;piece_push(v,n,(Piece){q.offset+lo,hi-lo,q.source});}pos=end;}
}
int ar_piece_splice(ArPieceText *t,size_t at,size_t del,const char *s,size_t n){
 if(!t||at>t->length||del>t->length-at||(!s&&n)||n>SIZE_MAX-(t->length-del)-1||n>SIZE_MAX-t->used||(n&&memchr(s,0,n)))return 0;
 if(!del&&!n)return 1;
 if(t->count>SIZE_MAX/sizeof(Piece)-3)return 0;
 size_t total=t->length-del+n,cap=t->count+3,count=0;
 Piece *v=malloc(cap*sizeof *v);if(!v)return 0;
 /* The caller may insert a substring of the flat view. Copy it before
    reserving the cache (which may move), without changing logical state. */
 char *ins=NULL;if(n){ins=malloc(n);if(!ins){free(v);return 0;}memcpy(ins,s,n);}
 if(!piece_reserve(&t->added,&t->add_cap,t->used+n)||!piece_reserve(&t->flat,&t->flat_cap,total+1)){free(ins);free(v);return 0;}
 piece_slice(t,v,&count,0,at);if(n){memcpy(t->added+t->used,ins,n);piece_push(v,&count,(Piece){t->used,n,1});}
 piece_slice(t,v,&count,at+del,t->length);
 free(ins);free(t->pieces);t->pieces=v;t->count=count;t->piece_cap=cap;t->used+=n;t->length=total;t->dirty=1;
 /* Bound dead append storage after extensive editing; failure is harmless.
    Original buffers remain immutable between these optional checkpoints. */
 if(t->used>1048576&&t->used/2>t->length){
  char *original=malloc(total+1);if(original){memcpy(original,ar_piece_view(t),total+1);free(t->original);t->original=original;t->original_len=total;free(t->added);t->added=NULL;t->used=t->add_cap=0;t->count=total?1:0;if(total)t->pieces[0]=(Piece){0,total,0};}
 }
 return 1;
}

void ar_story_free(ArStory *s){free(s->lines);memset(s,0,sizeof *s);}
int ar_story_build(ArStory *s,const char *text,unsigned columns){
 if(!columns||!text)return 0;size_t at=0,len=strlen(text);s->count=0;
 for(;;){size_t end=at,space=at;
  while(end<len&&end-at<columns&&text[end]!='\n'){if(text[end]==' ')space=end+1;end++;}
  size_t next=end;
  if(end<len&&text[end]=='\n')next=end+1;
  else if(end<len&&end-at==columns&&space>at&&text[space-1]==' '&&text[end]!=' ')end=next=space;
  if(s->count==s->capacity){size_t cap=s->capacity?s->capacity*2:64;if(cap<s->capacity||cap>SIZE_MAX/sizeof *s->lines){s->count=0;return 0;}ArStoryLine *p=realloc(s->lines,cap*sizeof *p);if(!p){s->count=0;return 0;}s->lines=p;s->capacity=cap;}
  s->lines[s->count++]=(ArStoryLine){at,end,next};
  if(next==len&&!(end<len&&text[end]=='\n'))return 1;
  at=next;
 }
}
size_t ar_story_line_at(const ArStory *s,size_t cursor){if(!s->count)return 0;size_t lo=0,hi=s->count;while(lo+1<hi){size_t m=lo+(hi-lo)/2;if(s->lines[m].start<=cursor)lo=m;else hi=m;}return lo;}

/* Format fields have a stable serialized order, independent of machine word size. */
static void format_normalize(ArFormat *f){
 /* Members are accessed individually to avoid aliasing array arithmetic. */
 if(!(f->mask&AR_R_FONT))f->font=0;if(!(f->mask&AR_R_SIZE))f->size=0;
 if(!(f->mask&AR_R_BOLD))f->bold=0;if(!(f->mask&AR_R_ITALIC))f->italic=0;
 if(!(f->mask&AR_R_UNDER))f->under=0;if(!(f->mask&AR_R_COLOR))f->color=0;
 if(!(f->mask&AR_R_ALIGN))f->align=0;if(!(f->mask&AR_R_INDENT))f->indent=0;
 if(!(f->mask&AR_R_SPACE))f->space=0;if(!(f->mask&AR_R_AFTER))f->after=0;
}
static int format_valid(const ArRich *r,ArFormat f){
 return !(f.mask&~AR_R_ALL)&&(!(f.mask&AR_R_FONT)||ar_rich_font_name(r,f.font))&&(!(f.mask&AR_R_SIZE)||(f.size>=4&&f.size<=144))
 &&f.bold<=1&&f.italic<=1&&f.under<=1&&f.color<=0xffffff&&f.align<=3&&f.indent<=120&&f.space<=48&&f.after<=72;
}
static ArFormat format_merge(ArFormat f,ArFormat p,unsigned clear){
 f.mask&=~clear;f.mask|=p.mask;
#define SET(bit,field) if(p.mask&bit)f.field=p.field
 SET(AR_R_FONT,font);SET(AR_R_SIZE,size);SET(AR_R_BOLD,bold);SET(AR_R_ITALIC,italic);SET(AR_R_UNDER,under);SET(AR_R_COLOR,color);
 SET(AR_R_ALIGN,align);SET(AR_R_INDENT,indent);SET(AR_R_SPACE,space);SET(AR_R_AFTER,after);
#undef SET
 format_normalize(&f);return f;
}
static const char *const preset_fonts[AR_FONT_PRESETS]={"Sans","Serif","Monospace","DejaVu Sans","DejaVu Serif","Liberation Sans"};
int ar_font_name_valid(const char *name){
 if(!name||!*name)return 0;const unsigned char *p=(const unsigned char *)name;
 while(*p){unsigned c=*p++,n=0,min=0;if(c<32||c==127)return 0;if(c<128)continue;
  if(c>=0xc2&&c<=0xdf){c&=31;n=1;min=0x80;}else if(c>=0xe0&&c<=0xef){c&=15;n=2;min=0x800;}else if(c>=0xf0&&c<=0xf4){c&=7;n=3;min=0x10000;}else return 0;
  while(n--){if((*p&0xc0)!=0x80)return 0;c=(c<<6)|(*p++&63);}
  if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff)||(c>=0x80&&c<=0x9f))return 0;
 }return 1;
}
const char *ar_rich_font_name(const ArRich *r,uint32_t id){if(id<AR_FONT_PRESETS)return preset_fonts[id];size_t i=id-AR_FONT_PRESETS;return r&&i<r->font_count?r->fonts[i]:NULL;}
int ar_rich_font_intern(ArRich *r,const char *name,uint32_t *id){
 if(!r||!id||!ar_font_name_valid(name))return 0;
 for(uint32_t i=0;i<AR_FONT_PRESETS;i++)if(!strcmp(name,preset_fonts[i])){*id=i;return 1;}
 for(size_t i=0;i<r->font_count;i++)if(!strcmp(name,r->fonts[i])){*id=(uint32_t)i+AR_FONT_PRESETS;return 1;}
 if(r->font_count>=UINT32_MAX-AR_FONT_PRESETS)return 0;
 if(r->font_count==r->font_capacity){size_t n=r->font_capacity?r->font_capacity*2:8;if(n<r->font_capacity||n>SIZE_MAX/sizeof *r->fonts)return 0;char **f=realloc(r->fonts,n*sizeof *f);if(!f)return 0;r->fonts=f;r->font_capacity=n;}
 size_t n=strlen(name)+1;char *copy=malloc(n);if(!copy)return 0;memcpy(copy,name,n);*id=(uint32_t)r->font_count+AR_FONT_PRESETS;r->fonts[r->font_count++]=copy;return 1;
}
int ar_rich_font_remap(ArRich *dst,const ArRich *src,ArFormat *f){if(!(f->mask&AR_R_FONT))return 1;return ar_rich_font_intern(dst,ar_rich_font_name(src,f->font),&f->font);}
void ar_rich_free(ArRich *r){free(r->runs);for(size_t i=0;i<r->font_count;i++)free(r->fonts[i]);free(r->fonts);memset(r,0,sizeof *r);}
size_t ar_rich_bytes(const ArRich *r){size_t n=r->capacity*sizeof(ArRichRun)+r->font_capacity*sizeof(char *);for(size_t i=0;i<r->font_count;i++)n+=strlen(r->fonts[i])+1;return n;}
int ar_rich_clone(ArRich *dst,const ArRich *src){
 if(dst==src)return 1;ArRich t={0};if(src->count){if(src->count>SIZE_MAX/sizeof(ArRichRun))return 0;t.runs=malloc(src->count*sizeof(ArRichRun));if(!t.runs)return 0;t.count=t.capacity=src->count;memcpy(t.runs,src->runs,t.count*sizeof(ArRichRun));}
 for(size_t i=0;i<src->font_count;i++){uint32_t id;if(!ar_rich_font_intern(&t,src->fonts[i],&id)||id!=i+AR_FONT_PRESETS){ar_rich_free(&t);return 0;}}
 ar_rich_free(dst);*dst=t;return 1;
}
int ar_rich_equal(const ArRich *a,const ArRich *b){
 if(a->count!=b->count||a->font_count!=b->font_count||(a->count&&memcmp(a->runs,b->runs,a->count*sizeof(ArRichRun))))return 0;
 for(size_t i=0;i<a->font_count;i++)if(strcmp(a->fonts[i],b->fonts[i]))return 0;return 1;
}
/* Move the unchanged name table with the rebuilt run array. No per-keystroke name allocation. */
static void replace_runs(ArRich *r,ArRich *t){
 free(r->runs);r->runs=t->runs;r->count=t->count;r->capacity=t->capacity;
 if(!r->count)ar_rich_free(r);
}
static int add_run(ArRich *r,size_t a,size_t b,ArFormat f){
 if(a==b||!f.mask)return 1;if(a>b||b>UINT32_MAX)return 0;
 if(r->count){ArRichRun *p=r->runs+r->count-1;if(p->end>a)return 0;if(p->end==a&&!memcmp(&p->format,&f,sizeof f)){p->end=(uint32_t)b;return 1;}}
 if(r->count==r->capacity){size_t n=r->capacity?r->capacity*2:8;if(n<r->capacity||n>SIZE_MAX/sizeof(ArRichRun))return 0;ArRichRun *p=realloc(r->runs,n*sizeof *p);if(!p)return 0;r->runs=p;r->capacity=n;}
 r->runs[r->count++]=(ArRichRun){(uint32_t)a,(uint32_t)b,f};return 1;
}
int ar_rich_valid(const ArRich *r,const char *s){
 if(r->font_count>UINT32_MAX-AR_FONT_PRESETS)return 0;for(size_t i=0;i<r->font_count;i++)if(!ar_font_name_valid(r->fonts[i]))return 0;
 size_t n=strlen(s),last=0;for(size_t i=0;i<r->count;i++){const ArRichRun *p=r->runs+i;ArFormat f=p->format;format_normalize(&f);
  if(p->start<last||p->start>=p->end||p->end>n||!p->format.mask||!format_valid(r,p->format)||memcmp(&f,&p->format,sizeof f)||((unsigned char)s[p->start]&0xc0)==0x80||((unsigned char)s[p->end]&0xc0)==0x80)return 0;last=p->end;
 }return 1;
}
ArFormat ar_rich_at(const ArRich *r,size_t byte){
 size_t lo=0,hi=r->count;while(lo<hi){size_t m=lo+(hi-lo)/2;if(r->runs[m].end<=byte)lo=m+1;else hi=m;}return lo<r->count&&r->runs[lo].start<=byte?r->runs[lo].format:(ArFormat){0};
}
int ar_rich_apply(ArRich *r,size_t a,size_t b,ArFormat patch,unsigned clear){
 if(a>b||b>UINT32_MAX||!format_valid(r,patch)||clear&~AR_R_ALL)return 0;if(a==b)return 1;ArRich t={0};size_t pos=a;
 for(size_t i=0;i<r->count;i++){ArRichRun q=r->runs[i];
  if(q.end<=a){if(!add_run(&t,q.start,q.end,q.format))goto bad;continue;}
  if(q.start>=b){if(pos<b&&!add_run(&t,pos,b,format_merge((ArFormat){0},patch,clear)))goto bad;pos=b;if(!add_run(&t,q.start,q.end,q.format))goto bad;continue;}
  if(q.start<a&&!add_run(&t,q.start,a,q.format))goto bad;
  size_t start=q.start>a?q.start:a,end=q.end<b?q.end:b;
  if(pos<start&&!add_run(&t,pos,start,format_merge((ArFormat){0},patch,clear)))goto bad;
  if(!add_run(&t,start,end,format_merge(q.format,patch,clear)))goto bad;pos=end;
  if(q.end>b&&!add_run(&t,b,q.end,q.format))goto bad;
 }
 if(pos<b&&!add_run(&t,pos,b,format_merge((ArFormat){0},patch,clear)))goto bad;
 replace_runs(r,&t);return 1;
bad:ar_rich_free(&t);return 0;
}
int ar_rich_splice(ArRich *r,size_t at,size_t remove,size_t insert){
 if(!r->count)return 1;if(at>UINT32_MAX||remove>UINT32_MAX-at||insert>UINT32_MAX-at)return 0;
 size_t tail=at+remove;ArRich t={0};
 /* Replacement inherits the first removed character; insertion inherits the preceding run. */
 ArFormat f=ar_rich_at(r,remove?at:at?at-1:0);int added=0;
 for(size_t i=0;i<r->count;i++){ArRichRun q=r->runs[i];
  if(q.start<at&&!add_run(&t,q.start,q.end<at?q.end:at,q.format))goto bad;
  if(q.end<=at)continue;
  if(!added){if(!add_run(&t,at,at+insert,f))goto bad;added=1;}
  if(q.end>tail){size_t a=q.start>tail?q.start:tail;if(q.end-tail>UINT32_MAX-at-insert||!add_run(&t,at+insert+(a-tail),at+insert+(q.end-tail),q.format))goto bad;}
 }
 if(!added&&!add_run(&t,at,at+insert,f))goto bad;
 replace_runs(r,&t);return 1;
bad:ar_rich_free(&t);return 0;
}
void ar_paragraph_range(const char *s,size_t *a,size_t *b){
 size_t n=strlen(s);if(*a>n)*a=n;if(*b>n)*b=n;
 if(*b<*a)*b=*a;size_t end=*b;
 if(end>*a&&s[end-1]=='\n')end--;while(*a&&s[*a-1]!='\n')--*a;while(end<n&&s[end]!='\n')end++;if(end<n)end++;*b=end;
}

int ar_paragraph_preset(ArParagraphPreset preset,ArFormat *out){
 if(!out||preset<AR_P_BODY||preset>=AR_P_COUNT)return 0;
 /* Keep the user's chosen family, text color and underline. Presets control
    hierarchy, size, weight, alignment, paragraph indent and line gaps. */
 static const ArFormat formats[AR_P_COUNT]={
  [AR_P_BODY]={.size=12,.space=2,.after=6},
  [AR_P_TITLE]={.size=28,.bold=1,.align=1,.space=2,.after=16},
  [AR_P_HEADING1]={.size=22,.bold=1,.space=2,.after=12},
  [AR_P_HEADING2]={.size=16,.bold=1,.space=2,.after=9},
  [AR_P_QUOTE]={.size=12,.italic=1,.indent=18,.space=3,.after=8},
  [AR_P_CAPTION]={.size=10,.italic=1,.align=1,.space=1,.after=5}
 };
 *out=formats[preset];out->mask=AR_R_SIZE|AR_R_BOLD|AR_R_ITALIC|AR_R_PARA;return 1;
}
