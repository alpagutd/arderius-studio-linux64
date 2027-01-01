#define _XOPEN_SOURCE 700
#include "lua_debug.h"
#include "debug_model.h"
#include <lauxlib.h>
#include <sys/socket.h>
#include <poll.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
static ArDebugList bps;
static char *input;
static size_t input_len,input_cap;
static int enabled,mode,level,base_level,depth0,interrupt_pending,stopped_error;
enum {RUN,INTO,OVER,OUT};
static void emit(const char *s){size_t n=strlen(s);while(n){ssize_t k=send(0,s,n,MSG_NOSIGNAL);if(k<0&&errno==EINTR)continue;if(k<=0)_exit(1);s+=k;n-=(size_t)k;}}
static void fmt(const char *f,...){char b[256];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);emit(b);}
static void quoted(const char *s){char *q=ar_debug_quote(s?s:"");if(q){emit(q);free(q);}else emit("\"<allocation failed>\"");}
static void key(const char *k,const char *s){emit(k);emit("=");quoted(s);}
static char *get_arg(const char *s){while(isspace((unsigned char)*s))s++;if(*s!='"')return strdup(s);char *d=malloc(strlen(s)+1);if(!d)return NULL;char *p=d;while(*++s&&*s!='"'){unsigned char c=*s;if(c=='\\'&&s[1]){c=*++s;if(c>='0'&&c<='7'){unsigned v=c-'0';for(int i=0;i<2&&s[1]>='0'&&s[1]<='7';i++)v=v*8+*++s-'0';c=v;}}*p++=c;}*p=0;return d;}
static const char *source(lua_Debug *a){return a->source&&a->source[0]=='@'?a->source+1:"";}
static int frame(lua_State *L,int index,lua_Debug *a){return lua_getstack(L,index,a)&&lua_getinfo(L,"Sln",a);}
static int depth(lua_State *L){lua_Debug a;int n=0;while(lua_getstack(L,n,&a))n++;return n;}
static void frame_record(lua_Debug *a,int index){fmt("{level=\"%d\",",index);key("func",a->name?a->name:"<chunk>");emit(",");key("fullname",source(a));fmt(",line=\"%d\"}",a->currentline>0?a->currentline:0);}
static void value(lua_State *L,int i){
 int t=lua_type(L,i);char b[96];if(t==LUA_TSTRING){size_t n;const char *s=lua_tolstring(L,i,&n);char *v=malloc((n>512?512:n)+4);if(!v){quoted("<allocation failed>");return;}size_t z=n>512?512:n;for(size_t j=0;j<z;j++)v[j]=s[j]?s[j]:' ';if(z<n){memcpy(v+z,"...",3);z+=3;}v[z]=0;quoted(v);free(v);}else if(t==LUA_TNUMBER){const char *s=lua_tostring(L,i);quoted(s);}else if(t==LUA_TBOOLEAN)quoted(lua_toboolean(L,i)?"true":"false");else if(t==LUA_TNIL)quoted("nil");else{snprintf(b,sizeof b,"<%s>",lua_typename(L,t));quoted(b);}
}
static void locals(lua_State *L){lua_Debug a;emit("^done,variables=[");int comma=0;if(frame(L,level,&a)){for(int i=1;;i++){const char *n=lua_getlocal(L,&a,i);if(!n)break;if(n[0]!='('){if(comma++)emit(",");emit("{");key("name",n);emit(",value=");value(L,-1);emit("}");}lua_pop(L,1);}
 if(lua_getinfo(L,"f",&a)){for(int i=1;;i++){const char *n=lua_getupvalue(L,-1,i);if(!n)break;if(strcmp(n,"_ENV")){if(comma++)emit(",");emit("{");key("name",n);emit(",value=");value(L,-1);emit("}");}lua_pop(L,1);}lua_pop(L,1);}}
 emit("]\n");
}
static void stack(lua_State *L){emit("^done,stack=[");lua_Debug a;int comma=0;for(int i=base_level;frame(L,i,&a);i++){if(comma++)emit(",");emit("frame=");frame_record(&a,i-base_level);}emit("]\n");}
static int identifier(const char *s,size_t *n){if(!isalpha((unsigned char)*s)&&*s!='_')return 0;size_t i=1;while(isalnum((unsigned char)s[i])||s[i]=='_')i++;*n=i;return 1;}
/* Inspect only raw local/upvalue/global and table fields; no evaluation or metamethods. */
static int watch(lua_State *L,const char *expr){size_t n;lua_Debug a;if(!identifier(expr,&n)||!frame(L,level,&a))return 0;int top=lua_gettop(L),found=0;
 for(int i=1;;i++){const char *s=lua_getlocal(L,&a,i);if(!s)break;if(strlen(s)==n&&!memcmp(s,expr,n)){if(found)lua_remove(L,-2);found=1;}else lua_pop(L,1);}
 if(!found&&lua_getinfo(L,"f",&a)){for(int i=1;;i++){const char *s=lua_getupvalue(L,-1,i);if(!s)break;if(strlen(s)==n&&!memcmp(s,expr,n)){lua_remove(L,-2);found=1;break;}lua_pop(L,1);}if(!found)lua_pop(L,1);}
 if(!found){lua_pushglobaltable(L);lua_pushlstring(L,expr,n);lua_rawget(L,-2);lua_remove(L,-2);}
 expr+=n;while(*expr=='.'){expr++;if(!identifier(expr,&n)||!lua_istable(L,-1)){lua_settop(L,top);return 0;}lua_pushlstring(L,expr,n);lua_rawget(L,-2);lua_remove(L,-2);expr+=n;}
 if(*expr){lua_settop(L,top);return 0;}return 1;
}
static int command(lua_State *L,char *s,int paused){char *p=s;while(isdigit((unsigned char)*p))p++;char *arg=strchr(p,' ');if(arg)*arg++=0;
 if(!strcmp(p,"-gdb-exit"))_exit(0);
 if(!strcmp(p,"-break-insert")&&arg){int temp=!strncmp(arg,"-t ",3);char *v=get_arg(arg+(temp?3:0));if(v){char *c=strrchr(v,':');if(c&&c[1]){*c++=0;size_t n=strtoul(c,NULL,10);if(n&&ar_debug_row_add(&bps,temp?"temp":"break","",v,n)){free(v);emit("^done\n");return 0;}}free(v);}emit("^error,msg=\"Invalid breakpoint\"\n");return 0;}
 if(!strcmp(p,"-exec-interrupt")){interrupt_pending=1;return 0;}
 if(!paused)return 0;
 if(!strcmp(p,"-stack-list-variables")){locals(L);return 0;}
 if(!strcmp(p,"-stack-list-frames")){stack(L);return 0;}
 if(!strcmp(p,"-stack-select-frame")&&arg){unsigned long n=strtoul(arg,NULL,10);lua_Debug a;if(n<(unsigned long)depth(L)&&frame(L,base_level+(int)n,&a)){level=base_level+(int)n;emit("^done\n");}else emit("^error,msg=\"Invalid stack frame\"\n");return 0;}
 if(!strcmp(p,"-data-evaluate-expression")&&arg){char *v=get_arg(arg);if(p>s){char saved=*p;*p=0;emit(s);*p=saved;}if(v&&watch(L,v)){emit("^done,value=");value(L,-1);lua_pop(L,1);emit("\n");}else emit("^error,msg=\"Use a local name or raw table.field\"\n");free(v);return 0;}
 if(!strcmp(p,"-exec-run")||!strcmp(p,"-exec-continue"))mode=RUN;
 else if(!strcmp(p,"-exec-step"))mode=INTO;
 else if(!strcmp(p,"-exec-next"))mode=OVER;
 else if(!strcmp(p,"-exec-finish"))mode=OUT;
 else {emit("^error,msg=\"Unsupported Lua debugger command\"\n");return 0;}
 depth0=depth(L);interrupt_pending=0;emit("^running\n*running,thread-id=\"all\"\n");return 1;
}
static int receive(lua_State *L,int paused){
 for(;;){char *nl=input_len?memchr(input,'\n',input_len):NULL;if(nl){*nl=0;int resume=command(L,input,paused);size_t used=(size_t)(nl-input)+1;memmove(input,input+used,input_len-used);input_len-=used;if(resume)return 1;continue;}
  if(paused){struct pollfd f={0,POLLIN,0};int r;do{r=poll(&f,1,-1);}while(r<0&&errno==EINTR);if(r<0)_exit(1);}
  char buf[4096];ssize_t n=recv(0,buf,sizeof buf,MSG_DONTWAIT);if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK)){if(paused)continue;return 0;}if(n<0&&errno==EINTR)continue;if(n<=0)_exit(0);
  if((size_t)n>input_cap-input_len){size_t cap=input_len+(size_t)n+4096;char *q=realloc(input,cap);if(!q)_exit(1);input=q;input_cap=cap;}
  memcpy(input+input_len,buf,(size_t)n);input_len+=(size_t)n;
 }
}
static void pause_at(lua_State *L,lua_Debug *a,const char *reason){emit("*stopped,");key("reason",reason);emit(",frame=");frame_record(a,0);emit("\n");receive(L,1);}
static void hook(lua_State *L,lua_Debug *a){
 receive(L,0);if(!interrupt_pending&&a->event!=LUA_HOOKLINE)return;
 if(!lua_getinfo(L,"Sln",a)||a->currentline<=0)return;
 const char *path=source(a);if(!*path)return;base_level=level=0;int hit=0;
 char *abs=path[0]=='/'?NULL:realpath(path,NULL);if(abs)path=abs;
 if(a->event==LUA_HOOKLINE)for(size_t i=0;i<bps.count;i++){ArDebugRow *b=bps.rows+i;if(!strcmp(b->path,path)&&(b->line==(size_t)a->currentline||(!strcmp(b->name,"temp")&&b->line<=(size_t)a->currentline))){hit=1;if(!strcmp(b->name,"temp"))ar_debug_row_remove(&bps,i);break;}}
 free(abs);int d=depth(L);if(interrupt_pending||hit||(a->event==LUA_HOOKLINE&&(mode==INTO||(mode==OVER&&d<=depth0)||(mode==OUT&&d<depth0))))pause_at(L,a,interrupt_pending?"interrupt":hit?"breakpoint-hit":"end-stepping-range");
}
int ar_lua_debug_begin(lua_State *L){enabled=1;mode=RUN;base_level=level=0;receive(L,1);lua_sethook(L,hook,LUA_MASKLINE|LUA_MASKCOUNT,1000);return 1;}
void ar_lua_debug_error(lua_State *L){if(!enabled||stopped_error)return;lua_Debug a;for(int i=0;frame(L,i,&a);i++)if(a.currentline>0&&*source(&a)){base_level=level=i;stopped_error=1;pause_at(L,&a,"lua-error");break;}}
void ar_lua_debug_end(lua_State *L,int rc){if(!enabled)return;lua_sethook(L,NULL,0,0);emit(rc?"*stopped,reason=\"exited-with-error\"\n":"*stopped,reason=\"exited-normally\"\n");ar_debug_list_clear(&bps);free(input);input=NULL;enabled=0;}
