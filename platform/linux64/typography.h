#ifndef ARD_LINUX_TYPOGRAPHY_H
#define ARD_LINUX_TYPOGRAPHY_H
#include "story.h"
#include "render.h"
#include "pdf.h"
/* Byte offsets refer to the original UTF-8 story; all geometry is logical pixels.
 * Pango owns glyph runs. Layouts are reusable until their inputs change. */
typedef struct ArTypeLayout {
 ArStory story;
 void *native;
 char *text;
 int *origins;
 ArTextStyle style;
 int width, height, gap;
} ArTypeLayout;
int ar_type_available(void);
int ar_type_build(ArTypeLayout *,const char *,int width,ArTextStyle,int gap);
void ar_type_free(ArTypeLayout *);
int ar_type_x(const ArTypeLayout *,size_t line,size_t byte);
size_t ar_type_hit(const ArTypeLayout *,size_t line,int x);
size_t ar_type_prev(const char *,size_t);
size_t ar_type_next(const char *,size_t);
typedef void (*ArTypeRange)(void *,int,int);
void ar_type_selection(const ArTypeLayout *,size_t,size_t,size_t,ArTypeRange,void *);
void ar_type_paint(void *cairo,const ArTypeLayout *,size_t,int x,int y,double zoom);
void ar_type_paint_buffer(uint32_t *,int w,int h,const ArTypeLayout *,size_t,int,int);
int ar_type_cell(void *cairo,const char *,int,int,int,int,ArTextStyle);
int ar_type_cell_n(void *,const char *,size_t,int,int,int,int,ArTextStyle);
int ar_type_cell_buffer(uint32_t *,int,int,const char *,size_t,int,int,int,int,ArTextStyle);
void *ar_linux_cairo_context(void);
int ar_type_pdf(const char *,unsigned,unsigned,uint32_t,double,double,ArPdfPage,void *);
#endif
