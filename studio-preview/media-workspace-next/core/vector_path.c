#include "vector_path.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <math.h>
#include <limits.h>

static int valid_node_links(const ArPath *p);
unsigned ar_path_width(const ArPath *p){return p&&p->style==AR_PATH_STROKE?(p->width?p->width:2):0;}
void ar_path_free(ArPath *p){if(p){free(p->items);memset(p,0,sizeof *p);}}
int ar_path_valid(const ArPath *p){
 if(!p||!p->items||p->count<2||p->count>AR_PATH_MAX||(p->style!=AR_PATH_FILL&&p->style!=AR_PATH_STROKE)||p->width>AR_PATH_WIDTH_MAX||(p->style==AR_PATH_FILL&&p->width))return 0;
 int open=0,drawn=0,any=0;
 for(size_t i=0;i<p->count;i++){
  const ArPathSegment *s=p->items+i;
  if(s->x>AR_PATH_SCALE||s->y>AR_PATH_SCALE||s->x1>AR_PATH_SCALE||s->y1>AR_PATH_SCALE||s->x2>AR_PATH_SCALE||s->y2>AR_PATH_SCALE)return 0;
  if(s->node>AR_NODE_SYMMETRIC||(s->op==AR_PATH_CLOSE&&s->node))return 0;
  if(s->op!=AR_PATH_CUBIC&&(s->x1||s->y1||s->x2||s->y2))return 0;
  if(s->op==AR_PATH_MOVE){if(open&&(!drawn||p->style==AR_PATH_FILL))return 0;open=1;drawn=0;}
  else if(s->op==AR_PATH_LINE||s->op==AR_PATH_CUBIC){if(!open)return 0;drawn=any=1;}
  else if(s->op==AR_PATH_CLOSE){if(!open||!drawn||s->x||s->y)return 0;open=0;}
  else return 0;
 }
 return any&&(!open||(drawn&&p->style==AR_PATH_STROKE))&&valid_node_links(p);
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
  trim(&text);if((*text=='S'||*text=='Y')&&(!text[1]||isspace((unsigned char)text[1]))){s.node=*text++=='S'?AR_NODE_SMOOTH:AR_NODE_SYMMETRIC;}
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
  if(s->node){if(cap-used<3)return 0;out[used++]=' ';out[used++]=s->node==AR_NODE_SMOOTH?'S':'Y';out[used]=0;}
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
/* The explicit end at the start of a closed contour is one topological
 * node, even though the native M/L/C/Z encoding contains both coordinates. */
static size_t contour_start(const ArPath *p,size_t i){while(i&&p->items[i].op!=AR_PATH_MOVE)i--;return i;}
static size_t contour_end(const ArPath *p,size_t i){while(i+1<p->count&&p->items[i+1].op!=AR_PATH_MOVE&&p->items[i+1].op!=AR_PATH_CLOSE)i++;return i;}
static int seam(const ArPath *p,size_t i){
 if(i==0||i+1>=p->count||p->items[i].op==AR_PATH_MOVE||p->items[i+1].op!=AR_PATH_CLOSE)return 0;
 const ArPathSegment *a=p->items+contour_start(p,i),*b=p->items+i;return a->x==b->x&&a->y==b->y;
}
size_t ar_path_anchor(const ArPath *p,size_t i){
 if(!p||!p->items||i>=p->count||p->items[i].op==AR_PATH_CLOSE)return SIZE_MAX;
 return seam(p,i)?contour_start(p,i):i;
}
static size_t incoming(const ArPath *p,size_t i){
 if(p->items[i].op!=AR_PATH_MOVE)return i;
 size_t end=contour_end(p,i);return seam(p,end)?end:SIZE_MAX;
}
static size_t outgoing(const ArPath *p,size_t i){
 return i+1<p->count&&p->items[i+1].op!=AR_PATH_MOVE?i+1:SIZE_MAX;
}
static int node_range(int64_t x,int64_t y){return x>=0&&x<=AR_PATH_SCALE&&y>=0&&y<=AR_PATH_SCALE;}
static int shift_xy(uint16_t *x,uint16_t *y,int dx,int dy){
 int64_t a=(int64_t)*x+dx,b=(int64_t)*y+dy;if(!node_range(a,b))return 0;*x=(uint16_t)a;*y=(uint16_t)b;return 1;
}
int ar_path_node_toggle(const ArPath *p,ArNodeSelection *s,size_t i){
 i=ar_path_anchor(p,i);if(!s||i==SIZE_MAX)return 0;s->chosen[i]^=1;return 1;
}
size_t ar_path_node_count(const ArNodeSelection *s){size_t n=0;if(s)for(size_t i=0;i<AR_PATH_MAX;i++)n+=!!s->chosen[i];return n;}
static int shift_anchor(ArPath *p,size_t i,int dx,int dy){
 size_t a=incoming(p,i),b=outgoing(p,i);ArPathSegment *n=p->items+i;
 if(!shift_xy(&n->x,&n->y,dx,dy))return 0;
 if(a!=SIZE_MAX){ArPathSegment *z=p->items+a;if(a!=i){z->x=n->x;z->y=n->y;}if(z->op==AR_PATH_CUBIC&&!shift_xy(&z->x2,&z->y2,dx,dy))return 0;}
 if(b!=SIZE_MAX&&p->items[b].op==AR_PATH_CUBIC&&!shift_xy(&p->items[b].x1,&p->items[b].y1,dx,dy))return 0;
 return 1;
}
int ar_path_move_nodes(ArPath *p,const ArNodeSelection *s,int dx,int dy){
 if(!ar_path_valid(p)||!s||!ar_path_node_count(s))return 0;
 ArPathSegment copy[AR_PATH_MAX];memcpy(copy,p->items,p->count*sizeof *copy);ArPath q=*p;q.items=copy;
 for(size_t i=0;i<AR_PATH_MAX;i++)if(s->chosen[i]&&(ar_path_anchor(p,i)!=i||!shift_anchor(&q,i,dx,dy)))return 0;
 for(size_t i=0;i<p->count;i++)if(ar_path_anchor(p,i)!=ar_path_anchor(&q,i))return 0;
 if(!ar_path_valid(&q))return 0;memcpy(p->items,copy,p->count*sizeof *copy);return 1;
}
static int set_xy(uint16_t *x,uint16_t *y,double a,double b){
 if(!isfinite(a)||!isfinite(b)||a<-.000001||b<-.000001||a>AR_PATH_SCALE+.000001||b>AR_PATH_SCALE+.000001)return 0;
 *x=(uint16_t)lround(fmax(0,fmin(AR_PATH_SCALE,a)));*y=(uint16_t)lround(fmax(0,fmin(AR_PATH_SCALE,b)));return 1;
}
/* Geometry-preserving line -> cubic conversion (up to normalized rounding). */
static void cubicize(ArPath *p,size_t i){
 ArPathSegment *s=p->items+i,*a=p->items+i-1;if(s->op!=AR_PATH_LINE)return;
 s->op=AR_PATH_CUBIC;s->x1=(2*a->x+s->x+1)/3;s->y1=(2*a->y+s->y+1)/3;
 s->x2=(a->x+2*s->x+1)/3;s->y2=(a->y+2*s->y+1)/3;
}
static int node_pair(const ArPath *p,size_t i,size_t *a,size_t *b){
 *a=incoming(p,i);*b=outgoing(p,i);
 return *a!=SIZE_MAX&&*b!=SIZE_MAX&&p->items[*a].op!=AR_PATH_CLOSE&&p->items[*b].op!=AR_PATH_CLOSE;
}
static int valid_node_links(const ArPath *p){
 for(size_t i=0;i<p->count;i++)if(p->items[i].node){
  size_t a,b;if(ar_path_anchor(p,i)!=i||!node_pair(p,i,&a,&b)||p->items[a].op!=AR_PATH_CUBIC||p->items[b].op!=AR_PATH_CUBIC)return 0;
  const ArPathSegment *n=p->items+i,*in=p->items+a,*out=p->items+b;
  double ax=(double)in->x2-n->x,ay=(double)in->y2-n->y,bx=(double)out->x1-n->x,by=(double)out->y1-n->y;
  double al=hypot(ax,ay),bl=hypot(bx,by);
  /* One normalized unit of rounding per coordinate is permitted. */
  if(ax*bx+ay*by>2.||fabs(ax*by-ay*bx)>2*(al+bl)+2.)return 0;
  if(n->node==AR_NODE_SYMMETRIC&&(fabs(ax+bx)>1.||fabs(ay+by)>1.))return 0;
 }return 1;
}
int ar_path_set_node_kind(ArPath *p,size_t i,ArNodeKind kind){
 if(!ar_path_valid(p)||(unsigned)kind>AR_NODE_SYMMETRIC||(i=ar_path_anchor(p,i))==SIZE_MAX)return 0;
 if(kind==AR_NODE_CORNER){p->items[i].node=0;return 1;}
 size_t a,b;if(!node_pair(p,i,&a,&b))return 0;
 ArPathSegment copy[AR_PATH_MAX];memcpy(copy,p->items,p->count*sizeof *copy);ArPath q=*p;q.items=copy;
 cubicize(&q,a);cubicize(&q,b);ArPathSegment *n=copy+i,*in=copy+a,*out=copy+b;
 double vx=out->x1-(double)n->x,vy=out->y1-(double)n->y,lout=hypot(vx,vy);
 double ix=n->x-(double)in->x2,iy=n->y-(double)in->y2,lin=hypot(ix,iy);
 if(lout>0){vx/=lout;vy/=lout;}else if(lin>0){vx=ix/lin;vy=iy/lin;}else return 0;
 if(kind==AR_NODE_SYMMETRIC)lin=lout=fmax(lin,lout);else{if(!lin)lin=lout;if(!lout)lout=lin;}
 if(!set_xy(&in->x2,&in->y2,n->x-vx*lin,n->y-vy*lin)||!set_xy(&out->x1,&out->y1,n->x+vx*lout,n->y+vy*lout))return 0;
 n->node=kind;if(!ar_path_valid(&q))return 0;memcpy(p->items,copy,p->count*sizeof *copy);return 1;
}
int ar_path_move_handle(ArPath *p,ArPathHandle h,unsigned x,unsigned y){
 uint16_t oldx,oldy;if(x>AR_PATH_SCALE||y>AR_PATH_SCALE||!ar_path_valid(p)||!ar_path_handle(p,h,&oldx,&oldy))return 0;
 if(!h.role){ArNodeSelection s={{0}};ar_path_node_toggle(p,&s,h.segment);return ar_path_move_nodes(p,&s,(int)x-oldx,(int)y-oldy);}
 size_t i=ar_path_anchor(p,h.role==1?h.segment-1:h.segment);if(i==SIZE_MAX)return 0;
 ArPathSegment copy[AR_PATH_MAX];memcpy(copy,p->items,p->count*sizeof *copy);ArPath q=*p;q.items=copy;ArPathSegment *n=copy+i,*s=copy+h.segment;
 if(n->node){
  size_t a,b;if(!node_pair(&q,i,&a,&b)||copy[a].op!=AR_PATH_CUBIC||copy[b].op!=AR_PATH_CUBIC)return 0;
  uint16_t *ox=h.role==1?&copy[a].x2:&copy[b].x1,*oy=h.role==1?&copy[a].y2:&copy[b].y1;
  double vx=(double)x-n->x,vy=(double)y-n->y,len=hypot(vx,vy);
  double other=hypot((double)*ox-n->x,(double)*oy-n->y);
  double scale=n->node==AR_NODE_SYMMETRIC?1.:len>0?other/len:0.;
  if(len==0&&n->node==AR_NODE_SMOOTH&&other>0)return 0;
  if(!set_xy(ox,oy,n->x-vx*scale,n->y-vy*scale))return 0;
 }
 if(h.role==1){s->x1=x;s->y1=y;}else{s->x2=x;s->y2=y;}
 if(!ar_path_valid(&q))return 0;memcpy(p->items,copy,p->count*sizeof *copy);return 1;
}
static uint16_t half(unsigned a,unsigned b){return (uint16_t)((a+b+1)/2);}
static uint16_t quarter(unsigned a,unsigned b,unsigned c){return (uint16_t)((a+2*b+c+2)/4);}
static uint16_t eighth(unsigned a,unsigned b,unsigned c,unsigned d){return (uint16_t)((a+3*b+3*c+d+4)/8);}
static ArPathSegment line_node(unsigned x,unsigned y){return (ArPathSegment){AR_PATH_LINE,0,0,0,0,x,y,0};}
int ar_path_split_after(const ArPath *p,size_t i,ArPath *out,size_t *new_anchor){
 if(!out||!new_anchor||!ar_path_valid(p)||p->count==AR_PATH_MAX||(i=ar_path_anchor(p,i))==SIZE_MAX)return 0;
 size_t k=outgoing(p,i);if(k==SIZE_MAX)return 0;
 ArPathSegment seg[AR_PATH_MAX];memcpy(seg,p->items,k*sizeof *seg);memcpy(seg+k+1,p->items+k,(p->count-k)*sizeof *seg);
 ArPathSegment a=p->items[i],b=p->items[k];if(b.op==AR_PATH_CLOSE)b=p->items[contour_start(p,i)];
 if(p->items[k].op==AR_PATH_CUBIC){
  seg[k]=(ArPathSegment){AR_PATH_CUBIC,half(a.x,b.x1),half(a.y,b.y1),quarter(a.x,b.x1,b.x2),quarter(a.y,b.y1,b.y2),eighth(a.x,b.x1,b.x2,b.x),eighth(a.y,b.y1,b.y2,b.y),AR_NODE_SMOOTH};
  seg[k+1].x1=quarter(b.x1,b.x2,b.x);seg[k+1].y1=quarter(b.y1,b.y2,b.y);seg[k+1].x2=half(b.x2,b.x);seg[k+1].y2=half(b.y2,b.y);
  /* A half segment shortens the handles at its ends; symmetry becomes
   * smoothness. A repeated seam endpoint stores its mode on MOVE. */
  size_t end=ar_path_anchor(p,k);if(seg[i].node==AR_NODE_SYMMETRIC)seg[i].node=AR_NODE_SMOOTH;
  if(end!=SIZE_MAX){size_t dest=end>=k?end+1:end;if(seg[dest].node==AR_NODE_SYMMETRIC)seg[dest].node=AR_NODE_SMOOTH;}
 }else seg[k]=line_node(half(a.x,b.x),half(a.y,b.y));
 if((seg[k].x==a.x&&seg[k].y==a.y)||(seg[k].x==b.x&&seg[k].y==b.y))return 0;
 ArPath q={seg,p->count+1,p->style,p->width};if(!ar_path_clone(out,&q))return 0;*new_anchor=k;return 1;
}
int ar_path_delete_node(const ArPath *p,size_t i,ArPath *out){
 if(!out||!ar_path_valid(p)||(i=ar_path_anchor(p,i))==SIZE_MAX)return 0;
 size_t start=contour_start(p,i),end=contour_end(p,i);
 int closed=end+1<p->count&&p->items[end+1].op==AR_PATH_CLOSE,repeat=seam(p,end);
 size_t nodes=end-start+1-repeat;
 if(nodes<=(closed?3u:2u)||(closed&&i==start))return 0;
 ArPathSegment seg[AR_PATH_MAX];memcpy(seg,p->items,p->count*sizeof *seg);
 if(i==start){ArPathSegment *n=seg+i+1;*n=(ArPathSegment){AR_PATH_MOVE,0,0,0,0,n->x,n->y,0};}
 else if(i<end){
  ArPathSegment *a=seg+i-1,*b=seg+i,*c=seg+i+1;
  if(b->op==AR_PATH_CUBIC||c->op==AR_PATH_CUBIC){
   if(b->op!=AR_PATH_CUBIC){b->x1=(2*a->x+c->x+1)/3;b->y1=(2*a->y+c->y+1)/3;}
   if(c->op!=AR_PATH_CUBIC){c->x2=(a->x+2*c->x+1)/3;c->y2=(a->y+2*c->y+1)/3;}
   c->op=AR_PATH_CUBIC;c->x1=b->x1;c->y1=b->y1;
  }
 }else seg[i-1].node=AR_NODE_CORNER;
 memmove(seg+i,seg+i+1,(p->count-i-1)*sizeof *seg);
 ArPath q={seg,p->count-1,p->style,p->width};return ar_path_clone(out,&q);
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
 return (ArPathSegment){curve?AR_PATH_CUBIC:AR_PATH_LINE,curve?a.hx:0,curve?a.hy:0,curve?cap_coord(2*b.x-b.hx,w):0,curve?cap_coord(2*b.y-b.hy,h):0,b.x,b.y,0};
}
static void pen_include(int x,int y,int *l,int *t,int *r,int *b){if(x<*l)*l=x;if(y<*t)*t=y;if(x>*r)*r=x;if(y>*b)*b=y;}
static unsigned norm(int x,int start,int extent){return (unsigned)(((int64_t)(x-start)*AR_PATH_SCALE+extent/2)/extent);}
int ar_pen_build(const ArPen *p,int w,int h,int minbox,int close,unsigned style,ArRect *box,ArPath *out){
 if(!p||!out||!box||p->count<2||p->count>AR_PEN_MAX||minbox<1||minbox>w||minbox>h||(style!=AR_PATH_STROKE&&style!=AR_PATH_FILL)||(style==AR_PATH_FILL&&(!close||p->count<3)))return 0;
 for(size_t i=0;i<p->count;i++)if(!pen_node_valid(p->nodes[i],w,h))return 0;
 ArPathSegment seg[AR_PATH_MAX];size_t n=0;ArPenNode first=p->nodes[0];
 seg[n++]=(ArPathSegment){AR_PATH_MOVE,0,0,0,0,first.x,first.y,0};
 for(size_t i=1;i<p->count;i++)seg[n++]=pen_segment(p->nodes[i-1],p->nodes[i],w,h);
 if(close){ArPenNode last=p->nodes[p->count-1];if(last.x!=last.hx||last.y!=last.hy||first.x!=first.hx||first.y!=first.hy)seg[n++]=pen_segment(last,first,w,h);seg[n++]=(ArPathSegment){AR_PATH_CLOSE,0,0,0,0,0,0,0};}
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
   ArPathSegment seg={k?AR_PATH_LINE:AR_PATH_MOVE,0,0,0,0,0,0,0};if(!quantpoint(ring[k],bounds,&seg.x,&seg.y))goto done;
   if(k&&seg.x==items[count-1].x&&seg.y==items[count-1].y)goto done;
   items[count++]=seg;
  }
  if(items[start].x==items[count-1].x&&items[start].y==items[count-1].y)goto done;
  for(size_t k=start;k<count;k++){ArPathSegment p=items[k],q=items[k+1==count?start:k+1];area+=(int64_t)p.x*q.y-(int64_t)p.y*q.x;}
  if(!area)goto done;items[count++]=(ArPathSegment){AR_PATH_CLOSE,0,0,0,0,0,0,0};
 }
 {ArPath p={items,count,AR_PATH_FILL,0};if(!ar_path_clone(out,&p))goto done;}
 *box=bounds;ok=1;
 done:free(boundary);ar_path_lines_free(&la);ar_path_lines_free(&lb);return ok;
}

