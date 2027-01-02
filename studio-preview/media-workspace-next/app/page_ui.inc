/* Native page editor, compiled into main.c. Document coordinates are preview pixels. */
#define IX (win_w-(office_right(graphics_workspace())?office_right(graphics_workspace()):10))
static int dtp_toolbox_width(void){return ar_ws_extent(graphics_workspace(),AR_WS_LEFT,IX,320,52);}
#define PY 94
static ArViewport viewport={{10,94,PAGE_W,PAGE_H},PAGE_W,PAGE_H};
static uint32_t *page_buffer;
static unsigned char *preview_line;
static size_t preview_line_cap;
static int render_to_buffer,preview_valid,arrange_damage_pending;
static uint32_t preview_page;
static ArRect arrange_damage;
static const char *kind_names[]={"None","Text","Table","Chart","Image","Rectangle","Ellipse","Path"};
static ArRect page_clip={0,0,PAGE_W,PAGE_H},page_area;
static int render_failed;
static void free_page_preview(void){free(page_buffer);free(preview_line);page_buffer=NULL;preview_line=NULL;preview_line_cap=0;render_to_buffer=preview_valid=arrange_damage_pending=0;}
static void prepare_viewport(void){
 ArViewport prior=viewport;int pw=page_canvas_width(&model),ph=page_canvas_height(&model);
 int left=dtp_toolbox_width();page_area=(ArRect){10+left,PY,IX-18-left,win_h-160};page_clip=(ArRect){0,0,pw,ph};render_failed=0;
 ar_viewport_zoom(&viewport,page_area,pw,ph,dtp_view_zoom,&dtp_pan_x,&dtp_pan_y);view_percent=viewport.screen.w*100/pw;
 ArRect visible;ar_intersect(viewport.screen,page_area,&visible);
 if(page_buffer&&(page_buffer[0]!=(uint32_t)pw||page_buffer[1]!=(uint32_t)ph))free_page_preview();
 render_to_buffer=viewport.screen.w!=pw||viewport.screen.h!=ph||visible.w!=pw||visible.h!=ph;
 if(!render_to_buffer&&page_buffer)free_page_preview();
 if(render_to_buffer){
   if(!page_buffer)page_buffer=malloc((2u+(size_t)pw*ph)*sizeof *page_buffer);
   size_t need=(size_t)visible.w*3;
   if(need>preview_line_cap){unsigned char *q=realloc(preview_line,need);if(q){preview_line=q;preview_line_cap=need;}}
   if(!page_buffer||preview_line_cap<need){free_page_preview();render_failed=1;message("Preview unavailable: not enough memory.");}
   else {page_buffer[0]=pw;page_buffer[1]=ph;}
 }
 if(dragging&&memcmp(&prior.screen,&viewport.screen,sizeof prior.screen)){Frame *f=page_find(&model,selected);if(f)record_transform(&history,f,drag_before);dragging=0;}
}
static void viewport_fill(ArRect r,unsigned c){ArRect clip;if(ar_intersect(r,page_area,&clip))rect(clip.x,clip.y,clip.w,clip.h,c);}
static void frame_rect(int x,int y,int w,int h,unsigned c){
 ArRect r;if(!ar_intersect((ArRect){x,y,w,h},page_clip,&r))return;
 if(render_to_buffer){for(int j=r.y;j<r.y+r.h;j++){uint32_t *p=page_buffer+2+(size_t)j*viewport.logical_w+r.x;for(int i=0;i<r.w;i++)p[i]=c&0xffffff;}}
 else viewport_fill(ar_viewport_rect(&viewport,r),c);
}
static void border(ArRect r,unsigned c){frame_rect(r.x,r.y,r.w,1,c);frame_rect(r.x,r.y+r.h-1,r.w,1,c);frame_rect(r.x,r.y,1,r.h,c);frame_rect(r.x+r.w-1,r.y,1,r.h,c);}
static void image_run(void *ctx,int x,int y,int w,const unsigned char *p){
 (void)ctx;if(w<=0)return;
 if(render_to_buffer){uint32_t *d=page_buffer+2+(size_t)y*viewport.logical_w+x;for(int i=0;i<w;i++)d[i]=(uint32_t)p[3*i]|(uint32_t)p[3*i+1]<<8|(uint32_t)p[3*i+2]<<16;}
 else _ksys3(SF_PUT_IMAGE,(unsigned long)p,((unsigned long)w<<16)|1,((unsigned long)(viewport.screen.x+x)<<16)|(unsigned)(viewport.screen.y+y));
}
static void native_fill(void *ctx,ArRect r,unsigned color){(void)ctx;frame_rect(r.x,r.y,r.w,r.h,color);}
static void native_text(void *ctx,int x,int y,const char *s,size_t n,ArTextStyle style){
 (void)ctx;if(x<0||x>=viewport.logical_w||y<0||y+(int)(AR_GLYPH_H*style.scale)>viewport.logical_h)return;
 size_t max=(viewport.logical_w-x)/(AR_GLYPH_W*style.scale);if(n>max)n=max;if(!n)return;
 unsigned long color=0x10000000UL|((unsigned long)(style.scale-1)<<24)|(style.color&0xffffffUL);
 unsigned long dest=0;int xx=viewport.screen.x+x,yy=viewport.screen.y+y;
 if(render_to_buffer){color|=0x08000000UL;dest=(unsigned long)page_buffer;xx=x;yy=y;}
 _ksys5(SF_DRAW_TEXT,((unsigned long)xx<<16)|(unsigned)yy,color,(unsigned long)s,dest,n);
 if(style.bold&&x+(int)(n*AR_GLYPH_W*style.scale)<viewport.logical_w)_ksys5(SF_DRAW_TEXT,((unsigned long)(xx+1)<<16)|(unsigned)yy,color,(unsigned long)s,dest,n);
}
static void native_image(void *ctx,const ArImage *im,ArTransform t){(void)ctx;if(!ar_raster_image(im,t,page_clip,image_run,NULL))border(t.rect,WARN);}
static int native_path(void *ctx,const ArPath *p,ArTransform t,unsigned c){return ar_path_raster(p,t,page_clip,c,native_fill,ctx);}
static int native_paint(void *ctx,const ArPath *p,ArTransform t,ArPaint style){return ar_path_paint_raster(p,t,style,page_clip,native_fill,ctx);}
static void native_shape(void *ctx,int ellipse,ArTransform t,unsigned c){(void)ctx;if(!ellipse&&!t.angle)frame_rect(t.rect.x,t.rect.y,t.rect.w,t.rect.h,c);else ar_raster_shape(ellipse,c,t,page_clip,image_run,NULL);}
static void present_viewport(void){
 if(!render_to_buffer)return;ArRect r=viewport.screen,z;if(!ar_intersect(r,page_area,&z)){render_to_buffer=0;return;}int prev=-1;
 for(int y=0;y<z.h;y++){int sy=(int)((int64_t)(z.y+y-r.y)*viewport.logical_h/r.h);if(sy!=prev){const uint32_t *src=page_buffer+2+(size_t)sy*viewport.logical_w;for(int x=0;x<z.w;x++){uint32_t c=src[(int)((int64_t)(z.x+x-r.x)*viewport.logical_w/r.w)];preview_line[3*x]=(unsigned char)c;preview_line[3*x+1]=(unsigned char)(c>>8);preview_line[3*x+2]=(unsigned char)(c>>16);}prev=sy;}
 _ksys3(SF_PUT_IMAGE,(unsigned long)preview_line,((unsigned long)z.w<<16)|1,((unsigned long)z.x<<16)|(unsigned)(z.y+y));}
 render_to_buffer=0;
}
#ifdef ARD_LINUX_TYPOGRAPHY
static int native_fit(void *ctx,int x,int y,int w,const char *s,size_t n,ArTextStyle style){
 (void)ctx;int h=(int)(AR_GLYPH_H*style.scale);if(y<0||y+h>viewport.logical_h)return 0;
 if(render_to_buffer)return ar_type_cell_buffer(page_buffer+2,viewport.logical_w,viewport.logical_h,s,n,x,y,w,h,style);
 return ar_type_cell_n(ar_linux_cairo_context(),s,n,viewport.screen.x+x,viewport.screen.y+y,w,h,style);
}
static void native_shaped(void *ctx,int x,int y,const ArTypeLayout *a,size_t line){
 (void)ctx;if(render_to_buffer)ar_type_paint_buffer(page_buffer+2,viewport.logical_w,viewport.logical_h,a,line,x,y);
 else ar_type_paint(ar_linux_cairo_context(),a,line,viewport.screen.x+x,viewport.screen.y+y,1);
}
#endif
static ArPainter native_painter={NULL,native_fill,native_text,native_image,native_shape
#ifdef ARD_LINUX_TYPOGRAPHY
,native_shaped,native_fit
#endif
,native_path,native_paint
};
static void small_button(int x,int y,int w,const char *s,int on){rect(x,y,w,23,on?ACCENT:PAPER);rect(x,y+22,w,1,EDGE);cliptext(x+5,y+5,on?PAPER:INK,s,(size_t)(w-8)/8);}
#include "table_ui.inc"
/* The selector and Arrange use the same transient object IDs. A group
 * never becomes a fake Frame, so text/node inspectors cannot edit it. */
