#include "sheet.h"
#ifdef ARD_LINUX_MATH
#include "sheet_lapack.h"
#endif
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define DEPTH_MAX 128u
#define TEXT_MAX (1024u*1024u)
#define TEXT_TEMP_MAX (4u*1024u*1024u)
static Sv val(SvType t,double n,SvError e){Sv v={.type=t,.error=e,.number=n};return v;}
static Sv textval(const char *text){Sv v=val(SV_TEXT,0,SE_NONE);v.text=text;return v;}
static Sv err(SvError e){return val(SV_ERROR,0,e);}
static Sv num(double n){return isfinite(n)?val(SV_NUMBER,n,SE_NONE):err(SE_NUM);}
static Sv boolean(int b){return val(SV_BOOL,b!=0,SE_NONE);}
static Sv blank(void){return val(SV_BLANK,0,SE_NONE);}
static Sv numeric(Sv v){return v.type==SV_BLANK?num(0):v.type==SV_TEXT?err(SE_VALUE):v.type==SV_BOOL?num(v.number):v;}
static void formula_free(struct SheetFormula *);
static void dep_free(struct SheetDeps *);
void sheet_init(Sheet *s){memset(s,0,sizeof *s);}
void sheet_free(Sheet *s){for(size_t i=0;i<s->count;i++){free(s->cells[i].input);free(s->cells[i].text_cache);formula_free(s->cells[i].formula);}free(s->cells);dep_free(s->deps);sheet_init(s);}
static size_t locate(const Sheet *s,uint32_t r,uint32_t c,int *found){size_t lo=0,hi=s->count;while(lo<hi){size_t m=lo+(hi-lo)/2;const SheetCell *p=&s->cells[m];
 if(p->row<r||(p->row==r&&p->col<c))lo=m+1;else hi=m;}*found=lo<s->count&&s->cells[lo].row==r&&s->cells[lo].col==c;return lo;}
/* Reverse index: exact references sorted by source coordinate, ranges stored
   as rectangles, never expanded into their (possibly billions of) cells. */
