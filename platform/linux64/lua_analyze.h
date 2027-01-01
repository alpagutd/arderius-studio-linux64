#ifndef ARD_LUA_ANALYZE_H
#define ARD_LUA_ANALYZE_H
#include <lua.h>
void ar_lua_analyze_begin(lua_State *);
void ar_lua_analyze_end(lua_State *);
void ar_lua_trace_begin(lua_State *);
#endif
