#ifndef ARD_STUDIO_LUA_H
#define ARD_STUDIO_LUA_H
#include <stddef.h>
#include <lua.h>
#include <lauxlib.h>
typedef int (*ArLuaSetup)(lua_State *,void *);
const char *ar_lua_version(void);
int ar_lua_run_file(const char *path,ArLuaSetup setup,void *ctx,unsigned timeout_ms,char *out,size_t cap);
void ar_lua_bind(lua_State *L,const char *name,const luaL_Reg *functions,void *ctx);
#endif