typedef struct {uint32_t r0,c0,r1,c1,row,col;} Dep;
struct SheetDeps {Dep *exact,*ranges;size_t nex,cex,nrg,crg;int sorted;};
typedef struct {uint32_t row,col;} Coord;
typedef struct {uint32_t row,col;char *input;int changed;} Prepared;
struct SheetBatch {size_t count;Prepared items[];};
static void dep_free(struct SheetDeps *d){if(d){free(d->exact);free(d->ranges);free(d);}}
size_t sheet_dependency_bytes(const Sheet *s){return s->deps?sizeof *s->deps+(s->deps->cex+s->deps->crg)*sizeof(Dep):0;}
static void clear_cache(SheetCell *c){free(c->text_cache);c->text_cache=NULL;c->cache=blank();c->state=0;}
static void invalidate_all(Sheet *s){
 for(size_t i=0;i<s->count;i++){clear_cache(s->cells+i);s->cells[i].deps_registered=0;}
 dep_free(s->deps);s->deps=NULL;s->dep_failed=0;s->cached=0;
}
static int dep_cmp(const void *a,const void *b){
 const Dep *x=a,*y=b;if(x->r0!=y->r0)return x->r0<y->r0?-1:1;
 if(x->c0!=y->c0)return x->c0<y->c0?-1:1;return 0;
}
static int dep_append(Dep **a,size_t *n,size_t *cap,Dep v){
 if(*n==*cap){size_t c=*cap?*cap*2:32;if(c<*cap||c>SIZE_MAX/sizeof(Dep))return 0;Dep *p=realloc(*a,c*sizeof *p);if(!p)return 0;*a=p;*cap=c;}
 (*a)[(*n)++]=v;return 1;
}
static size_t dep_remove(Dep *a,size_t n,uint32_t r,uint32_t c){
 size_t w=0;for(size_t i=0;i<n;i++)if(a[i].row!=r||a[i].col!=c)a[w++]=a[i];return w;
}
static void dep_forget(Sheet *s,const SheetCell *cell){
 if(!s->deps||!cell->deps_registered)return;struct SheetDeps *d=s->deps;
 d->nex=dep_remove(d->exact,d->nex,cell->row,cell->col);d->nrg=dep_remove(d->ranges,d->nrg,cell->row,cell->col);
}
static size_t dep_lower(const struct SheetDeps *d,uint32_t r,uint32_t c){
 size_t lo=0,hi=d->nex;while(lo<hi){size_t m=lo+(hi-lo)/2;const Dep *v=d->exact+m;
  if(v->r0<r||(v->r0==r&&v->c0<c))lo=m+1;else hi=m;}return lo;
}
typedef struct {Coord *items;size_t n,cap;} DirtyQueue;
static int dirty_enqueue(Sheet *s,DirtyQueue *q,uint32_t r,uint32_t c,int root){
 int found;size_t i=locate(s,r,c,&found);
 if(found&&s->cells[i].state==3)return 1;
 if(!root&&!found)return 1;
 if(q->n==q->cap){size_t cap=q->cap?q->cap*2:32;if(cap<q->cap||cap>SIZE_MAX/sizeof(Coord))return 0;
  Coord *p=realloc(q->items,cap*sizeof *p);if(!p)return 0;q->items=p;q->cap=cap;}
 if(found){clear_cache(s->cells+i);s->cells[i].state=3;}q->items[q->n++]=(Coord){r,c};return 1;
}
static void invalidate_changes(Sheet *s,const Prepared *edits,size_t n){
 if(!s->cached)return;
 if(s->dep_failed){invalidate_all(s);return;}
 struct SheetDeps *d=s->deps;if(!d||(!d->nex&&!d->nrg))return; /* Edited cells were cleared already. */
 if(!d->sorted){if(d->nex>1)qsort(d->exact,d->nex,sizeof(Dep),dep_cmp);d->sorted=1;}
 DirtyQueue q={0};
 for(size_t i=0;i<n;i++)if(edits[i].changed&&!dirty_enqueue(s,&q,edits[i].row,edits[i].col,1))goto fallback;
 for(size_t j=0;j<q.n;j++){
  Coord v=q.items[j];
  for(size_t k=dep_lower(d,v.row,v.col);k<d->nex;k++){const Dep *a=d->exact+k;if(a->r0!=v.row||a->c0!=v.col)break;
   if(!dirty_enqueue(s,&q,a->row,a->col,0))goto fallback;}
  for(size_t k=0;k<d->nrg;k++){const Dep *a=d->ranges+k;if(v.row>=a->r0&&v.row<=a->r1&&v.col>=a->c0&&v.col<=a->c1)
   if(!dirty_enqueue(s,&q,a->row,a->col,0))goto fallback;}
 }
 for(size_t j=0;j<q.n;j++){int found;size_t i=locate(s,q.items[j].row,q.items[j].col,&found);if(found)s->cells[i].state=0;}
 free(q.items);return;
fallback:free(q.items);invalidate_all(s);
}
static int reserve_cells(Sheet *s,size_t n){
 if(n<=s->capacity)return 1;size_t cap=s->capacity?s->capacity:32;
 while(cap<n){if(cap>SIZE_MAX/2){cap=n;break;}cap*=2;}
 if(cap>SIZE_MAX/sizeof *s->cells)return 0;SheetCell *p=realloc(s->cells,cap*sizeof *p);if(!p)return 0;s->cells=p;s->capacity=cap;return 1;
}
static int prepared_cmp(const void *a,const void *b){const Prepared *x=a,*y=b;if(x->row!=y->row)return x->row<y->row?-1:1;return (x->col>y->col)-(x->col<y->col);}
void sheet_batch_discard(struct SheetBatch *batch){if(batch){for(size_t i=0;i<batch->count;i++)free(batch->items[i].input);free(batch);}}
struct SheetBatch *sheet_batch_prepare(Sheet *s,const SheetEdit *edits,size_t n){
 if(!s||(!edits&&n)||n>(SIZE_MAX-sizeof(struct SheetBatch))/sizeof(Prepared))return NULL;
 struct SheetBatch *b=calloc(1,sizeof *b+n*sizeof(Prepared));if(!b)return NULL;b->count=n;size_t extra=0;
 for(size_t i=0;i<n;i++){
  const SheetEdit *e=edits+i;Prepared *p=b->items+i;
  if(!e->input||e->row>=SHEET_ROWS||e->col>=SHEET_COLS)goto bad;
  p->row=e->row;p->col=e->col;int found;size_t pos=locate(s,e->row,e->col,&found);
  if(!strcmp(found?s->cells[pos].input:"",e->input))continue;
  p->changed=1;if(*e->input){size_t bytes=strlen(e->input)+1;p->input=malloc(bytes);if(!p->input)goto bad;memcpy(p->input,e->input,bytes);if(!found)extra++;}
 }
 if(n>1){qsort(b->items,n,sizeof(Prepared),prepared_cmp);for(size_t i=1;i<n;i++)if(!prepared_cmp(b->items+i-1,b->items+i))goto bad;}
 if(extra>SIZE_MAX-s->count||!reserve_cells(s,s->count+extra))goto bad;return b;
bad:sheet_batch_discard(b);return NULL;
}
void sheet_batch_commit(Sheet *s,struct SheetBatch *b){
 /* All storage required by the edit was reserved; only the optional reverse
    index/dirty queue may allocate, and failure falls back to safe invalidation. */
 for(size_t j=0;j<b->count;j++){Prepared *p=b->items+j;if(!p->changed)continue;int found;size_t i=locate(s,p->row,p->col,&found);
  if(found){SheetCell *c=s->cells+i;dep_forget(s,c);clear_cache(c);free(c->input);formula_free(c->formula);c->formula=NULL;c->deps_registered=0;
   if(p->input){c->input=p->input;p->input=NULL;}
   else{memmove(s->cells+i,s->cells+i+1,(s->count-i-1)*sizeof *s->cells);s->count--;}
  }else if(p->input){memmove(s->cells+i+1,s->cells+i,(s->count-i)*sizeof *s->cells);
   s->cells[i]=(SheetCell){.row=p->row,.col=p->col,.input=p->input};p->input=NULL;s->count++;}
 }
 invalidate_changes(s,b->items,b->count);sheet_batch_discard(b);
}
int sheet_set(Sheet *s,uint32_t r,uint32_t c,const char *input){
 SheetEdit e={r,c,input};struct SheetBatch *b=sheet_batch_prepare(s,&e,1);if(!b)return 0;sheet_batch_commit(s,b);return 1;
}
const char *sheet_input(const Sheet *s,uint32_t r,uint32_t c){int f;size_t i=locate(s,r,c,&f);return f?s->cells[i].input:"";}
const char *sheet_text_value(Sheet *s,uint32_t r,uint32_t c){
 Sv v=sheet_value(s,r,c);return v.type==SV_TEXT?v.text:"";
}
int sheet_import_text_marker(const char *input){
 if(!input||!*input)return 0;if(*input=='\'')return 1;
 const unsigned char *p=(const unsigned char *)input;
 if(*p=='+'||*p=='-')p++;
 const unsigned char *start=p;
 while(*p>='0'&&*p<='9')p++;
 size_t digits=(size_t)(p-start);
 return !*p&&digits&&((digits>1&&*start=='0')||digits>15);
}
static Sv evaluate(Sheet *,uint32_t,uint32_t,unsigned);
/* Compact, per-formula syntax tree: nodes contain indices, never pointers into
   a reallocatable arena. Source offsets refer to the unchanged cell input.
   Parsing never reads worksheet values, including inactive IF branches. */
#define AST_MAX 8192u
typedef enum { N_NUMBER,N_TEXT,N_REF,N_RANGE,N_ERROR,N_BOOL,N_CALL,N_UNARY,N_BINARY } NodeKind;
enum { OP_LE=256,OP_GE,OP_NE };
typedef struct {
 NodeKind kind; unsigned op; uint32_t a,b,next;
 union { struct {uint32_t r0,c0,r1,c1;}; struct {size_t start,len;}; double number; };
} Node;
struct SheetFormula { Node *nodes; uint32_t count,capacity,root; SvError error; };
static void formula_free(struct SheetFormula *f){if(f){free(f->nodes);free(f);}}
size_t sheet_cell_aux_bytes(const SheetCell *c){return (c->text_cache?strlen(c->text_cache)+1:0)+(c->formula?sizeof *c->formula+(size_t)c->formula->capacity*sizeof(Node):0);}
/* Dependencies are conservative: register both branches of IF without
   evaluating either. A cached result is never left with a partial index. */
