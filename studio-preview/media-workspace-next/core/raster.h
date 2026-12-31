#ifndef ARD_RASTER_H
#define ARD_RASTER_H
#include <stdint.h>
#include <stddef.h>
#include "geometry.h"
typedef struct {uint32_t w,h;unsigned char *bgr;} ArImage;
void ar_image_free(ArImage *im);
size_t ar_image_bytes(uint32_t w,uint32_t h);
/* Uncompressed BMP 24/32 bit. Normalized top-down opaque BGR24. */
int ar_image_bmp(const char *path,ArImage *out);
/* Platform-selected import; failure leaves the prior image intact. */
int ar_image_load(const char *path,ArImage *out);
/* Renderer consumes each clipped, opaque horizontal run. No full sized transformed bitmap. */
typedef void (*ArRun)(void *ctx,int x,int y,int width,const unsigned char *bgr);
int ar_raster_image(const ArImage *image,ArTransform transform,ArRect clip,ArRun draw,void *ctx);
int ar_raster_shape(int ellipse,unsigned color,ArTransform transform,ArRect clip,ArRun draw,void *ctx);
#endif
