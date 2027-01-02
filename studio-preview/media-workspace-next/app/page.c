#include "page.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include <errno.h>
void page_init(PageDoc *d){memset(d,0,sizeof *d);office_init(&d->data);d->page_count=1;d->next_id=DTP_FIRST_ID;d->mode=AR_MODE_DTP;d->layout=(ArOfficeLayout){.word_margin=35,.sheet_width=80,.sheet_height=28,.sheet_grid=1};}
static void frame_free(Frame *f){ar_piece_free(f->story);ar_rich_free(&f->rich);ar_image_free(&f->image);ar_path_free(&f->path);}
void page_free(PageDoc *d){for(size_t i=0;i<d->count;i++)frame_free(&d->frames[i]);free(d->frames);free(d->sheet_styles);free(d->layers);free(d->groups);office_free(&d->data);memset(d,0,sizeof *d);}
static const ArLayer default_layer={0,AR_LAYER_VISIBLE|AR_LAYER_PRINT,"Default"};
size_t page_layers_count(const PageDoc *d){return d->layer_count?d->layer_count:1;}
const ArLayer *page_layer_at(const PageDoc *d,size_t i){return d->layer_count?(i<d->layer_count?d->layers+i:NULL):i?NULL:&default_layer;}
const ArLayer *page_layer_info(const PageDoc *d,uint32_t id){
 for(size_t i=0;i<page_layers_count(d);i++){const ArLayer *q=page_layer_at(d,i);if(q->id==id)return q;}return NULL;
}
int page_frame_editable(const PageDoc *d,const Frame *f){
 if(!f)return 0;const ArLayer *q=page_layer_info(d,f->layer);return q&&(q->flags&AR_LAYER_VISIBLE)&&!(q->flags&AR_LAYER_LOCKED);
}
int page_frame_visible(const PageDoc *d,const Frame *f,int print){
 const ArLayer *q=f?page_layer_info(d,f->layer):NULL;
 return q&&(q->flags&AR_LAYER_VISIBLE)&&(!print||(q->flags&AR_LAYER_PRINT));
}
static int layers_valid(const PageDoc *d){
 if(d->layer_count>AR_LAYER_LIMIT|| (d->layer_count&&(!d->layers||!ar_graphics_mode(d->mode))))return 0;
 int have_default=0;
 for(size_t i=0;i<page_layers_count(d);i++){
  const ArLayer *q=page_layer_at(d,i);if((q->flags&~7u)||!memchr(q->name,0,sizeof q->name)||!ar_font_name_valid(q->name))return 0;
  if(!q->id){if(q->flags!=default_layer.flags||strcmp(q->name,default_layer.name))return 0;have_default=1;}
  for(size_t j=0;j<i;j++)if(page_layer_at(d,j)->id==q->id||!strcmp(page_layer_at(d,j)->name,q->name))return 0;
 }
 if(!have_default)return 0;
 for(size_t i=0;i<d->count;i++)if(!page_layer_info(d,d->frames[i].layer))return 0;return 1;
}