static void dep_register(Sheet *s,SheetCell *cell){
 if(cell->deps_registered||s->dep_failed||!cell->formula)return;
 struct SheetFormula *f=cell->formula;
 if(f->error){cell->deps_registered=1;return;}
 for(uint32_t i=0;i<f->count;i++){
  Node *n=f->nodes+i;if(n->kind!=N_REF&&n->kind!=N_RANGE)continue;
  if(!s->deps){s->deps=calloc(1,sizeof *s->deps);if(!s->deps){s->dep_failed=1;return;}}
  struct SheetDeps *d=s->deps;Dep e={n->r0,n->c0,n->r1,n->c1,cell->row,cell->col};
  int good;if(n->kind==N_REF||(e.r0==e.r1&&e.c0==e.c1)){good=dep_append(&d->exact,&d->nex,&d->cex,e);d->sorted=0;}
  else good=dep_append(&d->ranges,&d->nrg,&d->crg,e);
  if(!good){s->dep_failed=1;return;}
 }
 cell->deps_registered=1;
}
typedef struct {struct SheetFormula *f;const char *source,*p;unsigned depth;} Syntax;
static void sws(Syntax *p){while(isspace((unsigned char)*p->p))p->p++;}
static int stake(Syntax *p,char ch){sws(p);if(*p->p!=ch)return 0;p->p++;return 1;}
static uint32_t fail(Syntax *p,SvError e){if(!p->f->error)p->f->error=e;return 0;}
static uint32_t node(Syntax *p,Node n){
 struct SheetFormula *f=p->f;
 if(f->error)return 0;
 if(f->count>=AST_MAX)return fail(p,SE_DEPTH);
 if(f->count==f->capacity){uint32_t c=f->capacity?f->capacity*2:16;if(c>AST_MAX)c=AST_MAX;
  Node *v=realloc(f->nodes,(size_t)c*sizeof *v);if(!v)return fail(p,SE_NUM);f->nodes=v;f->capacity=c;}
 f->nodes[f->count++]=n;return f->count;
}
static Node *at(struct SheetFormula *f,uint32_t i){return i?f->nodes+i-1:NULL;}
/* A coordinate is an ASCII A1 reference, optionally absolute. Out-of-range
   coordinates are represented by error nodes, so IF can avoid evaluating them. */
static int coord(Syntax *p,uint32_t *r,uint32_t *c){
 const char *begin=p->p;uint64_t a=0,b=0;int bad=0;
 sws(p);if(!strncmp(p->p,"#REF!",5)){p->p+=5;return -1;}if(*p->p=='$')p->p++;
 const char *letters=p->p;
 while((*p->p>='A'&&*p->p<='Z')||(*p->p>='a'&&*p->p<='z')){
  unsigned x=(unsigned)(toupper((unsigned char)*p->p++)-'A'+1);
  if(a>(SHEET_COLS-x)/26)bad=1;else a=a*26+x;
 }
 if(p->p==letters){p->p=begin;return 0;}
 if(*p->p=='$')p->p++;
 const char *digits=p->p;
 while(*p->p>='0'&&*p->p<='9'){unsigned x=(unsigned)(*p->p++-'0');if(b>(SHEET_ROWS-x)/10)bad=1;else b=b*10+x;}
 if(p->p==digits){p->p=begin;return 0;}
 if(isalnum((unsigned char)*p->p)||*p->p=='_'||*p->p=='.'||*p->p=='$'){p->p=begin;return 0;}
 if(bad||!a||!b||a>SHEET_COLS||b>SHEET_ROWS)return -1;
 *r=(uint32_t)b-1;*c=(uint32_t)a-1;return 1;
}
static uint32_t parse_expr(Syntax *p,unsigned min);
static uint32_t parse_nested(Syntax *p,unsigned min){
 if(p->depth>=DEPTH_MAX)return fail(p,SE_DEPTH);
 p->depth++;uint32_t n=parse_expr(p,min);p->depth--;return n;
}
static uint32_t parse_atom(Syntax *p){
 sws(p);const char *begin=p->p;
 if(*p->p=='"'){
  const char *start=++p->p;size_t decoded=0;
  while(*p->p){
   if(*p->p=='"'){if(p->p[1]!='"')break;p->p++;}
   if(++decoded>TEXT_MAX)return fail(p,SE_NUM);p->p++;
  }
  if(*p->p!='"')return fail(p,SE_PARSE);
  Node n={.kind=N_TEXT,.start=(size_t)(start-p->source),.len=(size_t)(p->p-start)};p->p++;return node(p,n);
 }
 if(stake(p,'(')){uint32_t n=parse_nested(p,1);return n&&stake(p,')')?n:fail(p,SE_PARSE);}
 if(isdigit((unsigned char)*p->p)||*p->p=='.'){
  char *end;double d=strtod(p->p,&end);if(end==p->p)return fail(p,SE_PARSE);
  p->p=end;return node(p,(Node){.kind=N_NUMBER,.number=d});
 }
 if(isalpha((unsigned char)*p->p)||*p->p=='$'||!strncmp(p->p,"#REF!",5)){
  if(*begin!='$'&&*begin!='#'){
   while(isalnum((unsigned char)*p->p)||*p->p=='_'||*p->p=='.')p->p++;
   size_t len=(size_t)(p->p-begin);
   if(stake(p,'(')){
    uint32_t first=0,last=0,nargs=0;
    if(!stake(p,')')){
     do{uint32_t arg=parse_nested(p,1);if(!arg)return 0;
      if(last)at(p->f,last)->next=arg;else first=arg;last=arg;nargs++;
     }while(stake(p,','));
     if(!stake(p,')'))return fail(p,SE_PARSE);
    }
    return node(p,(Node){.kind=N_CALL,.a=first,.b=nargs,.start=(size_t)(begin-p->source),.len=len});
   }
   p->p=begin;
  }
  Node n={.kind=N_REF};int a=coord(p,&n.r0,&n.c0);
  if(a){
   n.r1=n.r0;n.c1=n.c0;
   if(stake(p,':')){
    int b=coord(p,&n.r1,&n.c1);if(!b)return fail(p,SE_PARSE);
    if(a<0||b<0)return node(p,(Node){.kind=N_ERROR,.op=SE_REF});
    n.kind=N_RANGE;
    if(n.r0>n.r1){uint32_t t=n.r0;n.r0=n.r1;n.r1=t;}
    if(n.c0>n.c1){uint32_t t=n.c0;n.c0=n.c1;n.c1=t;}
   }
   return a<0?node(p,(Node){.kind=N_ERROR,.op=SE_REF}):node(p,n);
  }
  p->p=begin;while(isalnum((unsigned char)*p->p)||*p->p=='_'||*p->p=='.'||*p->p=='$')p->p++;
  size_t nlen=(size_t)(p->p-begin);
  if(nlen==4&&toupper((unsigned char)begin[0])=='T'&&toupper((unsigned char)begin[1])=='R'&&toupper((unsigned char)begin[2])=='U'&&toupper((unsigned char)begin[3])=='E')return node(p,(Node){.kind=N_BOOL,.number=1});
  if(nlen==5&&toupper((unsigned char)begin[0])=='F'&&toupper((unsigned char)begin[1])=='A'&&toupper((unsigned char)begin[2])=='L'&&toupper((unsigned char)begin[3])=='S'&&toupper((unsigned char)begin[4])=='E')return node(p,(Node){.kind=N_BOOL});
  return node(p,(Node){.kind=N_ERROR,.op=SE_REF});
 }
 return fail(p,SE_PARSE);
}
/* Precedence mirrors the existing formula language: percent around a power,
   unary sign below power (so -2^2 is -4), power right associative. */