static void arrange_sync(void);
static void selector_clear(void){arrange_selection.count=0;selection_gesture=0;}
static void selector_focus(uint32_t id){
 selector_clear();selected=0;
 if(id&&ar_dtp_selection_toggle(&model,&arrange_selection,id)&&!page_group(&model,id))selected=id;
}
static uint32_t selector_one(void){return arrange_selection.count==1?arrange_selection.ids[0]:0;}
static void selector_group(int ungroup){
 arrange_sync();if(!arrange_selection.count&&selected)ar_dtp_selection_toggle(&model,&arrange_selection,selected);
 ArDtpActionResult r=ungroup?ar_dtp_ungroup(&model,&history,&arrange_selection):ar_dtp_group(&model,&history,&arrange_selection);
 if(r==AR_DTP_CHANGED){path_ui_reset();selected=table_focus=inline_edit=link_from=0;dirty=1;layer_view=2;ar_ws_show(graphics_workspace(),AR_WS_RIGHT);message(ungroup?"Group released. One Undo.":"Group created. One Undo.");}
 else message("Group operation rejected: select adjacent siblings in one layer.");
}
static void selector_scope(int leave){
 arrange_sync();int ok=leave?ar_dtp_selection_leave(&model,&arrange_selection):ar_dtp_selection_enter(&model,&arrange_selection,selector_one());
 if(ok){selected=table_focus=inline_edit=link_from=0;arrange_first=layer_first=0;layer_view=2;message(leave?"Parent selection scope.":"Inside group. Select children; Esc goes back.");}
 else message("Select one group to enter.");
}
static void selector_transform(int dx,int dy,double scale,int angle){
 if(ar_dtp_transform_selection(&model,&history,&arrange_selection,dx,dy,scale,angle)==AR_DTP_CHANGED){dirty=1;message("Selection transformed. One Undo.");}
 else message("Selection unchanged or geometry outside page.");
}
static int selector_batch(void){return arrange_selection.count>1||page_group(&model,selector_one())!=NULL;}
static void precision_open(void){
 arrange_sync();path_ui_reset();place_kind=placing=inline_edit=table_focus=link_from=0;
 if(!arrange_selection.count&&selected)ar_dtp_selection_toggle(&model,&arrange_selection,selected);
 layer_view=3;ar_ws_show(graphics_workspace(),AR_WS_RIGHT);message("Precision: Shift-click two filled objects; choose a Boolean operation.");
}
static void precision_toggle(void){snap_on=!snap_on;snap_feedback.axes=0;message(snap_on?"Smart Snapping ON | drag objects":"Smart Snapping OFF");}
static void precision_boolean(ArBoolean op){
 arrange_sync();ArDtpActionResult r=ar_dtp_boolean(&model,&history,&arrange_selection,op);
 if(r==AR_DTP_CHANGED){path_ui_reset();selected=arrange_selection.ids[0];table_focus=link_from=inline_edit=0;layer_view=3;dirty=1;message("Boolean result created. One Undo restores both operands.");}
 else message("Boolean rejected: two filled root shapes on one layer; nonempty, bounded result required.");
}
static void precision_panel(void){
 char b[64];arrange_sync();label(IX+8,180,INK,"PRECISION");
 small_button(IX+8,199,195,snap_on?"Smart Snap: ON":"Smart Snap: OFF",snap_on);
 small_button(IX+8,227,62,"Object",!!(snap_flags&AR_SNAP_OBJECTS));
 small_button(IX+74,227,62,"Page",!!(snap_flags&AR_SNAP_PAGE));
 small_button(IX+140,227,63,"Grid",!!(snap_flags&AR_SNAP_GRID));
 snprintf(b,sizeof b,"Tolerance: %d px",snap_pixels);label(IX+8,260,MUTED,b);small_button(IX+140,252,29,"-",0);small_button(IX+174,252,29,"+",0);
 snprintf(b,sizeof b,"Grid step: %d",snap_grid);label(IX+8,288,MUTED,b);small_button(IX+140,280,29,"-",0);small_button(IX+174,280,29,"+",0);
 snprintf(b,sizeof b,"BOOLEAN | %lu selected",(unsigned long)arrange_selection.count);ar_tool_icon(rect,IX+8,315,AR_TI_BOOLEAN,INK);cliptext(IX+30,317,INK,b,21);
 small_button(IX+8,336,95,"All",0);small_button(IX+108,336,95,"Clear",0);
 const char *names[]={"Union","Intersect","Subtract","XOR"};int live=ar_dtp_boolean_available(&model,&arrange_selection);
 for(int i=0;i<4;i++){int x=IX+8+(i%2)*100,y=365+(i/2)*28;if(live)small_button(x,y,95,names[i],0);else{rect(x,y,95,23,HEADER);cliptext(x+5,y+5,MUTED,names[i],11);}}
 label(IX+8,425,MUTED,"Shift-click 2 filled shapes.");label(IX+8,445,MUTED,"Subtract: back minus front.");
}
static int precision_click(int rx,int y){
 if(rx<8||rx>=203)return 1;
 if(y>=199&&y<222)precision_toggle();
 else if(y>=227&&y<250)snap_flags^=rx<72?AR_SNAP_OBJECTS:rx<138?AR_SNAP_PAGE:AR_SNAP_GRID;
 else if(y>=252&&y<275&&rx>=140){snap_pixels+=rx<173?-1:1;if(snap_pixels<1)snap_pixels=1;if(snap_pixels>20)snap_pixels=20;}
 else if(y>=280&&y<303&&rx>=140){snap_grid+=rx<173?-5:5;if(snap_grid<5)snap_grid=5;if(snap_grid>100)snap_grid=100;}
 else if(y>=336&&y<359){if(rx<108){if(!ar_dtp_selection_all(&model,&arrange_selection))message("Selection full.");}else selector_clear();selected=0;}
 else if((y>=365&&y<388)||(y>=393&&y<416)){precision_boolean((ArBoolean)((y>=393?2:0)+(rx>=108?1:0)));}
 return 1;
}
static void precision_snap(const ArDtpSelection *s,int *dx,int *dy){
 snap_feedback.axes=0;if(!snap_on||!snap_flags||viewport.screen.w<=0)return;
 int tolerance=(snap_pixels*viewport.logical_w+viewport.screen.w-1)/viewport.screen.w;
 if(tolerance>100)tolerance=100;if(tolerance<1)tolerance=1;
 if(ar_dtp_snap_translation(&model,s,*dx,*dy,snap_flags,snap_grid,tolerance,&snap_feedback)){*dx=snap_feedback.dx;*dy=snap_feedback.dy;}
}
static void precision_guides(void){
 if(!snap_feedback.axes)return;ArRect screen=viewport.screen,clip;
 if(!ar_intersect(screen,page_area,&clip))return;unsigned c=0x139B75;
 if(snap_feedback.axes&AR_SNAP_X){ArRect q=ar_viewport_rect(&viewport,(ArRect){snap_feedback.x,0,1,viewport.logical_h});if(q.x==screen.x+screen.w)q.x--;viewport_fill((ArRect){q.x,clip.y,1,clip.h},c);}
 if(snap_feedback.axes&AR_SNAP_Y){ArRect q=ar_viewport_rect(&viewport,(ArRect){0,snap_feedback.y,viewport.logical_w,1});if(q.y==screen.y+screen.h)q.y--;viewport_fill((ArRect){clip.x,q.y,clip.w,1},c);}
}
static uint32_t object_scan(size_t k,size_t *count){
 size_t n=0;
 for(size_t l=page_layers_count(&model);l;l--){uint32_t previous=0;
  for(size_t i=model.count;i;i--){
   Frame *f=model.frames+i-1;if(f->page!=current_page||f->layer!=page_layer_at(&model,l-1)->id)continue;
   uint32_t id=page_frame_in_scope(&model,f,arrange_selection.scope);if(!id||id==previous)continue;previous=id;
   if(n++==k&&!count)return id;
  }
 }if(count)*count=n;return 0;
}
static uint32_t object_at(size_t k){return object_scan(k,NULL);}
static size_t layer_count(void){size_t n=0;object_scan(0,&n);return n;}
static size_t layer_rows(void){size_t r=7;int extra=(win_h-560)/22;if(extra>0)r+=(size_t)extra;return r;}
static int layer_end_y(void){return 181+(int)layer_rows()*22;}
static void layer_list_draw(void){
 char b[52];size_t n=layer_count(),rows=layer_rows();if(layer_first>=n)layer_first=n>rows?n-rows:0;
 for(size_t i=0;i<rows;i++){uint32_t id=object_at(layer_first+i);if(!id)break;Frame *f=page_find(&model,id);const ArGroup *g=page_group(&model,id);int y=181+(int)i*22;rect(IX+8,y,195,21,(id==selected||ar_dtp_selection_contains(&arrange_selection,id))?SELECT:PAPER);rect(IX+12,y+6,9,9,g?ACCENT:0x899497);snprintf(b,sizeof b,"#%u L%u %s%s",id,g?g->layer:f->layer,g?"Group >":kind_names[f->kind],page_object_editable(&model,current_page,id)?"":" *");cliptext(IX+28,y+3,INK,b,21);}
 if(!n)label(IX+8,185,MUTED,"No objects on page.");
 int y=layer_end_y()+2;small_button(IX+8,y,95,"Scroll up",0);small_button(IX+108,y,95,"Scroll down",0);
 snprintf(b,sizeof b,"%lu objects | front first",(unsigned long)n);cliptext(IX+8,y+27,MUTED,b,24);
 if(selected){small_button(IX+8,y+48,95,"Raise",0);small_button(IX+108,y+48,95,"Lower",0);small_button(IX+8,y+76,95,"To front",0);small_button(IX+108,y+76,95,"To back",0);small_button(IX+8,y+104,195,"Delete selected",0);}
}
static int layer_list_click(int x,int y){int rx=x-IX;size_t n=layer_count(),rows=layer_rows();Frame *f=page_find(&model,selected);int end=layer_end_y()+2;
 if(y>=181&&y<end-2){uint32_t id=object_at(layer_first+(size_t)(y-181)/22);if(id&&!page_object_editable(&model,current_page,id)){message("Layer hidden or locked; use Named Layers.");return 1;}if(id){selector_focus(id);table_focus=inline_edit=link_from=0;if(page_group(&model,id))layer_view=2;message("Object selected in layer stack.");}return 1;}
 if(y>=end&&y<end+23){if(rx<108){if(layer_first)layer_first--;}else if(layer_first+rows<n)layer_first++;return 1;}
 if(!f)return 1;
 if(y>=end+48&&y<end+71){if(page_layer_step(&model,selected,rx<108)){barrier();dirty=1;message("Object stacking order updated.");}}
 else if(y>=end+76&&y<end+99){if(page_layer(&model,selected,rx<108)){barrier();dirty=1;}}
 else if(y>=end+104&&y<end+127){if(page_delete(&model,selected)){barrier();selector_clear();selected=table_focus=link_from=0;dirty=1;message("Object removed.");}else message("Ungroup before deleting a member.");}
 return 1;
}
/* Arrange is a real palette, not a duplicate geometry implementation.
 * The selection uses stable object IDs; buttons execute typed shared actions. */
