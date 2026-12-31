#ifndef IDE_LUA_RUNTIME_H
#define IDE_LUA_RUNTIME_H

#include <stddef.h>

int lua_runtime_run(const char *source, size_t length,
                    char *output, size_t output_size);

#endif