static int sheet_style_valid(ArSheetStyle q){return q.r0<=q.r1&&q.c0<=q.c1&&q.r1<SHEET_ROWS&&q.c1<SHEET_COLS&&memchr(q.font,0,sizeof q.font)&&(!q.font[0]||ar_font_name_valid(q.font))&&(!q.point||(q.point>=6&&q.point<=24))&&(q.point||q.font[0]);}
int page_sheet_style_append(PageDoc *d,ArSheetStyle q){
 if(!d||d->mode!=AR_MODE_SHEET||!sheet_style_valid(q)||d->sheet_style_count>=AR_SHEET_STYLE_LIMIT)return 0;
 if(d->sheet_style_count==d->sheet_style_cap){size_t cap=d->sheet_style_cap?d->sheet_style_cap*2:16;if(cap>AR_SHEET_STYLE_LIMIT)cap=AR_SHEET_STYLE_LIMIT;ArSheetStyle *v=realloc(d->sheet_styles,cap*sizeof *v);if(!v)return 0;d->sheet_styles=v;d->sheet_style_cap=cap;}
 d->sheet_styles[d->sheet_style_count++]=q;return 1;
}
ArSheetFont page_sheet_font(const PageDoc *d,uint32_t r,uint32_t c){ArSheetFont out={NULL,0};for(size_t i=d->sheet_style_count;i&&(!out.font||!out.point);i--){const ArSheetStyle *q=d->sheet_styles+i-1;if(r<q->r0||r>q->r1||c<q->c0||c>q->c1)continue;if(!out.font&&*q->font)out.font=q->font;if(!out.point&&q->point)out.point=q->point;}return out;}
Frame *page_find(PageDoc *d,uint32_t id){if(id)for(size_t i=0;i<d->count;i++)if(d->frames[i].id==id)return d->frames+i;return NULL;}
static int clamp(int v,int low,int high){return v<low?low:v>high?high:v;}
void page_normalize(const PageDoc *d,Frame *f){int pw=page_canvas_width(d),ph=page_canvas_height(d);ArRect *r=&f->transform.rect;r->w=clamp(r->w,FRAME_MIN,pw);r->h=clamp(r->h,FRAME_MIN,ph);r->x=clamp(r->x,0,pw-r->w);r->y=clamp(r->y,0,ph-r->h);f->transform.angle=ar_angle(f->transform.angle);if(f->kind<=F_CHART){f->transform.angle=0;f->transform.flip=0;}}
Frame *page_add(PageDoc *d,uint32_t page,FrameKind kind,ArRect r){
 if(page>=d->page_count||!d->next_id||d->next_id==UINT32_MAX||kind<F_TEXT||kind>F_PATH||(kind==F_PATH&&!ar_graphics_mode(d->mode))||(d->mode==AR_MODE_VECTOR&&(page||!ar_vector_kind(kind))))return NULL;
 if(d->count==d->capacity){size_t cap=d->capacity?d->capacity*2:16;if(cap<d->capacity||cap>SIZE_MAX/sizeof *d->frames)return NULL;Frame *p=realloc(d->frames,cap*sizeof *p);if(!p)return NULL;d->frames=p;d->capacity=cap;}
 Frame f={0};f.id=d->next_id;f.page=page;f.kind=kind;f.transform.rect=r;f.color=0x3E8480;f.style=(ArTextStyle){0x24343D,1,0,AR_TEXT_LEFT};f.row=kind==F_CHART?1:0;f.col=kind==F_CHART?3:0;if(kind==F_TEXT){f.story=ar_piece_create("");if(!f.story)return NULL;f.text_root=f.id;}if(kind==F_PATH&&!ar_path_parse(&f.path,"stroke M 0 0 L 10000 10000"))return NULL;page_normalize(d,&f);d->next_id++;d->frames[d->count++]=f;return d->frames+d->count-1;
}
Frame *page_add_path(PageDoc *d,uint32_t pg,ArRect r,const ArPath *path){
 ArPath copy={0};if(!ar_path_clone(&copy,path))return NULL;
 Frame *f=page_add(d,pg,F_PATH,r);if(!f){ar_path_free(&copy);return NULL;}ar_path_free(&f->path);f->path=copy;return f;
}
int page_frame_path(const Frame *f,ArPathSegment items[6],ArPath *p){
 if(!f||!p||!ar_vector_kind(f->kind))return 0;
 if(f->kind==F_PATH)*p=f->path;else ar_shape_path(f->kind==F_ELLIPSE,items,p);return ar_path_valid(p);
}
ArPaint page_frame_paint(const Frame *f){
 if(!f||!ar_vector_kind(f->kind))return (ArPaint){0};if(f->paint.flags)return f->paint;
 int stroke=f->kind==F_PATH&&f->path.style==AR_PATH_STROKE;
 return (ArPaint){stroke?AR_PAINT_STROKE:AR_PAINT_FILL,f->color,stroke?f->color:0x24343D,stroke?ar_path_width(&f->path):2,AR_DASH_SOLID,AR_CAP_ROUND,AR_JOIN_ROUND};
}
int page_frame_paint_valid(const Frame *f,ArPaint s){
 if(!f||!ar_paint_valid(s))return 0;if(!s.flags)return 1;
 ArPathSegment items[6];ArPath p;return page_frame_path(f,items,&p)&&ar_path_paint_valid(&p,s);
}
int page_frame_visual_bounds(const Frame *f,ArRect *out){
 if(!f||!out)return 0;
 if(f->paint.flags){ArPathSegment items[6];ArPath p;return page_frame_path(f,items,&p)&&ar_path_paint_bounds(&p,f->transform,f->paint,out);}
 if(f->kind==F_PATH)return ar_path_bounds(&f->path,f->transform,out);
 *out=ar_bounds(f->transform);return 1;
}
static int frame_hit(const Frame *f,int x,int y){
 if(f->paint.flags){ArPathSegment items[6];ArPath p;return page_frame_path(f,items,&p)&&ar_path_paint_hit(&p,f->transform,f->paint,x,y);}
 return f->kind==F_PATH?ar_path_hit(&f->path,f->transform,x,y):ar_shape_hit(f->transform,f->kind==F_ELLIPSE,x,y);
}
int page_convert_path(PageDoc *d,uint32_t id){
 Frame *f=page_find(d,id);if(!page_frame_editable(d,f)||!ar_graphics_mode(d->mode))return 0;
 const char *spec=f->kind==F_RECT?"fill M 0 0 L 10000 0 L 10000 10000 L 0 10000 Z":f->kind==F_ELLIPSE?
 "fill M 10000 5000 C 10000 7761 7761 10000 5000 10000 C 2239 10000 0 7761 0 5000 C 0 2239 2239 0 5000 0 C 7761 0 10000 2239 10000 5000 Z":NULL;
 if(!spec||!ar_path_parse(&f->path,spec))return 0;f->kind=F_PATH;return 1;
}
Frame *page_add_path_gesture(PageDoc *d,uint32_t pg,int x0,int y0,int x1,int y1,int curve){
 int w=page_canvas_width(d),h=page_canvas_height(d);
 x0=clamp(x0,0,w);x1=clamp(x1,0,w);y0=clamp(y0,0,h);y1=clamp(y1,0,h);
 if(x0==x1&&y0==y1)return NULL;
 ArRect r={x0<x1?x0:x1,y0<y1?y0:y1,abs(x1-x0),abs(y1-y0)};
 if(r.w<FRAME_MIN){r.x-=(FRAME_MIN-r.w)/2;r.w=FRAME_MIN;}if(r.h<FRAME_MIN){r.y-=(FRAME_MIN-r.h)/2;r.h=FRAME_MIN;}
 r.x=clamp(r.x,0,w-r.w);r.y=clamp(r.y,0,h-r.h);
 unsigned ax=(x0-r.x)*AR_PATH_SCALE/r.w,ay=(y0-r.y)*AR_PATH_SCALE/r.h,bx=(x1-r.x)*AR_PATH_SCALE/r.w,by=(y1-r.y)*AR_PATH_SCALE/r.h;
 unsigned cy1=ay,cy2=by,cx1=(2*ax+bx)/3,cx2=(ax+2*bx)/3;
 if(curve&&ay==by){cy1=0;cy2=AR_PATH_SCALE;}else if(curve&&ax==bx){cx1=0;cx2=AR_PATH_SCALE;}
 ArPathSegment segs[2]={{AR_PATH_MOVE,0,0,0,0,ax,ay,0},{curve?AR_PATH_CUBIC:AR_PATH_LINE,curve?cx1:0,curve?cy1:0,curve?cx2:0,curve?cy2:0,bx,by,0}};
 ArPath path={segs,2,AR_PATH_STROKE,0};return page_add_path(d,pg,r,&path);
}
const char *frame_text(const Frame *f){return ar_piece_view(f?f->story:NULL);}
const char *page_text(PageDoc *d,const Frame *f){Frame *root=f&&f->kind==F_TEXT?page_find(d,f->text_root):NULL;return frame_text(root);}
int page_set_text(PageDoc *d,uint32_t id,const char *text){Frame *f=page_find(d,id);Frame *r=f&&f->kind==F_TEXT?page_find(d,f->text_root):NULL;if(!page_frame_editable(d,f)||!page_frame_editable(d,r)||!text)return 0;ArPieceText *p=ar_piece_create(text);if(!p)return 0;ar_piece_free(r->story);ar_rich_free(&r->rich);r->story=p;return 1;}
int page_link(PageDoc *d,uint32_t from,uint32_t to){Frame *a=page_find(d,from),*b=page_find(d,to);if(!page_frame_editable(d,a)||!page_frame_editable(d,b)||a==b||a->kind!=F_TEXT||b->kind!=F_TEXT||a->next||b->text_root!=b->id||b->next||!b->story||ar_piece_length(b->story)||a->text_root==b->id)return 0;a->next=b->id;b->text_root=a->text_root;ar_piece_free(b->story);ar_rich_free(&b->rich);b->story=NULL;return 1;}
static size_t flow_frame(const char *text,size_t off,const Frame *f,ArLine draw,void *ctx){ArRect r=f->transform.rect;unsigned scale=ar_style_valid(f->style)?f->style.scale:1;return ar_flow(text,off,(unsigned)(r.w-2*TEXT_PAD)/(TEXT_CHAR_W*scale),(unsigned)(r.h-2*TEXT_PAD)/(TEXT_LINE_H*scale),draw,ctx);}
size_t page_flow_basic(PageDoc *d,const Frame *f,ArLine draw,void *ctx,int *overset){if(overset)*overset=0;if(!f||f->kind!=F_TEXT)return 0;const char *text=page_text(d,f);
 Frame *cur=page_find(d,f->text_root);size_t off=0;for(size_t i=0;cur&&i<d->count;i++){if(cur->id==f->id){off=flow_frame(text,off,cur,draw,ctx);if(overset)*overset=!cur->next&&off<strlen(text);return off;}off=flow_frame(text,off,cur,NULL,NULL);cur=page_find(d,cur->next);}return 0;}