/* Shared opaque fill/stroke model. Explicit paint is orthogonal to the
 * legacy path style (which still encodes contour closure/old files). */
int ar_paint_valid(ArPaint p){
 if(!p.flags)return !p.fill&&!p.stroke&&!p.width&&!p.dash&&!p.cap&&!p.join;
 return !(p.flags&~3u)&&p.fill<=0xffffff&&p.stroke<=0xffffff&&p.width>0&&p.width<=AR_PATH_WIDTH_MAX&&p.dash<=AR_DASH_DOT&&p.cap<=AR_CAP_SQUARE&&p.join<=AR_JOIN_BEVEL;
}
static const char *const dash_names[]={"solid","dash","dot"},*const cap_names[]={"butt","round","square"},*const join_names[]={"miter","round","bevel"};
int ar_paint_format(ArPaint p,char *s,size_t n){
 if(!s||!n||!ar_paint_valid(p))return 0;
 int z=!p.flags?snprintf(s,n,"legacy"):snprintf(s,n,"%s %06X %06X %u %s %s %s",p.flags==3?"both":p.flags==1?"fill":"stroke",p.fill,p.stroke,p.width,dash_names[p.dash],cap_names[p.cap],join_names[p.join]);return z>=0&&(size_t)z<n;
}
static int lookup_paint(const char *s,const char *const *v){for(int i=0;i<3;i++)if(!strcmp(s,v[i]))return i;return -1;}
static int hex_color(const char *s,uint32_t *out){if(strlen(s)!=6)return 0;for(size_t i=0;i<6;i++)if(!isxdigit((unsigned char)s[i]))return 0;*out=(uint32_t)strtoul(s,NULL,16);return 1;}
int ar_paint_parse(ArPaint *out,const char *s){
 if(!out||!s)return 0;char mode[10],fill[8],stroke[8],width[12],dash[10],cap[10],join[10],extra[2];ArPaint p={0};
 int n=sscanf(s,"%9s %7s %7s %11s %9s %9s %9s %1s",mode,fill,stroke,width,dash,cap,join,extra);
 if(n==1&&!strcmp(mode,"legacy")){*out=p;return 1;}if(n!=7)return 0;
 p.flags=!strcmp(mode,"both")?3:!strcmp(mode,"fill")?1:!strcmp(mode,"stroke")?2:0;
 if(!p.flags||!hex_color(fill,&p.fill)||!hex_color(stroke,&p.stroke)||!*width)return 0;
 unsigned w=0;for(const char *q=width;*q;q++){if(!isdigit((unsigned char)*q))return 0;w=w*10+*q-'0';if(w>AR_PATH_WIDTH_MAX)return 0;}p.width=w;
 int a=lookup_paint(dash,dash_names),b=lookup_paint(cap,cap_names),c=lookup_paint(join,join_names);if(a<0||b<0||c<0)return 0;p.dash=a;p.cap=b;p.join=c;
 if(!ar_paint_valid(p))return 0;*out=p;return 1;
}
int ar_path_closed(const ArPath *p){
 if(!ar_path_valid(p))return 0;int open=0;
 for(size_t i=0;i<p->count;i++){if(p->items[i].op==AR_PATH_MOVE){if(open)return 0;open=1;}else if(p->items[i].op==AR_PATH_CLOSE)open=0;}return !open;
}
void ar_shape_path(int ellipse,ArPathSegment items[6],ArPath *p){
 static const ArPathSegment rects[]={{AR_PATH_MOVE,0,0,0,0,0,0,0},{AR_PATH_LINE,0,0,0,0,10000,0,0},{AR_PATH_LINE,0,0,0,0,10000,10000,0},{AR_PATH_LINE,0,0,0,0,0,10000,0},{AR_PATH_CLOSE,0,0,0,0,0,0,0}};
 static const ArPathSegment ellipses[]={{AR_PATH_MOVE,0,0,0,0,10000,5000,0},{AR_PATH_CUBIC,10000,7761,7761,10000,5000,10000,0},{AR_PATH_CUBIC,2239,10000,0,7761,0,5000,0},{AR_PATH_CUBIC,0,2239,2239,0,5000,0,0},{AR_PATH_CUBIC,7761,0,10000,2239,10000,5000,0},{AR_PATH_CLOSE,0,0,0,0,0,0,0}};
 size_t n=ellipse?6:5;memcpy(items,ellipse?ellipses:rects,n*sizeof *items);*p=(ArPath){items,n,AR_PATH_FILL,0};
}
int ar_path_paint_valid(const ArPath *p,ArPaint s){return ar_paint_valid(s)&&s.flags&&ar_path_valid(p)&&(!(s.flags&AR_PAINT_FILL)||ar_path_closed(p));}
int ar_path_paint_bounds(const ArPath *p,ArTransform t,ArPaint s,ArRect *out){
 if(!out||!ar_path_paint_valid(p,s))return 0;ArPath q=*p;q.style=AR_PATH_STROKE;q.width=1;ArRect r;if(!ar_path_bounds(&q,t,&r))return 0;
 int pad=s.flags&AR_PAINT_STROKE?(int)ceil(s.width*(s.join==AR_JOIN_MITER?2.:s.cap==AR_CAP_SQUARE?.707107:.5)):0;
 if((int64_t)r.x-pad<INT_MIN||(int64_t)r.y-pad<INT_MIN||(int64_t)r.x+r.w+pad>INT_MAX||(int64_t)r.y+r.h+pad>INT_MAX||(int64_t)r.w+2*pad>INT_MAX||(int64_t)r.h+2*pad>INT_MAX)return 0;
 *out=(ArRect){r.x-pad,r.y-pad,r.w+2*pad,r.h+2*pad};return 1;
}
int ar_paint_dashes(ArPaint s,double pattern[2]){
 if(!pattern||!ar_paint_valid(s)||!s.flags||s.dash==AR_DASH_SOLID)return 0;
 pattern[0]=(s.dash==AR_DASH_DASH?3.:1.)*s.width;pattern[1]=2.*s.width;return 2;
}
/* Portable stroker builds bounded opaque convex primitives instead of
 * repeatedly testing every pixel against the whole flattened path. Each
 * contour carries its own cumulative dash phase, including cubic pieces. */
