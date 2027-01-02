#include "page.h"
#include "../core/chart.h"
#include <stdio.h>
#include <string.h>
#define PAPER 0xFFFFFF
#define INK 0x24343D
#define MUTED 0x536A77
#define EDGE 0xBDC9CD
#define HEADER 0xDCE6E8
#define ACCENT 0x227C78
#define WARN 0x9A4337
static const ArTextStyle normal={INK,1,0,AR_TEXT_LEFT};
static const ArTextStyle muted={MUTED,1,0,AR_TEXT_LEFT};
static void fill(ArPainter *p,int x,int y,int w,int h,unsigned color){if(w>0&&h>0)p->fill(p->ctx,(ArRect){x,y,w,h},color);}
typedef struct{ArPainter *p;const Frame *f;} LineCtx;
static void story_line(void *ctx,unsigned n,const char *s,size_t len){LineCtx *l=ctx;const Frame *f=l->f;ArRect r=f->transform.rect;ar_text_fit(l->p,r.x+TEXT_PAD,r.y+TEXT_PAD+(int)(n*TEXT_LINE_H*f->style.scale),r.w-2*TEXT_PAD,s,len,f->style);}
static void table(PageDoc *d,ArPainter *p,const Frame *f,int guides){
 ArRect r=f->transform.rect;ArTableGrid g;char b[96];fill(p,r.x,r.y,r.w,r.h,PAPER);
 if(page_table_grid(f,&g))for(int y=0;y<g.rows;y++)for(int x=0;x<g.cols;x++){uint32_t sr=f->row+(uint32_t)y,sc=f->col+(uint32_t)x;ArRect cell;if(!page_table_rect(f,sr,sc,&cell))continue;
 fill(p,cell.x,cell.y,cell.w-1,cell.h-1,sr==0?HEADER:0xF2F6F6);sheet_format(&d->data.sheet,sr,sc,b,sizeof b);ar_text_fit(p,cell.x+3,cell.y+2,cell.w-5,b,strlen(b),normal);}
 if(guides)ar_border(p,r,EDGE);
}
typedef struct {PageDoc *d;const Frame *f;} ChartCtx;
static int read_chart(void *ctx,size_t index,double *value,char *name,size_t n){ChartCtx *c=ctx;uint32_t r=c->f->row+(uint32_t)index;if(r>=SHEET_ROWS)return 0;sheet_format(&c->d->data.sheet,r,0,name,n);if(n&&!*name)snprintf(name,n,"%u",r+1);Sv v=sheet_value(&c->d->data.sheet,r,c->f->col);if(v.type!=SV_NUMBER)return 0;*value=v.number;return 1;}
static void chart(PageDoc *d,ArPainter *p,const Frame *f,int guides){ArRect r=f->transform.rect;fill(p,r.x,r.y,r.w,r.h,0xF7FAFA);if(guides)ar_border(p,r,EDGE);if(r.w<80||r.h<48)return;char cl[12],title[40];sheet_column(f->col,cl,sizeof cl);snprintf(title,sizeof title,"%s%u:%s%u",cl,(unsigned)f->row+1,cl,(unsigned)(f->row+6>SHEET_ROWS?SHEET_ROWS:f->row+6));ar_text_fit(p,r.x+5,r.y+3,r.w-10,title,strlen(title),muted);ChartCtx cc={d,f};ChartPoint points[6];ChartScale scale=chart_collect(read_chart,&cc,points,6);int lw=r.w>135?44:16,left=r.x+lw,right=r.x+r.w-7,space=(r.h-26)/6;if(space<3)return;int zero=left+(int)((right-left)*chart_fraction(scale,0));fill(p,zero,r.y+22,1,space*6,EDGE);for(int i=0;i<6;i++){int y=r.y+22+i*space;if(!points[i].valid)continue;int end=left+(int)((right-left)*chart_fraction(scale,points[i].value));int a=end<zero?end:zero,b=end>zero?end:zero;fill(p,a,y+2,b-a,space>15?12:space-2,points[i].value<0?0xC87961:ACCENT);if(space>=16)ar_text_fit(p,r.x+3,y,lw-4,points[i].label,strlen(points[i].label),muted);}}
int page_render(PageDoc *d,uint32_t page,ArPainter *p,int guides){if(!d||page>=d->page_count||!p||!p->fill||!p->text||!p->image||!p->shape)return 0;fill(p,0,0,page_canvas_width(d),page_canvas_height(d),PAPER);for(size_t l=0;l<page_layers_count(d);l++)for(size_t i=0;i<d->count;i++){Frame *f=d->frames+i;if(f->page!=page||f->layer!=page_layer_at(d,l)->id||!page_frame_visible(d,f,!guides))continue;ArRect r=f->transform.rect;
 if(f->paint.flags){
  ArPathSegment items[6];ArPath path;if(!page_frame_path(f,items,&path))return 0;
  if(p->paint){if(!p->paint(p->ctx,&path,f->transform,f->paint))return 0;}
  else if(!ar_path_paint_raster(&path,f->transform,f->paint,(ArRect){0,0,page_canvas_width(d),page_canvas_height(d)},p->fill,p->ctx))return 0;
  continue;
 }
 switch(f->kind){case F_TEXT:{int over=0;LineCtx l={p,f};
#ifdef ARD_LINUX_TYPOGRAPHY
 ArTypeLayout layout={0};size_t from=0,rows=0;
 if(p->shaped&&page_type_frame(d,f,&layout,&from,&rows,&over)){
  for(size_t line=0;line<rows;line++)p->shaped(p->ctx,r.x+TEXT_PAD,r.y+TEXT_PAD+ar_type_line_y(&layout,0,line),&layout,line);
  ar_type_free(&layout);
 }else{
  Frame *root=page_find(d,f->text_root);if(!guides&&root&&root->rich.count)return 0;
  page_flow_basic(d,f,story_line,&l,&over);
 }
#else
 page_flow_basic(d,f,story_line,&l,&over);
#endif
 if(guides){if(!*page_text(d,f)){fill(p,r.x+1,r.y+1,r.w-2,r.h-2,0xEDF6F6);ArTextStyle hint={0x668184,1,0,AR_TEXT_LEFT};const char *note="Type text / F2";ar_text_fit(p,r.x+TEXT_PAD,r.y+TEXT_PAD,r.w-2*TEXT_PAD,note,strlen(note),hint);}ar_border(p,r,0x708A92);fill(p,r.x+r.w-17,r.y+r.h-10,8,8,over?WARN:f->next?ACCENT:0xA8BCC2);}break;}case F_TABLE:table(d,p,f,guides);break;case F_CHART:chart(d,p,f,guides);break;case F_IMAGE:p->image(p->ctx,&f->image,f->transform);break;case F_PATH:if(!p->path||!p->path(p->ctx,&f->path,f->transform,f->color))return 0;break;case F_RECT:case F_ELLIPSE:p->shape(p->ctx,f->kind==F_ELLIPSE,f->transform,f->color);break;}}return 1;}

