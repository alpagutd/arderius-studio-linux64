#ifndef ARD_FLOW_H
#define ARD_FLOW_H
#include <stddef.h>
typedef void (*ArLine)(void *ctx,unsigned row,const char *text,size_t len);
/* ASCII monospaced first backend, word wrapping with explicit newline. Returns next offset. */
size_t ar_flow(const char *text,size_t offset,unsigned cols,unsigned rows,ArLine line,void *ctx);
#endif