typedef struct {ArRect clip;unsigned color;ArPathSpan span;void *ctx;ArPaint style;double r;} StrokeDraw;
static ArPathPoint addp(ArPathPoint a,ArPathPoint b){return (ArPathPoint){a.x+b.x,a.y+b.y};}
static ArPathPoint mulp(ArPathPoint a,double s){return (ArPathPoint){a.x*s,a.y*s};}
static void stroke_poly(StrokeDraw *d,const ArPathPoint *v,size_t n){
 double top=v[0].y,bottom=top;for(size_t i=1;i<n;i++){top=fmin(top,v[i].y);bottom=fmax(bottom,v[i].y);}
 int lo=(int)fmax(d->clip.y,ceil(top-.5)),hi=(int)fmin(d->clip.y+d->clip.h,ceil(bottom-.5));
 for(int y=lo;y<hi;y++){double a=HUGE_VAL,b=-HUGE_VAL;
  for(size_t i=0;i<n;i++){double x;if(crossing((ArPathEdge){v[i],v[(i+1)%n]},y+.5,&x)){a=fmin(a,x);b=fmax(b,x);}}
  if(a<b){int l=(int)fmax(d->clip.x,ceil(a-.5)),r=(int)fmin(d->clip.x+d->clip.w,ceil(b-.5));if(r>l)d->span(d->ctx,(ArRect){l,y,r-l,1},d->color);}
 }
}
static void stroke_circle(StrokeDraw *d,ArPathPoint p){
 int lo=(int)fmax(d->clip.y,ceil(p.y-d->r-.5)),hi=(int)fmin(d->clip.y+d->clip.h,ceil(p.y+d->r-.5));
 for(int y=lo;y<hi;y++){double dy=y+.5-p.y,z=sqrt(fmax(0,d->r*d->r-dy*dy));int a=(int)fmax(d->clip.x,ceil(p.x-z-.5)),b=(int)fmin(d->clip.x+d->clip.w,ceil(p.x+z-.5));if(b>a)d->span(d->ctx,(ArRect){a,y,b-a,1},d->color);}
}
static ArPathPoint unit(ArPathEdge e){ArPathPoint v=subpoint(e.b,e.a);double l=hypot(v.x,v.y);return l?mulp(v,1/l):(ArPathPoint){0,0};}
static void stroke_body(StrokeDraw *d,ArPathEdge e){
 ArPathPoint u=unit(e),n={-u.y*d->r,u.x*d->r};ArPathPoint v[]={addp(e.a,n),addp(e.b,n),subpoint(e.b,n),subpoint(e.a,n)};stroke_poly(d,v,4);
}
static void stroke_cap(StrokeDraw *d,ArPathEdge e,int start){
 ArPathPoint a=start?e.a:e.b;if(d->style.cap==AR_CAP_ROUND){stroke_circle(d,a);return;}
 if(d->style.cap==AR_CAP_SQUARE){ArPathPoint u=mulp(unit(e),d->r*(start?-1:1));stroke_body(d,(ArPathEdge){a,addp(a,u)});}
}
static void stroke_join(StrokeDraw *d,ArPathEdge a,ArPathEdge b){
 ArPathPoint u=unit(a),v=unit(b),p=a.b;double cross=crosspoint(u,v);
 if(d->style.join==AR_JOIN_ROUND){stroke_circle(d,p);return;}
 if(fabs(cross)<1e-9)return;
 double k=cross>0?-d->r:d->r;ArPathPoint n={-u.y*k,u.x*k},m={-v.y*k,v.x*k};
 ArPathPoint x=addp(p,n),y=addp(p,m),poly[]={p,x,y};
 if(d->style.join==AR_JOIN_MITER){double t=crosspoint(subpoint(y,x),v)/cross;ArPathPoint tip=addp(x,mulp(u,t));
  if(hypot(tip.x-p.x,tip.y-p.y)<=4*d->r+1e-8){ArPathPoint q[]={p,x,tip,y};stroke_poly(d,q,4);return;}}
 stroke_poly(d,poly,3);
}
static int stroke_contour(const ArPath *p,ArTransform t,StrokeDraw *d,size_t *budget){
 ArPathLines l={0};if(!ar_path_flatten(p,t,.25,&l))return 0;
 double pattern[2],left=0;int dashed=ar_paint_dashes(d->style,pattern),on=1; if(dashed)left=pattern[0];
 ArPathEdge first={{0,0},{0,0}},prev=first;int have=0,first_cap=1,prev_connected=0,first_at_start=0;
 int closed=p->items[p->count-1].op==AR_PATH_CLOSE;ArPathPoint start=l.items[0].a;
 for(size_t i=0;i<l.count;i++){ArPathEdge e=l.items[i];double len=hypot(e.b.x-e.a.x,e.b.y-e.a.y);if(len<1e-9)continue;
  for(double pos=0;pos<len-1e-9;){double n=dashed?fmin(left,len-pos):len-pos;
   if(++*budget>32768){ar_path_lines_free(&l);return 0;}
   if(on){ArPathEdge cur={mix(e.a,e.b,pos/len),mix(e.a,e.b,(pos+n)/len)};stroke_body(d,cur);
    if(!have){first=cur;first_at_start=samepoint(cur.a,start);have=1;}
    else if(prev_connected&&samepoint(prev.b,cur.a))stroke_join(d,prev,cur);
    else {stroke_cap(d,prev,0);stroke_cap(d,cur,1);}
    prev=cur;prev_connected=1;
   }else prev_connected=0;
   pos+=n;if(dashed){left-=n;if(left<1e-9){on=!on;left=pattern[on?0:1];}}
  }
 }
 if(have){if(closed&&first_at_start&&prev_connected&&samepoint(prev.b,first.a)){stroke_join(d,prev,first);first_cap=0;}else stroke_cap(d,prev,0);if(first_cap)stroke_cap(d,first,1);}
 ar_path_lines_free(&l);return 1;
}
int ar_path_paint_raster(const ArPath *p,ArTransform t,ArPaint s,ArRect clip,ArPathSpan span,void *ctx){
 ArRect bounds,r;if(!span||!ar_path_paint_bounds(p,t,s,&bounds))return 0;if(!ar_intersect(bounds,clip,&r))return 1;
 if(s.flags&AR_PAINT_FILL){ArPath q=*p;q.style=AR_PATH_FILL;q.width=0;if(!ar_path_raster(&q,t,r,s.fill,span,ctx))return 0;}
 if(s.flags&AR_PAINT_STROKE){StrokeDraw d={r,s.stroke,span,ctx,s,s.width*.5};size_t budget=0;
  for(size_t a=0;a<p->count;){size_t b=a+1;while(b<p->count&&p->items[b].op!=AR_PATH_MOVE)b++;ArPath q={p->items+a,b-a,AR_PATH_STROKE,s.width};if(!stroke_contour(&q,t,&d,&budget))return 0;a=b;}
 }return 1;
}
static void paint_hit_span(void *ctx,ArRect r,unsigned c){(void)r;(void)c;*(int *)ctx=1;}
int ar_path_paint_hit(const ArPath *p,ArTransform t,ArPaint s,int x,int y){
 int hit=0;return ar_path_paint_raster(p,t,s,(ArRect){x,y,1,1},paint_hit_span,&hit)&&hit;
}
