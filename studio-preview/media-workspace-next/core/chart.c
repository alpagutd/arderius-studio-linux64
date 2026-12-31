#include "chart.h"
#include <math.h>
#include <string.h>
ChartScale chart_collect(ChartRead read,void *ctx,ChartPoint *points,size_t count){
 ChartScale s={0,0};for(size_t i=0;i<count;i++){ChartPoint *p=&points[i];memset(p,0,sizeof *p);p->valid=read(ctx,i,&p->value,p->label,sizeof p->label)&&isfinite(p->value);if(p->valid){if(p->value<s.min)s.min=p->value;if(p->value>s.max)s.max=p->value;}}if(s.min==s.max)s.max=1;return s;
}
double chart_fraction(ChartScale s,double value){double scale=fmax(fabs(s.min),fabs(s.max));if(!(scale>0))return 0;double denom=s.max/scale-s.min/scale;return denom>0?(value/scale-s.min/scale)/denom:0;}
