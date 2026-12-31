#ifndef STUDIO_CHART_H
#define STUDIO_CHART_H
#include <stddef.h>
/* Data-provider interface: renderer is independent of Office cells. */
typedef int (*ChartRead)(void *ctx,size_t index,double *value,char *label,size_t label_size);
typedef struct {double value; char label[24]; int valid;} ChartPoint;
typedef struct {double min,max;} ChartScale;
ChartScale chart_collect(ChartRead read,void *ctx,ChartPoint *points,size_t count);
double chart_fraction(ChartScale scale,double value);
#endif
