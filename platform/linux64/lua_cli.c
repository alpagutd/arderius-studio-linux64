/* Full Lua programs run outside the IDE, in its stoppable child process. */
#include "lua_debug.h"
#include "lua_analyze.h"
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include <stdio.h>
#include <string.h>
static int trace(lua_State *L){const char *s=lua_tostring(L,1);ar_lua_debug_error(L);luaL_traceback(L,L,s?s:"Lua error",1);return 1;}
int main(int argc,char **argv){
 if(argc==2&&(!strcmp(argv[1],"-v")||!strcmp(argv[1],"--version"))){puts(LUA_RELEASE);return 0;}
 int check=argc>1&&!strcmp(argv[1],"--check"),debug=argc>1&&!strcmp(argv[1],"--debug"),analyze=argc>1&&!strcmp(argv[1],"--analyze"),line_trace=argc>1&&!strcmp(argv[1],"--trace"),first=(check||debug||analyze||line_trace)?2:1;
 if(argc<=first){fprintf(stderr,"Usage: arderius-lua [--check|--analyze|--trace] script.lua [args...]\n");return 2;}
 lua_State *L=luaL_newstate();if(!L)return 1;luaL_openlibs(L);
 lua_createtable(L,argc-first,0);for(int i=first;i<argc;i++){lua_pushstring(L,argv[i]);lua_rawseti(L,-2,i-first);}lua_setglobal(L,"arg");
 lua_pushcfunction(L,trace);int rc=luaL_loadfilex(L,argv[first],"t");
 if(!rc&&!check){if(debug)ar_lua_debug_begin(L);if(analyze)ar_lua_analyze_begin(L);if(line_trace)ar_lua_trace_begin(L);for(int i=first+1;i<argc;i++)lua_pushstring(L,argv[i]);rc=lua_pcall(L,argc-first-1,LUA_MULTRET,1);}
 if(rc){const char *s=lua_tostring(L,-1);fprintf(stderr,"%s\n",s?s:"Lua error");}
 if(check&&!rc)puts("Lua syntax OK");
 if(debug)ar_lua_debug_end(L,rc);
 if(analyze)ar_lua_analyze_end(L);
 if(line_trace)lua_sethook(L,NULL,0,0);
 lua_close(L);return rc?1:0;
}
