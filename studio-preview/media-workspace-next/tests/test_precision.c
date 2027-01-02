#include "../app/changes.h"
#include "../app/export.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static uint32_t shape(PageDoc *d,FrameKind kind,int x,int y,int w,int h){Frame *f=page_add(d,0,kind,(ArRect){x,y,w,h});assert(f);return f->id;}
static void select2(PageDoc *d,ArDtpSelection *s,uint32_t a,uint32_t b){ar_dtp_selection_reset(s,0);assert(ar_dtp_selection_toggle(d,s,a)&&ar_dtp_selection_toggle(d,s,b));}
static void test_boolean(void){
 PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_VECTOR));ArHistory h;ar_history_init(&h,1<<20);
 uint32_t a=shape(&d,F_RECT,40,40,80,80),b=shape(&d,F_RECT,80,80,80,80);ArDtpSelection s={0};
 for(unsigned op=0;op<AR_BOOL_COUNT;op++){
  select2(&d,&s,b,a);assert(ar_dtp_boolean_available(&d,&s));
  assert(ar_dtp_boolean(&d,&h,&s,(ArBoolean)op)==AR_DTP_CHANGED&&d.count==1&&d.frames[0].id==a&&s.ids[0]==a&&s.count==1);
  Frame *f=d.frames;assert(f->kind==F_PATH&&ar_path_valid(&f->path));
  assert(ar_path_hit(&f->path,f->transform,50,50)==(op!=AR_BOOL_INTERSECT));
  assert(ar_path_hit(&f->path,f->transform,100,100)==(op==AR_BOOL_UNION||op==AR_BOOL_INTERSECT));
  assert(ar_path_hit(&f->path,f->transform,150,150)==(op==AR_BOOL_UNION||op==AR_BOOL_XOR));
  assert(!ar_path_hit(&f->path,f->transform,180,80));
  if(op==AR_BOOL_XOR){assert(page_save(&d,"boolean.arp")&&page_svg(&d,"boolean.svg")&&page_pdf(&d,"boolean.pdf"));PageDoc l;page_init(&l);assert(page_load(&l,"boolean.arp")&&ar_path_equal(&l.frames[0].path,&f->path));page_free(&l);}
  assert(ar_history_undo(&h,&d)&&d.count==2&&page_find(&d,a)->kind==F_RECT&&page_find(&d,b)->kind==F_RECT);
  assert(ar_history_redo(&h,&d)&&d.count==1);assert(ar_history_undo(&h,&d)&&d.count==2);
 }
 /* Collinear/coincident edge and enclosed hole. */
 page_find(&d,b)->transform.rect=(ArRect){120,40,60,80};select2(&d,&s,a,b);
 assert(ar_dtp_boolean(&d,&h,&s,AR_BOOL_UNION)==AR_DTP_CHANGED&&d.frames[0].path.count==5);
 assert(ar_history_undo(&h,&d));page_find(&d,b)->transform.rect=(ArRect){60,60,40,40};select2(&d,&s,a,b);
 assert(ar_dtp_boolean(&d,&h,&s,AR_BOOL_DIFFERENCE)==AR_DTP_CHANGED);
 assert(!ar_path_hit(&d.frames[0].path,d.frames[0].transform,80,80)&&ar_path_hit(&d.frames[0].path,d.frames[0].transform,45,45));assert(ar_history_undo(&h,&d));
 /* Rotated ellipse, disjoint empty intersection and invalid operand. */
 page_find(&d,b)->kind=F_ELLIPSE;page_find(&d,b)->transform=(ArTransform){{70,60,90,60},25,0};select2(&d,&s,a,b);
 assert(ar_dtp_boolean(&d,&h,&s,AR_BOOL_INTERSECT)==AR_DTP_CHANGED&&ar_path_hit(&d.frames[0].path,d.frames[0].transform,100,90));
 assert(ar_history_undo(&h,&d));page_find(&d,b)->transform=(ArTransform){{250,160,60,60},0,0};select2(&d,&s,a,b);
 size_t hc=h.count,cur=h.cursor;assert(ar_dtp_boolean(&d,&h,&s,AR_BOOL_INTERSECT)==AR_DTP_REJECTED&&d.count==2&&h.count==hc&&h.cursor==cur);
 assert(ar_dtp_boolean(&d,&h,&s,AR_BOOL_UNION)==AR_DTP_CHANGED&&ar_path_hit(&d.frames[0].path,d.frames[0].transform,280,190));assert(ar_history_undo(&h,&d));
 page_find(&d,b)->kind=F_PATH;assert(ar_path_parse(&page_find(&d,b)->path,"stroke M 0 0 L 10000 10000"));select2(&d,&s,a,b);assert(!ar_dtp_boolean_available(&d,&s));
 ar_history_clear(&h);page_free(&d);
}
static void test_snap(void){
 PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_VECTOR));ArHistory h;ar_history_init(&h,1<<20);
 uint32_t a=shape(&d,F_RECT,40,40,40,40),b=shape(&d,F_RECT,150,70,40,40);
 ArDtpSelection s={0};assert(ar_dtp_selection_toggle(&d,&s,a));ArSnapResult r;
 assert(ar_dtp_snap_translation(&d,&s,67,27,AR_SNAP_OBJECTS,10,6,&r));
 assert(r.dx==70&&r.dy==30&&r.x==150&&r.y==70&&r.axes==3);
 assert(page_find(&d,a)->transform.rect.x==40&&ar_dtp_transform_selection(&d,&h,&s,r.dx,r.dy,1.,0)==AR_DTP_CHANGED);
 assert(page_find(&d,a)->transform.rect.x==110&&page_find(&d,a)->transform.rect.y==70&&ar_history_undo(&h,&d));
 assert(ar_dtp_snap_translation(&d,&s,-38,-38,AR_SNAP_PAGE,10,5,&r)&&r.dx==-40&&r.dy==-40);
 assert(ar_dtp_snap_translation(&d,&s,13,14,AR_SNAP_GRID,10,5,&r)&&r.dx==10&&r.dy==10);
 assert(ar_dtp_snap_translation(&d,&s,13,14,0,10,5,&r)&&!r.axes&&r.dx==13);
 /* Group bounds are moved together; its own descendants are excluded. */
 assert(ar_dtp_selection_toggle(&d,&s,b)&&ar_dtp_group(&d,&h,&s)==AR_DTP_CHANGED);
 assert(ar_dtp_snap_translation(&d,&s,2,2,AR_SNAP_OBJECTS,10,6,&r)&&!r.axes&&r.dx==2);
 ar_history_clear(&h);page_free(&d);
}
int main(void){test_boolean();test_snap();puts("PASS: polygon Boolean union/intersection/difference/XOR, overlaps, holes, curves, persistence, atomic history and scoped smart snapping");return 0;}