size_t page_flow(PageDoc *d,const Frame *f,ArLine draw,void *ctx,int *overset){
#ifdef ARD_LINUX_TYPOGRAPHY
 if(!f||f->kind!=F_TEXT)return 0;const char *text=page_text(d,f);
 ArTypeLayout a={0};size_t start=0,rows=0;
 if(page_type_frame(d,f,&a,&start,&rows,overset)){
  for(size_t i=0;i<rows;i++){ArStoryLine l=a.story.lines[i];if(draw)draw(ctx,(unsigned)i,text+start+l.start,l.end-l.start);}
  size_t end=start+(rows?a.story.lines[rows-1].next:0);ar_type_free(&a);return end;
 }
#endif
 return page_flow_basic(d,f,draw,ctx,overset);
}
#ifdef ARD_LINUX_TYPOGRAPHY
int page_type_frame(PageDoc *d,const Frame *f,ArTypeLayout *out,size_t *start,size_t *rows,int *overset){
 if(!f||f->kind!=F_TEXT||!ar_type_available())return 0;
 const char *text=page_text(d,f);size_t len=strlen(text),off=0;
 Frame *cur=page_find(d,f->text_root);if(!cur)return 0;const ArRich *rich=&cur->rich;
 ArPaperGeometry g;if(!page_paper_geometry(d->mode,d->layout,&g))return 0;
 for(size_t i=0;cur&&i<d->count;i++){
  ArRect r=cur->transform.rect;ArTypeLayout a={0};
  if(!ar_type_build_rich(&a,text,off,r.w-2*TEXT_PAD,cur->style,0,rich,g.point_scale))return 0;
  size_t n=ar_type_fit(&a,0,r.h-2*TEXT_PAD);
  size_t end=n?off+a.story.lines[n-1].next:off;if(end>len){ar_type_free(&a);return 0;}
  if(cur->id==f->id){*start=off;*rows=n;if(overset)*overset=!cur->next&&end<len;ar_type_free(out);*out=a;return 1;}
  off=end;ar_type_free(&a);cur=page_find(d,cur->next);
 }
 return 0;
}
#endif
int page_delete(PageDoc *d,uint32_t id){Frame *f=page_find(d,id);if(!page_frame_editable(d,f)||f->parent)return 0;size_t i=(size_t)(f-d->frames);if(f->kind==F_TEXT){Frame *next=page_find(d,f->next);if(f->text_root==id&&next){next->story=f->story;f->story=NULL;next->rich=f->rich;f->rich=(ArRich){0};for(size_t k=0;k<d->count;k++)if(d->frames[k].text_root==id)d->frames[k].text_root=next->id;}else if(f->text_root!=id){for(size_t k=0;k<d->count;k++)if(d->frames[k].next==id)d->frames[k].next=f->next;}}
 frame_free(f);memmove(d->frames+i,d->frames+i+1,(d->count-i-1)*sizeof *f);d->count--;return 1;}
