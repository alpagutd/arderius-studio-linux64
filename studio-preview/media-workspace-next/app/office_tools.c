#include "office_tools.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static int wordch(unsigned char c){return isalnum(c)||c=='_'||c>=128;}
ArWordStats ar_word_stats(const char *s){ArWordStats v={0};int in=0,paragraph=0;v.lines=1;for(;*s;s++){unsigned char c=(unsigned char)*s;if((c&0xc0)!=0x80)v.characters++;if(wordch(c)){if(!in)v.words++;in=1;}else in=0;if(c=='\n'){v.lines++;paragraph=0;}else if(!isspace(c)&&!paragraph){v.paragraphs++;paragraph=1;}}return v;}
static int equal_at(const char *s,const char *q,size_t n,int cs){for(size_t i=0;i<n;i++){unsigned char a=(unsigned char)s[i],b=(unsigned char)q[i];if(cs?a!=b:tolower(a)!=tolower(b))return 0;}return 1;}
static int find_from(const char *s,size_t n,const char *q,size_t k,size_t start,int cs,int whole,size_t *at){if(!at||!k||k>n||start>n-k)return 0;for(size_t i=start;i<=n-k;i++){if(whole&&((i&&wordch((unsigned char)s[i-1]))||wordch((unsigned char)s[i+k])))continue;if(equal_at(s+i,q,k,cs)){*at=i;return 1;}}return 0;}
int ar_word_find(const char *s,const char *q,size_t start,int cs,int whole,size_t *at){return find_from(s,strlen(s),q,strlen(q),start,cs,whole,at);}
char *ar_word_replace_all(const char *s,const char *q,const char *rep,int cs,int whole,size_t *count){size_t n=strlen(s),k=strlen(q),m=strlen(rep),at=0,p=0,num=0,out=n;if(count)*count=0;if(!k)return NULL;
 while(find_from(s,n,q,k,p,cs,whole,&at)){if(m>k&&m-k>SIZE_MAX-out-1)return NULL;out=out-k+m;p=at+k;num++;}
 char *r=malloc(out+1);if(!r)return NULL;p=0;size_t w=0;
 while(find_from(s,n,q,k,p,cs,whole,&at)){memcpy(r+w,s+p,at-p);w+=at-p;memcpy(r+w,rep,m);w+=m;p=at+k;}memcpy(r+w,s+p,n-p+1);if(count)*count=num;return r;
}
static int valid(ArCellRange a){return a.r0<=a.r1&&a.c0<=a.c1&&a.r1<SHEET_ROWS&&a.c1<SHEET_COLS;}
static int contains(ArCellRange a,uint32_t r,uint32_t c){return r>=a.r0&&r<=a.r1&&c>=a.c0&&c<=a.c1;}
ArRangeStats ar_sheet_stats(Sheet *s,ArCellRange a){ArRangeStats t={0};if(!valid(a))return t;for(size_t i=0;i<s->count;i++){const SheetCell *c=s->cells+i;if(!contains(a,c->row,c->col))continue;t.filled++;Sv x=sheet_value(s,c->row,c->col);if(x.type==SV_ERROR)t.errors++;if(x.type!=SV_NUMBER)continue;if(!t.numbers||x.number<t.min)t.min=x.number;if(!t.numbers||x.number>t.max)t.max=x.number;t.numbers++;t.total+=x.number;}return t;}
/* Absolute references preserve their axis; relative references follow the
   copied formula. Function identifiers and scientific exponents are untouched. */
