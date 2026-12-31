#include "typography.h"
#include "fileio.h"
#include <dlfcn.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Stable C ABIs loaded together: no dependency on GTK or development headers.
 * Pango 1.50+ provides public line-offset accessors. No internal structs. */
typedef struct {int x,y,width,height;} PRect;
enum { PU=1024, RGB24=1 };
static void *pango,*cairo,*font_context;
static int tried;
static struct {
 void *(*font_map)(void);
 void *(*context)(void *);
 void *(*layout)(void *);
 void (*unref)(void *);
 void (*free_mem)(void *);
 int (*valid_utf8)(const char *,long,const char **);
 void *(*font_desc)(const char *);
 void (*font_size)(void *,double);
 void (*font_weight)(void *,int);
 void (*font_free)(void *);
 void (*set_font)(void *,const void *);
 void (*set_text)(void *,const char *,int);
 void (*set_width)(void *,int);
 void (*set_wrap)(void *,int);
 void (*set_align)(void *,int);
 void (*set_ellipsize)(void *,int);
 void (*set_single)(void *,int);
 int (*line_count)(void *);
 void *(*line)(void *,int);
 int (*start)(void *);
 int (*length)(void *);
 void (*extents)(void *,PRect *,PRect *);
 void (*index_x)(void *,int,int,int *);
 int (*x_index)(void *,int,int *,int *);
 void (*ranges)(void *,int,int,int **,int *);
 void *(*iter)(void *);
 void (*iter_extents)(void *,PRect *,PRect *);
 int (*iter_next)(void *);
 void (*iter_free)(void *);
 void (*show)(void *,void *);
 void *(*attrs_new)(void);void (*attrs_unref)(void *);void (*attrs_insert)(void *,void *);
 void (*set_attrs)(void *,void *);void (*set_indent)(void *,int);void (*set_justify)(void *,int);
 void *(*attr_family)(const char *);void *(*attr_size)(int);void *(*attr_weight)(int);
 void *(*attr_style)(int);void *(*attr_under)(int);void *(*attr_color)(unsigned short,unsigned short,unsigned short);
} p;
static struct {
 void *(*create)(void *);
 void (*destroy)(void *);
 int (*status)(void *);
 void (*save)(void *);
 void (*restore)(void *);
 void (*translate)(void *,double,double);
 void (*scale)(void *,double,double);
 void (*rotate)(void *,double);
 void (*rectangle)(void *,double,double,double,double);
 void (*clip)(void *);
 void (*fill)(void *);
 void (*rgb)(void *,double,double,double);
 void (*move)(void *,double,double);
 void (*arc)(void *,double,double,double,double,double);
 void (*show_page)(void *);
 void (*source_surface)(void *,void *,double,double);
 void *(*image)(int,int,int);
 void *(*image_data)(unsigned char *,int,int,int,int);
 unsigned char *(*data)(void *);
 int (*stride)(void *);
 void (*dirty)(void *);
 void (*flush)(void *);
 int (*surface_status)(void *);
 void (*surface_destroy)(void *);
 void (*finish)(void *);
 void *(*pdf)(int (*)(void *,const unsigned char *,unsigned),void *,double,double);
} c;
#define P(field,sym) do{void *symbol=dlsym(pango,sym);if(!symbol||sizeof p.field!=sizeof symbol)goto fail;memcpy(&p.field,&symbol,sizeof symbol);}while(0)
#define C(field,sym) do{void *symbol=dlsym(cairo,"cairo_" sym);if(!symbol||sizeof c.field!=sizeof symbol)goto fail;memcpy(&c.field,&symbol,sizeof symbol);}while(0)
int ar_type_available(void){
 if(tried)return pango!=NULL;tried=1;
 if(getenv("ARDERIUS_DISABLE_TYPOGRAPHY"))return 0;
 pango=dlopen("libpangocairo-1.0.so.0",RTLD_NOW|RTLD_LOCAL);
 cairo=dlopen("libcairo.so.2",RTLD_NOW|RTLD_LOCAL);
 if(!pango||!cairo)goto fail;
 P(font_map,"pango_cairo_font_map_get_default");P(context,"pango_font_map_create_context");P(layout,"pango_layout_new");P(unref,"g_object_unref");P(free_mem,"g_free");P(valid_utf8,"g_utf8_validate");
 P(font_desc,"pango_font_description_from_string");P(font_size,"pango_font_description_set_absolute_size");P(font_weight,"pango_font_description_set_weight");P(font_free,"pango_font_description_free");P(set_font,"pango_layout_set_font_description");P(set_text,"pango_layout_set_text");P(set_width,"pango_layout_set_width");P(set_wrap,"pango_layout_set_wrap");P(set_align,"pango_layout_set_alignment");P(set_ellipsize,"pango_layout_set_ellipsize");P(set_single,"pango_layout_set_single_paragraph_mode");
 P(line_count,"pango_layout_get_line_count");P(line,"pango_layout_get_line_readonly");P(start,"pango_layout_line_get_start_index");P(length,"pango_layout_line_get_length");P(extents,"pango_layout_line_get_extents");P(index_x,"pango_layout_line_index_to_x");P(x_index,"pango_layout_line_x_to_index");P(ranges,"pango_layout_line_get_x_ranges");P(iter,"pango_layout_get_iter");P(iter_extents,"pango_layout_iter_get_line_extents");P(iter_next,"pango_layout_iter_next_line");P(iter_free,"pango_layout_iter_free");P(show,"pango_cairo_show_layout_line");
 P(attrs_new,"pango_attr_list_new");P(attrs_unref,"pango_attr_list_unref");P(attrs_insert,"pango_attr_list_insert");P(set_attrs,"pango_layout_set_attributes");
 P(set_indent,"pango_layout_set_indent");P(set_justify,"pango_layout_set_justify");
 P(attr_family,"pango_attr_family_new");P(attr_size,"pango_attr_size_new_absolute");P(attr_weight,"pango_attr_weight_new");P(attr_style,"pango_attr_style_new");P(attr_under,"pango_attr_underline_new");P(attr_color,"pango_attr_foreground_new");
 C(create,"create");C(destroy,"destroy");C(status,"status");C(save,"save");C(restore,"restore");C(translate,"translate");C(scale,"scale");C(rotate,"rotate");C(rectangle,"rectangle");C(clip,"clip");C(fill,"fill");C(rgb,"set_source_rgb");C(move,"move_to");C(arc,"arc");C(show_page,"show_page");C(source_surface,"set_source_surface");C(image,"image_surface_create");C(image_data,"image_surface_create_for_data");C(data,"image_surface_get_data");C(stride,"image_surface_get_stride");C(dirty,"surface_mark_dirty");C(flush,"surface_flush");C(surface_status,"surface_status");C(surface_destroy,"surface_destroy");C(finish,"surface_finish");C(pdf,"pdf_surface_create_for_stream");
 if(!p.font_map()||!(font_context=p.context(p.font_map())))goto fail;
 return 1;
fail:
 if(pango)dlclose(pango);if(cairo)dlclose(cairo);pango=cairo=NULL;return 0;
}
void ar_type_free(ArTypeLayout *a){if(a->owner_count){for(size_t i=0;i<a->owner_count;i++)p.unref(a->owners[i]);}else if(a->native)p.unref(a->native);free(a->owners);free(a->metrics);ar_rich_free(&a->rich);free(a->text);free(a->origins);ar_story_free(&a->story);memset(a,0,sizeof *a);}
static void *new_layout(const char *text,int len,int width,ArTextStyle style){
 void *l=p.layout(font_context);if(!l)return NULL;
 const char *family=getenv("ARDERIUS_TEXT_FONT");if(!family||!*family)family="Sans";
 void *font=p.font_desc(family);if(!font){p.unref(l);return NULL;}
 p.font_size(font,13.0*style.scale*PU);p.font_weight(font,style.bold?700:400);
 p.set_font(l,font);p.font_free(font);p.set_text(l,text,len);
 p.set_width(l,width*PU);p.set_wrap(l,2);p.set_align(l,(int)style.align);
 return l;
}
int ar_type_build(ArTypeLayout *a,const char *text,int width,ArTextStyle style,int gap){
 if(!ar_type_available()||!text||width<1||width>INT_MAX/PU||!ar_style_valid(style)||gap<0)return 0;
 size_t len=strlen(text);
 if(len>INT_MAX||!p.valid_utf8(text,(long)len,NULL))return 0;
 if(a->native&&!a->rich.count&&a->width==width&&a->gap==gap&&!memcmp(&style,&a->style,sizeof style)&&!strcmp(text,a->text))return 1;
 ArTypeLayout t={0};t.native=new_layout(text,(int)len,width,style);if(!t.native)return 0;
 t.text=malloc(len+1);int count=p.line_count(t.native);if(!t.text||count<1||(size_t)count>SIZE_MAX/sizeof(ArStoryLine))goto bad;
 memcpy(t.text,text,len+1);t.story.lines=malloc((size_t)count*sizeof *t.story.lines);if(!t.story.lines)goto bad;
 t.origins=malloc((size_t)count*sizeof *t.origins);if(!t.origins)goto bad;
 t.story.count=t.story.capacity=(size_t)count;t.style=style;t.width=width;t.gap=gap;
 t.height=(int)(AR_GLYPH_H*style.scale);
 for(int i=0;i<count;i++){void *line=p.line(t.native,i);if(!line)goto bad;int start=p.start(line),n=p.length(line);
  if(start<0||n<0||(size_t)start+(size_t)n>len)goto bad;
  ArStoryLine *q=t.story.lines+i;*q=(ArStoryLine){(size_t)start,(size_t)start+(size_t)n,len};
  if(i){ArStoryLine *prev=q-1;if(q->start<prev->end)goto bad;prev->next=q->start;}
  PRect r;p.extents(line,NULL,&r);int h=(r.height+PU-1)/PU;if(h>t.height)t.height=h;
 }
 void *it=p.iter(t.native);if(!it)goto bad;
 for(int i=0;i<count;i++){PRect full,local;p.iter_extents(it,NULL,&full);p.extents(p.line(t.native,i),NULL,&local);t.origins[i]=full.x-local.x;if(i+1<count&&!p.iter_next(it)){p.iter_free(it);goto bad;}}
 p.iter_free(it);
 t.height+=gap;ar_type_free(a);*a=t;return 1;
bad:ar_type_free(&t);return 0;
}
/* PangoAttribute header is public C ABI: klass pointer and UTF-8 range. */
typedef struct {const void *klass;unsigned start_index,end_index;} PAttr;
static int attr(void *list,void *value,size_t a,size_t b){
 if(!value)return 0;PAttr *v=value;v->start_index=(unsigned)a;v->end_index=(unsigned)b;p.attrs_insert(list,v);return 1;
}
static int add_attrs(void *l,const ArRich *rich,size_t begin,size_t end,double scale){
 static const char *fonts[]={"Sans","Serif","Monospace","DejaVu Sans","DejaVu Serif","Liberation Sans"};
 void *list=p.attrs_new();if(!list)return 0;int ok=1;
 size_t lo=0,hi=rich->count;while(lo<hi){size_t m=lo+(hi-lo)/2;if(rich->runs[m].end<=begin)lo=m+1;else hi=m;}
 for(size_t i=lo;i<rich->count&&ok;i++){ArRichRun q=rich->runs[i];if(q.start>=end)break;size_t a=(q.start>begin?q.start:begin)-begin,b=(q.end<end?q.end:end)-begin;ArFormat f=q.format;
#define ATTR(bit,expr) if((f.mask&bit)&&!attr(list,(expr),a,b))ok=0
 ATTR(AR_R_FONT,p.attr_family(fonts[f.font]));ATTR(AR_R_SIZE,p.attr_size((int)lround(f.size*scale*PU)));
 ATTR(AR_R_BOLD,p.attr_weight(f.bold?700:400));ATTR(AR_R_ITALIC,p.attr_style(f.italic?2:0));ATTR(AR_R_UNDER,p.attr_under(f.under?1:0));
 ATTR(AR_R_COLOR,p.attr_color((unsigned short)(((f.color>>16)&255)*257),(unsigned short)(((f.color>>8)&255)*257),(unsigned short)((f.color&255)*257)));
#undef ATTR
 }
 if(ok)p.set_attrs(l,list);p.attrs_unref(list);return ok;
}
static int add_owner(ArTypeLayout *a,void *l){
 if(a->owner_count==a->owner_capacity){size_t n=a->owner_capacity?a->owner_capacity*2:8;if(n<a->owner_capacity||n>SIZE_MAX/sizeof(void *))return 0;void **v=realloc(a->owners,n*sizeof *v);if(!v)return 0;a->owners=v;a->owner_capacity=n;}a->owners[a->owner_count++]=l;if(!a->native)a->native=l;return 1;
}
static int rich_line(ArTypeLayout *a,ArStoryLine line,ArTypeMetric m,int origin){
 if(a->story.count==a->story.capacity){size_t n=a->story.capacity?a->story.capacity*2:32;if(n<a->story.capacity||n>SIZE_MAX/sizeof(ArTypeMetric)||n>SIZE_MAX/sizeof(ArStoryLine))return 0;
 ArStoryLine *s=realloc(a->story.lines,n*sizeof *s);if(!s)return 0;a->story.lines=s;ArTypeMetric *v=realloc(a->metrics,n*sizeof *v);if(!v)return 0;a->metrics=v;int *o=realloc(a->origins,n*sizeof *o);if(!o)return 0;a->origins=o;a->story.capacity=n;}
 size_t i=a->story.count++;a->story.lines[i]=line;a->metrics[i]=m;a->origins[i]=origin;if(m.height>a->height)a->height=m.height;return 1;
}
int ar_type_build_rich(ArTypeLayout *out,const char *s,size_t off,int width,ArTextStyle style,int gap,const ArRich *rich,double scale){
 if(!s||!rich)return 0;size_t len=strlen(s);if(off>len)return 0;
 if(!rich->count)return ar_type_build(out,s+off,width,style,gap);
 if(!ar_type_available()||width<1||width>INT_MAX/PU||gap<0||gap>1000||!ar_style_valid(style)||!isfinite(scale)||scale<=0||scale>4||len>INT_MAX||!p.valid_utf8(s,(long)len,NULL)||!ar_rich_valid(rich,s))return 0;
 if(out->native&&out->width==width&&out->gap==gap&&out->offset==off&&out->point_scale==scale&&!memcmp(&style,&out->style,sizeof style)&&!strcmp(s+off,out->text)&&ar_rich_equal(rich,&out->rich))return 1;
 ArTypeLayout a={0};a.width=width;a.gap=gap;a.style=style;a.offset=off;a.point_scale=scale;a.text=malloc(len-off+1);
 if(!a.text||!ar_rich_clone(&a.rich,rich))goto bad;memcpy(a.text,s+off,len-off+1);
 size_t pos=off;int64_t y=0;
 for(;;){
  size_t end=pos,base=pos;while(end<len&&s[end]!='\n')end++;while(base&&s[base-1]!='\n')base--;
  ArFormat para=ar_rich_at(rich,base<len?base:base?base-1:0);
  ArTextStyle st=style;if(para.mask&AR_R_ALIGN)st.align=para.align==3?0:para.align;
  void *l=new_layout(s+pos,(int)(end-pos),width,st);if(!l)goto bad;if(!add_owner(&a,l)){p.unref(l);goto bad;}
  if((para.mask&AR_R_ALIGN)&&para.align==3)p.set_justify(l,1);
  if((para.mask&AR_R_INDENT)&&pos==base){int indent=(int)lround(para.indent*scale);if(indent>width/2)indent=width/2;p.set_indent(l,indent*PU);}
  if(!add_attrs(l,rich,pos,end,scale))goto bad;int count=p.line_count(l);if(count<1)goto bad;void *it=p.iter(l);if(!it)goto bad;
  int good=1;
  for(int i=0;i<count;i++){void *ln=p.line(l,i);if(!ln){good=0;break;}int start=p.start(ln),n=p.length(ln);if(start<0||n<0||(size_t)start+(size_t)n>end-pos){good=0;break;}
   PRect full,r;p.iter_extents(it,NULL,&full);p.extents(ln,NULL,&r);
   int h=(r.height+PU-1)/PU+gap+((para.mask&AR_R_SPACE)?(int)lround(para.space*scale):0);if(i+1==count&&end<len&&(para.mask&AR_R_AFTER))h+=(int)lround(para.after*scale);
   if(h<1)h=1;size_t a0=pos-off+(size_t)start,b=a0+(size_t)n,next=i+1==count?end-off+(end<len):b;
   if(a.story.count)a.story.lines[a.story.count-1].next=a0;
   if(!rich_line(&a,(ArStoryLine){a0,b,next},(ArTypeMetric){ln,pos-off,h,y},full.x-r.x)){good=0;break;}y+=h;
   if(i+1<count&&!p.iter_next(it)){good=0;break;}
  }p.iter_free(it);if(!good)goto bad;if(end==len)break;pos=end+1;
 }
 ar_type_free(out);*out=a;return 1;
bad:ar_type_free(&a);return 0;
}
int ar_type_line_height(const ArTypeLayout *a,size_t i){return i<a->story.count?(a->metrics?a->metrics[i].height:a->height):0;}
int ar_type_line_y(const ArTypeLayout *a,size_t first,size_t i){
 if(first>i||i>=a->story.count)return 0;int64_t y=a->metrics?a->metrics[i].y-a->metrics[first].y:(int64_t)(i-first)*a->height;return y>INT_MAX?INT_MAX:(int)y;
}
size_t ar_type_fit(const ArTypeLayout *a,size_t first,int height){
 size_t i=first;while(i<a->story.count){int y=ar_type_line_y(a,first,i),h=ar_type_line_height(a,i);if(y>height||h>height-y)break;i++;}return i-first;
}
size_t ar_type_pages(const ArTypeLayout *a,int height){
 size_t n=0,i=0;while(i<a->story.count){size_t rows=ar_type_fit(a,i,height);if(!rows)return 0;i+=rows;n++;}return n;
}
static void *at_line(const ArTypeLayout *a,size_t row){return a->metrics?a->metrics[row].line:p.line(a->native,(int)row);}
static size_t line_base(const ArTypeLayout *a,size_t row){return a->metrics?a->metrics[row].base:0;}
static int origin(const ArTypeLayout *a,size_t row){return a->origins[row];}
int ar_type_x(const ArTypeLayout *a,size_t row,size_t byte){
 if(!a->native||row>=a->story.count)return 0;ArStoryLine q=a->story.lines[row];
 if(byte<q.start)byte=q.start;if(byte>q.end)byte=q.end;
 int x=0;void *l=at_line(a,row);p.index_x(l,(int)(byte-line_base(a,row)),0,&x);return (origin(a,row)+x)/PU;
}
size_t ar_type_next(const char *s,size_t at){if(!s[at])return at;at++;while(((unsigned char)s[at]&0xc0)==0x80)at++;return at;}
size_t ar_type_prev(const char *s,size_t at){if(at)do{at--;}while(at&&((unsigned char)s[at]&0xc0)==0x80);return at;}
size_t ar_type_hit(const ArTypeLayout *a,size_t row,int x){
 if(!a->native||row>=a->story.count)return 0;ArStoryLine q=a->story.lines[row];int at=0,tail=0;
 if(x<0)x=0;if(x>a->width)x=a->width;
 p.x_index(at_line(a,row),x*PU-origin(a,row),&at,&tail);
 size_t pos=at<0?q.start:line_base(a,row)+(size_t)at;if(pos<q.start)pos=q.start;if(pos>q.end)pos=q.end;
 while(tail-->0&&pos<q.end)pos=ar_type_next(a->text,pos);return pos>q.end?q.end:pos;
}
void ar_type_selection(const ArTypeLayout *a,size_t row,size_t lo,size_t hi,ArTypeRange draw,void *ctx){
 if(!a->native||row>=a->story.count||!draw)return;ArStoryLine q=a->story.lines[row];
 if(lo<q.start)lo=q.start;if(hi>q.end)hi=q.end;if(lo>=hi)return;
 int *ranges=NULL,n=0;p.ranges(at_line(a,row),(int)(lo-line_base(a,row)),(int)(hi-line_base(a,row)),&ranges,&n);
 for(int i=0;i<n;i++){int x=ranges[2*i]/PU,end=(ranges[2*i+1]+PU-1)/PU;if(end>x)draw(ctx,x,end-x);}p.free_mem(ranges);
}
static void rgb(void *cr,unsigned color){c.rgb(cr,((color>>16)&255)/255.,((color>>8)&255)/255.,(color&255)/255.);}
void ar_type_paint(void *cr,const ArTypeLayout *a,size_t row,int x,int y,double zoom){
 if(!cr||!a->native||row>=a->story.count||zoom<=0)return;
 void *l=at_line(a,row);PRect r;p.extents(l,NULL,&r);
 c.save(cr);c.translate(cr,x,y);c.scale(cr,zoom,zoom);c.rectangle(cr,0,0,a->width,ar_type_line_height(a,row));c.clip(cr);rgb(cr,a->style.color);
 c.move(cr,origin(a,row)/(double)PU,-r.y/(double)PU);p.show(cr,l);c.restore(cr);
}
void ar_type_paint_buffer(uint32_t *data,int w,int h,const ArTypeLayout *a,size_t row,int x,int y){
 if(!data||!a->native||w<=0||h<=0||w>INT_MAX/4)return;
 void *surf=c.image_data((unsigned char *)data,RGB24,w,h,w*4);
 if(!c.surface_status(surf)){c.dirty(surf);void *cr=c.create(surf);ar_type_paint(cr,a,row,x,y,1);c.destroy(cr);c.flush(surf);}c.surface_destroy(surf);
}
int ar_type_cell_n(void *cr,const char *text,size_t n,int x,int y,int width,int height,ArTextStyle style){
 if(!cr||!ar_type_available()||!text||width<=0||width>INT_MAX/PU||height<=0)return 0;
 if(n>INT_MAX||!p.valid_utf8(text,(long)n,NULL))return 0;
 void *l=new_layout(text,(int)n,width,style);if(!l)return 0;
 p.set_single(l,1);p.set_ellipsize(l,3);
 void *line=p.line(l,0);if(!line){p.unref(l);return 0;}PRect r;p.extents(line,NULL,&r);void *it=p.iter(l);PRect full;p.iter_extents(it,NULL,&full);p.iter_free(it);
 c.save(cr);c.rectangle(cr,x,y,width,height);c.clip(cr);rgb(cr,style.color);c.move(cr,x+(full.x-r.x)/(double)PU,y+(height-r.height/(double)PU)/2-r.y/(double)PU);p.show(cr,line);c.restore(cr);p.unref(l);return 1;
}