static void arrange_sync(void){
 if(arrange_selection.page!=current_page){ar_dtp_selection_reset(&arrange_selection,current_page);arrange_first=0;}
 ar_dtp_selection_prune(&model,&arrange_selection);
 size_t count=layer_count();if(arrange_first>=count)arrange_first=count>5?count-5:0;
}
static void arrange_open(void){
 arrange_sync();layer_view=2;ar_ws_show(graphics_workspace(),AR_WS_RIGHT);
 if(!arrange_selection.count&&selected)ar_dtp_selection_toggle(&model,&arrange_selection,selected);
 selected=table_focus=inline_edit=link_from=place_kind=placing=dragging=0;
 message("Arrange: click object rows, then choose an operation.");
}
typedef struct {ArArrangeMode mode;int x,y,w;} ArrangeControl;
static const ArrangeControl arrange_controls[]={
 {AR_ARR_LEFT,8,340,62},{AR_ARR_HCENTER,74,340,62},{AR_ARR_RIGHT,140,340,63},
 {AR_ARR_TOP,8,368,62},{AR_ARR_VCENTER,74,368,62},{AR_ARR_BOTTOM,140,368,63},
 {AR_ARR_DIST_X,8,396,95},{AR_ARR_DIST_Y,108,396,95},{AR_ARR_SNAP,8,424,195}
};
static void arrange_panel(void){
 arrange_sync();char b[80];size_t n=layer_count();
 for(size_t i=0;i<5;i++){uint32_t id=object_at(arrange_first+i);if(!id)break;Frame *f=page_find(&model,id);int y=181+(int)i*22;
  int on=ar_dtp_selection_contains(&arrange_selection,id),live=page_object_editable(&model,current_page,id);
  rect(IX+8,y,195,20,on?SELECT:PAPER);snprintf(b,sizeof b,"[%c] #%u %s%s",on?'x':' ',id,f?kind_names[f->kind]:"Group >",live?"":" *");cliptext(IX+12,y+3,live?INK:MUTED,b,23);
 }
 if(!n)label(IX+8,185,MUTED,"No objects on page.");
 small_button(IX+8,292,48,"Prev",0);small_button(IX+58,292,48,"Next",0);small_button(IX+108,292,45,"All",0);small_button(IX+158,292,45,"None",0);
 if(arrange_selection.scope)snprintf(b,sizeof b,"G%u | %lu selected",arrange_selection.scope,(unsigned long)arrange_selection.count);else snprintf(b,sizeof b,"%lu selected / %lu objects",(unsigned long)arrange_selection.count,(unsigned long)n);cliptext(IX+8,319,MUTED,b,24);
 for(size_t i=0;i<sizeof arrange_controls/sizeof *arrange_controls;i++){const ArrangeControl *c=arrange_controls+i;const char *name=ar_arrange_label(c->mode);if(ar_dtp_arrange_available(&model,&arrange_selection,c->mode))small_button(IX+c->x,c->y,c->w,name,0);else{rect(IX+c->x,c->y,c->w,23,HEADER);cliptext(IX+c->x+4,c->y+5,MUTED,name,(size_t)(c->w-8)/8);}}
 small_button(IX+8,452,95,"Group",0);small_button(IX+108,452,95,"Ungroup",0);small_button(IX+8,480,95,"Enter group",0);small_button(IX+108,480,95,"Back",0);
}
static int arrange_panel_click(int rx,int y){
 arrange_sync();
 if(rx>=8&&rx<203&&y>=181&&y<291){uint32_t id=object_at(arrange_first+(size_t)(y-181)/22);if(id&&!ar_dtp_selection_toggle(&model,&arrange_selection,id))message("Object is protected or selection is full.");selected=0;return 1;}
 if(rx>=8&&rx<203&&y>=292&&y<315){
  if(rx<56){if(arrange_first)arrange_first--;}else if(rx<108){if(arrange_first+5<layer_count())arrange_first++;}
  else if(rx<153){if(!ar_dtp_selection_all(&model,&arrange_selection))message("Selection exceeds 128 editable objects.");}
  else selector_clear();return 1;
 }
 if(y>=452&&y<475){selector_group(rx>=108);return 1;}if(y>=480&&y<503){selector_scope(rx>=108);return 1;}
 for(size_t i=0;i<sizeof arrange_controls/sizeof *arrange_controls;i++){const ArrangeControl *c=arrange_controls+i;if(rx<c->x||rx>=c->x+c->w||y<c->y||y>=c->y+23)continue;
  ArDtpArrangePlan *plan=NULL;ArDtpActionResult r=ar_dtp_arrange_prepare(&model,&arrange_selection,c->mode,&plan);
  size_t moved=ar_dtp_arrange_changes(plan,NULL,0);ArRect damage;
  int has_damage=ar_dtp_arrange_damage(plan,&damage);
  if(r==AR_DTP_CHANGED)r=ar_dtp_arrange_commit(&model,&history,plan);
  if(r==AR_DTP_CHANGED&&has_damage){arrange_damage=damage;arrange_damage_pending=1;}
  if(r==AR_DTP_CHANGED){char status[100];snprintf(status,sizeof status,"Objects arranged. %lu moved; one Undo.",(unsigned long)moved);dirty=1;message(status);}
  else message(r==AR_DTP_UNCHANGED?"Objects already arranged.":"Selection or geometry does not permit this operation.");
  return 1;
 }return 1;
}
static const unsigned shape_colors[]={0x24343D,0x3E8480,0x285F99,0xC87961,0xD3AD44,0xFFFFFF};
static int modal_begin(int type,const char *s);
static Frame *paint_frame(void){Frame *f=page_find(&model,selected);return page_frame_editable(&model,f)&&ar_vector_kind(f->kind)?f:NULL;}
static void paint_open(void){
 path_ui_reset();place_kind=placing=inline_edit=table_focus=link_from=0;layer_view=4;ar_ws_show(graphics_workspace(),AR_WS_RIGHT);message("Fill & Stroke: select a vector object.");
}
static int paint_commit(ArPaint p){
 Frame *f=paint_frame();if(!f||!change_paint(&model,&history,f->id,p)){message("Paint rejected: open paths need stroke; at least one paint and valid values.");return 0;}
 dirty=1;message("Paint updated | one Undo");return 1;
}
static void paint_panel(void){
 Frame *f=paint_frame();char b[64];ar_tool_icon(rect,IX+8,174,AR_TI_COLOR,INK);label(IX+29,176,INK,"FILL & STROKE");
 if(!f){label(IX+8,207,MUTED,"Select a vector object.");return;}
 ArPaint p=page_frame_paint(f);small_button(IX+8,199,95,p.flags&1?"Fill: ON":"Fill: OFF",p.flags&1);small_button(IX+108,199,95,p.flags&2?"Stroke: ON":"Stroke: OFF",p.flags&2);
 snprintf(b,sizeof b,"%06X",p.fill);small_button(IX+8,228,95,b,0);rect(IX+80,232,18,14,p.fill);snprintf(b,sizeof b,"%06X",p.stroke);small_button(IX+108,228,95,b,0);rect(IX+180,232,18,14,p.stroke);
 label(IX+8,257,MUTED,"Fill color presets");for(int i=0;i<6;i++){rect(IX+8+i*32,274,30,18,EDGE);rect(IX+9+i*32,275,28,16,shape_colors[i]);}
 label(IX+8,299,MUTED,"Stroke color presets");for(int i=0;i<6;i++){rect(IX+8+i*32,316,30,18,EDGE);rect(IX+9+i*32,317,28,16,shape_colors[i]);}
 snprintf(b,sizeof b,"Width: %u",p.width);label(IX+8,344,MUTED,b);small_button(IX+140,337,29,"-",0);small_button(IX+174,337,29,"+",0);
 const char *dash[]={"Solid","Dash","Dot"},*cap[]={"Butt","Round","Square"},*join[]={"Miter","Round","Bevel"};
 snprintf(b,sizeof b,"Dash: %s",dash[p.dash]);small_button(IX+8,365,195,b,0);
 snprintf(b,sizeof b,"Cap: %s",cap[p.cap]);small_button(IX+8,393,195,b,0);
 snprintf(b,sizeof b,"Join: %s",join[p.join]);small_button(IX+8,421,195,b,0);
 small_button(IX+8,449,195,"Reset legacy paint",0);
}
static int paint_click(int rx,int y){
 Frame *f=paint_frame();if(!f||rx<8||rx>=203)return 1;ArPaint p=page_frame_paint(f);
 if(y>=199&&y<222){p.flags^=rx<108?AR_PAINT_FILL:AR_PAINT_STROKE;if(!p.flags){message("Keep at least one paint enabled.");return 1;}}
 else if(y>=228&&y<251){char b[16];snprintf(b,sizeof b,"%06X",rx<108?p.fill:p.stroke);modal_begin(rx<108?7:8,b);return 1;}
 else if((y>=274&&y<292)||(y>=316&&y<334)){int i=(rx-8)/32;if(i>=6)return 1;if(y<300)p.fill=shape_colors[i];else p.stroke=shape_colors[i];}
 else if(y>=337&&y<360&&rx>=140){if(rx<173&&p.width>1)p.width--;else if(rx>=173&&p.width<AR_PATH_WIDTH_MAX)p.width++;}
 else if(y>=365&&y<388)p.dash=(p.dash+1)%3;
 else if(y>=393&&y<416)p.cap=(p.cap+1)%3;
 else if(y>=421&&y<444)p.join=(p.join+1)%3;
 else if(y>=449&&y<472)p=(ArPaint){0};else return 1;
 paint_commit(p);return 1;
}
static void node_panel(void);
static int node_panel_click(int rx,int y);
static void inspector(void){char b[96];rect(IX,94,211,win_h-160,HEADER);small_button(IX+8,98,60,"Layers",layer_view==1);small_button(IX+70,98,60,"Object",layer_view==0);small_button(IX+132,98,71,"Arrange",layer_view==2);snprintf(b,sizeof b,"Page %u / %u",(unsigned)current_page+1,(unsigned)model.page_count);label(IX+8,126,MUTED,model.mode==AR_MODE_VECTOR?"Artboard":b);if(model.mode!=AR_MODE_VECTOR){small_button(IX+8,145,49,"Prev",0);small_button(IX+62,145,49,"Next",0);small_button(IX+116,145,87,"Add page",0);}
 if(paint_frame()||layer_view==4)small_button(IX+108,123,95,"Fill/Stroke",layer_view==4);
 if(layer_view==4){paint_panel();return;}if(layer_view==3){precision_panel();return;}if(layer_view==2){arrange_panel();return;}if(layer_view){layer_list_draw();return;}if(path_tool==PATH_TOOL_NODE){node_panel();return;}Frame *f=page_find(&model,selected);if(!f){label(IX+8,185,MUTED,"Select an object.");label(IX+8,207,MUTED,"Drag to move.");label(IX+8,225,MUTED,"Handle to resize.");return;}
 ArRect r=f->transform.rect;snprintf(b,sizeof b,"%s #%u",kind_names[f->kind],(unsigned)f->id);label(IX+8,181,INK,b);snprintf(b,sizeof b,"X:%d Y:%d  W:%d H:%d",r.x,r.y,r.w,r.h);cliptext(IX+8,199,MUTED,b,25);small_button(IX+8,219,45,"W-",0);small_button(IX+58,219,45,"W+",0);small_button(IX+108,219,45,"H-",0);small_button(IX+158,219,45,"H+",0);
 if(f->kind>=F_IMAGE){snprintf(b,sizeof b,"Rotation: %d deg",f->transform.angle);label(IX+8,249,MUTED,b);small_button(IX+8,266,92,"Rotate -",0);small_button(IX+106,266,97,"Rotate +",0);small_button(IX+8,294,92,"Flip H",f->transform.flip&1);small_button(IX+106,294,97,"Flip V",f->transform.flip&2);small_button(IX+8,322,195,ratio_lock?"Ratio lock: ON":"Ratio lock: OFF",ratio_lock);if(ar_vector_kind(f->kind)){for(int i=0;i<6;i++){rect(IX+8+i*32,346,30,13,EDGE);rect(IX+9+i*32,347,28,11,shape_colors[i]);}}}
 else if(f->kind==F_TEXT){small_button(IX+8,252,92,"Edit text",0);small_button(IX+106,252,97,link_from?"Pick box":"Link flow",link_from!=0);snprintf(b,sizeof b,"Size x%u / style",f->style.scale);label(IX+8,281,MUTED,b);small_button(IX+8,297,42,"A-",0);small_button(IX+55,297,42,"A+",0);small_button(IX+102,297,48,"Bold",f->style.bold);small_button(IX+155,297,48,"Align",0);small_button(IX+8,325,95,"Color",0);label(IX+110,331,MUTED,f->style.align==AR_TEXT_CENTER?"Center":f->style.align==AR_TEXT_RIGHT?"Right":"Left");}
 else{small_button(IX+8,252,195,"Bind sheet cell",0);char cl[12];sheet_column(f->col,cl,sizeof cl);snprintf(b,sizeof b,"Source starts %s%u",cl,(unsigned)f->row+1);label(IX+8,282,MUTED,b);if(f->kind==F_TABLE)table_inspector();}
 small_button(IX+8,361,92,"To back",0);small_button(IX+106,361,97,"To front",0);small_button(IX+8,389,195,"Delete object",0);if(f->kind==F_TABLE){label(IX+8,427,MUTED,"Click cell: type / F2");label(IX+8,445,MUTED,"Edge: move / resize");label(IX+8,463,MUTED,"Esc: exit cell edit");}else if(f->kind==F_PATH){if(page_frame_paint(f).flags&AR_PAINT_STROKE){snprintf(b,sizeof b,"Stroke: %u",page_frame_paint(f).width);small_button(IX+8,420,195,b,0);}small_button(IX+8,447,92,"Nodes",path_tool==PATH_TOOL_NODE);small_button(IX+106,447,97,"Edit Path",0);}else{label(IX+8,427,MUTED,"Arrows: move");label(IX+8,445,MUTED,"+/-: resize, R: rotate");label(IX+8,463,MUTED,"F2: edit text");}}