int page_layer(PageDoc *d,uint32_t id,int front){
 Frame *f=page_find(d,id);if(!page_frame_editable(d,f)||f->parent)return 0;
 size_t i=(size_t)(f-d->frames),j=i;
 if(front){for(size_t k=i+1;k<d->count;k++)if(d->frames[k].layer==f->layer&&d->frames[k].page==f->page)j=k;}
 else{for(size_t k=0;k<i;k++)if(d->frames[k].layer==f->layer&&d->frames[k].page==f->page){j=k;break;}}
 for(size_t k=i<j?i:j;k<=(i>j?i:j);k++)if(d->frames[k].page==f->page&&d->frames[k].layer==f->layer&&d->frames[k].parent)return 0;
 Frame saved=*f;if(j>i)memmove(d->frames+i,d->frames+i+1,(j-i)*sizeof *f);else if(j<i)memmove(d->frames+j+1,d->frames+j,(i-j)*sizeof *f);
 d->frames[j]=saved;return 1;
}
uint32_t page_hit(PageDoc *d,uint32_t page,int x,int y){
 for(size_t l=page_layers_count(d);l;l--){uint32_t id=page_layer_at(d,l-1)->id;for(size_t i=d->count;i;i--){Frame *f=d->frames+i-1;if(f->layer==id&&f->page==page&&page_frame_visible(d,f,0)&&frame_hit(f,x,y))return page_frame_editable(d,f)?f->id:0;}}
 return 0;
}
int page_import_image(PageDoc *d,uint32_t page,const char *path,uint32_t *id){ArImage im={0};if(!ar_image_load(path,&im))return 0;double scale=fmin(220.0/im.w,170.0/im.h);if(scale>1)scale=1;int w=(int)(im.w*scale+.5),h=(int)(im.h*scale+.5);Frame *f=page_add(d,page,F_IMAGE,(ArRect){36,40,w,h});if(!f){ar_image_free(&im);return 0;}f->image=im;if(id)*id=f->id;return 1;}
int page_demo(PageDoc *d){PageDoc t;page_init(&t);if(!office_demo(&t.data))goto fail;Frame *f=page_add(&t,0,F_RECT,(ArRect){12,12,536,38});if(!f)goto fail;f->color=0xD4E9E7;f=page_add(&t,0,F_TEXT,(ArRect){20,18,316,26});if(!f||!page_set_text(&t,f->id,"ARDERIUS  |  SALES REPORT"))goto fail;
 f=page_add(&t,0,F_TEXT,(ArRect){14,58,532,55});if(!f||!page_set_text(&t,f->id,"A combined report. Change the worksheet numbers to see live revenue and profit here. This layout contains independent, movable text, table and chart objects."))goto fail;uint32_t head=f->id;
 f=page_add(&t,0,F_TABLE,(ArRect){14,122,310,196});if(!f)goto fail;
 f=page_add(&t,0,F_CHART,(ArRect){335,122,211,196});if(!f)goto fail;
 f=page_add(&t,0,F_TEXT,(ArRect){14,330,532,52});if(!f||!page_link(&t,head,f->id))goto fail;
 page_free(d);*d=t;return 1;
 fail:page_free(&t);return 0;}

