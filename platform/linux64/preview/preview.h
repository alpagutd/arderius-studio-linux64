#ifndef ARD_PREVIEW_H
#define ARD_PREVIEW_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {uint32_t width,height;unsigned char *rgb;} ArPreviewImage;
int ar_preview_pages(const char *pdf,unsigned *count);
int ar_preview_render(const char *pdf,unsigned page,unsigned scale,ArPreviewImage *);
void ar_preview_free(ArPreviewImage *);
/* Fit a raster into a caller-owned XRGB8888 scanout, preserving aspect.
   Width, pitch and size come from the actual display backend. */
int ar_preview_blit(const ArPreviewImage *,void *,size_t,uint32_t width,uint32_t height,size_t pitch);
/* 0 = fit page, -1 = fit width, 25..400 = percentage of fit page. */
int ar_preview_blit_zoom(const ArPreviewImage *,void *,size_t,uint32_t,uint32_t,size_t,int,int *,int *);
int ar_preview_console(void);
#ifdef __cplusplus
}
#endif
#endif