static ArRect modal_box(void){int w=win_w-170,h=win_h-290;if(w<630)w=630;if(h<270)h=270;return (ArRect){(win_w-w)/2,(win_h-h)/2+6,w,h};}
static void modal_draw(void){
 ArRect m=modal_box();int mx=m.x+17,my=m.y+46,field_w=m.w-34,field_h=m.h-120,by=m.y+m.h-50;
 rect(m.x,m.y,m.w,m.h,INK);rect(m.x+3,m.y+3,m.w-6,m.h-6,PAPER);label(mx,m.y+18,INK,modal==1?IMAGE_PATH_LABEL:modal==3?"WIZARD - report / rapor / catalog / katalog":modal==4?"NEW PATH - stroke [width]/fill M L C Z":modal==5?"EDIT PATH - stroke [width]/fill M L C Z":modal==6?"STROKE WIDTH - 1..40 logical units":modal==7?"FILL COLOR - RRGGBB":modal==8?"STROKE COLOR - RRGGBB":"EDIT STORY - Enter adds line; F2 applies");
 rect(mx,my,field_w,field_h,0xEEF3F4);
 if(input){size_t n=strlen(input),cols=(size_t)(field_w-16)/8;int rows=(field_h-14)/16;if(rows<1)rows=1;
 if(modal!=2){size_t skip=n>cols?n-cols:0;cliptext(mx+8,my+10,INK,input+skip,cols);}
 else{
#ifdef ARD_LINUX_TYPOGRAPHY
  ArTypeLayout a={0};Frame *f=page_find(&model,selected);
  if(f&&ar_type_build(&a,input,field_w-16,f->style,4)){
   size_t visible=(size_t)(field_h-14)/(unsigned)a.height,first=a.story.count>visible?a.story.count-visible:0;
   for(size_t i=first;i<a.story.count;i++)ar_type_paint(ar_linux_cairo_context(),&a,i,mx+8,my+10+(int)(i-first)*a.height,1);
   ar_type_free(&a);
  }else
#endif
  {size_t skip=0;/* Scroll to the last visible wrapped lines, without altering stored text. */
   size_t line_count=1,run=0;
   for(size_t i=0;i<n;i++){if(input[i]=='\n'){line_count++;run=0;}else{if(run==cols){line_count++;run=0;}run++;}}
   size_t discard=line_count>(size_t)rows?line_count-(size_t)rows:0;run=0;
   while(discard&&skip<n){if(input[skip]=='\n'){discard--;run=0;skip++;}else if(run==cols){discard--;run=0;}else {run++;skip++;}}
   for(int i=0;i<rows&&skip<n;i++){size_t t=0;while(skip+t<n&&t<cols&&input[skip+t]!='\n')t++;txt(mx+8,my+10+i*16,INK,input+skip,t);skip+=t;if(skip<n&&input[skip]=='\n')skip++;}
 }}}
 small_button(mx,by,110,"Apply",1);small_button(mx+118,by,110,"Cancel",0);cliptext(mx+244,by+6,MUTED,modal==1?IMAGE_HINT:modal==3?"Builds pages from populated rows":(modal==4||modal==5)?"M x y | L x y | C x1 y1 x2 y2 x y | Z":modal==6?"Width independent of zoom and resize":modal==7||modal==8?"Six hexadecimal RGB digits":"Edits all linked text frames",(size_t)(field_w-244)/8);
}
typedef struct {unsigned row;size_t len;int seen;} Caret;
static void last_line(void *ctx,unsigned row,const char *s,size_t n){(void)s;Caret *c=ctx;c->row=row;c->len=n;c->seen=1;}
static void draw_text_caret(Frame *f){if(!inline_edit||!f||f->kind!=F_TEXT)return;const char *s=page_text(&model,f);
#ifdef ARD_LINUX_TYPOGRAPHY
 ArTypeLayout a={0};size_t from=0,rows=0;int excess=0;
 if(page_type_frame(&model,f,&a,&from,&rows,&excess)){
  size_t n=strlen(a.text),line=ar_story_line_at(&a.story,n);
  if(!excess&&line<rows){ArRect r=f->transform.rect;int x=ar_type_x(&a,line,n);if(x>=a.width)x=a.width-1;
   ArRect q=ar_viewport_rect(&viewport,(ArRect){r.x+TEXT_PAD+x,r.y+TEXT_PAD+ar_type_line_y(&a,0,line),2,ar_type_line_height(&a,line)});
   viewport_fill((ArRect){q.x,q.y,q.w?q.w:1,q.h?q.h:1},ACCENT);}
  ar_type_free(&a);return;
 }
#endif
 Caret c={0};int over=0;size_t end=page_flow_basic(&model,f,last_line,&c,&over);if(end!=strlen(s)||over)return;ArRect r=f->transform.rect;unsigned scale=f->style.scale;int cw=AR_GLYPH_W*scale,lh=TEXT_LINE_H*scale,w=r.w-2*TEXT_PAD;if(w<cw)return;int col=(int)c.len,row=(int)c.row;if(col>=w/cw){row++;col=0;}if(c.seen&&s[0]&&s[strlen(s)-1]=='\n'){row=(int)c.row+1;col=0;}if(row*lh+(int)AR_GLYPH_H*(int)scale>r.h-2*TEXT_PAD)return;int used=col*cw,x=r.x+TEXT_PAD+used;if(f->style.align==AR_TEXT_CENTER)x+=(w-used)/2;else if(f->style.align==AR_TEXT_RIGHT)x+=w-used;if(x>=r.x+r.w-1)x=r.x+r.w-2;frame_rect(x,r.y+TEXT_PAD+row*lh,2,AR_GLYPH_H*scale,ACCENT);}
