#ifndef ARD_RENDER_H
#define ARD_RENDER_H
#include "geometry.h"
#include "raster.h"
#include "vector_path.h"
#include <stddef.h>
#include <stdint.h>
/* Platform-neutral logical page coordinates, top-left origin. All operations are clipped to page. */
typedef struct { unsigned color; unsigned scale; unsigned bold; unsigned align; } ArTextStyle;
#define AR_TEXT_LEFT 0u
#define AR_TEXT_CENTER 1u
#define AR_TEXT_RIGHT 2u
#define AR_GLYPH_W 8u
#define AR_GLYPH_H 16u
#define AR_STYLE_MAX_SCALE 3u
struct ArTypeLayout;
typedef struct {
 void *ctx;
 void (*fill)(void *,ArRect,unsigned);
 void (*text)(void *,int,int,const char *,size_t,ArTextStyle);
 void (*image)(void *,const ArImage *,ArTransform);
 void (*shape)(void *,int ellipse,ArTransform,unsigned);
#ifdef ARD_LINUX_TYPOGRAPHY
 void (*shaped)(void *,int,int,const struct ArTypeLayout *,size_t);
 int (*fit)(void *,int,int,int,const char *,size_t,ArTextStyle);
#endif
 int (*path)(void *,const ArPath *,ArTransform,unsigned);
 int (*paint)(void *,const ArPath *,ArTransform,ArPaint);
} ArPainter;
void ar_border(ArPainter *p,ArRect r,unsigned color);
void ar_text_fit(ArPainter *p,int x,int y,int width,const char *s,size_t n,ArTextStyle style);
int ar_style_valid(ArTextStyle s);
#endif
