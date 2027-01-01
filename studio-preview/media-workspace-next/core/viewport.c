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
int ar_viewport_zoom(ArViewport *v,ArRect a,int w,int h,int zoom,int *px,int *py){
 if(!v||!px||!py||w<=0||h<=0||a.w<=0||a.h<=0||!(zoom==0||zoom==-1||(zoom>=25&&zoom<=400)))return 0;
 if(!zoom){*px=*py=0;return ar_viewport_fit(v,a,w,h);}
 int64_t sw=zoom==-1?a.w:((int64_t)w*zoom+50)/100;
 int64_t sh=zoom==-1?((int64_t)a.w*h+w/2)/w:((int64_t)h*zoom+50)/100;
 if(sw<1)sw=1;if(sh<1)sh=1;if(sw>INT32_MAX||sh>INT32_MAX)return 0;
 int mx=sw>a.w?(int)sw-a.w:0,my=sh>a.h?(int)sh-a.h:0;
 *px=*px<0?0:*px>mx?mx:*px;*py=*py<0?0:*py>my?my:*py;
 *v=(ArViewport){{a.x+(sw<=a.w?(a.w-(int)sw)/2:-*px),a.y+(sh<=a.h?(a.h-(int)sh)/2:-*py),(int)sw,(int)sh},w,h};return 1;
}
static int scaled(int x,int a,int b){int64_t n=(int64_t)x*a;return (int)(n>=0?n/b:-((-n+b-1)/b));}
ArRect ar_viewport_rect(const ArViewport *v,ArRect r){int x=scaled(r.x,v->screen.w,v->logical_w),y=scaled(r.y,v->screen.h,v->logical_h);return (ArRect){v->screen.x+x,v->screen.y+y,scaled(r.x+r.w,v->screen.w,v->logical_w)-x,scaled(r.y+r.h,v->screen.h,v->logical_h)-y};}
void ar_viewport_point(const ArViewport *v,int x,int y,int *lx,int *ly){*lx=scaled(x-v->screen.x,v->logical_w,v->screen.w);*ly=scaled(y-v->screen.y,v->logical_h,v->screen.h);}