/* One shared document format; Word stores a single story, Sheet stores cells only. */
Frame *page_word(PageDoc *d){return d->mode==AR_MODE_WORD&&d->count==1&&d->frames[0].kind==F_TEXT?d->frames:NULL;}
static const char *const paper_names[]={"A4","A3","A5","A6","Letter","Legal","Custom"};
static const uint32_t paper_sizes[][2]={{2100,2970},{2970,4200},{1480,2100},{1050,1480},{2159,2794},{2159,3556}};
const char *page_paper_name(unsigned paper){return paper<AR_PAPER_COUNT?paper_names[paper]:"Unknown";}
int page_layout_valid(ArOfficeLayout a){
 return a.word_margin>=15&&a.word_margin<=75&&a.word_landscape<=1&&a.sheet_width>=48&&a.sheet_width<=160&&a.sheet_height>=18&&a.sheet_height<=44&&a.sheet_grid<=1&&a.dtp_portrait<=1&&a.paper<AR_PAPER_COUNT&&
 (a.paper==AR_PAPER_CUSTOM?(a.custom_w10>=1000&&a.custom_h10>=a.custom_w10&&a.custom_h10<=10000):(!a.custom_w10&&!a.custom_h10));
}
int page_paper_custom(ArOfficeLayout *a,const char *value){
 if(!a||!value)return 0;char *end;errno=0;double w=strtod(value,&end);if(end==value||errno||!isfinite(w)||!isspace((unsigned char)*end))return 0;
 const char *second=end;while(isspace((unsigned char)*second))second++;errno=0;double h=strtod(second,&end);if(end==second||errno||!isfinite(h))return 0;while(isspace((unsigned char)*end))end++;
 if(*end||w<100||h<100||w>1000||h>1000)return 0;
 uint32_t x=(uint32_t)lround(w*10),y=(uint32_t)lround(h*10);a->paper=AR_PAPER_CUSTOM;a->custom_w10=x<y?x:y;a->custom_h10=x<y?y:x;return 1;
}
int page_paper_geometry(ArOfficeMode mode,ArOfficeLayout a,ArPaperGeometry *g){
 if(!g||!page_layout_valid(a)||mode<AR_MODE_DTP||mode>AR_MODE_VECTOR)return 0;
 uint32_t w=a.paper==AR_PAPER_CUSTOM?a.custom_w10:paper_sizes[a.paper][0],h=a.paper==AR_PAPER_CUSTOM?a.custom_h10:paper_sizes[a.paper][1];
 int landscape=mode==AR_MODE_WORD?a.word_landscape:mode==AR_MODE_SHEET||!a.dtp_portrait;
 if(landscape){uint32_t t=w;w=h;h=t;}
 g->mm_w10=w;g->mm_h10=h;g->pt_w=w*72.0/254.0;g->pt_h=h*72.0/254.0;
 if(a.paper==AR_PAPER_A4){g->w=mode==AR_MODE_WORD?(landscape?790:560):(landscape?PAGE_W:PAGE_H);g->h=mode==AR_MODE_WORD?(landscape?560:790):(landscape?PAGE_H:PAGE_W);}
 else{double units=mode==AR_MODE_WORD?560./2100:400./2100;g->w=(int)lround(w*units);g->h=(int)lround(h*units);}
 g->point_scale=fmin(g->w/g->pt_w,g->h/g->pt_h);return 1;
}
int page_canvas_width(const PageDoc *d){ArPaperGeometry g;return ar_graphics_mode(d->mode)&&page_paper_geometry(d->mode,d->layout,&g)?g.w:PAGE_W;}
int page_canvas_height(const PageDoc *d){ArPaperGeometry g;return ar_graphics_mode(d->mode)&&page_paper_geometry(d->mode,d->layout,&g)?g.h:PAGE_H;}
int page_layout_fits(const PageDoc *d,ArOfficeLayout l){
 ArPaperGeometry g;if(!page_paper_geometry(d->mode,l,&g))return 0;
 if(d->mode==AR_MODE_SHEET)return l.paper==AR_PAPER_A4&&!l.dtp_portrait;
 if(d->mode==AR_MODE_WORD)return g.w>(int)(2*l.word_margin+32)&&g.h>(int)(2*l.word_margin+40);
 for(size_t i=0;i<d->count;i++){ArRect r=d->frames[i].transform.rect;if(r.x<0||r.y<0||r.w<FRAME_MIN||r.h<FRAME_MIN||r.w>g.w-r.x||r.h>g.h-r.y)return 0;}
 return 1;
}
int page_mode_valid(const PageDoc *d){
 if(!layers_valid(d)||!page_groups_valid(d)||!page_layout_fits(d,d->layout)||d->sheet_style_count>AR_SHEET_STYLE_LIMIT||(d->sheet_style_count&&(!d->sheet_styles||d->mode!=AR_MODE_SHEET)))return 0;
 for(size_t i=0;i<d->sheet_style_count;i++)if(!sheet_style_valid(d->sheet_styles[i]))return 0;
 for(size_t i=0;i<d->count;i++){const Frame *f=d->frames+i;if(!page_frame_paint_valid(f,f->paint))return 0;if(f->kind==F_PATH){if(!ar_graphics_mode(d->mode)||!ar_path_valid(&f->path))return 0;}else if(f->path.items||f->path.count||f->path.style||f->path.width)return 0;}
 if(d->mode==AR_MODE_DTP)return 1;
 if(d->page_count!=1)return 0;
 if(d->mode==AR_MODE_VECTOR){if(d->data.sheet.count)return 0;for(size_t i=0;i<d->count;i++)if(!ar_vector_kind(d->frames[i].kind)||d->frames[i].page||d->frames[i].color>0xffffff)return 0;return 1;}
 if(d->mode==AR_MODE_SHEET)return d->count==0;
 if(d->mode==AR_MODE_WORD)return d->count==1&&!d->data.sheet.count&&d->frames[0].kind==F_TEXT&&d->frames[0].page==0&&d->frames[0].text_root==d->frames[0].id&&!d->frames[0].next&&d->frames[0].story;
 return 0;
}
int page_new(PageDoc *d,ArOfficeMode mode){
 if(mode<AR_MODE_DTP||mode>AR_MODE_VECTOR)return 0;
 PageDoc t;page_init(&t);t.mode=mode;
 if(mode==AR_MODE_WORD&&!page_add(&t,0,F_TEXT,(ArRect){25,25,PAGE_W-50,PAGE_H-50})){page_free(&t);return 0;}
 page_free(d);*d=t;return 1;
}
int page_splice_text(PageDoc *d,uint32_t id,size_t at,size_t remove,const char *insert,size_t n){
 Frame *f=page_find(d,id);Frame *root=f&&f->kind==F_TEXT?page_find(d,f->text_root):NULL;
 if(!page_frame_editable(d,f)||!page_frame_editable(d,root)||!root->story||(!insert&&n))return 0;
 size_t len=ar_piece_length(root->story);if(at>len||remove>len-at||n>SIZE_MAX-(len-remove)-1)return 0;
 size_t total=len-remove+n;ArRich rich={0};
 if(root->rich.count){
  const char *p=frame_text(root);if(total>UINT32_MAX||((unsigned char)p[at]&0xc0)==0x80||((unsigned char)p[at+remove]&0xc0)==0x80||(n&&((unsigned char)insert[0]&0xc0)==0x80)||!ar_rich_clone(&rich,&root->rich)||!ar_rich_splice(&rich,at,remove,n)){ar_rich_free(&rich);return 0;}
 }
 if(!ar_piece_splice(root->story,at,remove,insert,n)){ar_rich_free(&rich);return 0;}
 ar_rich_free(&root->rich);root->rich=rich;return 1;
}