static int reference(const char *s,const char **end,uint32_t *r,uint32_t *c,int *ar,int *ac){
 const char *p=s;*ac=*p=='$';if(*ac)p++;uint32_t col=0,row=0;
 if(!isalpha((unsigned char)*p))return 0;
 while(isalpha((unsigned char)*p)){unsigned x=(unsigned)(toupper((unsigned char)*p++)-'A'+1);if(x<1||x>26||col>(SHEET_COLS-x)/26)return 0;col=col*26+x;}
 *ar=*p=='$';if(*ar)p++;if(!isdigit((unsigned char)*p))return 0;
 while(isdigit((unsigned char)*p)){unsigned x=(unsigned)(*p++-'0');if(row>(SHEET_ROWS-x)/10)return 0;row=row*10+x;}
 if(!row||!col||wordch((unsigned char)*p)||*p=='$')return 0;
 const char *z=p;while(isspace((unsigned char)*z))z++;if(*z=='(')return 0;
 *end=p;*r=row-1;*c=col-1;return 1;
}
int ar_cell_address(const char *s,uint32_t *r,uint32_t *c){const char *e;int a,b;while(isspace((unsigned char)*s))s++;if(!reference(s,&e,r,c,&a,&b))return 0;while(isspace((unsigned char)*e))e++;return !*e;}
static int append(char **out,size_t *n,size_t *cap,const char *s,size_t len){if(len>SIZE_MAX-*n-1)return 0;if(*n+len+1>*cap){size_t c=*cap?*cap:64;while(c<*n+len+1){if(c>SIZE_MAX/2){c=*n+len+1;break;}c*=2;}char *p=realloc(*out,c);if(!p)return 0;*out=p;*cap=c;}memcpy(*out+*n,s,len);*n+=len;(*out)[*n]=0;return 1;}
char *ar_formula_shift(const char *s,int64_t dr,int64_t dc){
 char *out=NULL;size_t n=0,cap=0;if(*s!='='){if(!append(&out,&n,&cap,s,strlen(s)))return NULL;return out;}
 const char *p=s;while(*p){const char *e;uint32_t r,c;int ar,ac;char b[40];size_t k;
 /* References inside quoted formula strings are literal characters. */
 if(*p=='"'){const char *start=p++;while(*p){if(*p++=='"'){if(*p=='"'){p++;continue;}break;}}if(!append(&out,&n,&cap,start,(size_t)(p-start)))goto bad;continue;}
 if((p==s||(!wordch((unsigned char)p[-1])&&p[-1]!='.'&&p[-1]!='$'))&&reference(p,&e,&r,&c,&ar,&ac)){
 int64_t rr=(int64_t)r+(ar?0:dr),cc=(int64_t)c+(ac?0:dc);if(rr<0||rr>=SHEET_ROWS||cc<0||cc>=SHEET_COLS){strcpy(b,"#REF!");}else{char col[16];sheet_column((uint32_t)cc,col,sizeof col);snprintf(b,sizeof b,"%s%s%s%lu",ac?"$":"",col,ar?"$":"",(unsigned long)rr+1);}k=strlen(b);if(!append(&out,&n,&cap,b,k))goto bad;p=e;
 }else{if(!append(&out,&n,&cap,p,1))goto bad;p++;}}
 return out;
 bad:free(out);return NULL;
}
void ar_sheet_clip_free(ArSheetClip *c){sheet_free(&c->contents);c->rows=c->cols=c->row=c->col=0;}
int ar_sheet_copy(ArSheetClip *clip,const Sheet *s,ArCellRange a){if(!valid(a))return 0;ArSheetClip next={a.r1-a.r0+1,a.c1-a.c0+1,a.r0,a.c0,{0}};for(size_t i=0;i<s->count;i++){const SheetCell *c=s->cells+i;if(contains(a,c->row,c->col)&&!sheet_set(&next.contents,c->row,c->col,c->input)){ar_sheet_clip_free(&next);return 0;}}/* Keep original coordinates for reference translation. */ar_sheet_clip_free(clip);*clip=next;return 1;}
typedef struct {ArCellEdit *items;size_t n,cap;} EditList;
static void edits_free(EditList *l){for(size_t i=0;i<l->n;i++)free((char *)l->items[i].text);free(l->items);}
static int edit_add(EditList *l,uint32_t r,uint32_t c,const char *s,int64_t dr,int64_t dc){
 char *p=ar_formula_shift(s,dr,dc);if(!p)return 0;
 if(l->n==l->cap){size_t k=l->cap?l->cap*2:32;if(k<l->cap||k>SIZE_MAX/sizeof *l->items){free(p);return 0;}ArCellEdit *v=realloc(l->items,k*sizeof *v);if(!v){free(p);return 0;}l->items=v;l->cap=k;}l->items[l->n++]=(ArCellEdit){r,c,p};return 1;
}
int ar_sheet_clear(PageDoc *d,ArHistory *h,ArCellRange a){if(!valid(a))return 0;EditList l={0};int ok=1;for(size_t i=0;i<d->data.sheet.count&&ok;i++){SheetCell *c=d->data.sheet.cells+i;if(contains(a,c->row,c->col))ok=edit_add(&l,c->row,c->col,"",0,0);}if(ok)ok=change_cells(d,h,l.items,l.n);edits_free(&l);return ok;}
int ar_sheet_paste(PageDoc *d,ArHistory *h,const ArSheetClip *clip,uint32_t row,uint32_t col){
 if(!clip->rows||!clip->cols||row>=SHEET_ROWS||col>=SHEET_COLS||clip->rows>SHEET_ROWS-row||clip->cols>SHEET_COLS-col)return 0;
 ArCellRange a={row,col,row+clip->rows-1,col+clip->cols-1};int64_t dr=(int64_t)row-clip->row,dc=(int64_t)col-clip->col;EditList l={0};int ok=1;
 /* Clear only populated targets whose source is blank. */
 for(size_t i=0;i<d->data.sheet.count&&ok;i++){const SheetCell *c=d->data.sheet.cells+i;if(contains(a,c->row,c->col)&&!*sheet_input(&clip->contents,c->row-row+clip->row,c->col-col+clip->col))ok=edit_add(&l,c->row,c->col,"",0,0);}
 for(size_t i=0;i<clip->contents.count&&ok;i++){const SheetCell *c=clip->contents.cells+i;ok=edit_add(&l,(uint32_t)((int64_t)c->row+dr),(uint32_t)((int64_t)c->col+dc),c->input,dr,dc);}
 if(ok)ok=change_cells(d,h,l.items,l.n);edits_free(&l);return ok;
}
int ar_sheet_fill(PageDoc *d,ArHistory *h,ArCellRange a,int right){
 if(!valid(a))return 0;EditList l={0};int ok=1;Sheet *s=&d->data.sheet;
 /* Only existing target cells need erasing when the seed is blank. */
 for(size_t i=0;i<s->count&&ok;i++){const SheetCell *c=s->cells+i;if(!contains(a,c->row,c->col))continue;uint32_t r=right?c->row:a.r0,k=right?a.c0:c->col;if(!*sheet_input(s,r,k))ok=edit_add(&l,c->row,c->col,"",0,0);}
 for(size_t i=0;i<s->count&&ok;i++){const SheetCell *c=s->cells+i;if(!contains(a,c->row,c->col)||(right?c->col!=a.c0:c->row!=a.r0))continue;
  for(uint32_t j=1;j<=(right?a.c1-a.c0:a.r1-a.r0)&&ok;j++)ok=edit_add(&l,c->row+(right?0:j),c->col+(right?j:0),c->input,right?0:j,right?j:0);
 }
 if(ok)ok=change_cells(d,h,l.items,l.n);edits_free(&l);return ok;
}