int page_render_rect_damage(PageDoc *d,uint32_t page,ArPainter *p,ArRect damage){
 if(!d||page>=d->page_count||!p||!p->fill||!p->shape)return 0;
 ArRect clip;if(!ar_intersect(damage,(ArRect){0,0,page_canvas_width(d),page_canvas_height(d)},&clip))return 0;
 /* Mixed pages may have linked text, tables and font overhangs: use the
    canonical full render instead of making an unsafe bound assumption.
    Rotated/elliptical rasterization is also left to the full renderer;
    clipping its floating-point scan origin can change edge pixels. */
 for(size_t i=0;i<d->count;i++){const Frame *f=d->frames+i;
  if(f->page==page&&page_frame_visible(d,f,0)&&(f->kind!=F_RECT||f->transform.angle||f->paint.flags))return 0;
 }
 fill(p,clip.x,clip.y,clip.w,clip.h,PAPER);
 for(size_t l=0;l<page_layers_count(d);l++)for(size_t i=0;i<d->count;i++){
  const Frame *f=d->frames+i;ArRect overlap;
  if(f->page==page&&f->layer==page_layer_at(d,l)->id&&page_frame_visible(d,f,0)&&ar_intersect(ar_bounds(f->transform),clip,&overlap))
   p->shape(p->ctx,f->kind==F_ELLIPSE,f->transform,f->color);
 }
 return 1;
}