int page_table_grid(const Frame *f,ArTableGrid *g){
 if(!f||!g||f->kind!=F_TABLE||f->row>=SHEET_ROWS||f->col>=SHEET_COLS)return 0;
 ArRect r=f->transform.rect;if(r.w<FRAME_MIN||r.h<FRAME_MIN)return 0;
 int nr=r.h/21,nc=r.w/61;if(nr<1)nr=1;if(nc<1)nc=1;
 /* Keep the geometry stable even when a table reaches the last sheet row/column. */
 g->cw=r.w/nc;g->rh=21;g->rows=nr;g->cols=nc;return 1;
}
int page_table_rect(const Frame *f,uint32_t row,uint32_t col,ArRect *cell){
 ArTableGrid g;if(!cell||!page_table_grid(f,&g)||row>=SHEET_ROWS||col>=SHEET_COLS||row<f->row||col<f->col||row-f->row>=(uint32_t)g.rows||col-f->col>=(uint32_t)g.cols)return 0;
 ArRect r=f->transform.rect;*cell=(ArRect){r.x+(int)(col-f->col)*g.cw,r.y+(int)(row-f->row)*g.rh,g.cw,g.rh};return 1;
}
int page_table_hit(const Frame *f,int x,int y,uint32_t *row,uint32_t *col){
 ArTableGrid g;if(!row||!col||!page_table_grid(f,&g))return 0;
 ArRect r=f->transform.rect;if(x<r.x||y<r.y||x-r.x>=g.cw*g.cols||y-r.y>=g.rh*g.rows)return 0;
 uint32_t rr=f->row+(uint32_t)((y-r.y)/g.rh),cc=f->col+(uint32_t)((x-r.x)/g.cw);if(rr>=SHEET_ROWS||cc>=SHEET_COLS)return 0;*row=rr;*col=cc;return 1;
}

