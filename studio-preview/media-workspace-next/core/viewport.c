#include "viewport.h"
#include <stdint.h>
int ar_viewport_fit(ArViewport *v,ArRect a,int w,int h){
 if(!v||a.w<=0||a.h<=0||w<=0||h<=0)return 0;
 int sw=a.w,sh=a.h;
 if((int64_t)sw*h>(int64_t)sh*w)sw=(int)((int64_t)sh*w/h);
 else sh=(int)((int64_t)sw*h/w);
 if(sw<=0||sh<=0)return 0;
 *v=(ArViewport){{a.x+(a.w-sw)/2,a.y+(a.h-sh)/2,sw,sh},w,h};return 1;
}
static int scaled(int x,int a,int b){int64_t n=(int64_t)x*a;return (int)(n>=0?n/b:-((-n+b-1)/b));}
ArRect ar_viewport_rect(const ArViewport *v,ArRect r){int x=scaled(r.x,v->screen.w,v->logical_w),y=scaled(r.y,v->screen.h,v->logical_h);return (ArRect){v->screen.x+x,v->screen.y+y,scaled(r.x+r.w,v->screen.w,v->logical_w)-x,scaled(r.y+r.h,v->screen.h,v->logical_h)-y};}
void ar_viewport_point(const ArViewport *v,int x,int y,int *lx,int *ly){*lx=scaled(x-v->screen.x,v->logical_w,v->screen.w);*ly=scaled(y-v->screen.y,v->logical_h,v->screen.h);}
