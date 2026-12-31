#include "sheet.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define DEPTH_MAX 128u
static Sv val(SvType t,double n,SvError e){Sv v={t,e,n};return v;}
static Sv err(SvError e){return val(SV_ERROR,0,e);}
static Sv num(double n){return isfinite(n)?val(SV_NUMBER,n,SE_NONE):err(SE_NUM);}
static Sv blank(void){return val(SV_BLANK,0,SE_NONE);}
static Sv numeric(Sv v){return v.type==SV_BLANK?num(0):v.type==SV_TEXT?err(SE_VALUE):v;}
void sheet_init(Sheet *s){memset(s,0,sizeof *s);}
void sheet_free(Sheet *s){for(size_t i=0;i<s->count;i++)free(s->cells[i].input);free(s->cells);sheet_init(s);}
static size_t locate(const Sheet *s,uint32_t r,uint32_t c,int *found){size_t lo=0,hi=s->count;while(lo<hi){size_t m=lo+(hi-lo)/2;const SheetCell *p=&s->cells[m];
 if(p->row<r||(p->row==r&&p->col<c))lo=m+1;else hi=m;}*found=lo<s->count&&s->cells[lo].row==r&&s->cells[lo].col==c;return lo;}
int sheet_set(Sheet *s,uint32_t r,uint32_t c,const char *input){
 if(!s||!input||r>=SHEET_ROWS||c>=SHEET_COLS)return 0;
 int found;size_t i=locate(s,r,c,&found);
 if(found&&!strcmp(input,s->cells[i].input))return 1;
 if(!found&&!*input)return 1;
 if(!*input){free(s->cells[i].input);memmove(s->cells+i,s->cells+i+1,(s->count-i-1)*sizeof *s->cells);s->count--;}
 else{size_t n=strlen(input)+1;char *copy=malloc(n);
 if(!copy)return 0;memcpy(copy,input,n);
 if(found){free(s->cells[i].input);s->cells[i].input=copy;}
 else{if(s->count==s->capacity){size_t cap=s->capacity?s->capacity*2:32;
 if(cap<s->capacity||cap>SIZE_MAX/sizeof *s->cells){free(copy);return 0;}SheetCell *p=realloc(s->cells,cap*sizeof *p);
 if(!p){free(copy);return 0;}s->cells=p;s->capacity=cap;}
 memmove(s->cells+i+1,s->cells+i,(s->count-i)*sizeof *s->cells);s->cells[i]=(SheetCell){.row=r,.col=c,.input=copy};s->count++;}}
 /* First version: invalidate caches globally, evaluate only requested cells. */
 if(s->cached){for(size_t j=0;j<s->count;j++)s->cells[j].state=0;s->cached=0;}
 return 1;
}
const char *sheet_input(const Sheet *s,uint32_t r,uint32_t c){int f;size_t i=locate(s,r,c,&f);return f?s->cells[i].input:"";}
static Sv evaluate(Sheet *,uint32_t,uint32_t,unsigned);
typedef struct {Sheet *s;const char *p;unsigned depth;} Parser;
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
typedef struct {double sum,min,max;size_t count;SvError e;} Aggregate;
static void accumulate(Aggregate *a,Sv v){if(v.type==SV_ERROR){if(!a->e)a->e=v.error;return;}if(v.type!=SV_NUMBER)return;
 if(!a->count||v.number<a->min)a->min=v.number;
 if(!a->count||v.number>a->max)a->max=v.number;a->sum+=v.number;a->count++;}
static void range(Parser *p,Aggregate *a,uint32_t r0,uint32_t c0,uint32_t r1,uint32_t c1){if(r0>r1){uint32_t q=r0;r0=r1;r1=q;}if(c0>c1){uint32_t q=c0;c0=c1;c1=q;}int f;size_t i=locate(p->s,r0,0,&f);for(;i<p->s->count&&p->s->cells[i].row<=r1;i++){SheetCell *c=&p->s->cells[i];
 if(c->col>=c0&&c->col<=c1)accumulate(a,evaluate(p->s,c->row,c->col,p->depth+1));
 if(a->e)break;}}
/* Skip a non-selected IF branch without evaluating cells or arithmetic.
   Delimiters must be balanced; the chosen branch is parsed normally. */
