#define _POSIX_C_SOURCE 200809L
#include "studio_lua.h"
#include <lualib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
typedef struct {ArLuaSetup setup;void *ctx;char *out;size_t cap,len;uint64_t deadline;} Run;
static uint64_t now_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static Run *run(lua_State *L){return *(Run **)lua_getextraspace(L);}
static void append(Run *r,const char *s,size_t n){size_t room=r->cap-r->len-1;if(n>room)n=room;memcpy(r->out+r->len,s,n);r->len+=n;r->out[r->len]=0;}
static int capture(lua_State *L){Run *r=run(L);int n=lua_gettop(L);for(int i=1;i<=n;i++){size_t len;const char *s=luaL_tolstring(L,i,&len);if(i>1)append(r," ",1);append(r,s,len);lua_pop(L,1);}append(r,"\n",1);return 0;}
static void deadline(lua_State *L,lua_Debug *d){(void)d;Run *r=run(L);if(r->deadline&&now_ms()>=r->deadline)luaL_error(L,"Macro time budget exceeded");}
static int trace(lua_State *L){const char *s=lua_tostring(L,1);luaL_traceback(L,L,s?s:"Lua error",1);return 1;}
static int setup_run(lua_State *L){
 Run *r=run(L);
 const luaL_Reg libs[]={{"_G",luaopen_base},{LUA_TABLIBNAME,luaopen_table},{LUA_STRLIBNAME,luaopen_string},{LUA_MATHLIBNAME,luaopen_math},{LUA_UTF8LIBNAME,luaopen_utf8},{NULL,NULL}};
 for(const luaL_Reg *p=libs;p->name;p++){luaL_requiref(L,p->name,p->func,1);lua_pop(L,1);}
 const char *deny[]={"load","loadfile","dofile","collectgarbage","pcall","xpcall",NULL};
 for(int i=0;deny[i];i++){lua_pushnil(L);lua_setglobal(L,deny[i]);}
 lua_pushcfunction(L,capture);lua_setglobal(L,"print");
 return r->setup?r->setup(L,r->ctx):0;
}
const char *ar_lua_version(void){return LUA_RELEASE;}
void ar_lua_bind(lua_State *L,const char *name,const luaL_Reg *functions,void *ctx){lua_newtable(L);lua_pushlightuserdata(L,ctx);luaL_setfuncs(L,functions,1);lua_setglobal(L,name);}
int ar_lua_run_file(const char *path,ArLuaSetup setup,void *ctx,unsigned timeout_ms,char *out,size_t cap){
 if(!out||!cap)return 0;out[0]=0;lua_State *L=luaL_newstate();if(!L){snprintf(out,cap,"Lua: allocation failed");return 0;}
 Run r={setup,ctx,out,cap,0,timeout_ms?now_ms()+timeout_ms:0};*(Run **)lua_getextraspace(L)=&r;
 lua_pushcfunction(L,trace);lua_pushcfunction(L,setup_run);int code=lua_pcall(L,0,0,1);
 if(!code)code=luaL_loadfilex(L,path,"t");
 if(!code){lua_sethook(L,deadline,LUA_MASKCOUNT,1000);code=lua_pcall(L,0,0,1);}
 if(code){const char *err=lua_tostring(L,-1);snprintf(out,cap,"%s",err?err:"Lua execution failed");}
 lua_close(L);return code==LUA_OK;
}
