#include "story.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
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
static int format_valid(ArFormat f){
 return !(f.mask&~AR_R_ALL)&&f.font<=5&&(!(f.mask&AR_R_SIZE)||(f.size>=4&&f.size<=144))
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
void ar_rich_free(ArRich *r){free(r->runs);memset(r,0,sizeof *r);}
int ar_rich_clone(ArRich *dst,const ArRich *src){
 if(dst==src)return 1;ArRich t={0};if(src->count){if(src->count>SIZE_MAX/sizeof(ArRichRun))return 0;t.runs=malloc(src->count*sizeof(ArRichRun));if(!t.runs)return 0;t.count=t.capacity=src->count;memcpy(t.runs,src->runs,t.count*sizeof(ArRichRun));}ar_rich_free(dst);*dst=t;return 1;
}
int ar_rich_equal(const ArRich *a,const ArRich *b){return a->count==b->count&&(!a->count||!memcmp(a->runs,b->runs,a->count*sizeof(ArRichRun)));}
static int add_run(ArRich *r,size_t a,size_t b,ArFormat f){
 if(a==b||!f.mask)return 1;if(a>b||b>UINT32_MAX)return 0;
 if(r->count){ArRichRun *p=r->runs+r->count-1;if(p->end>a)return 0;if(p->end==a&&!memcmp(&p->format,&f,sizeof f)){p->end=(uint32_t)b;return 1;}}
 if(r->count==r->capacity){size_t n=r->capacity?r->capacity*2:8;if(n<r->capacity||n>SIZE_MAX/sizeof(ArRichRun))return 0;ArRichRun *p=realloc(r->runs,n*sizeof *p);if(!p)return 0;r->runs=p;r->capacity=n;}
 r->runs[r->count++]=(ArRichRun){(uint32_t)a,(uint32_t)b,f};return 1;
}
int ar_rich_valid(const ArRich *r,const char *s){
 size_t n=strlen(s),last=0;for(size_t i=0;i<r->count;i++){const ArRichRun *p=r->runs+i;ArFormat f=p->format;format_normalize(&f);
  if(p->start<last||p->start>=p->end||p->end>n||!p->format.mask||!format_valid(p->format)||memcmp(&f,&p->format,sizeof f)||((unsigned char)s[p->start]&0xc0)==0x80||((unsigned char)s[p->end]&0xc0)==0x80)return 0;last=p->end;
 }return 1;
}
ArFormat ar_rich_at(const ArRich *r,size_t byte){
 size_t lo=0,hi=r->count;while(lo<hi){size_t m=lo+(hi-lo)/2;if(r->runs[m].end<=byte)lo=m+1;else hi=m;}return lo<r->count&&r->runs[lo].start<=byte?r->runs[lo].format:(ArFormat){0};
}
int ar_rich_apply(ArRich *r,size_t a,size_t b,ArFormat patch,unsigned clear){
 if(a>b||b>UINT32_MAX||!format_valid(patch)||clear&~AR_R_ALL)return 0;if(a==b)return 1;ArRich t={0};size_t pos=a;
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
 ar_rich_free(r);*r=t;return 1;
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
 ar_rich_free(r);*r=t;return 1;
bad:ar_rich_free(&t);return 0;
}
void ar_paragraph_range(const char *s,size_t *a,size_t *b){
 size_t n=strlen(s);if(*a>n)*a=n;if(*b>n)*b=n;
 if(*b<*a)*b=*a;size_t end=*b;
 if(end>*a&&s[end-1]=='\n')end--;while(*a&&s[*a-1]!='\n')--*a;while(end<n&&s[end]!='\n')end++;if(end<n)end++;*b=end;
}
