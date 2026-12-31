#ifndef IDE_COMPILER_H
#define IDE_COMPILER_H

#include <stddef.h>

enum {
    COMPILER_OK = 0,
    COMPILER_SOURCE_ERROR = -1,
    COMPILER_NOT_FOUND = -2,
    COMPILER_LAUNCH_ERROR = -3,
    COMPILER_ARGUMENT_ERROR = -4
};

int compiler_compile_file(int language, const char *source_path);

#endif
