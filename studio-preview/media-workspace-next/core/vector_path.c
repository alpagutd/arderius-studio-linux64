#include "vector_path.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <math.h>
#include <limits.h>

unsigned ar_path_width(const ArPath *p){return p&&p->style==AR_PATH_STROKE?(p->width?p->width:2):0;}
void ar_path_free(ArPath *p){if(p){free(p->items);memset(p,0,sizeof *p);}}
int ar_path_valid(const ArPath *p){
 if(!p||!p->items||p->count<2||p->count>AR_PATH_MAX||(p->style!=AR_PATH_FILL&&p->style!=AR_PATH_STROKE)||p->width>AR_PATH_WIDTH_MAX||(p->style==AR_PATH_FILL&&p->width))return 0;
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
 ArPath t={malloc(src->count*sizeof *src->items),src->count,src->style,src->width};if(!t.items)return 0;
 memcpy(t.items,src->items,src->count*sizeof *src->items);ar_path_free(out);*out=t;return 1;
}
int ar_path_equal(const ArPath *a,const ArPath *b){return ar_path_valid(a)&&ar_path_valid(b)&&a->style==b->style&&ar_path_width(a)==ar_path_width(b)&&a->count==b->count&&!memcmp(a->items,b->items,a->count*sizeof *a->items);}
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
 uint16_t width=0;trim(&text);if(style==AR_PATH_STROKE&&isdigit((unsigned char)*text)&&(!number(&text,&width)||!width||width>AR_PATH_WIDTH_MAX))return 0;
 ArPathSegment items[AR_PATH_MAX];size_t n=0;
 for(;;){trim(&text);if(!*text)break;if(n==AR_PATH_MAX)return 0;ArPathSegment s={0};
  char op=*text++;if(*text&&!isspace((unsigned char)*text))return 0;
  if(op=='M'||op=='L'){s.op=op=='M'?AR_PATH_MOVE:AR_PATH_LINE;if(!number(&text,&s.x)||!number(&text,&s.y))return 0;}
  else if(op=='C'){s.op=AR_PATH_CUBIC;if(!number(&text,&s.x1)||!number(&text,&s.y1)||!number(&text,&s.x2)||!number(&text,&s.y2)||!number(&text,&s.x)||!number(&text,&s.y))return 0;}
  else if(op=='Z')s.op=AR_PATH_CLOSE;else return 0;
  items[n++]=s;
 }
 ArPath p={items,n,style,width};return ar_path_clone(out,&p);
}
int ar_path_format(const ArPath *p,char *out,size_t cap){
 if(!out||!cap||!ar_path_valid(p))return 0;int n=snprintf(out,cap,"%s",p->style==AR_PATH_FILL?"fill":"stroke");
 if(n<0||(size_t)n>=cap)return 0;size_t used=(size_t)n;
 if(p->style==AR_PATH_STROKE&&ar_path_width(p)!=2){n=snprintf(out+used,cap-used," %u",ar_path_width(p));if(n<0||(size_t)n>=cap-used)return 0;used+=(size_t)n;}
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
int ar_path_handle(const ArPath *p,ArPathHandle h,uint16_t *x,uint16_t *y){
 if(!p||!p->items||h.segment>=p->count||h.role>2||!x||!y)return 0;
 const ArPathSegment *s=p->items+h.segment;
 if(s->op==AR_PATH_CLOSE||(h.role&&s->op!=AR_PATH_CUBIC))return 0;
 *x=h.role==1?s->x1:h.role==2?s->x2:s->x;*y=h.role==1?s->y1:h.role==2?s->y2:s->y;return 1;
}
int ar_path_move_handle(ArPath *p,ArPathHandle h,unsigned x,unsigned y){
 uint16_t a,b;if(x>AR_PATH_SCALE||y>AR_PATH_SCALE||!ar_path_valid(p)||!ar_path_handle(p,h,&a,&b))return 0;
 ArPathSegment *s=p->items+h.segment;
 if(h.role==1){s->x1=x;s->y1=y;}else if(h.role==2){s->x2=x;s->y2=y;}else{s->x=x;s->y=y;}
 return 1;
}
static int cap_coord(int v,int max){return v<0?0:v>max?max:v;}
int ar_path_unpoint(ArTransform t,double x,double y,uint16_t *a,uint16_t *b){
 if(!a||!b||t.rect.w<=0||t.rect.h<=0||!isfinite(x)||!isfinite(y))return 0;
 double dx=x-t.rect.x-t.rect.w*.5,dy=y-t.rect.y-t.rect.h*.5,ang=ar_angle(t.angle)*0.01745329251994329577,c=cos(ang),s=sin(ang);
 double nx=c*dx+s*dy,ny=-s*dx+c*dy;if(t.flip&1)nx=-nx;if(t.flip&2)ny=-ny;
 nx=(nx/t.rect.w+.5)*AR_PATH_SCALE;ny=(ny/t.rect.h+.5)*AR_PATH_SCALE;
 *a=(uint16_t)lround(fmax(0,fmin(AR_PATH_SCALE,nx)));*b=(uint16_t)lround(fmax(0,fmin(AR_PATH_SCALE,ny)));return 1;
}
static int pen_node_valid(ArPenNode a,int w,int h){
 return w>0&&h>0&&w<=AR_PATH_SCALE&&h<=AR_PATH_SCALE&&a.x>=0&&a.x<=w&&a.hx>=0&&a.hx<=w&&a.y>=0&&a.y<=h&&a.hy>=0&&a.hy<=h;
}
int ar_pen_push(ArPen *p,ArPenNode a,int w,int h){
 if(!p||p->count>=AR_PEN_MAX||!pen_node_valid(a,w,h))return 0;
 if(p->count&&p->nodes[p->count-1].x==a.x&&p->nodes[p->count-1].y==a.y)return 0;
 p->nodes[p->count++]=a;return 1;
}
static ArPathSegment pen_segment(ArPenNode a,ArPenNode b,int w,int h){
 int curve=a.x!=a.hx||a.y!=a.hy||b.x!=b.hx||b.y!=b.hy;
 return (ArPathSegment){curve?AR_PATH_CUBIC:AR_PATH_LINE,curve?a.hx:0,curve?a.hy:0,curve?cap_coord(2*b.x-b.hx,w):0,curve?cap_coord(2*b.y-b.hy,h):0,b.x,b.y};
}
static void pen_include(int x,int y,int *l,int *t,int *r,int *b){if(x<*l)*l=x;if(y<*t)*t=y;if(x>*r)*r=x;if(y>*b)*b=y;}
static unsigned norm(int x,int start,int extent){return (unsigned)(((int64_t)(x-start)*AR_PATH_SCALE+extent/2)/extent);}
int ar_pen_build(const ArPen *p,int w,int h,int minbox,int close,unsigned style,ArRect *box,ArPath *out){
 if(!p||!out||!box||p->count<2||p->count>AR_PEN_MAX||minbox<1||minbox>w||minbox>h||(style!=AR_PATH_STROKE&&style!=AR_PATH_FILL)||(style==AR_PATH_FILL&&(!close||p->count<3)))return 0;
 for(size_t i=0;i<p->count;i++)if(!pen_node_valid(p->nodes[i],w,h))return 0;
 ArPathSegment seg[AR_PATH_MAX];size_t n=0;ArPenNode first=p->nodes[0];
 seg[n++]=(ArPathSegment){AR_PATH_MOVE,0,0,0,0,first.x,first.y};
 for(size_t i=1;i<p->count;i++)seg[n++]=pen_segment(p->nodes[i-1],p->nodes[i],w,h);
 if(close){ArPenNode last=p->nodes[p->count-1];if(last.x!=last.hx||last.y!=last.hy||first.x!=first.hx||first.y!=first.hy)seg[n++]=pen_segment(last,first,w,h);seg[n++]=(ArPathSegment){AR_PATH_CLOSE,0,0,0,0,0,0};}
 int l=w,t=h,r=0,b=0;
 for(size_t i=0;i<n;i++){ArPathSegment a=seg[i];if(a.op==AR_PATH_CLOSE)continue;pen_include(a.x,a.y,&l,&t,&r,&b);if(a.op==AR_PATH_CUBIC){pen_include(a.x1,a.y1,&l,&t,&r,&b);pen_include(a.x2,a.y2,&l,&t,&r,&b);}}
 int bw=r-l,bh=b-t;if(bw<minbox){l=cap_coord(l-(minbox-bw)/2,w-minbox);bw=minbox;}if(bh<minbox){t=cap_coord(t-(minbox-bh)/2,h-minbox);bh=minbox;}
 for(size_t i=0;i<n;i++){ArPathSegment *a=seg+i;if(a->op==AR_PATH_CLOSE)continue;a->x=norm(a->x,l,bw);a->y=norm(a->y,t,bh);if(a->op==AR_PATH_CUBIC){a->x1=norm(a->x1,l,bw);a->y1=norm(a->y1,t,bh);a->x2=norm(a->x2,l,bw);a->y2=norm(a->y2,t,bh);}}
 ArPath v={seg,n,style,0};if(!ar_path_clone(out,&v))return 0;*box=(ArRect){l,t,bw,bh};return 1;
}
int ar_pen_parse(ArPen *out,int *close,unsigned *style,const char *s,int w,int h){
 if(!out||!close||!style||!s)return 0;trim(&s);int closed=0;unsigned mode=AR_PATH_STROKE;
 if(!strncmp(s,"open",4)&&isspace((unsigned char)s[4]))s+=4;else if(!strncmp(s,"close",5)&&isspace((unsigned char)s[5])){s+=5;closed=1;}else if(!strncmp(s,"fill",4)&&isspace((unsigned char)s[4])){s+=4;closed=1;mode=AR_PATH_FILL;}else return 0;
 ArPen p={0};for(;;){trim(&s);if(!*s)break;uint16_t a,b,c,d;if(!number(&s,&a)||!number(&s,&b)||!number(&s,&c)||!number(&s,&d)||!ar_pen_push(&p,(ArPenNode){a,b,c,d},w,h))return 0;}
 if(p.count<2||(mode==AR_PATH_FILL&&p.count<3))return 0;*out=p;*close=closed;*style=mode;return 1;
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
 double pad=ar_path_width(p)*.5,l=floor(z.l-pad),r=ceil(z.r+pad),top=floor(z.t-pad),b=ceil(z.b+pad);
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
  else if(distance2(q,e.a,e.b)<=pow(ar_path_width(p)*.5+2,2)){hit=1;break;}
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
 }else for(size_t i=0;i<lines.count;i++){ArPathEdge e=lines.items[i];double radius=ar_path_width(p)*.5;
  int top=(int)floor(fmin(e.a.y,e.b.y)-radius),bottom=(int)ceil(fmax(e.a.y,e.b.y)+radius);if(top<r.y)top=r.y;if(bottom>r.y+r.h)bottom=r.y+r.h;
  for(int y=top;y<bottom;y++){
   double a=0,z=1,dy=e.b.y-e.a.y;if(dy){a=(y+.5-radius-e.a.y)/dy;z=(y+.5+radius-e.a.y)/dy;if(a>z){double q=a;a=z;z=q;}if(a<0)a=0;if(z>1)z=1;if(z<a)continue;}
   double x0=mix(e.a,e.b,a).x,x1=mix(e.a,e.b,z).x;int left=(int)floor(fmin(x0,x1)-radius),right=(int)ceil(fmax(x0,x1)+radius);
   if(left<r.x)left=r.x;if(right>r.x+r.w)right=r.x+r.w;
   int run=-1;for(int x=left;x<right;x++){if(distance2((ArPathPoint){x+.5,y+.5},e.a,e.b)<=radius*radius){if(run<0)run=x;}else if(run>=0){paint(ctx,(ArRect){run,y,x-run,1},color);run=-1;}}if(run>=0)paint(ctx,(ArRect){run,y,right-run,1},color);
  }
 }ar_path_lines_free(&lines);return 1;
}