static unsigned precedence(unsigned op){
 switch(op){case '=':case '<':case '>':case OP_LE:case OP_GE:case OP_NE:return 1;
 case '&':return 2;case '+':case '-':return 3;case '*':case '/':return 4;case '%':return 5;case '^':return 6;default:return 0;}
}
static uint32_t parse_expr(Syntax *p,unsigned min){
 sws(p);unsigned c=(unsigned char)*p->p;uint32_t a;
 if(c=='+'||c=='-'){p->p++;uint32_t b=parse_nested(p,5);a=b?node(p,(Node){.kind=N_UNARY,.op=c,.a=b}):0;}
 else a=parse_atom(p);
 if(!a)return 0;
 int compared=0;
 for(;;){
  sws(p);unsigned op=(unsigned char)*p->p,n=1;
  if(op=='<'&&p->p[1]=='='){op=OP_LE;n=2;}else if(op=='>'&&p->p[1]=='='){op=OP_GE;n=2;}else if(op=='<'&&p->p[1]=='>'){op=OP_NE;n=2;}
  unsigned prec=precedence(op);
  if(!prec||prec<min)break;
  if(prec==1&&compared)return fail(p,SE_PARSE);if(prec==1)compared=1;
  p->p+=n;
  if(op=='%'){a=node(p,(Node){.kind=N_UNARY,.op=op,.a=a});if(!a)return 0;continue;}
  uint32_t b=parse_nested(p,op=='^'?5:prec+1);if(!b)return 0;
  a=node(p,(Node){.kind=N_BINARY,.op=op,.a=a,.b=b});if(!a)return 0;
 }
 return a;
}
static struct SheetFormula *formula_parse(const char *input){
 struct SheetFormula *f=calloc(1,sizeof *f);if(!f)return NULL;
 Syntax p={.f=f,.source=input,.p=input+1};f->root=parse_expr(&p,1);sws(&p);
 if(!f->error&&(!f->root||*p.p))f->error=SE_PARSE;
 if(f->error){free(f->nodes);f->nodes=NULL;f->count=f->capacity=f->root=0;}
 else if(f->count<f->capacity){Node *v=realloc(f->nodes,(size_t)f->count*sizeof *v);if(v){f->nodes=v;f->capacity=f->count;}}
 return f;
}
/* Temporary concatenation values live only during evaluation. */
typedef struct FormulaText {struct FormulaText *next;char data[];} FormulaText;
typedef struct {Sheet *s;struct SheetFormula *f;const char *source;unsigned depth;FormulaText *strings;size_t text_bytes;} Eval;
static char *text_alloc(Eval *p,size_t n){
 if(n>TEXT_MAX||n+1+sizeof(FormulaText)>TEXT_TEMP_MAX-p->text_bytes)return NULL;
 size_t bytes=sizeof(FormulaText)+n+1;FormulaText *t=malloc(bytes);
 if(!t)return NULL;t->next=p->strings;p->strings=t;p->text_bytes+=bytes;return t->data;
}
static void text_release(Eval *p){while(p->strings){FormulaText *t=p->strings;p->strings=t->next;free(t);}}
static Sv eval_node(Eval *p,uint32_t id);
static Sv arg(Eval *p,uint32_t *id){if(!*id)return err(SE_PARSE);uint32_t n=*id;*id=at(p->f,n)->next;return eval_node(p,n);}
static int call_name(Eval *p,const Node *n,char *name,size_t size){
 if(n->kind!=N_CALL||n->len>=size)return 0;
 for(size_t i=0;i<n->len;i++)name[i]=(char)toupper((unsigned char)p->source[n->start+i]);name[n->len]=0;return 1;
}
typedef struct {double sum,min,max;size_t count;SvError e;int moments;long double mean,m2;} Aggregate;
static void accumulate(Aggregate *a,Sv v){if(v.type==SV_ERROR){if(!a->e)a->e=v.error;return;}if(v.type!=SV_NUMBER)return;
 if(!a->count||v.number<a->min)a->min=v.number;
 if(!a->count||v.number>a->max)a->max=v.number;a->sum+=v.number;a->count++;
 if(a->moments){long double d=(long double)v.number-a->mean;a->mean+=d/a->count;a->m2+=d*((long double)v.number-a->mean);}}
