#include "vector_path.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <math.h>
#include <limits.h>

void ar_path_free(ArPath *p){if(p){free(p->items);memset(p,0,sizeof *p);}}
int ar_path_valid(const ArPath *p){
 if(!p||!p->items||p->count<2||p->count>AR_PATH_MAX||(p->style!=AR_PATH_FILL&&p->style!=AR_PATH_STROKE))return 0;
 int open=0,drawn=0,any=0;
 for(size_t i=0;i<p->count;i++){
  const ArPathSegment *s=p->items+i;
  if(s->x>AR_PATH_SCALE||s->y>AR_PATH_SCALE||s->x1>AR_PATH_SCALE||s->y1>AR_PATH_SCALE||s->x2>AR_PATH_SCALE||s->y2>AR_PATH_SCALE)return 0;
  if(s->op!=AR_PATH_CUBIC&&(s->x1||s->y1||s->x2||s->y2))return 0;
  if(s->op==AR_PATH_MOVE){if(open&&(!drawn||p->style==AR_PATH_FILL))return 0;open=1;drawn=0;}
  else if(s->op==AR_PATH_LINE||s->op==AR_PATH_CUBIC){if(!open)return 0;drawn=any=1;}
  else if(s->op==AR_PATH_CLOSE){if(!open||!drawn||s->x||s->y)return 0;open=0;}
  else return 0;
 }
 return any&&(!open||(drawn&&p->style==AR_PATH_STROKE));
}
int ar_path_clone(ArPath *out,const ArPath *src){
 if(!out||!ar_path_valid(src))return 0;
 ArPath t={malloc(src->count*sizeof *src->items),src->count,src->style};if(!t.items)return 0;
 memcpy(t.items,src->items,src->count*sizeof *src->items);ar_path_free(out);*out=t;return 1;
}
static void trim(const char **p){while(isspace((unsigned char)**p))++*p;}
static int number(const char **p,uint16_t *out){
 trim(p);unsigned v=0;if(!isdigit((unsigned char)**p))return 0;
 while(isdigit((unsigned char)**p)){v=v*10+(unsigned)(*(*p)++-'0');if(v>AR_PATH_SCALE)return 0;}
 if(**p&&!isspace((unsigned char)**p))return 0;*out=(uint16_t)v;return 1;
}
int ar_path_parse(ArPath *out,const char *text){
 if(!out||!text)return 0;trim(&text);unsigned style=0;
 if(!strncmp(text,"stroke",6)&&isspace((unsigned char)text[6])){style=AR_PATH_STROKE;text+=6;}
 else if(!strncmp(text,"fill",4)&&isspace((unsigned char)text[4])){style=AR_PATH_FILL;text+=4;}else return 0;
 ArPathSegment items[AR_PATH_MAX];size_t n=0;
 for(;;){trim(&text);if(!*text)break;if(n==AR_PATH_MAX)return 0;ArPathSegment s={0};
  char op=*text++;if(*text&&!isspace((unsigned char)*text))return 0;
  if(op=='M'||op=='L'){s.op=op=='M'?AR_PATH_MOVE:AR_PATH_LINE;if(!number(&text,&s.x)||!number(&text,&s.y))return 0;}
  else if(op=='C'){s.op=AR_PATH_CUBIC;if(!number(&text,&s.x1)||!number(&text,&s.y1)||!number(&text,&s.x2)||!number(&text,&s.y2)||!number(&text,&s.x)||!number(&text,&s.y))return 0;}
  else if(op=='Z')s.op=AR_PATH_CLOSE;else return 0;
  items[n++]=s;
 }
 ArPath p={items,n,style};return ar_path_clone(out,&p);
}
int ar_path_format(const ArPath *p,char *out,size_t cap){
 if(!out||!cap||!ar_path_valid(p))return 0;int n=snprintf(out,cap,"%s",p->style==AR_PATH_FILL?"fill":"stroke");
 if(n<0||(size_t)n>=cap)return 0;size_t used=(size_t)n;
 for(size_t i=0;i<p->count;i++){const ArPathSegment *s=p->items+i;
  if(s->op==AR_PATH_CLOSE)n=snprintf(out+used,cap-used," Z");
  else if(s->op==AR_PATH_CUBIC)n=snprintf(out+used,cap-used," C %u %u %u %u %u %u",s->x1,s->y1,s->x2,s->y2,s->x,s->y);
  else n=snprintf(out+used,cap-used," %c %u %u",s->op==AR_PATH_MOVE?'M':'L',s->x,s->y);
  if(n<0||(size_t)n>=cap-used)return 0;used+=(size_t)n;
 }return 1;
}
ArPathPoint ar_path_point(ArTransform t,unsigned x,unsigned y){
 double dx=((double)x/AR_PATH_SCALE-.5)*t.rect.w,dy=((double)y/AR_PATH_SCALE-.5)*t.rect.h;
 if(t.flip&1)dx=-dx;if(t.flip&2)dy=-dy;double a=ar_angle(t.angle)*0.01745329251994329577,c=cos(a),s=sin(a);
 return (ArPathPoint){t.rect.x+t.rect.w*.5+c*dx-s*dy,t.rect.y+t.rect.h*.5+s*dx+c*dy};
}
static ArPathPoint mix(ArPathPoint a,ArPathPoint b,double t){return (ArPathPoint){a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};}
static ArPathPoint cubic(ArPathPoint a,ArPathPoint b,ArPathPoint c,ArPathPoint d,double t){return mix(mix(mix(a,b,t),mix(b,c,t),t),mix(mix(b,c,t),mix(c,d,t),t),t);}
typedef struct {double l,t,r,b;} Bounds;
static void include(Bounds *z,ArPathPoint a){if(a.x<z->l)z->l=a.x;if(a.x>z->r)z->r=a.x;if(a.y<z->t)z->t=a.y;if(a.y>z->b)z->b=a.y;}
static void extrema(Bounds *z,ArPathPoint p0,ArPathPoint p1,ArPathPoint p2,ArPathPoint p3,int y){
 double a=y?p0.y:p0.x,b=y?p1.y:p1.x,c=y?p2.y:p2.x,d=y?p3.y:p3.x;
 double A=-a+3*b-3*c+d,B=2*(a-2*b+c),C=b-a,roots[2];int n=0;
 if(fabs(A)<1e-12){if(fabs(B)>1e-12)roots[n++]=-C/B;}
 else {double disc=B*B-4*A*C;if(disc>=0){double root=sqrt(disc);roots[n++]=(-B-root)/(2*A);roots[n++]=(-B+root)/(2*A);}}
 for(int i=0;i<n;i++)if(roots[i]>0&&roots[i]<1)include(z,cubic(p0,p1,p2,p3,roots[i]));
}
int ar_path_bounds(const ArPath *p,ArTransform t,ArRect *out){
 if(!out||!ar_path_valid(p)||t.rect.w<=0||t.rect.h<=0)return 0;
 Bounds z={HUGE_VAL,HUGE_VAL,-HUGE_VAL,-HUGE_VAL};ArPathPoint at={0,0},first={0,0};
 for(size_t i=0;i<p->count;i++){const ArPathSegment *s=p->items+i;ArPathPoint end=ar_path_point(t,s->x,s->y);
  if(s->op==AR_PATH_MOVE){at=first=end;continue;}
  if(s->op==AR_PATH_CLOSE)end=first;
  include(&z,at);include(&z,end);
  if(s->op==AR_PATH_CUBIC){ArPathPoint b=ar_path_point(t,s->x1,s->y1),c=ar_path_point(t,s->x2,s->y2);extrema(&z,at,b,c,end,0);extrema(&z,at,b,c,end,1);}
  at=end;
 }
 double pad=p->style==AR_PATH_STROKE?1:0,l=floor(z.l-pad),r=ceil(z.r+pad),top=floor(z.t-pad),b=ceil(z.b+pad);
 if(l<INT_MIN||top<INT_MIN||r>INT_MAX||b>INT_MAX||r-l>INT_MAX||b-top>INT_MAX)return 0;
 *out=(ArRect){(int)l,(int)top,(int)(r-l),(int)(b-top)};return 1;
}
void ar_path_lines_free(ArPathLines *l){if(l){free(l->items);memset(l,0,sizeof *l);}}
static int edge(ArPathLines *l,ArPathPoint a,ArPathPoint b){
 if(l->count==AR_PATH_EDGE_MAX)return 0;
 if(l->count==l->capacity){size_t n=l->capacity?l->capacity*2:32;ArPathEdge *p=realloc(l->items,n*sizeof *p);if(!p)return 0;l->items=p;l->capacity=n;}
 l->items[l->count++]=(ArPathEdge){a,b};return 1;
}
static double distance2(ArPathPoint p,ArPathPoint a,ArPathPoint b){
 double dx=b.x-a.x,dy=b.y-a.y,q=dx*dx+dy*dy,u=q?((p.x-a.x)*dx+(p.y-a.y)*dy)/q:0;
 if(u<0)u=0;if(u>1)u=1;dx=p.x-(a.x+u*dx);dy=p.y-(a.y+u*dy);return dx*dx+dy*dy;
}
static int flatten_cubic(ArPathLines *l,ArPathPoint a,ArPathPoint b,ArPathPoint c,ArPathPoint d,double tol2,unsigned depth){
 if(distance2(b,a,d)<=tol2&&distance2(c,a,d)<=tol2)return edge(l,a,d);
 if(depth==12)return 0;
 ArPathPoint ab=mix(a,b,.5),bc=mix(b,c,.5),cd=mix(c,d,.5),abc=mix(ab,bc,.5),bcd=mix(bc,cd,.5),mid=mix(abc,bcd,.5);
 return flatten_cubic(l,a,ab,abc,mid,tol2,depth+1)&&flatten_cubic(l,mid,bcd,cd,d,tol2,depth+1);
}
int ar_path_flatten(const ArPath *p,ArTransform t,double tolerance,ArPathLines *out){
 if(!out||!ar_path_valid(p)||t.rect.w<=0||t.rect.h<=0||!isfinite(tolerance)||tolerance<=0)return 0;
 ArPathLines l={0};ArPathPoint at={0,0},first={0,0};
 for(size_t i=0;i<p->count;i++){const ArPathSegment *s=p->items+i;ArPathPoint end=ar_path_point(t,s->x,s->y);
  if(s->op==AR_PATH_MOVE){at=first=end;continue;}
  if(s->op==AR_PATH_CLOSE)end=first;
  if(s->op==AR_PATH_CUBIC){if(!flatten_cubic(&l,at,ar_path_point(t,s->x1,s->y1),ar_path_point(t,s->x2,s->y2),end,tolerance*tolerance,0))goto bad;}
  else if(!edge(&l,at,end))goto bad;
  at=end;
 }ar_path_lines_free(out);*out=l;return 1;
 bad:ar_path_lines_free(&l);return 0;
}
static int crossing(ArPathEdge e,double y,double *x){
 if((e.a.y>y)==(e.b.y>y))return 0;*x=e.a.x+(y-e.a.y)*(e.b.x-e.a.x)/(e.b.y-e.a.y);return 1;
}
int ar_path_hit(const ArPath *p,ArTransform t,int x,int y){
 ArRect r;if(!ar_path_bounds(p,t,&r)||(int64_t)x<(int64_t)r.x-3||(int64_t)y<(int64_t)r.y-3||(int64_t)x>(int64_t)r.x+r.w+3||(int64_t)y>(int64_t)r.y+r.h+3)return 0;
 ArPathLines lines={0};if(!ar_path_flatten(p,t,.25,&lines))return 0;
 int hit=0;ArPathPoint q={x+.5,y+.5};
 for(size_t i=0;i<lines.count;i++){ArPathEdge e=lines.items[i];double cross;
  if(p->style==AR_PATH_FILL){if(crossing(e,q.y,&cross)&&cross>q.x)hit=!hit;}
  else if(distance2(q,e.a,e.b)<=9){hit=1;break;}
 }ar_path_lines_free(&lines);return hit;
}
static int cmp_double(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
int ar_path_raster(const ArPath *p,ArTransform t,ArRect clip,unsigned color,ArPathSpan paint,void *ctx){
 ArRect b,r;if(!paint||!ar_path_bounds(p,t,&b))return 0;if(!ar_intersect(b,clip,&r))return 1;
 ArPathLines lines={0};if(!ar_path_flatten(p,t,.25,&lines))return 0;
 if(p->style==AR_PATH_FILL){
  double *cross=malloc(lines.count*sizeof *cross);if(!cross){ar_path_lines_free(&lines);return 0;}
  for(int y=r.y;y<r.y+r.h;y++){size_t n=0;for(size_t i=0;i<lines.count;i++){double x;if(crossing(lines.items[i],y+.5,&x))cross[n++]=x;}
   qsort(cross,n,sizeof *cross,cmp_double);for(size_t i=0;i+1<n;i+=2){int l=(int)ceil(cross[i]-.5),right=(int)ceil(cross[i+1]-.5);if(l<r.x)l=r.x;if(right>r.x+r.w)right=r.x+r.w;if(right>l)paint(ctx,(ArRect){l,y,right-l,1},color);}
  }free(cross);
 }else for(size_t i=0;i<lines.count;i++){ArPathEdge e=lines.items[i];
  int top=(int)floor(fmin(e.a.y,e.b.y)-1),bottom=(int)ceil(fmax(e.a.y,e.b.y)+1);if(top<r.y)top=r.y;if(bottom>r.y+r.h)bottom=r.y+r.h;
  for(int y=top;y<bottom;y++){
   double a=0,z=1,dy=e.b.y-e.a.y;if(dy){a=(y+.5-1-e.a.y)/dy;z=(y+.5+1-e.a.y)/dy;if(a>z){double q=a;a=z;z=q;}if(a<0)a=0;if(z>1)z=1;if(z<a)continue;}
   double x0=mix(e.a,e.b,a).x,x1=mix(e.a,e.b,z).x;int left=(int)floor(fmin(x0,x1)-1),right=(int)ceil(fmax(x0,x1)+1);
   if(left<r.x)left=r.x;if(right>r.x+r.w)right=r.x+r.w;
   int run=-1;for(int x=left;x<right;x++){if(distance2((ArPathPoint){x+.5,y+.5},e.a,e.b)<=1){if(run<0)run=x;}else if(run>=0){paint(ctx,(ArRect){run,y,x-run,1},color);run=-1;}}if(run>=0)paint(ctx,(ArRect){run,y,right-run,1},color);
  }
 }ar_path_lines_free(&lines);return 1;
}
