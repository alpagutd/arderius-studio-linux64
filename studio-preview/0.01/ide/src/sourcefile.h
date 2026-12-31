#ifndef IDE_SOURCEFILE_H
#define IDE_SOURCEFILE_H
#include <stddef.h>
/* Return an allocated NUL-terminated text; reject oversized/binary files. */
char *sourcefile_read(const char *path, size_t limit);
/* 1 = saved, 0 = error, -1 = protected existing target. */
int sourcefile_write(const char *path, const char *text, size_t length, int replace);
#endif