static void zoom_bar_button(int x,int w,const char *label_text,int on){rect(x,78,w,16,on?SELECT:PAPER);rect(x,78,w,1,EDGE);rect(x,93,w,1,EDGE);rect(x,78,1,16,EDGE);rect(x+w-1,78,1,16,EDGE);cliptext(x+5,79,INK,label_text,(size_t)(w-10)/8);}
static int path_curve_tool;
static int pen_finish(int close,unsigned style){
 ArRect r;ArPath p={0};if(!ar_pen_build(&pen,page_canvas_width(&model),page_canvas_height(&model),FRAME_MIN,close,style,&r,&p)){message("Add at least two distinct nodes (three for a filled path).");return 0;}
 uint32_t id=change_add_path(&model,&history,current_page,r,&p);ar_path_free(&p);
 if(!id){message("Path not added; document unchanged.");return 0;}
 path_ui_reset();ar_dtp_selection_reset(&arrange_selection,current_page);selected=id;layer_view=0;dirty=1;message("Path created. One Undo removes the complete path.");return 1;
}
static void pen_tool(void){path_ui_reset();selector_clear();place_kind=placing=inline_edit=table_focus=0;selected=link_from=0;layer_view=0;path_tool=PATH_TOOL_PEN;message("Pen: click corners, drag tangents. Enter open | C close | F fill | Esc cancel.");}
static void node_tool(void){path_ui_reset();selector_clear();place_kind=placing=inline_edit=table_focus=0;link_from=0;layer_view=0;path_tool=PATH_TOOL_NODE;ar_ws_show(graphics_workspace(),AR_WS_RIGHT);message("Node: select path | Shift-click nodes | Tab | C/S/Y | I split | Del");}
static Frame *node_frame(void){Frame *f=page_find(&model,selected);return page_frame_editable(&model,f)&&f->kind==F_PATH&&f->page==current_page?f:NULL;}
enum {NODE_CORNER,NODE_SMOOTH,NODE_SYMMETRIC,NODE_SPLIT,NODE_DELETE,NODE_ALL,NODE_CLEAR};
static void node_select_one(const Frame *f,ArPathHandle h){
 node_selection=(ArNodeSelection){0};node_handle=h;node_chosen=1;
 if(!h.role){node_handle.segment=ar_path_anchor(&f->path,h.segment);ar_path_node_toggle(&f->path,&node_selection,node_handle.segment);}
}
static void node_command(int op){
 Frame *f=node_frame();if(!f){message("Select an editable path first.");return;}
 if(op==NODE_ALL||op==NODE_CLEAR){
  node_selection=(ArNodeSelection){0};node_chosen=0;
  if(op==NODE_ALL)for(size_t i=0;i<f->path.count;i++)if(ar_path_anchor(&f->path,i)==i){node_selection.chosen[i]=1;if(!node_chosen){node_handle=(ArPathHandle){i,0};node_chosen=1;}}
  return;
 }
 size_t n=ar_path_node_count(&node_selection),next;
 if(op<=NODE_SYMMETRIC){
  if(!n||!change_path_node_kind(&model,&history,f->id,&node_selection,(ArNodeKind)op)){message("Node mode rejected: choose anchors with two adjacent spans; keep handles inside frame.");return;}
  dirty=1;message(op==NODE_CORNER?"Corner nodes":op==NODE_SMOOTH?"Smooth nodes":"Symmetric nodes");return;
 }
 if(n!=1){message("Select exactly one anchor for Split/Delete.");return;}
 size_t i=0;while(!node_selection.chosen[i])i++;
 if(!change_path_topology(&model,&history,f->id,i,op==NODE_SPLIT,&next)){message("Node edit rejected: contour minimum, endpoint, seam or path limit.");return;}
 node_selection=(ArNodeSelection){0};node_chosen=0;
 if(next!=SIZE_MAX)node_select_one(f,(ArPathHandle){next,0});
 dirty=1;message(op==NODE_SPLIT?"Segment split | one Undo":"Node deleted | one Undo");
}
static void node_panel(void){
 Frame *f=node_frame();char b[64];label(IX+8,180,INK,"NODE TOOL");
 if(!f){label(IX+8,207,MUTED,"Select an editable path.");return;}
 snprintf(b,sizeof b,"Selected anchors: %lu",(unsigned long)ar_path_node_count(&node_selection));label(IX+8,205,MUTED,b);
 unsigned mode=3;size_t n=ar_path_node_count(&node_selection);
 if(n==1)for(size_t i=0;i<f->path.count;i++)if(node_selection.chosen[i])mode=f->path.items[i].node;
 small_button(IX+8,229,95,"All nodes",0);small_button(IX+108,229,95,"Clear",0);
 small_button(IX+8,257,95,"Corner",mode==AR_NODE_CORNER);small_button(IX+108,257,95,"Smooth",mode==AR_NODE_SMOOTH);
 small_button(IX+8,285,195,"Symmetric",mode==AR_NODE_SYMMETRIC);
 small_button(IX+8,322,95,"Split next",0);small_button(IX+108,322,95,"Delete node",0);
 label(IX+8,356,MUTED,"Shift-click: multi-select");
 label(IX+8,377,MUTED,"C/S/Y modes | I split");
 label(IX+8,398,MUTED,"Tab | Arrows | Delete");
 if(page_frame_paint(f).flags&AR_PAINT_STROKE){snprintf(b,sizeof b,"Stroke: %u",page_frame_paint(f).width);small_button(IX+8,420,195,b,0);}
 small_button(IX+8,447,95,"Exit Nodes",0);small_button(IX+108,447,95,"Edit Path",0);
}
static int node_panel_click(int rx,int y){
 if(rx<8||rx>=203)return 1;
 if(y>=229&&y<252)node_command(rx<108?NODE_ALL:NODE_CLEAR);
 else if(y>=257&&y<280)node_command(rx<108?NODE_CORNER:NODE_SMOOTH);
 else if(y>=285&&y<308)node_command(NODE_SYMMETRIC);
 else if(y>=322&&y<345)node_command(rx<108?NODE_SPLIT:NODE_DELETE);
 else return 0;
 return 1;
}
static int node_preview(ArPath *p){
 if(!node_handle.role&&ar_path_node_count(&node_selection))
  return ar_path_move_nodes(p,&node_selection,(int)node_x-node_origin_x,(int)node_y-node_origin_y);
 return ar_path_move_handle(p,node_handle,node_x,node_y);
}
static int page_coord(int v,int max){return v<0?0:v>max?max:v;}
static ArPathPoint path_screen(ArPathPoint p){return (ArPathPoint){viewport.screen.x+p.x*viewport.screen.w/viewport.logical_w,viewport.screen.y+p.y*viewport.screen.h/viewport.logical_h};}
static void overlay_rect(int x,int y,int w,int h,unsigned c){viewport_fill((ArRect){x,y,w,h},c);}
static void overlay_line(ArPathPoint a,ArPathPoint b,unsigned color){
 a=path_screen(a);b=path_screen(b);ar_t_line(overlay_rect,0,0,(int)lround(a.x),(int)lround(a.y),(int)lround(b.x),(int)lround(b.y),color);
}
static void overlay_point(ArPathPoint p,int role,int active){
 p=path_screen(p);int x=(int)lround(p.x),y=(int)lround(p.y),r=role?3:4;
 overlay_rect(x-r,y-r,r*2+1,r*2+1,active?0xC87961:ACCENT);
 if(!active)overlay_rect(x-r+1,y-r+1,r*2-1,r*2-1,role?0xF3D7B3:PAPER);
}
static void path_wire(const ArPath *p,ArTransform t){
 ArPathLines l={0};if(ar_path_flatten(p,t,.5,&l)){for(size_t i=0;i<l.count;i++)overlay_line(l.items[i].a,l.items[i].b,ACCENT);ar_path_lines_free(&l);}
}
static void path_tool_overlay(void){
 if(path_tool==PATH_TOOL_PEN){ArPen v=pen;if(pen_drag)ar_pen_push(&v,pen_pending,page_canvas_width(&model),page_canvas_height(&model));
  ArPath p={0};ArRect b;if(ar_pen_build(&v,page_canvas_width(&model),page_canvas_height(&model),FRAME_MIN,0,AR_PATH_STROKE,&b,&p)){path_wire(&p,(ArTransform){b,0,0});ar_path_free(&p);}
  for(size_t i=0;i<v.count;i++){ArPenNode a=v.nodes[i];ArPathPoint n={a.x,a.y},h={a.hx,a.hy};if(a.x!=a.hx||a.y!=a.hy){overlay_line(n,h,MUTED);overlay_point(h,1,0);}overlay_point(n,0,i==0);}return;
 }
 Frame *f=node_frame();if(path_tool!=PATH_TOOL_NODE||!f)return;
 ArPath p=f->path;ArPathSegment tmp[AR_PATH_MAX];if(node_drag){memcpy(tmp,p.items,p.count*sizeof *tmp);p.items=tmp;node_preview(&p);path_wire(&p,f->transform);}
 ArPathPoint prev={0,0},first={0,0};for(size_t i=0;i<p.count;i++){
  ArPathSegment a=p.items[i];ArPathPoint end=ar_path_point(f->transform,a.x,a.y);
  if(a.op==AR_PATH_MOVE)first=end;
  if(a.op==AR_PATH_CUBIC){overlay_line(prev,ar_path_point(f->transform,a.x1,a.y1),MUTED);overlay_line(end,ar_path_point(f->transform,a.x2,a.y2),MUTED);}
  prev=a.op==AR_PATH_CLOSE?first:end;
 }
 for(unsigned role=2;;role--){for(size_t i=0;i<p.count;i++){uint16_t a,b;ArPathHandle h={i,role};if((role||ar_path_anchor(&p,i)==i)&&ar_path_handle(&p,h,&a,&b))overlay_point(ar_path_point(f->transform,a,b),role,(!role&&node_selection.chosen[i])||(node_chosen&&node_handle.segment==i&&node_handle.role==role));}if(!role)break;}
}
static int node_pick(Frame *f,int x,int y,ArPathHandle *out){
 double best=49.;int found=0;for(unsigned role=0;role<3;role++)for(size_t i=0;i<f->path.count;i++){
  uint16_t a,b;ArPathHandle h={i,role};if((!role&&ar_path_anchor(&f->path,i)!=i)||!ar_path_handle(&f->path,h,&a,&b))continue;ArPathPoint p=path_screen(ar_path_point(f->transform,a,b));double d=(p.x-x)*(p.x-x)+(p.y-y)*(p.y-y);
  if(d<best){best=d;*out=h;found=1;}
 }return found;
}
static int pen_commit_node(ArPenNode a){if(!ar_pen_push(&pen,a,page_canvas_width(&model),page_canvas_height(&model))){message("Duplicate node or pen node limit.");return 0;}char b[120];snprintf(b,sizeof b,"Pen: %lu nodes | Enter open | C close | F fill | Backspace removes last",(unsigned long)pen.count);message(b);return 1;}
static int path_drag_mouse(int x,int y,int held){
 if(pen_drag){int a,b;ar_viewport_point(&viewport,x,y,&a,&b);pen_pending.hx=page_coord(a,page_canvas_width(&model));pen_pending.hy=page_coord(b,page_canvas_height(&model));
  if(!held){pen_drag=0;if(abs(pen_pending.hx-pen_pending.x)+abs(pen_pending.hy-pen_pending.y)<=2){pen_pending.hx=pen_pending.x;pen_pending.hy=pen_pending.y;}pen_commit_node(pen_pending);}return 1;}
 if(node_drag){Frame *f=node_frame();if(!f){node_drag=node_chosen=0;return 1;}
  ArPathPoint a=ar_path_point(f->transform,node_origin_x,node_origin_y);
  ar_path_unpoint(f->transform,a.x+(x-node_screen_x)*(double)viewport.logical_w/viewport.screen.w,a.y+(y-node_screen_y)*(double)viewport.logical_h/viewport.screen.h,&node_x,&node_y);
  if(!held){node_drag=0;if(node_x==node_origin_x&&node_y==node_origin_y)return 1;if((!node_handle.role&&ar_path_node_count(&node_selection)?change_path_nodes(&model,&history,f->id,&node_selection,(int)node_x-node_origin_x,(int)node_y-node_origin_y):change_path_handle(&model,&history,f->id,node_handle,node_x,node_y))){dirty=1;message("Node updated. Undo restores prior geometry.");}else message("Node edit rejected.");}return 1;}
 return 0;
}
static int path_canvas_mouse(int x,int y,int dx,int dy,int held){
 if(path_tool==PATH_TOOL_PEN){
  dx=page_coord(dx,page_canvas_width(&model));dy=page_coord(dy,page_canvas_height(&model));
  if(pen.count>=3){ArPathPoint a=path_screen((ArPathPoint){pen.nodes[0].x,pen.nodes[0].y});if(fabs(a.x-x)<=6&&fabs(a.y-y)<=6){pen_finish(1,AR_PATH_STROKE);return 1;}}
  pen_pending=(ArPenNode){dx,dy,dx,dy};if(held)pen_drag=1;else pen_commit_node(pen_pending);return 1;
 }
 if(path_tool==PATH_TOOL_NODE){Frame *f=node_frame();ArPathHandle pick;
  if(f&&node_pick(f,x,y,&pick)){
   unsigned mods=(unsigned)_ksys1(66,3);
   if((mods&3)&&!pick.role){ar_path_node_toggle(&f->path,&node_selection,pick.segment);node_handle=pick;node_chosen=1;return 1;}
   if(pick.role||!node_selection.chosen[pick.segment])node_select_one(f,pick);else{node_handle=pick;node_chosen=1;}
   ar_path_handle(&f->path,node_handle,&node_x,&node_y);node_origin_x=node_x;node_origin_y=node_y;node_screen_x=x;node_screen_y=y;node_drag=held;return 1;}
  selected=page_hit(&model,current_page,dx,dy);node_chosen=0;node_selection=(ArNodeSelection){0};if(!node_frame()){selected=0;message("Select an editable path.");}return 1;}
 return 0;
}
static int path_tool_key(unsigned scan,unsigned ch){
 if(!path_tool)return 0;if(scan==1){path_ui_reset();message("Path tool cancelled.");return 1;}
 if(path_tool==PATH_TOOL_PEN){if(pen_drag)return 1;if(scan==28||ch==13)pen_finish(0,AR_PATH_STROKE);else if(ch=='c'||ch=='C')pen_finish(1,AR_PATH_STROKE);else if(ch=='f'||ch=='F')pen_finish(1,AR_PATH_FILL);else if(scan==14&&pen.count&&!pen_drag){pen.count--;message("Last pending node removed.");}else return 1;return 1;}
 Frame *f=node_frame();if(!f)return scan==83;
 unsigned mods=(unsigned)_ksys1(66,3);if(mods&12)return 0;
 if(scan==15){size_t n=f->path.count*3,start=node_chosen?node_handle.segment*3+node_handle.role+1:0;for(size_t i=0;i<n;i++){size_t k=(start+i)%n;ArPathHandle h={k/3,(unsigned)(k%3)};if((h.role||ar_path_anchor(&f->path,h.segment)==h.segment)&&ar_path_handle(&f->path,h,&node_x,&node_y)){if(mods&3){node_handle=h;node_chosen=1;}else node_select_one(f,h);break;}}return 1;}
 if(ch==' '&&node_chosen&&!node_handle.role){ar_path_node_toggle(&f->path,&node_selection,node_handle.segment);return 1;}
 if(ch=='a'||ch=='A'){node_command(NODE_ALL);return 1;}if(ch=='n'||ch=='N'){node_command(NODE_CLEAR);return 1;}
 if(ch=='c'||ch=='C'){node_command(NODE_CORNER);return 1;}if(ch=='s'||ch=='S'){node_command(NODE_SMOOTH);return 1;}if(ch=='y'||ch=='Y'){node_command(NODE_SYMMETRIC);return 1;}
 if(ch=='i'||ch=='I'||scan==82){node_command(NODE_SPLIT);return 1;}if(scan==83||scan==14){node_command(NODE_DELETE);return 1;}
 if(scan==75||scan==77||scan==72||scan==80){
  int dx=scan==75?-100:scan==77?100:0,dy=scan==72?-100:scan==80?100:0,ok=0;uint16_t a,b;
  if(!node_handle.role&&ar_path_node_count(&node_selection))ok=change_path_nodes(&model,&history,f->id,&node_selection,dx,dy);
  else if(node_chosen&&ar_path_handle(&f->path,node_handle,&a,&b))ok=change_path_handle(&model,&history,f->id,node_handle,page_coord((int)a+dx,AR_PATH_SCALE),page_coord((int)b+dy,AR_PATH_SCALE));
  if(ok){dirty=1;message("Node nudged.");}else message("Node movement rejected.");return 1;
 }
 return 0;
}
static const FrameKind toolbox_kinds[]={0,F_TEXT,F_TABLE,F_CHART,F_RECT,F_ELLIPSE,F_IMAGE,F_PATH,F_PATH,F_PATH,F_PATH};
static const ArToolIcon toolbox_icons[]={AR_TI_SELECT,AR_TI_TEXT,AR_TI_TABLE,AR_TI_CHART,AR_TI_RECT,AR_TI_ELLIPSE,AR_TI_IMAGE,AR_TI_LINE,AR_TI_CURVE,AR_TI_PEN,AR_TI_NODE};
static const char *const toolbox_names[]={"Select","Draw text","Draw table","Draw chart","Draw rectangle","Draw ellipse","Import image","Line","Curve","Pen","Node"};
static int precision_tool_y(void){return model.mode==AR_MODE_VECTOR?338:468;}
static void dtp_toolbox_draw(void){
 if(!dtp_toolbox_width())return;
 rect(8,94,46,win_h-160,HEADER);
 for(int j=0;j<(model.mode==AR_MODE_VECTOR?7:11);j++){int i=model.mode==AR_MODE_VECTOR?(j<3?(j?j+3:j):j+4):j;ar_tool_button(rect,cliptext,14,100+j*34,32,28,toolbox_names[i],toolbox_icons[i],!i?!place_kind&&!path_tool:i==9?path_tool==PATH_TOOL_PEN:i==10?path_tool==PATH_TOOL_NODE:i>=7?place_kind==F_PATH&&path_curve_tool==i-7:place_kind==(int)toolbox_kinds[i]);}
 if(precision_tool_y()+23<win_h-56)ar_tool_button(rect,cliptext,14,precision_tool_y(),32,23,"Precision",AR_TI_MAGNET,layer_view==3||snap_on);
 if(precision_tool_y()+51<win_h-66)ar_tool_button(rect,cliptext,14,precision_tool_y()+28,32,23,"Paint",AR_TI_COLOR,layer_view==4);
}
static void draw_tool(FrameKind kind);
static void draw_path_tool(int curve){draw_tool(F_PATH);path_curve_tool=curve;message(curve?"Drag endpoints of a Bezier curve.":"Drag endpoints of a straight line.");}
static int dtp_toolbox_click(int x,int y){
 if(!dtp_toolbox_width()||x<8||x>=56||y<94||y>=win_h-66)return 0;
 if(y>=precision_tool_y()&&y<precision_tool_y()+23){precision_open();return 1;}
 if(precision_tool_y()+51<win_h-66&&y>=precision_tool_y()+28&&y<precision_tool_y()+51){paint_open();return 1;}
 int i=(y-100)/34;if(y<100||i<0||i>=11||(y-100)%34>=28)return 1;
 if(model.mode==AR_MODE_VECTOR){if(i>6)return 1;i=i<3?(i?i+3:i):i+4;}
 if(!i){path_ui_reset();place_kind=placing=inline_edit=0;link_from=0;message("Select tool.");}
 else if(i==9)pen_tool();else if(i==10)node_tool();else if(i>=7){draw_path_tool(i-7);}
 else if(toolbox_kinds[i]==F_IMAGE){picker_open(1);}
 else draw_tool(toolbox_kinds[i]);
 return 1;
}
static void draw_page(void){if(!start_draw())return;prepare_viewport();rect(8,28,win_w-20,52,HEADER);
 button(80,55,"New",0);button(140,58,"Open",0);button(203,58,"Save",0);
 if(model.mode==AR_MODE_VECTOR){button(10,65,"Undo",0);palette_rule(263);ar_tool_button(rect,cliptext,266,52,60,26,"Rect",AR_TI_RECT,place_kind==F_RECT);ar_tool_button(rect,cliptext,331,52,64,26,"Oval",AR_TI_ELLIPSE,place_kind==F_ELLIPSE);button(400,64,"Redo",0);button(469,64,"SVG out",0);}
 else{button(10,65,"Sheet",1);palette_rule(263);button(266,60,"Text+",0);button(331,64,"Table+",0);button(400,64,"Chart+",0);button(469,64,"Image+",0);}
 palette_rule(535);button(538,64,"Rect+",0);button(607,75,"Ellipse+",0);palette_rule(684);button(687,96,"PDF out",0);
 char zb[64];snprintf(zb,sizeof zb,"%s %s",page_paper_name(model.layout.paper),model.layout.dtp_portrait?"P":"L");ar_tool_field(rect,cliptext,10,78,110,16,zb,0);
 zoom_bar_button(124,62,"Fit",dtp_view_zoom==0);zoom_bar_button(190,68,"Width",dtp_view_zoom==-1);
 snprintf(zb,sizeof zb,"%d%%",view_percent);zoom_bar_button(262,26,"-",0);ar_tool_field(rect,cliptext,292,78,68,16,zb,0);zoom_bar_button(364,26,"+",0);
 zoom_bar_button(580,42,"<",0);zoom_bar_button(626,42,">",0);zoom_bar_button(672,42,"Up",0);zoom_bar_button(718,58,"Down",0);
#ifdef ARD_LINUX_TYPOGRAPHY
 if(model.mode!=AR_MODE_VECTOR&&ar_type_available()){ar_tool_field(rect,cliptext,400,78,106,16,"Font",0);ar_tool_field(rect,cliptext,510,78,64,16,"Size",0);}
#endif
 ArRect v=viewport.screen;viewport_fill((ArRect){v.x-1,v.y-1,v.w+2,v.h+2},EDGE);viewport_fill(v,PAPER);
 if(!render_failed){
  int done=0;
  if(render_to_buffer&&preview_valid&&preview_page==current_page&&arrange_damage_pending){
   ArRect full=page_clip;
   if(ar_intersect(arrange_damage,full,&page_clip))done=page_render_rect_damage(&model,current_page,&native_painter,page_clip);
   page_clip=full;
  }
  if(!done)done=page_render(&model,current_page,&native_painter,1);
  if(!done)message("Path preview unavailable.");preview_valid=render_to_buffer&&done;preview_page=current_page;present_viewport();
  if(!ar_resource_keep_preview(resource_profile))free_page_preview();
 }else preview_valid=0;
 arrange_damage_pending=0;
 arrange_sync();if(layer_view==2||layer_view==3||selector_batch()||arrange_selection.scope)for(size_t i=0;i<arrange_selection.count;i++){ArRect b;if(!page_object_bounds(&model,arrange_selection.ids[i],&b))continue;if(selection_gesture==2){b.x+=selection_end_x-selection_x;b.y+=selection_end_y-selection_y;}ArRect q=ar_viewport_rect(&viewport,b),z;if(ar_intersect(q,page_area,&z)&&z.w>=2&&z.h>=2){rect(z.x,z.y,z.w,2,ACCENT);rect(z.x,z.y+z.h-2,z.w,2,ACCENT);rect(z.x,z.y,2,z.h,ACCENT);rect(z.x+z.w-2,z.y,2,z.h,ACCENT);}}
 if(selection_gesture==1){ArRect b={selection_x<selection_end_x?selection_x:selection_end_x,selection_y<selection_end_y?selection_y:selection_end_y,abs(selection_end_x-selection_x),abs(selection_end_y-selection_y)},q=ar_viewport_rect(&viewport,b),z;if(ar_intersect(q,page_area,&z)&&z.w>1&&z.h>1){unsigned c=selection_end_x<selection_x?0x16865F:ACCENT;rect(z.x,z.y,z.w,1,c);rect(z.x,z.y+z.h-1,z.w,1,c);rect(z.x,z.y,1,z.h,c);rect(z.x+z.w-1,z.y,1,z.h,c);}}

 Frame *f=page_find(&model,selected);if(f&&f->page==current_page&&path_tool!=PATH_TOOL_NODE){ArRect b=ar_bounds(f->transform);ArRect q=ar_viewport_rect(&viewport,b),cl=page_area,z;if(ar_intersect(q,cl,&z)){rect(z.x,z.y,z.w,2,ACCENT);rect(z.x,z.y+z.h-2,z.w,2,ACCENT);rect(z.x,z.y,2,z.h,ACCENT);rect(z.x+z.w-2,z.y,2,z.h,ACCENT);for(int i=0;i<4;i++){int x=(i&1)?z.x+z.w-7:z.x,y=(i&2)?z.y+z.h-7:z.y;rect(x,y,7,7,ACCENT);rect(x+2,y+2,3,3,PAPER);}}}
 precision_guides();path_tool_overlay();draw_text_caret(f);table_selection_draw();
 if(placing){int x=drag_x<original.x?drag_x:original.x,y=drag_y<original.y?drag_y:original.y,w=abs(original.x-drag_x),h=abs(original.y-drag_y);border((ArRect){x,y,w?w:1,h?h:1},ACCENT);}
 dtp_toolbox_draw();if(office_right(graphics_workspace())){office_dock_begin(graphics_workspace());inspector();office_dock_end();office_dock_handle(graphics_workspace(),94);}rect(8,STATUS_Y,win_w-20,1,EDGE);cliptext(12,STATUS_Y+9,pending?WARN:MUTED,status,(size_t)(win_w-40)/8);label(12,win_h-20,INK,focused_table()?"TABLE EDIT | Type or F2 | Enter | Tab | Esc":model.mode==AR_MODE_VECTOR?"VECTOR DRAWING | Drag shapes | Arrange palette | SVG / PDF":"PAGE DESIGN | Click cell to edit | Drag edges to move objects");if(dirty)label(win_w-96,win_h-20,WARN,"Modified");if(modal)modal_draw();ui_overlay();_ksys1(SF_REDRAW,SSF_END_DRAW);}
