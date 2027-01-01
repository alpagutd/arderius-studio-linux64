#define _POSIX_C_SOURCE 200809L
#include "debug_model.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
static char *copy(const char *s){return strdup(s?s:"");}
static void free_row(ArDebugRow *r){free(r->name);free(r->value);free(r->path);}
void ar_debug_list_clear(ArDebugList *l){for(size_t i=0;i<l->count;i++)free_row(l->rows+i);free(l->rows);memset(l,0,sizeof *l);}
void ar_debug_row_remove(ArDebugList *l,size_t i){if(i>=l->count)return;free_row(l->rows+i);memmove(l->rows+i,l->rows+i+1,(l->count-i-1)*sizeof *l->rows);l->count--;}
int ar_debug_row_add(ArDebugList *l,const char *n,const char *v,const char *p,size_t line){
 ArDebugRow r={copy(n),copy(v),copy(p),line};if(!r.name||!r.value||!r.path){free_row(&r);return 0;}
 if(l->count==l->capacity){size_t cap=l->capacity?l->capacity*2:16;if(cap<l->capacity||cap>SIZE_MAX/sizeof r){free_row(&r);return 0;}void *q=realloc(l->rows,cap*sizeof r);if(!q){free_row(&r);return 0;}l->rows=q;l->capacity=cap;}
 l->rows[l->count++]=r;return 1;
}
int ar_debug_row_value(ArDebugRow *r,const char *s){char *v=copy(s);if(!v)return 0;free(r->value);r->value=v;return 1;}
void ar_debug_model_reset(ArDebugModel *m){free(m->path);free(m->reason);free(m->function);m->path=m->reason=m->function=NULL;m->line=0;m->selected_frame=0;m->state=ARD_DBG_IDLE;m->exit_known=m->exit_code=0;m->revision++;m->stop_revision++;ar_debug_list_clear(&m->locals);ar_debug_list_clear(&m->stack);ar_debug_list_clear(&m->trace);ar_debug_list_clear(&m->memory);ar_debug_list_clear(&m->registers);ar_debug_list_clear(&m->register_names);ar_debug_list_clear(&m->threads);for(size_t i=0;i<m->watches.count;i++)ar_debug_row_value(m->watches.rows+i,"Not evaluated");}
void ar_debug_model_clear(ArDebugModel *m){ar_debug_model_reset(m);ar_debug_list_clear(&m->watches);ar_debug_list_clear(&m->breakpoints);}
char *ar_debug_quote(const char *s){size_t n=strlen(s);if(n>(SIZE_MAX-3)/4)return NULL;char *o=malloc(4*n+3);if(!o)return NULL;char *d=o;*d++='"';for(const unsigned char *p=(const unsigned char *)s;*p;p++){if(*p=='"'||*p=='\\'){*d++='\\';*d++=(char)*p;}else if(*p<32||*p==127){snprintf(d,5,"\\%03o",*p);d+=4;}else *d++=(char)*p;}*d++='"';*d=0;return o;}
/* MI strings are decoded as data, not C or shell commands. */
static const char *skip_string(const char *p,const char *e){if(p>=e||*p!='"')return p;for(++p;p<e;p++){if(*p=='\\'&&p+1<e){p++;continue;}if(*p=='"')return p+1;}return e;}
static const char *skip_value(const char *p,const char *e){if(p>=e)return e;if(*p=='"')return skip_string(p,e);if(*p=='{'||*p=='['){size_t depth=0;for(;p<e;p++){if(*p=='"'){p=skip_string(p,e)-1;continue;}if(*p=='{'||*p=='[')depth++;else if(*p=='}'||*p==']'){if(!--depth)return p+1;}}return e;}while(p<e&&*p!=','&&*p!='}'&&*p!=']')p++;return p;}
static const char *find(const char *p,const char *e,const char *key,const char **end){size_t n=strlen(key);while(p<e){if(*p==','||*p=='{'||*p=='['||isspace((unsigned char)*p)){p++;continue;}const char *a=p;while(p<e&&(isalnum((unsigned char)*p)||*p=='_'||*p=='-'))p++;if(p<e&&*p=='='){const char *v=p+1,*z=skip_value(v,e);if((size_t)(p-a)==n&&!memcmp(a,key,n)){*end=z;return v;}p=z;}else{const char *z=skip_value(a,e);p=z>a?z:a+1;}}return NULL;}
static char *decode(const char *p,const char *e){if(!p)return copy("");if(p==e||*p!='"')return strndup(p,(size_t)(e-p));char *s=malloc((size_t)(e-p)+1);if(!s)return NULL;char *d=s;for(p++;p<e&&*p!='"';p++){unsigned char v=(unsigned char)*p;if(v=='\\'&&p+1<e){v=(unsigned char)*++p;if(v>='0'&&v<='7'){unsigned x=v-'0';for(int i=0;i<2&&p+1<e&&p[1]>='0'&&p[1]<='7';i++)x=x*8+*++p-'0';v=(unsigned char)x;}else if(v=='n'||v=='r'||v=='t')v=' ';}*d++=v<32?' ':v;}*d=0;return s;}
static char *field(const char *p,const char *e,const char *k){const char *z=NULL,*a=find(p,e,k,&z);return decode(a,z);}
static void replace(char **d,char *v){if(v){free(*d);*d=v;}}
static void frame(ArDebugModel *m,const char *p,const char *e){char *f=field(p,e,"fullname");if(f&&!*f){free(f);f=field(p,e,"file");}replace(&m->path,f);replace(&m->function,field(p,e,"func"));char *n=field(p,e,"line");m->line=n?strtoul(n,NULL,10):0;free(n);}
static int records(ArDebugList *out,const char *p,const char *e,int stack){
 ArDebugList l={0};if(!p||*p!='[')return 0;for(p++;p<e&&*p!=']';){
  if(*p=='{' ){const char *z=skip_value(p,e);char *n=field(p,z,stack?"func":"name"),*v=field(p,z,stack?"level":"value"),*f=stack?field(p,z,"fullname"):copy(""),*line=stack?field(p,z,"line"):copy("");
   if(stack&&f&&!*f){free(f);f=field(p,z,"file");}int ok=n&&v&&f&&line&&ar_debug_row_add(&l,n,v,f,strtoul(line,NULL,10));free(n);free(v);free(f);free(line);if(!ok){ar_debug_list_clear(&l);return 0;}p=z;
  }else if(*p==','||isspace((unsigned char)*p))p++;else if(e-p>=6&&!memcmp(p,"frame=",6))p+=6;else{ar_debug_list_clear(&l);return 0;}
 }ar_debug_list_clear(out);*out=l;return 1;
}
/* Native GDB inspection records use the same MI parser, never a shell. */
static int native_records(ArDebugModel *m,const char *p,const char *e,const char *kind){
 ArDebugList l={0};if(!p||*p!='[')return 0;int ok=1;
 for(p++;p<e&&*p!=']'&&ok;){
  if(*p==','||isspace((unsigned char)*p)){p++;continue;}
  if(!strcmp(kind,"register-names")&&*p=='"'){
   const char *z=skip_string(p,e);char *n=decode(p,z);ok=n&&ar_debug_row_add(&l,n,"","",l.count);free(n);p=z;continue;}
  if(*p!='{'){ok=0;break;}
  const char *z=skip_value(p,e);
  if(!strcmp(kind,"register-values")){
   char *number=field(p,z,"number"),*v=field(p,z,"value");size_t i=number?strtoul(number,NULL,10):SIZE_MAX;
   const char *name=i<m->register_names.count&&*m->register_names.rows[i].name?m->register_names.rows[i].name:number;
   ok=number&&v&&ar_debug_row_add(&l,name,v,"",i);free(number);free(v);
  }else if(!strcmp(kind,"threads")){
   char *id=field(p,z,"id"),*state=field(p,z,"state"),*name=field(p,z,"name");
   char *v=malloc((state?strlen(state):0)+(name?strlen(name):0)+4);if(v)snprintf(v,(state?strlen(state):0)+(name?strlen(name):0)+4,"%s %s",state?state:"",name?name:"");
   ok=id&&v&&ar_debug_row_add(&l,id,v,"",0);free(id);free(state);free(name);free(v);
  }else{
   char *a=field(p,z,"begin"),*v=field(p,z,"contents");if(!a||!v){free(a);free(v);ok=0;break;}
   unsigned long long addr=strtoull(a,NULL,0);size_t n=strlen(v);
   for(size_t i=0;i<n&&ok;i+=32){char address[40],hex[64];snprintf(address,sizeof address,"0x%llx",addr+i/2);
    size_t j=0,k=0;for(;i+j<n&&j<32;j++){if(j&&j%2==0)hex[k++]=' ';hex[k++]=v[i+j];}hex[k]=0;
    ok=ar_debug_row_add(&l,address,hex,"",0);
   }free(a);free(v);
  }p=z;
 }
 if(!ok){ar_debug_list_clear(&l);return 0;}
 ArDebugList *target=!strcmp(kind,"register-names")?&m->register_names:!strcmp(kind,"register-values")?&m->registers:!strcmp(kind,"threads")?&m->threads:&m->memory;
 ar_debug_list_clear(target);*target=l;return 1;
}
int ar_debug_model_record(ArDebugModel *m,const char *s){
 const char *e=s+strlen(s),*p=s;while(isdigit((unsigned char)*p))p++;size_t token=p==s?0:strtoul(s,NULL,10);
 if(!strncmp(p,"*running",8)){m->state=ARD_DBG_RUNNING;m->revision++;return 1;}
 if(!strncmp(p,"*stopped",8)){
  replace(&m->reason,field(p+8,e,"reason"));m->line=0;replace(&m->path,copy(""));replace(&m->function,copy(""));
  const char *z=NULL,*f=find(p+8,e,"frame",&z);if(f)frame(m,f,z);
  m->state=m->reason&&!strncmp(m->reason,"exited",6)?ARD_DBG_EXITED:ARD_DBG_PAUSED;
  m->exit_known=0;m->exit_code=0;
  if(m->state==ARD_DBG_EXITED&&m->reason){
   if(!strcmp(m->reason,"exited-normally"))m->exit_known=1;
   else if(!strcmp(m->reason,"exited-with-error")){m->exit_known=1;m->exit_code=1;}
   else if(!strcmp(m->reason,"exited")){char *code=field(p+8,e,"exit-code");if(code&&*code){char *end;unsigned long v=strtoul(code,&end,0);if(!*end&&v<=255){m->exit_known=1;m->exit_code=(int)v;}}free(code);}
  }
  if(m->reason&&!strcmp(m->reason,"signal-received")){char *sig=field(p+8,e,"signal-name");if(sig&&*sig){char b[128];snprintf(b,sizeof b,"signal-received: %.100s",sig);replace(&m->reason,copy(b));}free(sig);}
  ar_debug_row_add(&m->trace,m->function&&*m->function?m->function:"Process",m->reason,m->path,m->line);
  ar_debug_list_clear(&m->memory);ar_debug_list_clear(&m->registers);ar_debug_list_clear(&m->threads);
  ar_debug_list_clear(&m->locals);ar_debug_list_clear(&m->stack);for(size_t i=0;i<m->watches.count;i++)ar_debug_row_value(m->watches.rows+i,"Not evaluated");m->selected_frame=0;m->revision++;m->stop_revision++;return 1;
 }
 if(!strncmp(p,"^done",5)){const char *z=NULL,*a=NULL;
  const char *native[]={"register-names","register-values","threads","memory"};
  for(size_t i=0;i<4;i++){a=find(p+5,e,native[i],&z);if(a&&native_records(m,a,z,native[i])){m->revision++;return 1;}}
  a=find(p+5,e,"variables",&z);if(a&&records(&m->locals,a,z,0)){m->revision++;return 1;}a=find(p+5,e,"stack",&z);if(a&&records(&m->stack,a,z,1)){m->revision++;return 1;}}
 if(token==10&&!strncmp(p,"^error",6)){char *v=field(p+6,e,"msg");ar_debug_list_clear(&m->memory);ar_debug_row_add(&m->memory,"Memory read failed",v,"",0);free(v);m->revision++;return 1;}
 if(token>=1000&&(!strncmp(p,"^done",5)||!strncmp(p,"^error",6))){for(size_t i=0;i<m->watches.count;i++)if(m->watches.rows[i].line==token){char *v=field(p+(p[1]=='d'?5:6),e,p[1]=='d'?"value":"msg");if(v){ar_debug_row_value(m->watches.rows+i,v);free(v);m->revision++;return 1;}break;}}

 return 0;
}
