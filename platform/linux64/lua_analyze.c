/* Lightweight Lua line hit / instruction-sample analysis in the runner. */
#include "lua_analyze.h"
#include <lauxlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef struct {char *source;int line;uint64_t hits,calls,samples;int known,kind;} Entry;
static Entry *rows;static size_t count,cap,*slots,slot_cap;static int incomplete;
static size_t hash(const char *s,int line,int kind){size_t h=2166136261u;for(;*s;s++)h=(h^(unsigned char)*s)*16777619u;return (h^(unsigned)line)*16777619u+(unsigned)kind;}
static int grow_index(void){
 size_t n=slot_cap?slot_cap*2:128;if(n<slot_cap||n>SIZE_MAX/sizeof *slots)return 0;
 size_t *p=calloc(n,sizeof *p);if(!p)return 0;
 for(size_t i=0;i<count;i++){Entry *e=rows+i;size_t k=hash(e->source,e->line,e->kind)&(n-1);while(p[k])k=(k+1)&(n-1);p[k]=i+1;}
 free(slots);slots=p;slot_cap=n;return 1;
}
static Entry *entry(const char *source,int line,int known,int kind){
 if(!source||!*source||line<0||(!kind&&!line))return NULL;
 if(!slot_cap||count>=slot_cap/2)if(!grow_index()){incomplete=1;return NULL;}
 size_t k=hash(source,line,kind)&(slot_cap-1);
 while(slots[k]){Entry *e=rows+slots[k]-1;if(e->line==line&&e->kind==kind&&!strcmp(e->source,source)){e->known|=known;return e;}k=(k+1)&(slot_cap-1);}
 if(count==cap){size_t n=cap?cap*2:64;if(n<cap||n>SIZE_MAX/sizeof *rows){incomplete=1;return NULL;}Entry *p=realloc(rows,n*sizeof *p);if(!p){incomplete=1;return NULL;}rows=p;cap=n;}
 char *p=malloc(strlen(source)+1);if(!p){incomplete=1;return NULL;}strcpy(p,source);rows[count]=(Entry){p,line,0,0,0,known,kind};slots[k]=count+1;return rows+count++;
}
static void hook(lua_State *L,lua_Debug *a){
 if(!lua_getinfo(L,"Sl",a)||!a->source||a->source[0]!='@')return;
 const char *src=a->source+1;
 if(a->event==LUA_HOOKLINE){Entry *e=entry(src,a->currentline,1,0);if(e)e->hits++;}
 else if(a->event==LUA_HOOKCOUNT){Entry *e=entry(src,a->currentline,1,0);if(e)e->samples++;Entry *fn=entry(src,a->linedefined>=0?a->linedefined:0,0,1);if(fn)fn->samples++;}
 else if(a->event==LUA_HOOKCALL||a->event==LUA_HOOKTAILCALL){
  int line=a->linedefined>=0?a->linedefined:0;Entry *e=entry(src,line,0,1);if(e)e->calls++;
  if(e&&e->calls==1&&lua_getinfo(L,"L",a)){if(lua_istable(L,-1)){lua_pushnil(L);while(lua_next(L,-2)){if(lua_isinteger(L,-2))entry(src,(int)lua_tointeger(L,-2),1,0);lua_pop(L,1);}}lua_pop(L,1);}
 }
}
static int cmp(const void *a,const void *b){const Entry *x=a,*y=b;int c=strcmp(x->source,y->source);return c?c:x->line!=y->line?(x->line>y->line)-(x->line<y->line):x->kind-y->kind;}
void ar_lua_analyze_begin(lua_State *L){lua_sethook(L,hook,LUA_MASKLINE|LUA_MASKCALL|LUA_MASKCOUNT,1000);}
void ar_lua_analyze_end(lua_State *L){
 lua_sethook(L,NULL,0,0);qsort(rows,count,sizeof *rows,cmp);size_t known=0,hit=0;
 puts("\nLua execution analysis (main thread; discovered functions only)");
 for(size_t i=0;i<count;i++){Entry *e=rows+i;if(e->known){known++;hit+=e->hits!=0;}printf("%s:%d | hits=%llu calls=%llu instruction-samples=%llu%s\n",e->source,e->line,(unsigned long long)e->hits,(unsigned long long)e->calls,(unsigned long long)e->samples,e->kind?" [function entry]":"");free(e->source);}
 printf("Discovered executable lines: %zu/%zu hit%s\n",hit,known,incomplete?" (incomplete: allocation failed)":"");free(rows);free(slots);rows=NULL;slots=NULL;count=cap=slot_cap=0;incomplete=0;
}

static void trace_hook(lua_State *L,lua_Debug *a){
 if(lua_getinfo(L,"Sl",a)&&a->source&&a->source[0]=='@'&&a->currentline>0){
  fflush(stdout);fprintf(stderr,"TRACE %s:%d\n",a->source+1,a->currentline);
 }
}
void ar_lua_trace_begin(lua_State *L){lua_sethook(L,trace_hook,LUA_MASKLINE,0);}
