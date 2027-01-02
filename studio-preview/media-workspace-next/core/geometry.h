#ifndef ARD_GEOMETRY_H
#define ARD_GEOMETRY_H
#include <stdint.h>
typedef struct { int x,y,w,h; } ArRect;
typedef struct { ArRect rect; int angle; unsigned flip; } ArTransform;
/* Rotation in clockwise screen degrees, around center, non-destructive. */
int ar_angle(int angle);
ArRect ar_bounds(ArTransform t);
int ar_intersect(ArRect a,ArRect b,ArRect *out);
int ar_inverse(ArTransform t,double x,double y,double *u,double *v);
int ar_hit(ArTransform t,int x,int y);
/* Same filled ellipse test as the shared raster renderer. */
int ar_shape_hit(ArTransform t,int ellipse,int x,int y);
#endif
