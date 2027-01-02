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
static Sv blank(void){return val(SV_BLANK,0,SE_NONE);}
static Sv numeric(Sv v){return v.type==SV_BLANK?num(0):v.type==SV_TEXT?err(SE_VALUE):v;}
void sheet_init(Sheet *s){memset(s,0,sizeof *s);}
void sheet_free(Sheet *s){for(size_t i=0;i<s->count;i++){free(s->cells[i].input);free(s->cells[i].text_cache);}free(s->cells);sheet_init(s);}
static size_t locate(const Sheet *s,uint32_t r,uint32_t c,int *found){size_t lo=0,hi=s->count;while(lo<hi){size_t m=lo+(hi-lo)/2;const SheetCell *p=&s->cells[m];
 if(p->row<r||(p->row==r&&p->col<c))lo=m+1;else hi=m;}*found=lo<s->count&&s->cells[lo].row==r&&s->cells[lo].col==c;return lo;}
int sheet_set(Sheet *s,uint32_t r,uint32_t c,const char *input){
 if(!s||!input||r>=SHEET_ROWS||c>=SHEET_COLS)return 0;
 int found;size_t i=locate(s,r,c,&found);
 if(found&&!strcmp(input,s->cells[i].input))return 1;
 if(!found&&!*input)return 1;
 if(!*input){free(s->cells[i].input);free(s->cells[i].text_cache);memmove(s->cells+i,s->cells+i+1,(s->count-i-1)*sizeof *s->cells);s->count--;}
 else{size_t n=strlen(input)+1;char *copy=malloc(n);
 if(!copy)return 0;memcpy(copy,input,n);
 if(found){free(s->cells[i].input);s->cells[i].input=copy;}
 else{if(s->count==s->capacity){size_t cap=s->capacity?s->capacity*2:32;
 if(cap<s->capacity||cap>SIZE_MAX/sizeof *s->cells){free(copy);return 0;}SheetCell *p=realloc(s->cells,cap*sizeof *p);
 if(!p){free(copy);return 0;}s->cells=p;s->capacity=cap;}
 memmove(s->cells+i+1,s->cells+i,(s->count-i)*sizeof *s->cells);s->cells[i]=(SheetCell){.row=r,.col=c,.input=copy};s->count++;}}
 /* First version: invalidate caches globally, evaluate only requested cells. */
 if(s->cached){for(size_t j=0;j<s->count;j++){SheetCell *cell=&s->cells[j];free(cell->text_cache);cell->text_cache=NULL;cell->cache=blank();cell->state=0;}s->cached=0;}
 return 1;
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
/* Expression-local strings are owned by the parser. Only the final text
   result is copied to the cell cache, so recursive reads never alias a
   temporary expression buffer. */
typedef struct FormulaText {struct FormulaText *next;char data[];} FormulaText;
typedef struct {Sheet *s;const char *p;unsigned depth;FormulaText *strings;size_t text_bytes;} Parser;
static char *text_alloc(Parser *p,size_t n){
 if(n>TEXT_MAX||n+1+sizeof(FormulaText)>TEXT_TEMP_MAX-p->text_bytes)return NULL;
 size_t bytes=sizeof(FormulaText)+n+1;FormulaText *t=malloc(bytes);
 if(!t)return NULL;t->next=p->strings;p->strings=t;p->text_bytes+=bytes;return t->data;
}
static void text_release(Parser *p){while(p->strings){FormulaText *t=p->strings;p->strings=t->next;free(t);}}
/* Spreadsheet strings use a doubled quote to encode a literal quote. */
static Sv string_literal(Parser *p){
 const char *start=++p->p,*end=start;size_t n=0;
 while(*end){
  if(*end=='"'){if(end[1]!='"')break;end++;}
  if(++n>TEXT_MAX)return err(SE_NUM);end++;
 }
 if(*end!='"')return err(SE_PARSE);
 char *out=text_alloc(p,n);if(!out)return err(SE_NUM);
 char *w=out;for(const char *r=start;r<end;r++){*w++=*r;if(*r=='"')r++;}
 *w=0;p->p=end+1;return textval(out);
}
static void ws(Parser *p){while(isspace((unsigned char)*p->p))p->p++;}
static int take(Parser *p,char ch){ws(p);
 if(*p->p!=ch)return 0;p->p++;return 1;}
/* $ anchors are accepted for references and preserved by the copy/fill layer. */
static int cell_ref(Parser *p,uint32_t *r,uint32_t *c){
 const char *start=p->p;uint32_t a=0,b=0;ws(p);
 if(*p->p=='$')p->p++;
 if(!isalpha((unsigned char)*p->p)){p->p=start;return 0;}
 while(isalpha((unsigned char)*p->p)){unsigned x=(unsigned)(toupper((unsigned char)*p->p++)-'A'+1);
 if(a>(SHEET_COLS-x)/26){p->p=start;return 0;}a=a*26+x;}
 if(*p->p=='$')p->p++;
 if(!isdigit((unsigned char)*p->p)){p->p=start;return 0;}
 while(isdigit((unsigned char)*p->p)){unsigned x=(unsigned)(*p->p++-'0');
 if(b>(SHEET_ROWS-x)/10){p->p=start;return 0;}b=b*10+x;}
 if(!a||!b||a>SHEET_COLS||b>SHEET_ROWS){p->p=start;return 0;}
 *r=b-1;*c=a-1;return 1;
}
static Sv expr(Parser *p);
static Sv nested(Parser *p){if(p->depth>=DEPTH_MAX)return err(SE_DEPTH);p->depth++;Sv v=expr(p);p->depth--;return v;}
typedef struct {double sum,min,max;size_t count;SvError e;int moments;long double mean,m2;} Aggregate;
static void accumulate(Aggregate *a,Sv v){if(v.type==SV_ERROR){if(!a->e)a->e=v.error;return;}if(v.type!=SV_NUMBER)return;
 if(!a->count||v.number<a->min)a->min=v.number;
 if(!a->count||v.number>a->max)a->max=v.number;a->sum+=v.number;a->count++;
 if(a->moments){long double d=(long double)v.number-a->mean;a->mean+=d/a->count;a->m2+=d*((long double)v.number-a->mean);}}
static void range(Parser *p,Aggregate *a,uint32_t r0,uint32_t c0,uint32_t r1,uint32_t c1){if(r0>r1){uint32_t q=r0;r0=r1;r1=q;}if(c0>c1){uint32_t q=c0;c0=c1;c1=q;}int f;size_t i=locate(p->s,r0,0,&f);for(;i<p->s->count&&p->s->cells[i].row<=r1;i++){SheetCell *c=&p->s->cells[i];
 if(c->col>=c0&&c->col<=c1)accumulate(a,evaluate(p->s,c->row,c->col,p->depth+1));
 if(a->e)break;}}
/* Range-only scalar statistics and matrix functions. They reuse normal cell
   evaluation, invalidation and cycle detection and do not own a second sheet. */
typedef struct {uint32_t r0,c0,r1,c1;} MathRange;
static int math_range(Parser *p,MathRange *r){
 if(!cell_ref(p,&r->r0,&r->c0))return 0;
 r->r1=r->r0;r->c1=r->c0;
 if(take(p,':')&&!cell_ref(p,&r->r1,&r->c1))return 0;
 if(r->r0>r->r1){uint32_t t=r->r0;r->r0=r->r1;r->r1=t;}
 if(r->c0>r->c1){uint32_t t=r->c0;r->c0=r->c1;r->c1=t;}
 return 1;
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
static Sv paired_math(Parser *p,const char *name){
 double target=0;int forecast=!strcmp(name,"FORECAST")||!strcmp(name,"FORECAST.LINEAR");
 if(forecast){Sv x=numeric(nested(p));if(x.type==SV_ERROR)return x;target=x.number;if(!take(p,','))return err(SE_PARSE);}
 MathRange a,b;
 if(!math_range(p,&a)||!take(p,',')||!math_range(p,&b)||!take(p,')'))return err(SE_PARSE);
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
static Sv matrix_math(Parser *p,MathRange r,int inverse,unsigned row,unsigned col){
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
static int matrix_inverse_start(Parser *p){
 const char *save=p->p;ws(p);const char *word="MINVERSE";
 while(*word&&toupper((unsigned char)*p->p)==*word){p->p++;word++;}
 if(!*word&&take(p,'('))return 1;p->p=save;return 0;
}
static Sv index_math(Parser *p){
 int inv=matrix_inverse_start(p);MathRange r;
 if(!math_range(p,&r)||(inv&&!take(p,')'))||!take(p,','))return err(SE_PARSE);
 Sv row=numeric(nested(p));if(row.type==SV_ERROR)return row;if(!take(p,','))return err(SE_PARSE);
 Sv col=numeric(nested(p));if(col.type==SV_ERROR)return col;if(!take(p,')'))return err(SE_PARSE);
 if(row.number<1||row.number>r.r1-r.r0+1||row.number!=floor(row.number)||col.number<1||col.number>r.c1-r.c0+1||col.number!=floor(col.number))return err(SE_REF);
 unsigned rr=(unsigned)row.number-1,cc=(unsigned)col.number-1;
 return inv?matrix_math(p,r,1,rr,cc):evaluate(p->s,r.r0+rr,r.c0+cc,p->depth+1);
}
/* Skip a non-selected IF branch without evaluating cells or arithmetic.
   Delimiters must be balanced; the chosen branch is parsed normally. */
static int skip_branch(Parser *p){unsigned depth=0;int content=0;ws(p);while(*p->p){char c=*p->p;
 if(!depth&&(c==','||c==')'))return content;
 if(c=='"'){p->p++;for(;;){if(!*p->p)return 0;if(*p->p++=='"'){if(*p->p=='"'){p->p++;continue;}break;}}content=1;continue;}
 if(c=='('){if(depth>=DEPTH_MAX)return 0;depth++;}else if(c==')'){if(!depth)return 0;depth--;}if(!isspace((unsigned char)c))content=1;p->p++;}return 0;}
static Sv function(Parser *p,const char *name){
 if(!strcmp(name,"IF")){Sv cond=numeric(nested(p));if(cond.type==SV_ERROR)return cond;if(!take(p,','))return err(SE_PARSE);Sv v;
  if(cond.number!=0){v=nested(p);if(v.type==SV_ERROR)return v;if(!take(p,',')||!skip_branch(p)||!take(p,')'))return err(SE_PARSE);}
  else{if(!skip_branch(p)||!take(p,','))return err(SE_PARSE);v=nested(p);if(v.type==SV_ERROR)return v;if(!take(p,')'))return err(SE_PARSE);}return v;}
 if(!strcmp(name,"AND")||!strcmp(name,"OR")){int isand=!strcmp(name,"AND"),truth=isand;do{Sv v=numeric(nested(p));if(v.type==SV_ERROR)return v;truth=isand?(truth&&v.number!=0):(truth||v.number!=0);}while(take(p,','));return take(p,')')?num(truth):err(SE_PARSE);}

 if(pair_name(name))return paired_math(p,name);
 if(!strcmp(name,"MDETERM")){MathRange r;if(!math_range(p,&r)||!take(p,')'))return err(SE_PARSE);return matrix_math(p,r,0,0,0);}
 if(!strcmp(name,"INDEX"))return index_math(p);
 if(!strcmp(name,"MINVERSE")){MathRange r;return math_range(p,&r)&&take(p,')')?err(SE_NA):err(SE_PARSE);}
 int stdev=!strcmp(name,"STDEV")||!strcmp(name,"STDEVP")||!strcmp(name,"STDEV.S")||!strcmp(name,"STDEV.P");
 int variance=!strcmp(name,"VAR")||!strcmp(name,"VARP")||!strcmp(name,"VAR.S")||!strcmp(name,"VAR.P");
 int population=!strcmp(name,"VARP")||!strcmp(name,"VAR.P")||!strcmp(name,"STDEVP")||!strcmp(name,"STDEV.P");
 int agg=stdev||variance||!strcmp(name,"SUM")||!strcmp(name,"AVERAGE")||!strcmp(name,"MIN")||!strcmp(name,"MAX")||!strcmp(name,"COUNT");
 if(agg){Aggregate a={.moments=stdev||variance};
 if(take(p,')'))return stdev||variance||!strcmp(name,"AVERAGE")?err(SE_DIV0):num(0);do{const char *begin=p->p;uint32_t r,c,r2,c2;
 if(cell_ref(p,&r,&c)&&take(p,':')){if(!cell_ref(p,&r2,&c2))return err(SE_REF);range(p,&a,r,c,r2,c2);}else{p->p=begin;accumulate(&a,nested(p));}if(a.e)return err(a.e);}while(take(p,','));
 if(!take(p,')'))return err(SE_PARSE);
 if(stdev||variance){
  if(a.count<=(size_t)!population)return err(SE_DIV0);
  long double value=a.m2/(a.count-!population);
  if(value<0)value=0;return num((double)(stdev?sqrtl(value):value));
 }
 if(!strcmp(name,"COUNT"))return num((double)a.count);
 if(!strcmp(name,"SUM"))return num(a.sum);
 if(!strcmp(name,"AVERAGE"))return a.count?num(a.sum/(double)a.count):err(SE_DIV0);return num(!strcmp(name,"MIN")?a.min:a.max);}
 if(!strcmp(name,"PI"))return take(p,')')?num(3.14159265358979323846):err(SE_PARSE);
 if(!strcmp(name,"TRUE")||!strcmp(name,"FALSE"))return take(p,')')?num(!strcmp(name,"TRUE")):err(SE_PARSE);
 if(!strcmp(name,"NORM.DIST")||!strcmp(name,"NORM.S.DIST")){
  Sv x=numeric(nested(p));if(x.type==SV_ERROR)return x;double mean=0,sd=1;
  if(!take(p,','))return err(SE_PARSE);
  if(!strcmp(name,"NORM.DIST")){Sv m=numeric(nested(p));if(m.type==SV_ERROR)return m;if(!take(p,','))return err(SE_PARSE);Sv z=numeric(nested(p));if(z.type==SV_ERROR)return z;mean=m.number;sd=z.number;if(sd<=0)return err(SE_NUM);if(!take(p,','))return err(SE_PARSE);}
  Sv cum=numeric(nested(p));if(cum.type==SV_ERROR)return cum;if(!take(p,')'))return err(SE_PARSE);
  long double z=((long double)x.number-mean)/sd;
  return num((double)(cum.number!=0?0.5L*erfcl(-z/1.4142135623730950488L):expl(-z*z/2)/(2.5066282746310005024L*sd)));
 }
 Sv x=numeric(nested(p));
 if(x.type==SV_ERROR)return x;double a=x.number,b=0;int two=take(p,',');
 if(two){Sv y=numeric(nested(p));
 if(y.type==SV_ERROR)return y;b=y.number;}if(!take(p,')'))return err(SE_PARSE);
 if(two){if(!strcmp(name,"POWER"))return num(pow(a,b));
 if(!strcmp(name,"MOD")){if(b==0)return err(SE_DIV0);double r=fmod(a,b);if(r!=0&&signbit(r)!=signbit(b))r+=b;return num(r==0?0:r);}
 if(!strcmp(name,"ROUND")){if(b!=trunc(b)||b<-308||b>308)return err(SE_NUM);double q=pow(10,b);
 if(!isfinite(a*q))return err(SE_NUM);return num(round(a*q)/q);}return err(SE_NAME);}
 if(!strcmp(name,"NOT"))return num(a==0);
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
static Sv primary(Parser *p){
 ws(p);
 if(*p->p=='"')return string_literal(p);
 if(!strncmp(p->p,"#REF!",5)){p->p+=5;return err(SE_REF);}
 if(take(p,'(')){Sv v=nested(p);
 if(v.type==SV_ERROR)return v;return take(p,')')?v:err(SE_PARSE);}
 if(isdigit((unsigned char)*p->p)||*p->p=='.'){char *end;double d=strtod(p->p,&end);
 if(end==p->p)return err(SE_PARSE);p->p=end;return num(d);}
 if(isalpha((unsigned char)*p->p)||*p->p=='$'){
  /* Function names such as LOG10 also resemble cell references: '(' wins. */
  const char *start=p->p;char name[32];size_t n=0;while(isalnum((unsigned char)*p->p)||*p->p=='_'||*p->p=='.'){if(n+1>=sizeof name)return err(SE_NAME);name[n++]=(char)toupper((unsigned char)*p->p++);}name[n]=0;
  if(n&&take(p,'('))return function(p,name);
  p->p=start;uint32_t r,c;
 if(cell_ref(p,&r,&c))return evaluate(p->s,r,c,p->depth+1);return err(SE_REF);
 }
 return err(SE_PARSE);
}
static Sv unary(Parser *p);
static Sv power(Parser *p){Sv a=primary(p);
 if(a.type==SV_ERROR)return a;
 if(take(p,'^')){if(p->depth>=DEPTH_MAX)return err(SE_DEPTH);p->depth++;Sv b=numeric(unary(p));p->depth--;a=numeric(a);
 if(a.type==SV_ERROR)return a;
 if(b.type==SV_ERROR)return b;return num(pow(a.number,b.number));}return a;}
static Sv unary(Parser *p){if(take(p,'+')){if(p->depth>=DEPTH_MAX)return err(SE_DEPTH);p->depth++;Sv v=numeric(unary(p));p->depth--;return v;}if(take(p,'-')){if(p->depth>=DEPTH_MAX)return err(SE_DEPTH);p->depth++;Sv v=numeric(unary(p));p->depth--;return v.type==SV_ERROR?v:num(-v.number);}Sv v=power(p);while(v.type!=SV_ERROR&&take(p,'%')){v=numeric(v);
 if(v.type!=SV_ERROR)v=num(v.number/100);}return v;}
static Sv term(Parser *p){Sv a=unary(p);while(a.type!=SV_ERROR){ws(p);char op=*p->p;
 if(op!='*'&&op!='/')break;p->p++;Sv b=numeric(unary(p));a=numeric(a);
 if(a.type==SV_ERROR)return a;
 if(b.type==SV_ERROR)return b;
 if(op=='/'&&b.number==0)return err(SE_DIV0);a=num(op=='*'?a.number*b.number:a.number/b.number);}return a;}
static Sv sum_expr(Parser *p){Sv a=term(p);while(a.type!=SV_ERROR){ws(p);char op=*p->p;
 if(op!='+'&&op!='-')break;p->p++;Sv b=numeric(term(p));a=numeric(a);
 if(a.type==SV_ERROR)return a;
 if(b.type==SV_ERROR)return b;a=num(op=='+'?a.number+b.number:a.number-b.number);}return a;}
static const char *concat_text(Sv v,char *buf,size_t n){
 if(v.type==SV_TEXT)return v.text;if(v.type==SV_BLANK)return "";
 snprintf(buf,n,"%.15g",v.number);return buf;
}
static Sv concat_expr(Parser *p){
 Sv a=sum_expr(p);
 while(a.type!=SV_ERROR&&take(p,'&')){
  Sv b=sum_expr(p);if(b.type==SV_ERROR)return b;
  char ab[64],bb[64];const char *x=concat_text(a,ab,sizeof ab),*y=concat_text(b,bb,sizeof bb);
  size_t nx=strlen(x),ny=strlen(y);if(nx>TEXT_MAX||ny>TEXT_MAX-nx)return err(SE_NUM);
  char *out=text_alloc(p,nx+ny);if(!out)return err(SE_NUM);
  memcpy(out,x,nx);memcpy(out+nx,y,ny+1);a=textval(out);
 }
 return a;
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
static Sv expr(Parser *p){Sv a=concat_expr(p);if(a.type==SV_ERROR)return a;ws(p);char op=*p->p;if(op!='='&&op!='<'&&op!='>')return a;p->p++;char next=0;if((*p->p=='='&&op!='=')||(op=='<'&&*p->p=='>'))next=*p->p++;
 Sv b=concat_expr(p);if(b.type==SV_ERROR)return b;int x=compare(a,b);
 return num(op=='='?x==0:op=='<'?(next=='='?x<=0:next=='>'?x!=0:x<0):(next=='='?x>=0:x>0));}
static Sv evaluate(Sheet *s,uint32_t r,uint32_t c,unsigned depth){
 if(r>=SHEET_ROWS||c>=SHEET_COLS)return err(SE_REF);
 if(depth>=DEPTH_MAX)return err(SE_DEPTH);
 int f;size_t i=locate(s,r,c,&f);
 if(!f)return blank();SheetCell *p=&s->cells[i];
 if(p->state==2)return p->cache;
 if(p->state==1)return err(SE_CYCLE);p->state=1;
 Sv v;const char *t=p->input;
 if(*t=='='){
  Parser q={.s=s,.p=t+1,.depth=depth};v=expr(&q);ws(&q);
  if(v.type!=SV_ERROR&&*q.p)v=err(SE_PARSE);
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
 if(v.type==SV_NUMBER)snprintf(out,n,"%.10g",v.number);else if(v.type==SV_ERROR)snprintf(out,n,"%s",sheet_error(v.error));else if(v.type==SV_TEXT)snprintf(out,n,"%s",v.text);else *out=0;}
void sheet_column(uint32_t col,char *out,size_t n){char rev[16];size_t i=0;
 if(!n)return;
 if(col>=SHEET_COLS){*out=0;return;}uint32_t x=col+1;while(x){x--;rev[i++]=(char)('A'+x%26);x/=26;}size_t k=0;while(i&&k+1<n)out[k++]=rev[--i];out[k]=0;}