static void range(Eval *p,Aggregate *a,uint32_t r0,uint32_t c0,uint32_t r1,uint32_t c1){if(r0>r1){uint32_t q=r0;r0=r1;r1=q;}if(c0>c1){uint32_t q=c0;c0=c1;c1=q;}int f;size_t i=locate(p->s,r0,0,&f);for(;i<p->s->count&&p->s->cells[i].row<=r1;i++){SheetCell *c=&p->s->cells[i];
 if(c->col>=c0&&c->col<=c1)accumulate(a,evaluate(p->s,c->row,c->col,p->depth+1));
 if(a->e)break;}}
/* Range-only scalar statistics and matrix functions. They reuse normal cell
   evaluation, invalidation and cycle detection and do not own a second sheet. */
typedef struct {uint32_t r0,c0,r1,c1;} MathRange;
static int math_range(Eval *p,uint32_t id,MathRange *r){
 Node *n=at(p->f,id);if(!n||(n->kind!=N_REF&&n->kind!=N_RANGE))return 0;
 *r=(MathRange){n->r0,n->c0,n->r1,n->c1};return 1;
}
typedef struct {MathRange r;size_t i;} MathIter;
static MathIter math_iter(Sheet *s,MathRange r){int found;MathIter it={r,locate(s,r.r0,0,&found)};return it;}
static const SheetCell *math_peek(Sheet *s,MathIter *it,uint64_t *key){
 while(it->i<s->count){
  const SheetCell *c=s->cells+it->i;
  if(c->row>it->r.r1)break;
  if(c->col>=it->r.c0&&c->col<=it->r.c1){
   *key=(uint64_t)(c->row-it->r.r0)*(it->r.c1-it->r.c0+1)+(c->col-it->r.c0);
   return c;
  }
  it->i++;
 }
 *key=UINT64_MAX;return NULL;
}
static int pair_name(const char *n){return !strcmp(n,"SUMPRODUCT")||!strcmp(n,"CORREL")||!strcmp(n,"PEARSON")||!strcmp(n,"COVAR")||!strcmp(n,"COVARIANCE.S")||!strcmp(n,"COVARIANCE.P")||!strcmp(n,"SLOPE")||!strcmp(n,"INTERCEPT")||!strcmp(n,"RSQ")||!strcmp(n,"FORECAST")||!strcmp(n,"FORECAST.LINEAR");}
static Sv paired_math(Eval *p,const char *name,uint32_t id,unsigned nargs){
 double target=0;int forecast=!strcmp(name,"FORECAST")||!strcmp(name,"FORECAST.LINEAR");
 if(nargs!=(unsigned)(forecast?3:2))return err(SE_PARSE);
 if(forecast){Sv x=numeric(arg(p,&id));if(x.type==SV_ERROR)return x;target=x.number;}
 MathRange a,b;
 if(!math_range(p,id,&a)||!math_range(p,at(p->f,id)->next,&b))return err(SE_PARSE);
 if(a.r1-a.r0!=b.r1-b.r0||a.c1-a.c0!=b.c1-b.c0)return err(SE_VALUE);
 MathIter ia=math_iter(p->s,a),ib=math_iter(p->s,b);
 long double sum=0,mx=0,my=0,vx=0,vy=0,co=0;size_t count=0;
 int product=!strcmp(name,"SUMPRODUCT");
 for(;;){
  uint64_t ka,kb;const SheetCell *x=math_peek(p->s,&ia,&ka),*y=math_peek(p->s,&ib,&kb);
  if(!x&&!y)break;
  Sv v=blank(),w=blank();
  /* Merge positions in the sparse ranges, including unmatched errors;
     never scan billions of empty coordinate pairs. */
  if(x&&ka<=kb){v=evaluate(p->s,x->row,x->col,p->depth+1);ia.i++;}
  if(y&&kb<=ka){w=evaluate(p->s,y->row,y->col,p->depth+1);ib.i++;}
  if(v.type==SV_ERROR)return v;if(w.type==SV_ERROR)return w;
  if(v.type!=SV_NUMBER||w.type!=SV_NUMBER)continue;
  long double X=v.number,Y=w.number;
  if(product){sum+=X*Y;continue;}
  count++;long double dx=X-mx,dy=Y-my;
  mx+=dx/count;my+=dy/count;vx+=dx*(X-mx);vy+=dy*(Y-my);co+=dx*(Y-my);
 }
 if(product)return num((double)sum);
 if(!strcmp(name,"COVAR")||!strcmp(name,"COVARIANCE.P"))return count?num((double)(co/count)):err(SE_DIV0);
 if(!strcmp(name,"COVARIANCE.S"))return count>1?num((double)(co/(count-1))):err(SE_DIV0);
 if(!strcmp(name,"CORREL")||!strcmp(name,"PEARSON")||!strcmp(name,"RSQ")){
  if(count<2||vx<=0||vy<=0)return err(SE_DIV0);
  long double r=co/sqrtl(vx)/sqrtl(vy);if(r>1)r=1;if(r<-1)r=-1;
  return num((double)(!strcmp(name,"RSQ")?r*r:r));
 }
 /* SLOPE, INTERCEPT and FORECAST take known_y first, known_x second. */
 if(count<2||vy<=0)return err(SE_DIV0);
 long double slope=co/vy,intercept=mx-slope*my;
 return num((double)(forecast?intercept+slope*target:!strcmp(name,"SLOPE")?slope:intercept));
}
static Sv small_matrix(const double *v,unsigned n,int inverse,unsigned row,unsigned col){
 /* Only 1x1, 2x2 and 3x3 use this bounded elimination; bigger matrices
    are delegated to LAPACK, rather than growing a second math engine. */
 long double a[3][4]={{0}},det=1;
 for(unsigned i=0;i<n;i++){for(unsigned j=0;j<n;j++)a[i][j]=v[(size_t)j*n+i];a[i][n]=i==col;}
 for(unsigned k=0;k<n;k++){
  unsigned pivot=k;for(unsigned i=k+1;i<n;i++)if(fabsl(a[i][k])>fabsl(a[pivot][k]))pivot=i;
  if(a[pivot][k]==0)return inverse?err(SE_NUM):num(0);
  if(pivot!=k){for(unsigned j=0;j<=n;j++){long double t=a[k][j];a[k][j]=a[pivot][j];a[pivot][j]=t;}det=-det;}
  det*=a[k][k];
  for(unsigned i=k+1;i<n;i++){long double f=a[i][k]/a[k][k];for(unsigned j=k+1;j<=n;j++)a[i][j]-=f*a[k][j];a[i][k]=0;}
 }
 if(!inverse)return num((double)det);
 for(unsigned i=n;i-->0;){for(unsigned j=i+1;j<n;j++)a[i][n]-=a[i][j]*a[j][n];a[i][n]/=a[i][i];}
 return num((double)a[row][n]);
}
static Sv matrix_math(Eval *p,MathRange r,int inverse,unsigned row,unsigned col){
 unsigned n=r.r1-r.r0+1;
 if(n!=r.c1-r.c0+1)return err(SE_VALUE);
 if(inverse&&(row>=n||col>=n))return err(SE_REF);
 if((size_t)n>SIZE_MAX/sizeof(double)/n||(size_t)n*n>p->s->count)return err(SE_VALUE);
 /* Validate all required positions without allocating or opening a backend.
    A missing/nonnumeric cell must remain a value error even without LAPACK. */
 MathIter it=math_iter(p->s,r);size_t total=(size_t)n*n;
 for(size_t i=0;i<total;i++){uint64_t key;const SheetCell *cell=math_peek(p->s,&it,&key);
  if(!cell||key!=i)return err(SE_VALUE);
  Sv v=evaluate(p->s,cell->row,cell->col,p->depth+1);
  if(v.type!=SV_NUMBER)return v.type==SV_ERROR?v:err(SE_VALUE);
  it.i++;
 }
 if(n>3){
#ifdef ARD_LINUX_MATH
  if(!ar_lapack_available())return err(SE_NA);
#else
  return err(SE_NA);
#endif
 }
 double small[9],*a=n<=3?small:malloc((size_t)n*n*sizeof *a);
 if(!a)return err(SE_NUM);
 Sv result=err(SE_NUM);
 it=math_iter(p->s,r);
 for(size_t i=0;i<total;i++){uint64_t key;const SheetCell *cell=math_peek(p->s,&it,&key);
  /* The validation above populated the numeric cache; no cell was mutated. */
  if(!cell||key!=i||cell->state!=2||cell->cache.type!=SV_NUMBER){result=err(SE_VALUE);goto done;}
  a[(i%n)*n+i/n]=cell->cache.number;it.i++;
 }
 if(n<=3)result=small_matrix(a,n,inverse,row,col);
#ifdef ARD_LINUX_MATH
 else{double value=0;int rc=inverse?ar_lapack_inverse_element(a,n,row,col,&value):ar_lapack_det(a,n,&value);result=rc==AR_LAPACK_OK?num(value):err(rc==AR_LAPACK_UNAVAILABLE?SE_NA:SE_NUM);}
#endif
done:
 if(a!=small)free(a);return result;
}
static Sv index_math(Eval *p,uint32_t id,unsigned nargs){
 if(nargs!=3)return err(SE_PARSE);
 Node *first=at(p->f,id);char nm[32];int inv=call_name(p,first,nm,sizeof nm)&&!strcmp(nm,"MINVERSE");
 MathRange r;if(!math_range(p,inv?first->a:id,&r)||(inv&&first->b!=1))return err(SE_PARSE);
 id=first->next;Sv row=numeric(arg(p,&id));if(row.type==SV_ERROR)return row;
 Sv col=numeric(arg(p,&id));if(col.type==SV_ERROR)return col;
 if(row.number<1||row.number>r.r1-r.r0+1||row.number!=floor(row.number)||col.number<1||col.number>r.c1-r.c0+1||col.number!=floor(col.number))return err(SE_REF);
 unsigned rr=(unsigned)row.number-1,cc=(unsigned)col.number-1;
 return inv?matrix_math(p,r,1,rr,cc):evaluate(p->s,r.r0+rr,r.c0+cc,p->depth+1);
}
static Sv function(Eval *p,const Node *call){
 char name[32];if(!call_name(p,call,name,sizeof name))return err(SE_NAME);
 uint32_t id=call->a;unsigned nargs=call->b;
 if(!strcmp(name,"IF")){
  if(nargs!=3)return err(SE_PARSE);Sv cond=numeric(arg(p,&id));if(cond.type==SV_ERROR)return cond;
  return eval_node(p,cond.number!=0?id:at(p->f,id)->next);
 }
 if(!strcmp(name,"AND")||!strcmp(name,"OR")){
  if(!nargs)return err(SE_PARSE);int isand=!strcmp(name,"AND"),truth=isand;
  while(id){Sv v=numeric(arg(p,&id));if(v.type==SV_ERROR)return v;truth=isand?(truth&&v.number!=0):(truth||v.number!=0);}return boolean(truth);
 }
 if(pair_name(name))return paired_math(p,name,id,nargs);
 if(!strcmp(name,"MDETERM")){MathRange r;if(nargs!=1||!math_range(p,id,&r))return err(SE_PARSE);return matrix_math(p,r,0,0,0);}
 if(!strcmp(name,"INDEX"))return index_math(p,id,nargs);
 if(!strcmp(name,"MINVERSE")){MathRange r;return nargs==1&&math_range(p,id,&r)?err(SE_NA):err(SE_PARSE);}
 int stdev=!strcmp(name,"STDEV")||!strcmp(name,"STDEVP")||!strcmp(name,"STDEV.S")||!strcmp(name,"STDEV.P");
 int variance=!strcmp(name,"VAR")||!strcmp(name,"VARP")||!strcmp(name,"VAR.S")||!strcmp(name,"VAR.P");
 int population=!strcmp(name,"VARP")||!strcmp(name,"VAR.P")||!strcmp(name,"STDEVP")||!strcmp(name,"STDEV.P");
 int agg=stdev||variance||!strcmp(name,"SUM")||!strcmp(name,"AVERAGE")||!strcmp(name,"MIN")||!strcmp(name,"MAX")||!strcmp(name,"COUNT");
 if(agg){Aggregate a={.moments=stdev||variance};
  while(id){Node *n=at(p->f,id);if(n->kind==N_RANGE){range(p,&a,n->r0,n->c0,n->r1,n->c1);id=n->next;}
   else{Sv v=arg(p,&id);/* Explicit logical arguments count as numbers; referenced Booleans do not. */
    if(v.type==SV_BOOL&&n->kind!=N_REF)v=numeric(v);accumulate(&a,v);}
   if(a.e)return err(a.e);}
 if(stdev||variance){
  if(a.count<=(size_t)!population)return err(SE_DIV0);
  long double value=a.m2/(a.count-!population);
  if(value<0)value=0;return num((double)(stdev?sqrtl(value):value));
 }
 if(!strcmp(name,"COUNT"))return num((double)a.count);
 if(!strcmp(name,"SUM"))return num(a.sum);
 if(!strcmp(name,"AVERAGE"))return a.count?num(a.sum/(double)a.count):err(SE_DIV0);return num(!strcmp(name,"MIN")?a.min:a.max);}
 if(!strcmp(name,"PI"))return !nargs?num(3.14159265358979323846):err(SE_PARSE);
 if(!strcmp(name,"TRUE")||!strcmp(name,"FALSE"))return !nargs?boolean(!strcmp(name,"TRUE")):err(SE_PARSE);
 if(!strcmp(name,"NORM.DIST")||!strcmp(name,"NORM.S.DIST")){
  int norm=!strcmp(name,"NORM.DIST");if(nargs!=(unsigned)(norm?4:2))return err(SE_PARSE);
  Sv x=numeric(arg(p,&id));if(x.type==SV_ERROR)return x;double mean=0,sd=1;
  if(norm){Sv m=numeric(arg(p,&id));if(m.type==SV_ERROR)return m;Sv z=numeric(arg(p,&id));if(z.type==SV_ERROR)return z;mean=m.number;sd=z.number;if(sd<=0)return err(SE_NUM);}
  Sv cum=numeric(arg(p,&id));if(cum.type==SV_ERROR)return cum;
  long double z=((long double)x.number-mean)/sd;
  return num((double)(cum.number!=0?0.5L*erfcl(-z/1.4142135623730950488L):expl(-z*z/2)/(2.5066282746310005024L*sd)));
 }
 if(!strcmp(name,"ISTEXT")||!strcmp(name,"ISNUMBER")||!strcmp(name,"ISLOGICAL")||!strcmp(name,"ISBLANK")||!strcmp(name,"ISERROR")){
  if(nargs!=1)return err(SE_PARSE);Sv v=arg(p,&id);if(v.type==SV_ERROR&&(v.error==SE_DEPTH||v.error==SE_CYCLE))return v;
  return boolean(!strcmp(name,"ISERROR")?v.type==SV_ERROR:!strcmp(name,"ISTEXT")?v.type==SV_TEXT:!strcmp(name,"ISNUMBER")?v.type==SV_NUMBER:!strcmp(name,"ISLOGICAL")?v.type==SV_BOOL:v.type==SV_BLANK);
 }
 if(nargs<1||nargs>2)return err(SE_PARSE);
 Sv x=numeric(arg(p,&id));if(x.type==SV_ERROR)return x;double a=x.number,b=0;int two=nargs==2;
 if(two){Sv y=numeric(arg(p,&id));if(y.type==SV_ERROR)return y;b=y.number;}
 if(two){if(!strcmp(name,"POWER"))return num(pow(a,b));
 if(!strcmp(name,"MOD")){if(b==0)return err(SE_DIV0);double r=fmod(a,b);if(r!=0&&signbit(r)!=signbit(b))r+=b;return num(r==0?0:r);}
 if(!strcmp(name,"ROUND")){if(b!=trunc(b)||b<-308||b>308)return err(SE_NUM);double q=pow(10,b);
 if(!isfinite(a*q))return err(SE_NUM);return num(round(a*q)/q);}return err(SE_NAME);}
 if(!strcmp(name,"NOT"))return boolean(a==0);
 if(!strcmp(name,"ABS"))return num(fabs(a));
 if(!strcmp(name,"SQRT"))return num(sqrt(a));
 if(!strcmp(name,"SIN"))return num(sin(a));
 if(!strcmp(name,"COS"))return num(cos(a));
 if(!strcmp(name,"TAN"))return num(tan(a));
 if(!strcmp(name,"LN"))return num(log(a));
 if(!strcmp(name,"LOG10"))return num(log10(a));
 if(!strcmp(name,"EXP"))return num(exp(a));
 if(!strcmp(name,"INT"))return num(floor(a));
 if(!strcmp(name,"ROUND"))return num(round(a));
 if(!strcmp(name,"ASIN"))return num(asin(a));
 if(!strcmp(name,"ACOS"))return num(acos(a));
 if(!strcmp(name,"ATAN"))return num(atan(a));
 if(!strcmp(name,"SINH"))return num(sinh(a));
 if(!strcmp(name,"COSH"))return num(cosh(a));
 if(!strcmp(name,"TANH"))return num(tanh(a));
 if(!strcmp(name,"ERF"))return num(erf(a));
 if(!strcmp(name,"ERFC"))return num(erfc(a));
 if(!strcmp(name,"GAMMA"))return num(tgamma(a));
 if(!strcmp(name,"GAMMALN"))return a>0?num(lgamma(a)):err(SE_NUM);
 return err(SE_NAME);
}
static const char *concat_text(Sv v,char *buf,size_t n){
 if(v.type==SV_TEXT)return v.text;if(v.type==SV_BOOL)return v.number?"TRUE":"FALSE";if(v.type==SV_BLANK)return "";
 snprintf(buf,n,"%.15g",v.number);return buf;
}
/* Compare ASCII letters case-insensitively, preserving all UTF-8 bytes;
   locale-aware Unicode collation is a future compatibility layer. */
