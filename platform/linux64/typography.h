#ifndef ARD_LINUX_TYPOGRAPHY_H
#define ARD_LINUX_TYPOGRAPHY_H
#include "story.h"
#include "render.h"
#include "pdf.h"
/* Byte offsets refer to the original UTF-8 story; all geometry is logical pixels.
 * Pango owns glyph runs. Layouts are reusable until their inputs change. */
typedef struct {void *line;size_t base;int height;int64_t y;} ArTypeMetric;
typedef struct ArTypeLayout {
 ArStory story;
 void *native;
 char *text;
 int *origins;
 ArTypeMetric *metrics;
 void **owners;size_t owner_count,owner_capacity;
 ArRich rich;size_t offset;double point_scale;
 ArTextStyle style;
 int width, height, gap;
 unsigned long font_generation;
} ArTypeLayout;
int ar_type_available(void);
/* Font catalog snapshots own only names, not font faces or glyph data. */
typedef struct {char **names;size_t count;} ArFontList;
int ar_font_list(ArFontList *);
void ar_font_list_free(ArFontList *);
int ar_font_match(const char *family,const char *query);
int ar_font_library_available(void);
char *ar_font_library_path(void); /* caller frees; per-user, no root */
int ar_font_library_refresh(void);
int ar_font_import(const char *path);
int ar_font_import_folder(const char *path,size_t *added,size_t *skipped);
int ar_type_build(ArTypeLayout *,const char *,int width,ArTextStyle,int gap);
int ar_type_build_rich(ArTypeLayout *,const char *,size_t offset,int width,ArTextStyle,int gap,const ArRich *,double point_scale);
int ar_type_line_height(const ArTypeLayout *,size_t);
int ar_type_line_y(const ArTypeLayout *,size_t first,size_t line);
size_t ar_type_fit(const ArTypeLayout *,size_t first,int height);
size_t ar_type_pages(const ArTypeLayout *,int height);
void ar_type_free(ArTypeLayout *);
int ar_type_x(const ArTypeLayout *,size_t line,size_t byte);
size_t ar_type_hit(const ArTypeLayout *,size_t line,int x);
size_t ar_type_prev(const char *,size_t);
size_t ar_type_next(const char *,size_t);
typedef void (*ArTypeRange)(void *,int,int);
void ar_type_selection(const ArTypeLayout *,size_t,size_t,size_t,ArTypeRange,void *);
void ar_type_paint(void *cairo,const ArTypeLayout *,size_t,int x,int y,double zoom);
void ar_type_paint_clipped(void *,const ArTypeLayout *,size_t,int,int,double,ArRect);
void ar_type_paint_buffer(uint32_t *,int w,int h,const ArTypeLayout *,size_t,int,int);
int ar_type_cell_font(void *,const char *,int,int,int,int,ArTextStyle,const char *,unsigned);
int ar_type_cell(void *cairo,const char *,int,int,int,int,ArTextStyle);
int ar_type_cell_n(void *,const char *,size_t,int,int,int,int,ArTextStyle);
int ar_type_cell_buffer(uint32_t *,int,int,const char *,size_t,int,int,int,int,ArTextStyle);
void *ar_linux_cairo_context(void);
int ar_type_pdf_cell_font(ArPainter *,const char *,int,int,int,int,ArTextStyle,const char *,unsigned);
int ar_type_pdf(const char *,unsigned,unsigned,uint32_t,double,double,ArPdfPage,void *);
#endif
