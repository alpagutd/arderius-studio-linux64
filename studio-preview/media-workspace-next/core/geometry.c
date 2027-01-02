#include "geometry.h"
#include <math.h>
#define RAD 0.01745329251994329577
int ar_angle(int angle){angle%=360;return angle<0?angle+360:angle;}
static void trig(int angle,double *c,double *s){angle=ar_angle(angle);switch(angle){case 0:*c=1;*s=0;break;case 90:*c=0;*s=1;break;case 180:*c=-1;*s=0;break;case 270:*c=0;*s=-1;break;default:*c=cos(angle*RAD);*s=sin(angle*RAD);}}
ArRect ar_bounds(ArTransform t){double c,s;trig(t.angle,&c,&s);c=fabs(c);s=fabs(s);double w=t.rect.w*c+t.rect.h*s,h=t.rect.w*s+t.rect.h*c,cx=t.rect.x+t.rect.w*.5,cy=t.rect.y+t.rect.h*.5;int x=(int)floor(cx-w*.5),y=(int)floor(cy-h*.5);return (ArRect){x,y,(int)ceil(cx+w*.5)-x,(int)ceil(cy+h*.5)-y};}
int ar_intersect(ArRect a,ArRect b,ArRect *o){int x=a.x>b.x?a.x:b.x,y=a.y>b.y?a.y:b.y,r=a.x+a.w<b.x+b.w?a.x+a.w:b.x+b.w,d=a.y+a.h<b.y+b.h?a.y+a.h:b.y+b.h;*o=(ArRect){x,y,r-x,d-y};return r>x&&d>y;}
int ar_inverse(ArTransform t,double x,double y,double *u,double *v){if(t.rect.w<=0||t.rect.h<=0)return 0;double c,s;trig(t.angle,&c,&s);double dx=x-t.rect.x-t.rect.w*.5,dy=y-t.rect.y-t.rect.h*.5;double px=(c*dx+s*dy)/t.rect.w+.5,py=(-s*dx+c*dy)/t.rect.h+.5;if(px<0||px>=1||py<0||py>=1)return 0;*u=(t.flip&1)?1-px:px;*v=(t.flip&2)?1-py:py;return 1;}
int ar_hit(ArTransform t,int x,int y){double u,v;return ar_inverse(t,x+.5,y+.5,&u,&v);}

int ar_shape_hit(ArTransform t,int ellipse,int x,int y){double u,v;if(!ar_inverse(t,x+.5,y+.5,&u,&v))return 0;if(!ellipse)return 1;u-=.5;v-=.5;return u*u+v*v<=.25;}
