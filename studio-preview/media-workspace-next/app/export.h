#ifndef ARD_EXPORT_H
#define ARD_EXPORT_H
#include "page.h"
int page_svg(PageDoc *d,const char *path);
int page_pdf(PageDoc *d,const char *path);
#endif