static int modal_begin(int type,const char *s){size_t n=strlen(s);if(!reserve(n+1)){message("Not enough memory.");return 0;}memcpy(input,s,n+1);length=n;modal=type;return 1;}
static void created_frame(Frame *,FrameKind);
static void path_edit_open(void){Frame *f=node_frame();char spec[8192];if(!f||!ar_path_format(&f->path,spec,sizeof spec)){message("Select an editable path.");return;}path_ui_reset();modal_begin(5,spec);}
static void path_width_open(void){Frame *f=paint_frame();if(!f||!(page_frame_paint(f).flags&AR_PAINT_STROKE)){message("Select a stroke path.");return;}char b[16];snprintf(b,sizeof b,"%u",page_frame_paint(f).width);path_ui_reset();modal_begin(6,b);}
static void modal_apply(void){if(modal==1){uint32_t id;if(!page_import_image(&model,current_page,input,&id)){message(ar_io_error());modal=0;return;}barrier();ar_dtp_selection_reset(&arrange_selection,current_page);selected=id;dirty=1;message("Image embedded. Drag, resize, rotate or flip using inspector.");}else if(modal==2){if(!change_text(&model,&history,selected,input)){message("Text edit failed.");return;}dirty=1;message("Story and linked frames updated.");}else if(modal==7||modal==8){Frame *f=paint_frame();if(!f||strlen(input)!=6){message("Enter six hexadecimal RGB digits.");return;}for(size_t i=0;i<6;i++)if(!isxdigit((unsigned char)input[i])){message("Enter six hexadecimal RGB digits.");return;}ArPaint p=page_frame_paint(f);if(modal==7)p.fill=(unsigned)strtoul(input,NULL,16);else p.stroke=(unsigned)strtoul(input,NULL,16);if(!paint_commit(p))return;
 }else if(modal==6){char *end;unsigned long w=strtoul(input,&end,10);if(end==input||*end||!w||w>AR_PATH_WIDTH_MAX||!change_path_width(&model,&history,selected,(unsigned)w)){message("Stroke width must be 1..40 on an editable stroke path.");return;}dirty=1;message("Stroke width updated.");}else if(modal==5){ArPath path={0};int ok=ar_path_parse(&path,input)&&change_path(&model,&history,selected,&path);ar_path_free(&path);if(!ok){message("Invalid or protected path; no changes made.");return;}dirty=1;message("Path geometry updated.");}else if(modal==4){ArPath path={0};if(!ar_path_parse(&path,input)){message("Invalid path: check command and coordinate syntax.");return;}uint32_t id=change_add_path(&model,&history,current_page,(ArRect){30,40,136,88},&path);ar_path_free(&path);if(!id){message("Cannot allocate path.");return;}ar_dtp_selection_reset(&arrange_selection,current_page);selected=id;layer_view=0;dirty=1;message("Path created. One Undo removes it.");}else if(modal==3){uint32_t first,count;if(!page_wizard(&model,input,col?col:doc.chart_col,&first,&count)){message(model.layout.paper||model.layout.dtp_portrait?"Report/Catalog template requires A4 landscape.":"Use report/rapor or catalog/katalog; document unchanged.");return;}barrier();current_page=first;selected=0;link_from=0;dirty=1;char b[100];snprintf(b,sizeof b,"Wizard appended %u data-driven page(s).",(unsigned)count);message(b);}modal=0;}