int page_layer_step(PageDoc *d,uint32_t id,int forward){
 Frame *f=page_find(d,id);if(!page_frame_editable(d,f)||f->parent)return 0;size_t i=(size_t)(f-d->frames),j=i;
 if(forward){while(++j<d->count)if(d->frames[j].page==f->page&&d->frames[j].layer==f->layer)break;if(j==d->count)return 0;}
 else{while(j>0){--j;if(d->frames[j].page==f->page&&d->frames[j].layer==f->layer)break;}if(d->frames[j].page!=f->page||d->frames[j].layer!=f->layer||j==i)return 0;}
 if(d->frames[j].parent)return 0;Frame v=*f;*f=d->frames[j];d->frames[j]=v;return 1;
}

/* Group nodes carry no paint or asset payload. Walk at most AR_GROUP_DEPTH
 * parents, even when inspecting malformed input. */
const ArGroup *page_group(const PageDoc *d,uint32_t id){
 if(d&&id){size_t a=0,b=d->group_count;while(a<b){size_t m=a+(b-a)/2;if(d->groups[m].id<id)a=m+1;else b=m;}if(a<d->group_count&&d->groups[a].id==id)return d->groups+a;}
 return NULL;
}
uint32_t page_object_parent(const PageDoc *d,uint32_t id){
 const ArGroup *g=page_group(d,id);if(g)return g->parent;
 if(d&&id)for(size_t i=0;i<d->count;i++)if(d->frames[i].id==id)return d->frames[i].parent;
 return 0;
}
uint32_t page_object_in_scope(const PageDoc *d,uint32_t id,uint32_t scope){
 if(!id||id==scope)return 0;if(!d->group_count)return scope?0:id;
 for(unsigned i=0;i<=AR_GROUP_DEPTH;i++){
  uint32_t p=page_object_parent(d,id);
  if(p==scope)return id;if(!p)return 0;id=p;
 }
 return 0;
}
uint32_t page_frame_in_scope(const PageDoc *d,const Frame *f,uint32_t scope){
 if(!f)return 0;if(f->parent==scope)return f->id;
 return f->parent?page_object_in_scope(d,f->parent,scope):0;
}
int page_object_contains(const PageDoc *d,uint32_t id,const Frame *f){
 if(!id||!f)return 0;
 if(f->id==id)return 1;
 uint32_t p=f->parent;
 for(unsigned i=0;p&&i<AR_GROUP_DEPTH;i++){
  if(p==id)return 1;const ArGroup *g=page_group(d,p);if(!g)return 0;p=g->parent;
 }
 return 0;
}
int page_object_editable(const PageDoc *d,uint32_t page,uint32_t id){
 if(!d||!id||page>=d->page_count||!ar_graphics_mode(d->mode))return 0;
 const ArGroup *g=page_group(d,id);
 if(g){const ArLayer *l=page_layer_info(d,g->layer);return g->page==page&&l&&(l->flags&AR_LAYER_VISIBLE)&&!(l->flags&AR_LAYER_LOCKED);}
 for(size_t i=0;i<d->count;i++)if(d->frames[i].id==id)return d->frames[i].page==page&&page_frame_editable(d,d->frames+i);
 return 0;
}
int page_object_bounds(const PageDoc *d,uint32_t id,ArRect *out){
 if(!d||!id||!out)return 0;int have=0;
 for(size_t i=0;i<d->count;i++)if(page_object_contains(d,id,d->frames+i)){
  ArRect r=ar_bounds(d->frames[i].transform);if(d->frames[i].paint.flags)page_frame_visual_bounds(d->frames+i,&r);
  if(!have){*out=r;have=1;}else{
   int x=out->x<r.x?out->x:r.x,y=out->y<r.y?out->y:r.y;
   int z=out->x+out->w>r.x+r.w?out->x+out->w:r.x+r.w,b=out->y+out->h>r.y+r.h?out->y+out->h:r.y+r.h;
   *out=(ArRect){x,y,z-x,b-y};
  }
 }
 return have;
}
uint32_t page_object_hit_cycle(const PageDoc *d,uint32_t page,uint32_t scope,int x,int y,uint32_t after){
 if(!d||page>=d->page_count)return 0;uint32_t first=0,previous=0;int found=!after;
 for(size_t l=page_layers_count(d);l;l--)for(size_t i=d->count;i;i--){
  const Frame *f=d->frames+i-1;
  if(f->page!=page||f->layer!=page_layer_at(d,l-1)->id||!page_frame_editable(d,f))continue;
  uint32_t id=page_frame_in_scope(d,f,scope);if(!id||id==previous)continue;
  if(!frame_hit(f,x,y))continue;
  previous=id;if(!first)first=id;if(found)return id;if(id==after)found=1;
 }
 return first;
}
uint32_t page_object_hit(const PageDoc *d,uint32_t page,uint32_t scope,int x,int y){return page_object_hit_cycle(d,page,scope,x,y,0);}
int page_groups_valid(const PageDoc *d){
 if(d->group_count>AR_GROUP_LIMIT||(d->group_count&&(!d->groups||!ar_graphics_mode(d->mode))))return 0;
 for(size_t i=1;i<d->group_count;i++)if(d->groups[i-1].id>=d->groups[i].id)return 0;
 for(size_t i=0;i<d->group_count;i++){
  const ArGroup *g=d->groups+i;
  if(!g->id||g->id>=d->next_id||g->page>=d->page_count||!page_layer_info(d,g->layer))return 0;
  uint32_t p=g->parent;unsigned depth=1;
  while(p){const ArGroup *a=page_group(d,p);if(!a||a->id==g->id||a->page!=g->page||a->layer!=g->layer||++depth>AR_GROUP_DEPTH)return 0;p=a->parent;}
  size_t children=0;int interval=0;
  for(size_t j=0;j<d->group_count;j++)if(d->groups[j].parent==g->id)children++;
  for(size_t j=0;j<d->count;j++){
   const Frame *f=d->frames+j;if(f->id==g->id)return 0;
   if(f->parent==g->id)children++;
   if(f->page!=g->page||f->layer!=g->layer)continue;
   if(page_object_contains(d,g->id,f)){if(interval==2)return 0;interval=1;}else if(interval==1)interval=2;
  }
  if(children<2||!interval)return 0;
 }
 for(size_t i=0;i<d->count;i++)if(d->frames[i].parent){
  const Frame *f=d->frames+i;const ArGroup *g=page_group(d,f->parent);
  if(!g||g->page!=f->page||g->layer!=f->layer)return 0;
 }
 return 1;
}
