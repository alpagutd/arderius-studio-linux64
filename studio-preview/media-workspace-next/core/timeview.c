#include "timeview.h"
#include <limits.h>
uint64_t ar_timeview_span(ArTimeView v){return v.width>0?(uint64_t)(unsigned)v.width*v.units_per_pixel:0;}
int ar_timeview_init(ArTimeView *v,int x,int width,uint32_t scale,uint64_t origin){
    if(!v||x<=INT_MIN||width<=0||!scale||x>INT_MAX-width)return 0;
    *v=(ArTimeView){origin,scale,x,width};
    uint64_t span=ar_timeview_span(*v);
    if(origin>UINT64_MAX-span)v->origin=UINT64_MAX-span;
    return 1;
}
int ar_timeview_pixel(ArTimeView v,uint64_t t){
    if(!v.units_per_pixel||v.width<=0)return v.x;
    if(t<v.origin)return v.x-1;
    uint64_t p=(t-v.origin)/v.units_per_pixel;
    if(p>=(unsigned)v.width)return v.x+v.width;
    return v.x+(int)p;
}
uint64_t ar_timeview_time(ArTimeView v,int p){
    if(!v.units_per_pixel||v.width<=0||p<=v.x)return v.origin;
    uint64_t d=(uint64_t)((int64_t)p-v.x);if(d>(unsigned)v.width)d=(unsigned)v.width;
    uint64_t offset=d*v.units_per_pixel;return offset>UINT64_MAX-v.origin?UINT64_MAX:v.origin+offset;
}
uint64_t ar_timeview_reveal(ArTimeView v,uint64_t cursor){
    uint64_t span=ar_timeview_span(v);if(!span)return v.origin;
    if(cursor>=v.origin&&cursor-v.origin<span)return v.origin;
    uint64_t chunk=span/2?span/2:1,origin=cursor/chunk*chunk;
    return origin>UINT64_MAX-span?UINT64_MAX-span:origin;
}
uint64_t ar_timeview_snap(uint64_t t,uint32_t grid,int nearest){
    if(!grid)return t;
    uint64_t floor=t/grid*grid;
    if(nearest&&t-floor>=(grid+1ull)/2&&floor<=UINT64_MAX-grid)return floor+grid;
    return floor;
}