/* Boundary arrangement: split at intersections, classify both sides by
 * even-odd occupancy, retain directed result boundaries, then stitch simple
 * contours. This avoids rasterizing or relying on a heavyweight library.
 * Refuse ambiguous contour connections and excessive complexity atomically. */
enum { BOOL_EDGE_LIMIT=512, BOOL_BOUNDARY_LIMIT=1024, BOOL_PIECE_LIMIT=8192 };
#define BOOL_EPS 1e-7
static ArPathPoint subpoint(ArPathPoint a,ArPathPoint b){return (ArPathPoint){a.x-b.x,a.y-b.y};}
static double crosspoint(ArPathPoint a,ArPathPoint b){return a.x*b.y-a.y*b.x;}
static double dotpoint(ArPathPoint a,ArPathPoint b){return a.x*b.x+a.y*b.y;}
static int samepoint(ArPathPoint a,ArPathPoint b){ArPathPoint v=subpoint(a,b);return dotpoint(v,v)<BOOL_EPS*BOOL_EPS;}
static void addcut(double *v,size_t *n,double t){if(t>=-BOOL_EPS&&t<=1+BOOL_EPS)v[(*n)++]=fmax(0,fmin(1,t));}
static void cuts_for(ArPathEdge a,ArPathEdge b,double *v,size_t *n){
 ArPathPoint u=subpoint(a.b,a.a),w=subpoint(b.b,b.a),q=subpoint(b.a,a.a);
 double d=crosspoint(u,w),uu=dotpoint(u,u),ww=dotpoint(w,w);if(uu<BOOL_EPS*BOOL_EPS||ww<BOOL_EPS*BOOL_EPS)return;
 if(fabs(d)>BOOL_EPS*sqrt(uu*ww)){
  double t=crosspoint(q,w)/d,s=crosspoint(q,u)/d;
  if(s>=-BOOL_EPS&&s<=1+BOOL_EPS)addcut(v,n,t);
 }else if(fabs(crosspoint(q,u))<=BOOL_EPS*sqrt(uu)){
  addcut(v,n,dotpoint(q,u)/uu);addcut(v,n,dotpoint(subpoint(b.b,a.a),u)/uu);
 }
}
static int inside_lines(const ArPathLines *l,ArPathPoint p){
 int hit=0;for(size_t i=0;i<l->count;i++){double x;if(crossing(l->items[i],p.y,&x)&&x>p.x)hit=!hit;}return hit;
}
static int bool_inside(const ArPathLines *a,const ArPathLines *b,ArBoolean op,ArPathPoint p){
 int x=inside_lines(a,p),y=inside_lines(b,p);
 switch(op){case AR_BOOL_UNION:return x||y;case AR_BOOL_INTERSECT:return x&&y;case AR_BOOL_DIFFERENCE:return x&&!y;case AR_BOOL_XOR:return x!=y;default:return 0;}
}
typedef struct {ArPathEdge edge;int used;} BoolEdge;
static int add_boundary(BoolEdge *v,size_t *n,ArPathEdge e){
 for(size_t i=0;i<*n;i++){
  if(samepoint(v[i].edge.a,e.a)&&samepoint(v[i].edge.b,e.b))return 1;
  if(samepoint(v[i].edge.a,e.b)&&samepoint(v[i].edge.b,e.a))return 0;
 }
 if(*n==BOOL_BOUNDARY_LIMIT)return 0;v[(*n)++]=(BoolEdge){e,0};return 1;
}
static int redundant_point(ArPathPoint a,ArPathPoint b,ArPathPoint c){
 ArPathPoint u=subpoint(b,a),v=subpoint(c,b);
 return fabs(crosspoint(u,v))<=BOOL_EPS*(sqrt(dotpoint(u,u))+sqrt(dotpoint(v,v)))&&dotpoint(u,v)>0;
}
static int quantpoint(ArPathPoint p,ArRect box,uint16_t *x,uint16_t *y){
 double a=(p.x-box.x)*AR_PATH_SCALE/box.w,b=(p.y-box.y)*AR_PATH_SCALE/box.h;
 if(a<-.001||b<-.001||a>AR_PATH_SCALE+.001||b>AR_PATH_SCALE+.001)return 0;
 *x=(uint16_t)lround(fmax(0,fmin(AR_PATH_SCALE,a)));*y=(uint16_t)lround(fmax(0,fmin(AR_PATH_SCALE,b)));return 1;
}
int ar_path_boolean(const ArPath *a,ArTransform ta,const ArPath *b,ArTransform tb,ArBoolean op,int pw,int ph,int minbox,ArRect *box,ArPath *out){
 if(!box||!out||!a||!b||a->style!=AR_PATH_FILL||b->style!=AR_PATH_FILL||(unsigned)op>=AR_BOOL_COUNT||pw<minbox||ph<minbox||pw>AR_PATH_SCALE||ph>AR_PATH_SCALE||minbox<1)return 0;
 ArPathLines la={0},lb={0};BoolEdge *boundary=NULL;int ok=0;
 if(!ar_path_flatten(a,ta,.25,&la)||!ar_path_flatten(b,tb,.25,&lb)||la.count+lb.count>BOOL_EDGE_LIMIT)goto done;
 size_t total=la.count+lb.count,n=0,pieces=0;ArPathEdge edges[BOOL_EDGE_LIMIT];
 memcpy(edges,la.items,la.count*sizeof *edges);memcpy(edges+la.count,lb.items,lb.count*sizeof *edges);
 boundary=calloc(BOOL_BOUNDARY_LIMIT,sizeof *boundary);if(!boundary)goto done;
 for(size_t i=0;i<total;i++){
  ArPathEdge e=edges[i];ArPathPoint d=subpoint(e.b,e.a);double len=sqrt(dotpoint(d,d));if(len<BOOL_EPS)continue;
  double cuts[2*BOOL_EDGE_LIMIT+2]={0,1};size_t cn=2;
  for(size_t j=0;j<total;j++)if(i!=j)cuts_for(e,edges[j],cuts,&cn);
  qsort(cuts,cn,sizeof *cuts,cmp_double);
  for(size_t k=1;k<cn;k++){
   double diff=cuts[k]-cuts[k-1];if(diff*len<BOOL_EPS)continue;if(++pieces>BOOL_PIECE_LIMIT)goto done;
   ArPathPoint p=mix(e.a,e.b,cuts[k-1]),q=mix(e.a,e.b,cuts[k]),m=mix(p,q,.5);
   /* Keep both probes inside the local face: shrink the step near a
    * distinct edge instead of testing across a thin nearby feature. */
   double probe=fmin(.0001,diff*len*.01);
   for(size_t j=0;j<total;j++){double dist=sqrt(distance2(m,edges[j].a,edges[j].b));if(dist>BOOL_EPS&&dist*.25<probe)probe=dist*.25;}
   if(probe<BOOL_EPS*.25)goto done;
   ArPathPoint normal={-d.y/len*probe,d.x/len*probe};
   int left=bool_inside(&la,&lb,op,(ArPathPoint){m.x+normal.x,m.y+normal.y});
   int right=bool_inside(&la,&lb,op,(ArPathPoint){m.x-normal.x,m.y-normal.y});
   if(left!=right&&!add_boundary(boundary,&n,left?(ArPathEdge){p,q}:(ArPathEdge){q,p}))goto done;
  }
 }
 if(!n)goto done;
 Bounds z={HUGE_VAL,HUGE_VAL,-HUGE_VAL,-HUGE_VAL};
 size_t next[BOOL_BOUNDARY_LIMIT],uses[BOOL_BOUNDARY_LIMIT]={0};
 /* At contacts (including XOR crossings), keep the selected face on
  * the left: choose the first outgoing ray clockwise from the reverse
  * incoming ray. Verify a permutation before following any contours. */
 for(size_t i=0;i<n;i++){
  ArPathEdge e=boundary[i].edge;double reverse=atan2(e.a.y-e.b.y,e.a.x-e.b.x),best=7.;size_t pick=n;
  for(size_t j=0;j<n;j++)if(samepoint(boundary[j].edge.a,e.b)){
   ArPathEdge f=boundary[j].edge;double angle=atan2(f.b.y-f.a.y,f.b.x-f.a.x);
   double turn=fmod(reverse-angle+2*3.141592653589793,2*3.141592653589793);
   if(turn<best){best=turn;pick=j;}
  }
  if(pick==n||++uses[pick]!=1)goto done;next[i]=pick;include(&z,e.a);include(&z,e.b);
 }
 if(z.l<-BOOL_EPS||z.t<-BOOL_EPS||z.r>pw+BOOL_EPS||z.b>ph+BOOL_EPS)goto done;
 int x=(int)floor(fmax(0,z.l+BOOL_EPS)),y=(int)floor(fmax(0,z.t+BOOL_EPS)),w=(int)ceil(fmin(pw,z.r-BOOL_EPS))-x,h=(int)ceil(fmin(ph,z.b-BOOL_EPS))-y;
 if(w<minbox){x=cap_coord(x-(minbox-w)/2,pw-minbox);w=minbox;}if(h<minbox){y=cap_coord(y-(minbox-h)/2,ph-minbox);h=minbox;}
 ArRect bounds={x,y,w,h};ArPathSegment items[AR_PATH_MAX];size_t count=0;
 for(size_t i=0;i<n;i++)if(!boundary[i].used){
  ArPathPoint ring[BOOL_BOUNDARY_LIMIT];size_t nr=0,j=i;
  do{
   if(boundary[j].used||nr==BOOL_BOUNDARY_LIMIT)goto done;
   boundary[j].used=1;ring[nr++]=boundary[j].edge.a;
   j=next[j];
  }while(j!=i);
  if(nr<3)goto done;
  for(size_t k=0;k<nr&&nr>3;){if(redundant_point(ring[(k+nr-1)%nr],ring[k],ring[(k+1)%nr])){memmove(ring+k,ring+k+1,(--nr-k)*sizeof *ring);if(k)k--;}else k++;}
  if(nr+1>AR_PATH_MAX-count)goto done;
  int64_t area=0;size_t start=count;
  for(size_t k=0;k<nr;k++){
   ArPathSegment seg={k?AR_PATH_LINE:AR_PATH_MOVE,0,0,0,0,0,0};if(!quantpoint(ring[k],bounds,&seg.x,&seg.y))goto done;
   if(k&&seg.x==items[count-1].x&&seg.y==items[count-1].y)goto done;
   items[count++]=seg;
  }
  if(items[start].x==items[count-1].x&&items[start].y==items[count-1].y)goto done;
  for(size_t k=start;k<count;k++){ArPathSegment p=items[k],q=items[k+1==count?start:k+1];area+=(int64_t)p.x*q.y-(int64_t)p.y*q.x;}
  if(!area)goto done;items[count++]=(ArPathSegment){AR_PATH_CLOSE,0,0,0,0,0,0};
 }
 {ArPath p={items,count,AR_PATH_FILL,0};if(!ar_path_clone(out,&p))goto done;}
 *box=bounds;ok=1;
 done:free(boundary);ar_path_lines_free(&la);ar_path_lines_free(&lb);return ok;
}