static unsigned char fold_ascii(unsigned char c){return c>='A'&&c<='Z'?(unsigned char)(c+('a'-'A')):c;}
static int text_compare(const char *a,const char *b){
 while(*a&&fold_ascii((unsigned char)*a)==fold_ascii((unsigned char)*b)){a++;b++;}
 return (int)fold_ascii((unsigned char)*a)-(int)fold_ascii((unsigned char)*b);
}
static int compare(Sv a,Sv b){
 if(a.type==SV_BLANK)a=b.type==SV_TEXT?textval(""):num(0);
 if(b.type==SV_BLANK)b=a.type==SV_TEXT?textval(""):num(0);
 if(a.type==SV_TEXT&&b.type==SV_TEXT)return text_compare(a.text,b.text);
 if(a.type==SV_TEXT)return 1;if(b.type==SV_TEXT)return -1;
 return (a.number>b.number)-(a.number<b.number);
}
static Sv eval_inner(Eval *p,uint32_t id){
 Node *n=at(p->f,id);
 switch(n->kind){
 case N_NUMBER:return num(n->number);
 case N_BOOL:return boolean(n->number!=0);
 case N_ERROR:return err((SvError)n->op);
 case N_REF:return evaluate(p->s,n->r0,n->c0,p->depth);
 case N_RANGE:return err(SE_VALUE);
 case N_TEXT:{
  const char *r=p->source+n->start,*end=r+n->len;size_t len=0;
  for(const char *q=r;q<end;q++){len++;if(*q=='"')q++;}
  char *out=text_alloc(p,len);if(!out)return err(SE_NUM);char *w=out;
  while(r<end){*w++=*r;if(*r++=='"')r++;}*w=0;return textval(out);
 }
 case N_CALL:return function(p,n);
 case N_UNARY:{
  Sv v=numeric(eval_node(p,n->a));if(v.type==SV_ERROR)return v;
  return num(n->op=='-'?-v.number:n->op=='%'?v.number/100:v.number);
 }
 case N_BINARY:{
  Sv a=eval_node(p,n->a);if(a.type==SV_ERROR)return a;
  Sv b=eval_node(p,n->b);if(b.type==SV_ERROR)return b;
  if(n->op=='&'){
   char ab[64],bb[64];const char *x=concat_text(a,ab,sizeof ab),*y=concat_text(b,bb,sizeof bb);
   size_t nx=strlen(x),ny=strlen(y);if(nx>TEXT_MAX||ny>TEXT_MAX-nx)return err(SE_NUM);
   char *out=text_alloc(p,nx+ny);if(!out)return err(SE_NUM);
   memcpy(out,x,nx);memcpy(out+nx,y,ny+1);return textval(out);
  }
  if(precedence(n->op)==1){int x=compare(a,b);return boolean(n->op=='='?x==0:n->op=='<'?x<0:n->op=='>'?x>0:n->op==OP_LE?x<=0:n->op==OP_GE?x>=0:x!=0);}
  a=numeric(a);b=numeric(b);if(a.type==SV_ERROR)return a;if(b.type==SV_ERROR)return b;
  switch(n->op){case '+':return num(a.number+b.number);case '-':return num(a.number-b.number);case '*':return num(a.number*b.number);
  case '/':return b.number==0?err(SE_DIV0):num(a.number/b.number);case '^':return num(pow(a.number,b.number));default:return err(SE_PARSE);}
 }
 }
 return err(SE_PARSE);
}
static Sv eval_node(Eval *p,uint32_t id){
 if(!id)return err(SE_PARSE);if(p->depth>=DEPTH_MAX)return err(SE_DEPTH);
 p->depth++;Sv v=eval_inner(p,id);p->depth--;return v;
}
static Sv evaluate(Sheet *s,uint32_t r,uint32_t c,unsigned depth){
 if(r>=SHEET_ROWS||c>=SHEET_COLS)return err(SE_REF);
 if(depth>=DEPTH_MAX)return err(SE_DEPTH);
 int f;size_t i=locate(s,r,c,&f);
 if(!f)return blank();SheetCell *p=&s->cells[i];
 if(p->state==2)return p->cache;
 if(p->state==1)return err(SE_CYCLE);p->state=1;
 Sv v;const char *t=p->input;
 if(*t=='='){
  if(!p->formula)p->formula=formula_parse(t);
  if(!p->formula)s->dep_failed=1;
  dep_register(s,p);
  Eval q={.s=s,.source=t,.f=p->formula,.depth=depth};
  v=!p->formula?err(SE_NUM):p->formula->error?err(p->formula->error):eval_node(&q,p->formula->root);
  if(v.type==SV_BLANK)v=num(0);
  if(v.type==SV_TEXT){
   size_t n=strlen(v.text);char *copy=n<=TEXT_MAX?malloc(n+1):NULL;
   if(!copy)v=err(SE_NUM);else{memcpy(copy,v.text,n+1);p->text_cache=copy;v=textval(copy);}
  }
  text_release(&q);
 }else{char *end;double d=strtod(t,&end);
 if(end!=t){while(isspace((unsigned char)*end))end++;}v=end!=t&&!*end?num(d):textval(*t=='\''?t+1:t);}
 /* Depth errors depend on traversal root: do not cache them. */
 p->cache=v;p->state=(v.type==SV_ERROR&&v.error==SE_DEPTH)?0:2;return v;
}
Sv sheet_value(Sheet *s,uint32_t r,uint32_t c){s->cached=1;return evaluate(s,r,c,0);}
const char *sheet_error(SvError e){switch(e){case SE_PARSE:return "#PARSE!";case SE_REF:return "#REF!";case SE_DIV0:return "#DIV/0!";case SE_VALUE:return "#VALUE!";case SE_NUM:return "#NUM!";case SE_CYCLE:return "#CYCLE!";case SE_DEPTH:return "#DEPTH!";case SE_NAME:return "#NAME?";case SE_NA:return "#N/A";default:return "#ERR!";}}
void sheet_format(Sheet *s,uint32_t r,uint32_t c,char *out,size_t n){if(!n)return;Sv v=sheet_value(s,r,c);
 if(v.type==SV_NUMBER)snprintf(out,n,"%.10g",v.number);else if(v.type==SV_BOOL)snprintf(out,n,"%s",v.number?"TRUE":"FALSE");else if(v.type==SV_ERROR)snprintf(out,n,"%s",sheet_error(v.error));else if(v.type==SV_TEXT)snprintf(out,n,"%s",v.text);else *out=0;}
void sheet_column(uint32_t col,char *out,size_t n){char rev[16];size_t i=0;
 if(!n)return;
 if(col>=SHEET_COLS){*out=0;return;}uint32_t x=col+1;while(x){x--;rev[i++]=(char)('A'+x%26);x/=26;}size_t k=0;while(i&&k+1<n)out[k++]=rev[--i];out[k]=0;}
