#ifndef ARD_LUA_DEBUG_H
#define ARD_LUA_DEBUG_H
#include <lua.h>
int ar_lua_debug_begin(lua_State *);
void ar_lua_debug_error(lua_State *);
void ar_lua_debug_end(lua_State *,int);
#endif
