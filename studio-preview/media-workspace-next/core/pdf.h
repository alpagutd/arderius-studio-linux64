#ifndef ARD_PDF_H
#define ARD_PDF_H
#include "render.h"
/* A portable streaming renderer. Caller owns document and original images. */
typedef int (*ArPdfPage)(void *ctx,uint32_t page,ArPainter *p);
int ar_pdf_write(const char *path,unsigned width,unsigned height,unsigned pages,
 double paper_w,double paper_h,const ArImage *const *images,size_t image_count,
 ArPdfPage draw,void *ctx);
#endif
