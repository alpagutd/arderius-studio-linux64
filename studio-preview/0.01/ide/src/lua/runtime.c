#include "runtime.h"

#include <string.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

typedef struct {
    char *data;
    size_t size;
    size_t length;
} LuaOutput;

static void output_append(LuaOutput *out, const char *text, size_t length)
{
    size_t available;

    if (!out || !out->data || out->size == 0)
        return;

    available = out->size - out->length - 1;
    if (length > available)
        length = available;

    if (length) {
        memcpy(out->data + out->length, text, length);
        out->length += length;
        out->data[out->length] = '\0';
    }
}

static int lua_ide_print(lua_State *L)
{
    LuaOutput *out = (LuaOutput *)lua_touserdata(L, lua_upvalueindex(1));
    int count = lua_gettop(L);

    for (int i = 1; i <= count; ++i) {
        size_t length;
        const char *text = luaL_tolstring(L, i, &length);

        if (i > 1)
            output_append(out, "\t", 1);

        output_append(out, text, length);
        lua_pop(L, 1);
    }

    output_append(out, "\n", 1);
    return 0;
}

static void open_library(lua_State *L, const char *name,
                         lua_CFunction function)
{
    luaL_requiref(L, name, function, 1);
    lua_pop(L, 1);
}

int lua_runtime_run(const char *source, size_t length,
                    char *output, size_t output_size)
{
    lua_State *L;
    LuaOutput out;
    int result;

    if (!source || length == 0 || !output || output_size == 0)
        return -1;

    out.data = output;
    out.size = output_size;
    out.length = 0;
    output[0] = '\0';

    L = luaL_newstate();
    if (!L) {
        output_append(&out, "Lua: cannot create state", 24);
        return -1;
    }

    open_library(L, "_G", luaopen_base);
    open_library(L, LUA_TABLIBNAME, luaopen_table);
    open_library(L, LUA_STRLIBNAME, luaopen_string);
    open_library(L, LUA_MATHLIBNAME, luaopen_math);
    open_library(L, LUA_UTF8LIBNAME, luaopen_utf8);
    open_library(L, LUA_COLIBNAME, luaopen_coroutine);

    lua_pushlightuserdata(L, &out);
    lua_pushcclosure(L, lua_ide_print, 1);
    lua_setglobal(L, "print");

    result = luaL_loadbufferx(L, source, length, "IDE", NULL);

    if (result == LUA_OK)
        result = lua_pcall(L, 0, LUA_MULTRET, 0);

    if (result != LUA_OK) {
        size_t error_length;
        const char *error = lua_tolstring(L, -1, &error_length);

        if (error) {
            output_append(&out, "Lua error: ", 11);
            output_append(&out, error, error_length);
        } else {
            output_append(&out, "Lua: unknown error", 18);
        }
    }

    lua_close(L);
    return result == LUA_OK ? 0 : -1;
}