static int skip_branch(Parser *p){unsigned depth=0;int content=0;ws(p);while(*p->p){char c=*p->p;if(!depth&&(c==','||c==')'))return content;if(c=='('){if(depth>=DEPTH_MAX)return 0;depth++;}else if(c==')'){if(!depth)return 0;depth--;}if(!isspace((unsigned char)c))content=1;p->p++;}return 0;}
static Sv function(Parser *p,const char *name){
 if(!strcmp(name,"IF")){Sv cond=numeric(nested(p));if(cond.type==SV_ERROR)return cond;if(!take(p,','))return err(SE_PARSE);Sv v;
  if(cond.number!=0){v=nested(p);if(v.type==SV_ERROR)return v;if(!take(p,',')||!skip_branch(p)||!take(p,')'))return err(SE_PARSE);}
  else{if(!skip_branch(p)||!take(p,','))return err(SE_PARSE);v=nested(p);if(v.type==SV_ERROR)return v;if(!take(p,')'))return err(SE_PARSE);}return v;}
 if(!strcmp(name,"AND")||!strcmp(name,"OR")){int isand=!strcmp(name,"AND"),truth=isand;do{Sv v=numeric(nested(p));if(v.type==SV_ERROR)return v;truth=isand?(truth&&v.number!=0):(truth||v.number!=0);}while(take(p,','));return take(p,')')?num(truth):err(SE_PARSE);}

 int agg=!strcmp(name,"SUM")||!strcmp(name,"AVERAGE")||!strcmp(name,"MIN")||!strcmp(name,"MAX")||!strcmp(name,"COUNT");
 if(agg){Aggregate a={0};
 if(take(p,')'))return !strcmp(name,"AVERAGE")?err(SE_DIV0):num(0);do{const char *begin=p->p;uint32_t r,c,r2,c2;
 if(cell_ref(p,&r,&c)&&take(p,':')){if(!cell_ref(p,&r2,&c2))return err(SE_REF);range(p,&a,r,c,r2,c2);}else{p->p=begin;accumulate(&a,nested(p));}if(a.e)return err(a.e);}while(take(p,','));
 if(!take(p,')'))return err(SE_PARSE);
 if(!strcmp(name,"COUNT"))return num((double)a.count);
 if(!strcmp(name,"SUM"))return num(a.sum);
 if(!strcmp(name,"AVERAGE"))return a.count?num(a.sum/(double)a.count):err(SE_DIV0);return num(!strcmp(name,"MIN")?a.min:a.max);}
 if(!strcmp(name,"PI"))return take(p,')')?num(3.14159265358979323846):err(SE_PARSE);
 Sv x=numeric(nested(p));
 if(x.type==SV_ERROR)return x;double a=x.number,b=0;int two=take(p,',');
 if(two){Sv y=numeric(nested(p));
 if(y.type==SV_ERROR)return y;b=y.number;}if(!take(p,')'))return err(SE_PARSE);
 if(two){if(!strcmp(name,"POWER"))return num(pow(a,b));
 if(!strcmp(name,"MOD"))return b==0?err(SE_DIV0):num(fmod(a,b));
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
 return err(SE_NAME);
}
static Sv primary(Parser *p){
 ws(p);
 if(!strncmp(p->p,"#REF!",5)){p->p+=5;return err(SE_REF);}
 if(take(p,'(')){Sv v=nested(p);
 if(v.type==SV_ERROR)return v;return take(p,')')?v:err(SE_PARSE);}
 if(isdigit((unsigned char)*p->p)||*p->p=='.'){char *end;double d=strtod(p->p,&end);
 if(end==p->p)return err(SE_PARSE);p->p=end;return num(d);}
 if(isalpha((unsigned char)*p->p)||*p->p=='$'){
  /* Function names such as LOG10 also resemble cell references: '(' wins. */
  const char *start=p->p;char name[32];size_t n=0;while(isalnum((unsigned char)*p->p)||*p->p=='_'){if(n+1>=sizeof name)return err(SE_NAME);name[n++]=(char)toupper((unsigned char)*p->p++);}name[n]=0;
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
static Sv expr(Parser *p){Sv a=sum_expr(p);if(a.type==SV_ERROR)return a;ws(p);char op=*p->p;if(op!='='&&op!='<'&&op!='>')return a;p->p++;char next=0;if((*p->p=='='&&op!='=')||(op=='<'&&*p->p=='>'))next=*p->p++;Sv b=sum_expr(p);a=numeric(a);b=numeric(b);if(a.type==SV_ERROR)return a;if(b.type==SV_ERROR)return b;double x=a.number,y=b.number;return num(op=='='?x==y:op=='<'?(next=='='?x<=y:next=='>'?x!=y:x<y):(next=='='?x>=y:x>y));}
static Sv evaluate(Sheet *s,uint32_t r,uint32_t c,unsigned depth){
 if(r>=SHEET_ROWS||c>=SHEET_COLS)return err(SE_REF);
 if(depth>=DEPTH_MAX)return err(SE_DEPTH);
 int f;size_t i=locate(s,r,c,&f);
 if(!f)return blank();SheetCell *p=&s->cells[i];
 if(p->state==2)return p->cache;
 if(p->state==1)return err(SE_CYCLE);p->state=1;
 Sv v;const char *t=p->input;
 if(*t=='='){Parser q={s,t+1,depth};v=expr(&q);ws(&q);
 if(v.type!=SV_ERROR&&*q.p)v=err(SE_PARSE);v=numeric(v);}else{char *end;double d=strtod(t,&end);
 if(end!=t){while(isspace((unsigned char)*end))end++;}v= end!=t&&!*end?num(d):val(SV_TEXT,0,SE_NONE);}
 /* Depth errors depend on traversal root: do not cache them. */
 p->cache=v;p->state=(v.type==SV_ERROR&&v.error==SE_DEPTH)?0:2;return v;
}
Sv sheet_value(Sheet *s,uint32_t r,uint32_t c){s->cached=1;return evaluate(s,r,c,0);}
const char *sheet_error(SvError e){switch(e){case SE_PARSE:return "#PARSE!";case SE_REF:return "#REF!";case SE_DIV0:return "#DIV/0!";case SE_VALUE:return "#VALUE!";case SE_NUM:return "#NUM!";case SE_CYCLE:return "#CYCLE!";case SE_DEPTH:return "#DEPTH!";case SE_NAME:return "#NAME?";default:return "#ERR!";}}
void sheet_format(Sheet *s,uint32_t r,uint32_t c,char *out,size_t n){if(!n)return;Sv v=sheet_value(s,r,c);
 if(v.type==SV_NUMBER)snprintf(out,n,"%.10g",v.number);else if(v.type==SV_ERROR)snprintf(out,n,"%s",sheet_error(v.error));else if(v.type==SV_TEXT)snprintf(out,n,"%s",sheet_input(s,r,c));else *out=0;}
void sheet_column(uint32_t col,char *out,size_t n){char rev[16];size_t i=0;
 if(!n)return;
 if(col>=SHEET_COLS){*out=0;return;}uint32_t x=col+1;while(x){x--;rev[i++]=(char)('A'+x%26);x/=26;}size_t k=0;while(i&&k+1<n)out[k++]=rev[--i];out[k]=0;}
