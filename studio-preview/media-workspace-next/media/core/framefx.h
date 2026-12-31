#ifndef ARD_FRAMEFX_H
#define ARD_FRAMEFX_H
#include <stdint.h>
#include <stddef.h>
/* Portable bounded non-destructive 2D filter recipe. No Lua in the frame loop.
   BGR24, top-down; caller owns the buffer. Recipe can later be authored in Lua. */
#define AR_FX_LIMIT 16
typedef enum {AR_FX_GRAY=1,AR_FX_BRIGHTNESS,AR_FX_CONTRAST,AR_FX_INVERT,AR_FX_FLIP_X} ArFxKind;
typedef struct {unsigned kind; int value;} ArFx;
typedef struct {unsigned count;ArFx items[AR_FX_LIMIT];} ArFrameFx;
int ar_fx_add(ArFrameFx *fx,unsigned kind,int value);
int ar_fx_valid(const ArFrameFx *fx);
int ar_fx_apply(const ArFrameFx *fx,unsigned char *bgr,uint32_t w,uint32_t h,size_t bytes);
#endif