static void edit_text(void){Frame *f=page_find(&model,selected);if(page_frame_editable(&model,f)&&f->kind==F_TEXT){if(!page_frame_editable(&model,page_find(&model,f->text_root))){message("Story root layer is hidden or locked.");return;}
#ifdef ARD_LINUX_TYPOGRAPHY
 if(ar_type_available()){story_edit_begin(f->id);return;}
#endif
 modal_begin(2,page_text(&model,f));}}
static ArRect default_box(FrameKind kind){ArRect r={30,40,170,90};if(kind==F_TABLE)r=(ArRect){30,50,305,172};else if(kind==F_CHART)r=(ArRect){30,50,218,170};else if(kind==F_RECT||kind==F_ELLIPSE)r=(ArRect){30,40,136,88};return r;}
static void created_frame(Frame *f,FrameKind kind){if(!f){message("Cannot allocate object.");return;}barrier();ar_dtp_selection_reset(&arrange_selection,current_page);selected=f->id;layer_view=0;table_focus=0;dirty=1;link_from=0;inline_edit=kind==F_TEXT;if(kind==F_TABLE||kind==F_CHART){f->row=row;f->col=col;}if(kind==F_TABLE){focus_table(f,f->row,f->col);return;}char b[100];snprintf(b,sizeof b,"%s #%u added%s",kind_names[kind],(unsigned)f->id,kind==F_TEXT?". Type directly, Esc finishes.":". Selected; drag or resize with corner.");message(b);}
static void create_frame(FrameKind kind,ArRect r){created_frame(page_add(&model,current_page,kind,r),kind);}
static void create_path_gesture(int x0,int y0,int x1,int y1){if(x0==x1&&y0==y1){x1=x0+100;y1=y0+60;if(x1>page_canvas_width(&model))x1=x0-100;if(y1>page_canvas_height(&model))y1=y0-60;}created_frame(page_add_path_gesture(&model,current_page,x0,y0,x1,y1,path_curve_tool),F_PATH);}
static void add_frame(FrameKind kind){path_ui_reset();pending=0;inline_edit=0;place_kind=placing=0;if(kind==F_IMAGE){picker_open(1);return;}ArRect r=default_box(kind);/* Offset repeated identical boxes so a new one cannot hide behind the previous. */for(size_t i=0;i<model.count;i++){Frame *f=model.frames+i;if(f->page==current_page&&f->transform.rect.x==r.x&&f->transform.rect.y==r.y){r.x+=12;r.y+=12;if(r.x+r.w>page_canvas_width(&model)||r.y+r.h>page_canvas_height(&model)){r=default_box(kind);break;}}}create_frame(kind,r);}
static void draw_tool(FrameKind kind){path_ui_reset();selector_clear();inline_edit=0;selected=0;link_from=0;place_kind=kind;placing=0;message("Drag on the page to set object position and size. Esc cancels.");}
static int inline_key(unsigned scan,unsigned ch){Frame *f=page_find(&model,selected);if(!inline_edit||!f||f->kind!=F_TEXT){inline_edit=0;return 0;}if(scan==60){inline_edit=0;edit_text();return 1;}if(scan==1){inline_edit=0;message("Text editing finished.");return 1;}if(scan==65||scan==66){history_action(scan==66);return 1;}const char *s=page_text(&model,f);size_t n=strlen(s);if(scan==28||ch==13)ch='\n';if(scan==14||ch==8){if(!n)return 1;if(!reserve(n+1))return 1;memcpy(input,s,n+1);
#ifdef ARD_LINUX_TYPOGRAPHY
 input[ar_type_prev(input,n)]=0;
#else
 input[n-1]=0;
#endif
}else if((ch>=32&&ch<=126)||ch=='\n'){if(!reserve(n+2))return 1;memcpy(input,s,n);input[n]=(char)ch;input[n+1]=0;}else return 0;if(change_text(&model,&history,selected,input)){dirty=1;message("Text updated in page. Esc finishes; F2 full editor.");}return 1;}
static void resize_frame(Frame *f,int w,int h,int proportional){ArRect *r=&f->transform.rect;if(proportional&&r->w>0&&r->h>0){double factor;if(abs(w-r->w)>=abs(h-r->h))factor=(double)w/r->w;else factor=(double)h/r->h;double max=fmin((page_canvas_width(&model)-r->x)/(double)r->w,(page_canvas_height(&model)-r->y)/(double)r->h),min=fmax((double)FRAME_MIN/r->w,(double)FRAME_MIN/r->h);if(factor>max)factor=max;if(factor<min)factor=min;w=(int)(r->w*factor+.5);h=(int)(r->h*factor+.5);}r->w=w>page_canvas_width(&model)-r->x?page_canvas_width(&model)-r->x:w;r->h=h>page_canvas_height(&model)-r->y?page_canvas_height(&model)-r->y:h;page_normalize(&model,f);dirty=1;}
static void switch_page(int dir){path_ui_reset();selector_clear();table_focus=0;if(dir<0&&current_page)current_page--;else if(dir>0&&current_page+1<model.page_count)current_page++;selected=0;layer_view=1;layer_first=0;dragging=0;}
static void inspector_click(int x,int y){int rx=x-IX;Frame *f=page_find(&model,selected);if(y>=98&&y<121){path_ui_reset();if(rx>=132)arrange_open();else layer_view=rx<70?1:0;return;}if(y>=123&&y<145&&rx>=108&&(paint_frame()||layer_view==4)){paint_open();return;}if(y>=145&&y<168){if(model.mode==AR_MODE_VECTOR)return;if(rx<58)switch_page(-1);else if(rx<113)switch_page(1);else if(model.page_count<UINT32_MAX){path_ui_reset();barrier();current_page=model.page_count++;selected=0;layer_view=1;layer_first=0;dirty=1;}return;}if(layer_view==4){paint_click(rx,y);return;}if(layer_view==3){precision_click(rx,y);return;}if(layer_view==2){arrange_panel_click(rx,y);return;}if(layer_view){layer_list_click(x,y);return;}if(path_tool==PATH_TOOL_NODE){if(node_panel_click(rx,y))return;if(y>=447&&y<470&&rx<108){path_ui_reset();return;}if(y<420)return;}if(!page_frame_editable(&model,f))return;if(f->kind==F_PATH&&y>=420&&y<443&&(page_frame_paint(f).flags&AR_PAINT_STROKE)){path_width_open();return;}if(f->kind==F_PATH&&y>=447&&y<470){if(rx<104)node_tool();else path_edit_open();return;}ArTransform prev_t=f->transform;ArTextStyle prev_s=f->style;
 if(y>=219&&y<242){ArRect r=f->transform.rect;if(rx<56)resize_frame(f,r.w-8,r.h,ratio_lock&&f->kind>=F_IMAGE);else if(rx<106)resize_frame(f,r.w+8,r.h,ratio_lock&&f->kind>=F_IMAGE);else if(rx<156)resize_frame(f,r.w,r.h-8,ratio_lock&&f->kind>=F_IMAGE);else resize_frame(f,r.w,r.h+8,ratio_lock&&f->kind>=F_IMAGE);}
 else if(f->kind>=F_IMAGE&&y>=266&&y<289){f->transform.angle=ar_angle(f->transform.angle+(rx<104?-15:15));dirty=1;}
 else if(f->kind>=F_IMAGE&&y>=294&&y<317){f->transform.flip^=rx<104?1u:2u;dirty=1;}
 else if(f->kind>=F_IMAGE&&y>=322&&y<345){ratio_lock=!ratio_lock;}
 else if(y>=252&&y<275&&f->kind==F_TEXT){if(rx<104)edit_text();else{link_from=f->id;message("Now choose an EMPTY text frame, possibly on another page.");}}
 else if(f->kind==F_TEXT&&y>=297&&y<320){if(rx<54&&f->style.scale>1)f->style.scale--;else if(rx>=54&&rx<101&&f->style.scale<AR_STYLE_MAX_SCALE)f->style.scale++;else if(rx>=101&&rx<154)f->style.bold^=1;else if(rx>=154)f->style.align=(f->style.align+1)%3;dirty=1;}
 else if(f->kind==F_TEXT&&y>=325&&y<348){unsigned colors[]={0x24343D,0x285F99,0x267D61,0x9A4337};unsigned j=0;while(j<4&&colors[j]!=f->style.color)j++;f->style.color=colors[(j+1)%4];dirty=1;}
 else if(y>=252&&y<275&&(f->kind==F_TABLE||f->kind==F_CHART)){barrier();f->row=row;f->col=col;dirty=1;message("Bound to last selected worksheet cell.");}
 else if(ar_vector_kind(f->kind)&&y>=346&&y<359&&rx>=8&&rx<200){unsigned c=shape_colors[(rx-8)/32];if(c!=f->color&&change_shape_color(&model,&history,f->id,c))dirty=1;}
 else if(y>=361&&y<384){if(page_layer(&model,selected,rx>=104)){barrier();dirty=1;}else message("Cannot split a group interval.");return;}
 else if(y>=389&&y<412){if(page_delete(&model,selected)){barrier();selector_clear();if(link_from==selected)link_from=0;selected=0;dirty=1;message("Object removed.");}else message("Ungroup before deleting a member.");return;}
 record_transform(&history,f,prev_t);record_style(&history,f,prev_s); }
static void page_key(unsigned long k){if(k&255)return;unsigned ch=(k>>8)&255,scan=(k>>16)&255;if(!modal&&path_tool_key(scan,ch))return;if(!modal&&table_key(k))return;if(!modal&&inline_key(scan,ch))return;
 if(!modal){unsigned mods=(unsigned)_ksys1(66,3);arrange_sync();
  if((mods&12)&&scan==50){precision_toggle();return;}
  if((mods&12)&&scan==34){selector_group(!!(mods&3));return;}
  if((mods&12)&&scan==30){int ok=(mods&3)?ar_dtp_selection_similar(&model,&arrange_selection,selector_one()?selector_one():selected):ar_dtp_selection_all(&model,&arrange_selection);if(ok){selected=0;layer_view=2;ar_ws_show(graphics_workspace(),AR_WS_RIGHT);}else message("Select one object first or selection is full.");return;}
  if((mods&12)&&(scan==44||scan==21)){history_action(scan==21);return;}
  if(scan==28&&page_group(&model,selector_one())){selector_scope(0);return;}
  if(scan==1&&selection_gesture){selection_gesture=0;snap_feedback.axes=0;return;}
  if(scan==1&&arrange_selection.scope){selector_scope(1);return;}
  if(selector_batch()&&(scan==75||scan==77||scan==72||scan==80||ch=='+'||ch=='-'||ch=='r'||ch=='R')){selector_transform(scan==75?-4:scan==77?4:0,scan==72?-4:scan==80?4:0,ch=='+'?1.1:ch=='-'?1./1.1:1.,ch=='r'||ch=='R'?15:0);return;}
 }
 if(scan==1){snap_feedback.axes=0;selector_clear();place_kind=placing=0;if(dragging){Frame *f=page_find(&model,selected);if(f)f->transform=drag_before;}modal=0;pending=0;link_from=0;dragging=0;message("Cancelled.");return;}if(modal){if(scan==60||(modal!=2&&(scan==28||ch==13))){modal_apply();return;}if(scan==14||ch==8){if(length){
#ifdef ARD_LINUX_TYPOGRAPHY
 if(modal==2)length=ar_type_prev(input,length);else length--;
 input[length]=0;
#else
 input[--length]=0;
#endif
 }return;}if(modal==2&&(scan==28||ch==13))ch='\n';if((ch>=32&&ch<=126)||ch=='\n'){if(reserve(length+2)){input[length++]=(char)ch;input[length]=0;}}return;}
 pending=0;if(scan==65||scan==66){history_action(scan==66);return;}Frame *f=page_find(&model,selected);if(!f)return;ArTransform prev_t=f->transform;ArRect *r=&f->transform.rect;if(scan==83){if(page_delete(&model,selected)){barrier();selector_clear();if(link_from==selected)link_from=0;selected=0;dirty=1;}else message("Ungroup before deleting a member.");return;}else if(scan==60){if(f->kind==F_TABLE){focus_table(f,f->row,f->col);begin(1);}else if(f->kind==F_PATH)path_edit_open();else edit_text();}else if(scan==75||scan==77||scan==72||scan==80){r->x+=(scan==75?-4:scan==77?4:0);r->y+=(scan==72?-4:scan==80?4:0);page_normalize(&model,f);dirty=1;}else if((ch=='r'||ch=='R')&&f->kind>=F_IMAGE){f->transform.angle=ar_angle(f->transform.angle+15);dirty=1;}else if(ch=='+'||ch=='-'){int delta=ch=='+'?8:-8;resize_frame(f,r->w+delta,r->h+delta,ratio_lock&&f->kind>=F_IMAGE);}record_transform(&history,f,prev_t);}
