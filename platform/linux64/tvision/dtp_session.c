#include "dtp_session.h"
#include "../office_libraries.h"
#include <string.h>
#include <math.h>
static int mode(ArOfficeSession *s){return s&&ar_graphics_mode(s->doc.mode)&&s->dtp_page<s->doc.page_count;}
static void barrier(ArOfficeSession *s){ar_history_clear(&s->history);s->dirty=1;}
Frame *ar_dtp_selected(ArOfficeSession *s){
    if(!mode(s))return NULL;
    Frame *f=page_find(&s->doc,s->dtp_selected);
    return page_frame_editable(&s->doc,f)&&f->page==s->dtp_page&&page_object_in_scope(&s->doc,f->id,s->dtp_selection.scope)==f->id?f:NULL;
}
int ar_dtp_select(ArOfficeSession *s,uint32_t id){
    if(!mode(s))return 0;
    if(id&&!page_object_editable(&s->doc,s->dtp_page,id))return 0;
    if(id){id=page_object_in_scope(&s->doc,id,s->dtp_selection.scope);if(!id)return 0;}
    s->dtp_selected=id;s->cursor=s->anchor=0;s->selecting=0;return 1;
}
int ar_dtp_page(ArOfficeSession *s,uint32_t page){
    if(!mode(s)||page>=s->doc.page_count)return 0;
    s->dtp_page=page;ar_dtp_selection_reset(&s->dtp_selection,page);return ar_dtp_select(s,0);
}
int ar_dtp_append_page(ArOfficeSession *s){
    if(!mode(s)||s->doc.mode!=AR_MODE_DTP||s->doc.page_count==UINT32_MAX)return 0;
    s->doc.page_count++;barrier(s);return ar_dtp_page(s,s->doc.page_count-1);
}
int ar_dtp_cycle(ArOfficeSession *s,int forward){
 if(!mode(s))return 0;size_t n=s->doc.count;if(!n)return 0;
 size_t start=forward?0:n-1;
 for(size_t i=0;i<n;i++)if(page_object_in_scope(&s->doc,s->doc.frames[i].id,s->dtp_selection.scope)==s->dtp_selected&&s->dtp_selected){
  start=forward?(i+1)%n:(i+n-1)%n;break;
 }
 for(size_t i=0;i<n;i++){
  Frame *f=&s->doc.frames[forward?(start+i)%n:(start+n-i)%n];
  if(f->page!=s->dtp_page||!page_frame_editable(&s->doc,f))continue;
  uint32_t id=page_object_in_scope(&s->doc,f->id,s->dtp_selection.scope);
  if(id&&id!=s->dtp_selected)return ar_dtp_select(s,id);
 }
 return 0;
}
int ar_dtp_add(ArOfficeSession *s,FrameKind kind){
    if(!mode(s)||kind==F_IMAGE||kind<F_TEXT||kind>F_PATH)return 0;
    int offset=10+(int)(s->doc.count%10)*12;
    ArRect r={offset,offset,kind==F_TABLE?300:kind==F_CHART?240:200,kind==F_TEXT?100:140};
    Frame *f=page_add(&s->doc,s->dtp_page,kind,r);
    if(!f)return 0;
    barrier(s);ar_dtp_selection_reset(&s->dtp_selection,s->dtp_page);return ar_dtp_select(s,f->id);
}
int ar_dtp_convert_path(ArOfficeSession *s){if(!mode(s)||!ar_dtp_selected(s)||!page_convert_path(&s->doc,s->dtp_selected))return 0;barrier(s);return 1;}
int ar_dtp_path(ArOfficeSession *s,const char *spec){
 if(!mode(s))return 0;ArPath p={0};if(!ar_path_parse(&p,spec))return 0;
 int offset=10+(int)(s->doc.count%10)*12;
 uint32_t id=change_add_path(&s->doc,&s->history,s->dtp_page,(ArRect){offset,offset,200,140},&p);ar_path_free(&p);
 if(!id)return 0;s->dirty=1;ar_dtp_selection_reset(&s->dtp_selection,s->dtp_page);return ar_dtp_select(s,id);
}
int ar_dtp_pen(ArOfficeSession *s,const char *spec){
 if(!mode(s))return 0;ArPen pen={0};int close;unsigned style;ArPath p={0};ArRect r;
 int w=page_canvas_width(&s->doc),h=page_canvas_height(&s->doc);
 if(!ar_pen_parse(&pen,&close,&style,spec,w,h)||!ar_pen_build(&pen,w,h,FRAME_MIN,close,style,&r,&p))return 0;
 uint32_t id=change_add_path(&s->doc,&s->history,s->dtp_page,r,&p);ar_path_free(&p);
 if(!id)return 0;s->dirty=1;ar_dtp_selection_reset(&s->dtp_selection,s->dtp_page);return ar_dtp_select(s,id);
}
int ar_dtp_node(ArOfficeSession *s,ArPathHandle h,unsigned x,unsigned y){
 Frame *f=ar_dtp_selected(s);if(!f||!change_path_handle(&s->doc,&s->history,f->id,h,x,y))return 0;s->dirty=1;return 1;
}
int ar_dtp_path_edit(ArOfficeSession *s,const char *spec){
 Frame *f=ar_dtp_selected(s);if(!f||f->kind!=F_PATH)return 0;
 ArPath p={0};int ok=ar_path_parse(&p,spec)&&change_path(&s->doc,&s->history,f->id,&p);ar_path_free(&p);if(ok)s->dirty=1;return ok;
}
int ar_dtp_stroke(ArOfficeSession *s,unsigned w){
 Frame *f=ar_dtp_selected(s);if(!f||!change_path_width(&s->doc,&s->history,f->id,w))return 0;s->dirty=1;return 1;
}
int ar_dtp_image(ArOfficeSession *s,const char *path){
    if(!mode(s)||!path||!*path)return 0;
    ArImage im={0};
    if(!ar_image_load(path,&im)&&!ar_linux_image_load(path,&im))return 0;
    double k=fmin(1.,fmin(220./im.w,170./im.h));
    Frame *f=page_add(&s->doc,s->dtp_page,F_IMAGE,(ArRect){36,40,(int)(im.w*k+.5),(int)(im.h*k+.5)});
    if(!f){ar_image_free(&im);return 0;}
    f->image=im;barrier(s);ar_dtp_selection_reset(&s->dtp_selection,s->dtp_page);return ar_dtp_select(s,f->id);
}
int ar_dtp_transform(ArOfficeSession *s,ArTransform t){
    Frame *f=ar_dtp_selected(s);if(!f||t.flip>3)return 0;
    ArTransform old=f->transform;
    f->transform=t;page_normalize(&s->doc,f);
    if(!memcmp(&old,&f->transform,sizeof old))return 1;
    record_transform(&s->history,f,old);s->dirty=1;return 1;
}
static int bound(int64_t x,int max){return x<0?0:x>max?max:(int)x;}
int ar_dtp_step(ArOfficeSession *s,int dx,int dy,int resize){
    Frame *f=ar_dtp_selected(s);if(!f){
     if(!page_group(&s->doc,s->dtp_selected))return 0;
     ArDtpSelection sel={0};sel.page=s->dtp_page;sel.scope=s->dtp_selection.scope;
     if(!ar_dtp_selection_toggle(&s->doc,&sel,s->dtp_selected))return 0;
     ArDtpActionResult r=ar_dtp_transform_selection(&s->doc,&s->history,&sel,resize?0:dx,resize?0:dy,resize?(dx+dy>0?1.1:1./1.1):1.,0);
     if(r==AR_DTP_CHANGED)s->dirty=1;return r!=AR_DTP_REJECTED;
    }
    ArTransform t=f->transform;
    if(resize){t.rect.w=bound((int64_t)t.rect.w+dx,page_canvas_width(&s->doc));t.rect.h=bound((int64_t)t.rect.h+dy,page_canvas_height(&s->doc));}
    else{t.rect.x=bound((int64_t)t.rect.x+dx,page_canvas_width(&s->doc));t.rect.y=bound((int64_t)t.rect.y+dy,page_canvas_height(&s->doc));}
    return ar_dtp_transform(s,t);
}
int ar_dtp_arrange(ArOfficeSession *s,const char *spec){
 if(!mode(s))return 0;ArDtpActionResult r=ar_dtp_action_text(&s->doc,&s->history,s->dtp_page,AR_DTP_ARRANGE,spec);if(r==AR_DTP_CHANGED)s->dirty=1;return r!=AR_DTP_REJECTED;
}
int ar_dtp_delete(ArOfficeSession *s){
    Frame *f=ar_dtp_selected(s);if(!f||!page_delete(&s->doc,f->id))return 0;
    barrier(s);return ar_dtp_select(s,0);
}
int ar_dtp_layer(ArOfficeSession *s,int forward){
    Frame *f=ar_dtp_selected(s);if(!f||!page_layer_step(&s->doc,f->id,forward))return 0;
    barrier(s);return 1;
}
int ar_dtp_link(ArOfficeSession *s,uint32_t target){
    Frame *f=ar_dtp_selected(s);if(!f||!page_link(&s->doc,f->id,target))return 0;
    barrier(s);return 1;
}
/* Bind to the same sparse sheet used by the X11 DTP tables and charts. */
int ar_dtp_bind(ArOfficeSession *s,uint32_t row,uint32_t col){
    Frame *f=ar_dtp_selected(s);if(!f||(f->kind!=F_TABLE&&f->kind!=F_CHART)||row>=SHEET_ROWS||col>=SHEET_COLS)return 0;
    if(f->row!=row||f->col!=col){f->row=row;f->col=col;barrier(s);}return 1;
}
int ar_dtp_cell(ArOfficeSession *s,uint32_t row,uint32_t col,const char *value){
    if(!mode(s)||s->doc.mode!=AR_MODE_DTP||row>=SHEET_ROWS||col>=SHEET_COLS||!value)return 0;
    if(!strcmp(sheet_input(&s->doc.data.sheet,row,col),value))return 1;
    if(!change_cell(&s->doc,&s->history,row,col,value))return 0;s->dirty=1;return 1;
}
int ar_dtp_color(ArOfficeSession *s,unsigned color){
    Frame *f=ar_dtp_selected(s);if(!f||!ar_vector_kind(f->kind)||color>0xffffff)return 0;
    if(f->color==color)return 1;if(!change_shape_color(&s->doc,&s->history,f->id,color))return 0;s->dirty=1;return 1;
}
const char *ar_dtp_kind(FrameKind k){
    switch(k){case F_TEXT:return "Text";case F_TABLE:return "Table";case F_CHART:return "Chart";case F_IMAGE:return "Image";case F_RECT:return "Rectangle";case F_ELLIPSE:return "Ellipse";case F_PATH:return "Path";default:return "Unknown";}
}