#include "../core/fileio.h"
/* A UTF-8 BOM is a transport prefix, not cell/document content. */
static int skip_utf8_bom(ArFile *f){
 int a=ar_fgetc(f);if(a==0xef){int b=ar_fgetc(f),c=ar_fgetc(f);if(b==0xbb&&c==0xbf)return 1;}
 return !ar_ferror(f)&&!ar_fseek(f,0,SEEK_SET);
}
static int csv_store(Sheet *s,uint32_t row,uint32_t col,const char *value,size_t len,int was_quoted){
 if(!len)return 1;
 /* Keep legacy unquoted formulas. A quoted formula is literal CSV text. */
 if(!sheet_import_text_marker(value)&&!(was_quoted&&*value=='='))return sheet_set(s,row,col,value);
 if(len>SIZE_MAX-2)return 0;char *escaped=malloc(len+2);if(!escaped)return 0;
 escaped[0]='\'';memcpy(escaped+1,value,len+1);int ok=sheet_set(s,row,col,escaped);free(escaped);return ok;
}
/* Load into a temporary sparse sheet: malformed input never replaces a document.
   RFC-style quoted commas, doubled quotes, CRLF, and multiline fields. */
int ar_csv_load(Sheet *out,const char *path){
 ArFile *f=ar_fopen(path,"rb");if(!f)return 0;Sheet s;sheet_init(&s);char *field=NULL;size_t len=0,cap=0;uint32_t r=0,c=0;int quoted=0,closed=0,started=0,ok=skip_utf8_bom(f),ch,record=0;
 while(ok&&(ch=ar_fgetc(f))!=EOF){
  if(ch==0){ok=0;break;}
  if(quoted){if(ch=='"'){quoted=0;closed=1;}else{char b=(char)ch;ok=append(&field,&len,&cap,&b,1);}continue;}
  if(closed&&ch=='"'){char b='"';ok=append(&field,&len,&cap,&b,1);quoted=1;closed=0;continue;}
  if(ch=='"'&&!started&&!closed){quoted=1;started=record=1;continue;}
  if(ch==','||ch=='\n'||ch=='\r'){
   if(r>=SHEET_ROWS||c>=SHEET_COLS){ok=0;break;}
   if(len)ok=csv_store(&s,r,c,field,len,closed);
   len=0;if(field)field[0]=0;started=closed=0;
   if(ch==','){c++;record=1;}else{r++;c=0;record=0;if(ch=='\r'){int next=ar_fgetc(f);if(next!=EOF&&next!='\n'){if(ar_fseek(f,-1,SEEK_CUR))ok=0;}}}continue;
  }
  if(closed||ch=='"'){ok=0;break;}
  started=record=1;char b=(char)ch;ok=append(&field,&len,&cap,&b,1);
 }
 if(quoted||ar_ferror(f))ok=0;
 if(ok&&(record||started||closed||len)){if(r>=SHEET_ROWS||c>=SHEET_COLS)ok=0;else if(len)ok=csv_store(&s,r,c,field,len,closed);}
 free(field);if(ar_fclose(f))ok=0;if(!ok){sheet_free(&s);ar_io_fail("Malformed CSV or insufficient memory");return 0;}sheet_free(out);*out=s;return 1;
}
static int csv_field(ArFile *f,const char *s,int force_quote){int quote=force_quote||strpbrk(s,",\"\r\n")!=NULL;if(quote&&ar_fputc('"',f)==EOF)return 0;for(;*s;s++){if(*s=='"'&&ar_fputc('"',f)==EOF)return 0;if(ar_fputc((unsigned char)*s,f)==EOF)return 0;}return !quote||ar_fputc('"',f)!=EOF;}
int ar_csv_export(Sheet *s,const char *path){
 ArFile *f=ar_stage_open(path,0);if(!f)return 0;int ok=1;uint32_t maxr=0,maxc=0;for(size_t i=0;i<s->count;i++){SheetCell *p=s->cells+i;if(p->row>maxr)maxr=p->row;if(p->col>maxc)maxc=p->col;}
 /* CSV is rectangular. Stream empty spans in chunks without allocating a dense grid. */
 char commas[4096];memset(commas,',',sizeof commas);size_t index=0;
 for(uint32_t r=0;r<=maxr&&ok;r++){uint32_t col=0;while(index<s->count&&s->cells[index].row==r&&ok){SheetCell *cell=s->cells+index++;uint32_t target=cell->col;
  while(col<target&&ok){size_t n=target-col;if(n>sizeof commas)n=sizeof commas;ok=ar_fwrite(commas,1,n,f)==n;col+=(uint32_t)n;}
  Sv v=sheet_value(s,r,target);char b[64];const char *t=cell->input;
  /* Preserve the original spelling of numeric literals; compute formula values.
     For formula results prefer concise decimals which round-trip as a double. */
  if(v.type==SV_NUMBER&&*t=='='){for(int digits=15;digits<=17;digits++){snprintf(b,sizeof b,"%.*g",digits,v.number);if(strtod(b,NULL)==v.number)break;}if(sheet_import_text_marker(b))snprintf(b,sizeof b,"%.16e",v.number);t=b;}
  else if(v.type==SV_BOOL)t=v.number?"TRUE":"FALSE";
  else if(v.type==SV_ERROR)t=sheet_error(v.error);
  else if(v.type==SV_TEXT)t=sheet_text_value(s,r,target);
  if(ok)ok=csv_field(f,t,v.type==SV_TEXT&&*t=='=');
 }while(col<maxc&&ok){size_t n=maxc-col;if(n>sizeof commas)n=sizeof commas;ok=ar_fwrite(commas,1,n,f)==n;col+=(uint32_t)n;}if(ok)ok=ar_fputs("\r\n",f)>=0;}
 return ar_stage_finish(f,path,ok,0);
}
char *ar_text_load(const char *path){ArFile *f=ar_fopen(path,"rb");if(!f)return NULL;char *out=NULL;size_t n=0,cap=0;int ok=skip_utf8_bom(f),ch;
 while(ok&&(ch=ar_fgetc(f))!=EOF){if(!ch){ok=0;break;}if(ch=='\r'){char b='\n';ok=append(&out,&n,&cap,&b,1);int next=ar_fgetc(f);if(next!=EOF&&next!='\n')if(ar_fseek(f,-1,SEEK_CUR))ok=0;}else{char b=(char)ch;ok=append(&out,&n,&cap,&b,1);}}
 if(ar_ferror(f))ok=0;if(ar_fclose(f))ok=0;if(ok&&!out)ok=append(&out,&n,&cap,"",0);if(!ok){free(out);ar_io_fail("Invalid text or insufficient memory");return NULL;}return out;
}
int ar_text_export(const char *s,const char *path){ArFile *f=ar_stage_open(path,0);if(!f)return 0;size_t n=strlen(s);return ar_stage_finish(f,path,ar_fwrite(s,1,n,f)==n,0);}