int ar_type_cell(void *cr,const char *text,int x,int y,int width,int height,ArTextStyle style){
 return text&&ar_type_cell_n(cr,text,strlen(text),x,y,width,height,style);
}
int ar_type_cell_buffer(uint32_t *data,int w,int h,const char *s,size_t n,int x,int y,int width,int height,ArTextStyle style){
 if(!ar_type_available()||!data||w<=0||h<=0||w>INT_MAX/4)return 0;
 void *surf=c.image_data((unsigned char *)data,RGB24,w,h,w*4);int ok=0;
 if(!c.surface_status(surf)){c.dirty(surf);void *cr=c.create(surf);ok=ar_type_cell_n(cr,s,n,x,y,width,height,style);c.destroy(cr);c.flush(surf);}c.surface_destroy(surf);return ok;
}
/* Cairo's vector PDF surface embeds fonts and keeps selectable text. Use the
 * common painter and staged, no-replace file API for documents and images. */
typedef struct {void *cr;int ok;} Print;
static int write_pdf(void *v,const unsigned char *s,unsigned n){return ar_fwrite(s,1,n,v)==n?0:11;}
static void fill_pdf(void *v,ArRect r,unsigned color){Print *d=v;rgb(d->cr,color);c.rectangle(d->cr,r.x,r.y,r.w,r.h);c.fill(d->cr);}
static void line_pdf(void *v,int x,int y,const ArTypeLayout *a,size_t row){Print *d=v;ar_type_paint(d->cr,a,row,x,y,1);}
static int fit_pdf(void *v,int x,int y,int width,const char *s,size_t n,ArTextStyle style){
 Print *d=v;int ok=ar_type_cell_n(d->cr,s,n,x,y,width,(int)(AR_GLYPH_H*style.scale),style);
 /* Do not silently replace invalid UTF-8 in an advanced PDF. */
 if(!ok)d->ok=0;return 1;
}
static void text_pdf(void *v,int x,int y,const char *s,size_t n,ArTextStyle style){
 Print *d=v;if(!n)return;
 if(n>INT_MAX/PU/24){d->ok=0;return;}
 style.align=AR_TEXT_LEFT;fit_pdf(v,x,y,(int)(n*24+16),s,n,style);
}
static void transform(void *cr,ArTransform t){c.translate(cr,t.rect.x+t.rect.w*.5,t.rect.y+t.rect.h*.5);c.rotate(cr,t.angle*0.01745329251994329577);}
static void shape_pdf(void *v,int ellipse,ArTransform t,unsigned color){
 Print *d=v;void *cr=d->cr;c.save(cr);transform(cr,t);rgb(cr,color);
 if(ellipse){c.scale(cr,t.rect.w*.5,t.rect.h*.5);c.arc(cr,0,0,1,0,6.283185307179586);}
 else c.rectangle(cr,-t.rect.w*.5,-t.rect.h*.5,t.rect.w,t.rect.h);c.fill(cr);c.restore(cr);
}
static void image_pdf(void *v,const ArImage *im,ArTransform t){
 Print *d=v;void *cr=d->cr;if(!im->bgr||!ar_image_bytes(im->w,im->h)||im->w>INT_MAX||im->h>INT_MAX){d->ok=0;return;}
 void *surface=c.image(RGB24,(int)im->w,(int)im->h);if(c.surface_status(surface)){d->ok=0;c.surface_destroy(surface);return;}
 c.flush(surface);unsigned char *data=c.data(surface);int stride=c.stride(surface);
 for(uint32_t y=0;y<im->h;y++){uint32_t *dest=(uint32_t *)(data+(size_t)y*stride);const unsigned char *src=im->bgr+(size_t)y*im->w*3;
  for(uint32_t x=0;x<im->w;x++)dest[x]=(uint32_t)src[3*x]|(uint32_t)src[3*x+1]<<8|(uint32_t)src[3*x+2]<<16;}
 c.dirty(surface);c.save(cr);transform(cr,t);c.scale(cr,(t.flip&1?-1.:1.)*t.rect.w/im->w,(t.flip&2?-1.:1.)*t.rect.h/im->h);
 c.source_surface(cr,surface,-(double)im->w*.5,-(double)im->h*.5);c.rectangle(cr,-(double)im->w*.5,-(double)im->h*.5,im->w,im->h);c.fill(cr);c.restore(cr);c.surface_destroy(surface);
}
int ar_type_pdf(const char *path,unsigned w,unsigned h,uint32_t pages,double pw,double ph,ArPdfPage draw,void *ctx){
 if(!ar_type_available()||!path||!w||!h||!pages||pw<=0||ph<=0||!draw)return 0;
 ArFile *f=ar_stage_open(path,0);if(!f)return 0;
 void *surface=c.pdf(write_pdf,f,pw,ph);void *cr=c.create(surface);
 Print d={cr,!c.surface_status(surface)&&!c.status(cr)};
 ArPainter painter={&d,fill_pdf,text_pdf,image_pdf,shape_pdf,line_pdf,fit_pdf};
 double scale=fmin(pw/w,ph/h);
 for(uint32_t i=0;i<pages&&d.ok;i++){c.save(cr);c.translate(cr,(pw-w*scale)*.5,(ph-h*scale)*.5);c.scale(cr,scale,scale);c.rectangle(cr,0,0,w,h);c.clip(cr);
  d.ok=draw(ctx,i,&painter)&&d.ok;c.restore(cr);c.show_page(cr);if(c.status(cr))d.ok=0;}
 c.destroy(cr);c.finish(surface);if(c.surface_status(surface))d.ok=0;c.surface_destroy(surface);return ar_stage_finish(f,path,d.ok,0);
}
