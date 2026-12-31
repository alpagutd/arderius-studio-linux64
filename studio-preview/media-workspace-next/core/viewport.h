#ifndef ARD_VIEWPORT_H
#define ARD_VIEWPORT_H
#include "geometry.h"
/* Logical page stays fixed; viewport is a fitted, aspect-preserving screen rect. */
typedef struct { ArRect screen; int logical_w,logical_h; } ArViewport;
int ar_viewport_fit(ArViewport *v,ArRect area,int w,int h);
ArRect ar_viewport_rect(const ArViewport *v,ArRect logical);
void ar_viewport_point(const ArViewport *v,int x,int y,int *lx,int *ly);
#endif