static void export_pdf(void){picker_open(4);}
static int page_mouse(void){if(TOO_SMALL)return 0;unsigned long pos=ui_pos,e=ui_event;int x=(int16_t)(pos>>16),y=(int16_t)pos;if(y<0)return 0;int pressed=(e&(1UL<<8))!=0,held=(e&1)!=0;
 if(path_drag_mouse(x,y,held))return 1;
 if(selection_gesture){ar_viewport_point(&viewport,x,y,&selection_end_x,&selection_end_y);
  if(selection_gesture==2){int dx=selection_end_x-selection_x,dy=selection_end_y-selection_y;precision_snap(&arrange_selection,&dx,&dy);selection_end_x=selection_x+dx;selection_end_y=selection_y+dy;}
  if(!held||(e&(1UL<<16))){int mode=selection_gesture;selection_gesture=0;snap_feedback.axes=0;
   if(mode==1){if(ar_dtp_selection_box(&model,&arrange_selection,selection_x,selection_y,selection_end_x,selection_end_y,selection_append)){selected=0;if(arrange_selection.count&&layer_view!=3)layer_view=2;}else message("Selection full.");}
   else selector_transform(selection_end_x-selection_x,selection_end_y-selection_y,1.,0);
  }return 1;
 }

 if(dragging){if(!held||(e&(1UL<<16))){Frame *f=page_find(&model,selected);if(f)record_transform(&history,f,drag_before);dragging=0;snap_feedback.axes=0;return 1;}Frame *f=page_find(&model,selected);if(!f){dragging=0;return 0;}int lx,ly;ar_viewport_point(&viewport,x,y,&lx,&ly);int dx=lx-drag_x,dy=ly-drag_y;f->transform.rect=original;if(dragging==1){
  ArDtpSelection one={0};one.page=current_page;one.scope=arrange_selection.scope;
  if(ar_dtp_selection_toggle(&model,&one,selected))precision_snap(&one,&dx,&dy);
  f->transform.rect.x+=dx;f->transform.rect.y+=dy;page_normalize(&model,f);dirty=1;}else resize_frame(f,original.w+dx,original.h+dy,ratio_lock&&f->kind>=F_IMAGE);return 1;}
 if(placing){int lx,ly;ar_viewport_point(&viewport,x,y,&lx,&ly);if(lx<0)lx=0;if(ly<0)ly=0;if(lx>page_canvas_width(&model))lx=page_canvas_width(&model);if(ly>page_canvas_height(&model))ly=page_canvas_height(&model);original.x=lx;original.y=ly;if(!held||(e&(1UL<<16))){int k=place_kind;placing=place_kind=0;if(k==F_PATH){create_path_gesture(drag_x,drag_y,lx,ly);return 1;}ArRect r={drag_x<lx?drag_x:lx,drag_y<ly?drag_y:ly,abs(lx-drag_x),abs(ly-drag_y)};if(r.w<FRAME_MIN||r.h<FRAME_MIN){r=default_box((FrameKind)k);r.x=drag_x;r.y=drag_y;}create_frame((FrameKind)k,r);}return 1;}
 if(!pressed)return 0;if(modal){ArRect m=modal_box();int by=m.y+m.h-50,mx=m.x+17;if(y>=by&&y<by+23){if(x>=mx&&x<mx+110)modal_apply();else if(x>=mx+118&&x<mx+228){modal=0;message("Cancelled.");}}return 1;}
 if(office_dock_hit(graphics_workspace(),x)&&!layer_view&&focused_table()&&office_dock_hit_x(graphics_workspace(),x)>=IX+8&&office_dock_hit_x(graphics_workspace(),x)<IX+203&&y>=324&&y<348){if(!editing)begin(1);return 1;}
 if(!commit())return 1;
 if(dtp_toolbox_click(x,y))return 1;
 if(y>=78&&y<94){
  if(x>=10&&x<120)paper_open();else if(x>=124&&x<186)zoom_set(0);else if(x>=190&&x<258)zoom_set(-1);else if(x>=262&&x<288)zoom_step(-1);else if(x>=292&&x<360)zoom_open();else if(x>=364&&x<390)zoom_step(1);
  else if(x>=580&&x<622)zoom_pan(-100,0);else if(x>=626&&x<668)zoom_pan(100,0);else if(x>=672&&x<714)zoom_pan(0,-100);else if(x>=718&&x<776)zoom_pan(0,100);else goto font_or_page;
  return 1;
 }
 font_or_page:
 if(y>=52&&y<78){path_ui_reset();table_focus=0;inline_edit=0;place_kind=0;if(model.mode==AR_MODE_VECTOR&&x>=10&&x<75){history_action(0);}else if(model.mode==AR_MODE_VECTOR&&x>=266&&x<533){if(x<326)draw_tool(F_RECT);else if(x>=331&&x<395)draw_tool(F_ELLIPSE);else if(x>=400&&x<464)history_action(1);else if(x>=469)picker_open(13);}else if(x>=10&&x<75){page_mode=0;pending=0;message("Worksheet: choose cells or edit formulas.");}else if(x>=80&&x<135)action(2);else if(x>=140&&x<198)action(3);else if(x>=203&&x<261)action(4);else if(x>=266&&x<326)add_frame(F_TEXT);else if(x>=331&&x<395)add_frame(F_TABLE);else if(x>=400&&x<464)add_frame(F_CHART);else if(x>=469&&x<533)add_frame(F_IMAGE);else if(x>=538&&x<602)add_frame(F_RECT);else if(x>=607&&x<682)add_frame(F_ELLIPSE);else if(x>=687&&x<783)export_pdf();return 1;}

#ifdef ARD_LINUX_TYPOGRAPHY
 if(model.mode!=AR_MODE_VECTOR&&y>=78&&y<94&&x>=400&&x<574&&ar_type_available()){Frame *f=page_find(&model,selected);if(f&&f->kind==F_TEXT){story_edit_begin(f->id);word_all();if(x<506)font_picker_open();else word_size_open();}else message("Select a text frame to change its font or point size.");return 1;}
#endif
 pending=0;if(office_dock_hit(graphics_workspace(),x)&&y>=94&&y<win_h-66){table_focus=0;inline_edit=0;inspector_click(office_dock_hit_x(graphics_workspace(),x),y);return 1;}ArRect v;if(!ar_intersect(viewport.screen,page_area,&v))return 1;if(x<v.x||x>=v.x+v.w||y<v.y||y>=v.y+v.h){table_focus=0;return 1;}int dx,dy;ar_viewport_point(&viewport,x,y,&dx,&dy);if(path_canvas_mouse(x,y,dx,dy,held))return 1;if(place_kind){if(held){placing=1;drag_x=dx;drag_y=dy;original.x=dx;original.y=dy;}else{int k=place_kind;place_kind=0;if(k==F_PATH){create_path_gesture(dx,dy,dx,dy);return 1;}ArRect r=default_box((FrameKind)k);r.x=dx;r.y=dy;create_frame((FrameKind)k,r);}return 1;}arrange_sync();
 unsigned mods=(unsigned)_ksys1(66,3);
 uint32_t hit=page_object_hit(&model,current_page,arrange_selection.scope,dx,dy);
 if(mods&48){uint32_t id=page_object_hit_cycle(&model,current_page,arrange_selection.scope,dx,dy,selector_one()?selector_one():selected);selector_focus(id);layer_view=page_group(&model,id)?2:0;message("Cycle Selection");return 1;}
 if(hit&&page_group(&model,hit)&&((mods&12)||(e&(1UL<<24)))){if(ar_dtp_selection_enter(&model,&arrange_selection,hit)){selected=0;layer_view=2;arrange_first=0;message("Inside group. Esc returns.");}return 1;}
 if((mods&3)&&!arrange_selection.count&&selected)ar_dtp_selection_toggle(&model,&arrange_selection,selected);
 if((mods&3)||(layer_view==2&&office_right(graphics_workspace())&&!(hit&&ar_dtp_selection_contains(&arrange_selection,hit)&&page_group(&model,hit)))){
  if(hit){if(!ar_dtp_selection_toggle(&model,&arrange_selection,hit))message("Object protected or selection full.");selected=0;if(mods&3){if(layer_view!=3)layer_view=2;ar_ws_show(graphics_workspace(),AR_WS_RIGHT);}return 1;}
 }
 if(!link_from&&!hit){if(!(mods&3))selector_clear();selected=table_focus=inline_edit=0;if(held){selection_gesture=1;selection_append=!!(mods&3);selection_x=selection_end_x=dx;selection_y=selection_end_y=dy;}return 1;}
 if(!link_from&&hit&&(page_group(&model,hit)||(selector_batch()&&ar_dtp_selection_contains(&arrange_selection,hit)))){
  if(!ar_dtp_selection_contains(&arrange_selection,hit))selector_focus(hit);
  selected=table_focus=inline_edit=0;if(held){selection_gesture=2;selection_x=selection_end_x=dx;selection_y=selection_end_y=dy;}return 1;
 }
 inline_edit=0;table_focus=0;Frame *f=page_find(&model,selected);
 if(link_from){uint32_t to=page_hit(&model,current_page,dx,dy);if(page_link(&model,link_from,to)){barrier();dirty=1;selected=to;link_from=0;message("Text flow linked across frames.");}else message("Link failed: select an empty standalone text box, Esc cancels.");return 1;}
 if(f&&f->page==current_page){ArRect b=ar_bounds(f->transform);if(dx>=b.x+b.w-9&&dx<b.x+b.w&&dy>=b.y+b.h-9&&dy<b.y+b.h){dragging=2;drag_x=dx;drag_y=dy;original=f->transform.rect;drag_before=f->transform;return 1;}}
 selector_focus(hit);f=page_find(&model,selected);if(f){if(layer_view!=3&&layer_view!=4)layer_view=0;if(f->kind==F_TABLE){ArRect r=f->transform.rect;uint32_t rr,cc;
 if(dx>=r.x+3&&dx<r.x+r.w-3&&dy>=r.y+3&&dy<r.y+r.h-3&&page_table_hit(f,dx,dy,&rr,&cc)){focus_table(f,rr,cc);if(e&(1UL<<24))begin(1);return 1;}}
 if((e&(1UL<<24))&&f->kind==F_TEXT){inline_edit=1;message("Type in selected text; Esc finishes; F2 full editor.");return 1;}dragging=1;drag_x=dx;drag_y=dy;original=f->transform.rect;drag_before=f->transform;}return 1;}
