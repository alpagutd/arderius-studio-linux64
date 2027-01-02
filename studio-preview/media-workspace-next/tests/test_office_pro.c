#include "../core/workspace.h"
#include "../core/resources.h"
#include "../app/office_tools.h"
#include "../app/export.h"
#include "../core/dropmenu.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void writef(const char *path,const char *s){FILE *f=fopen(path,"wb");assert(f&&fputs(s,f)>=0&&!fclose(f));}
static void formula(const char *src,int dr,int dc,const char *expected){char *p=ar_formula_shift(src,dr,dc);assert(p&&!strcmp(p,expected));free(p);}
static double value(Sheet *s,unsigned r,unsigned c){Sv v=sheet_value(s,r,c);assert(v.type==SV_NUMBER);return v.number;}
static int logical(Sheet *s,unsigned r,unsigned c){Sv v=sheet_value(s,r,c);assert(v.type==SV_BOOL);return v.number!=0;}
static void text_is(Sheet *s,unsigned r,unsigned c,const char *expected){Sv v=sheet_value(s,r,c);assert(v.type==SV_TEXT&&v.text&&!strcmp(v.text,expected)&&!strcmp(sheet_text_value(s,r,c),expected));}
static int enabled(int c){return c!=2;}

static SheetCell *find_cell(Sheet *s,unsigned r,unsigned c){for(size_t i=0;i<s->count;i++)if(s->cells[i].row==r&&s->cells[i].col==c)return s->cells+i;return NULL;}
static void dependencies(void){
 PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_SHEET));Sheet *s=&d.data.sheet;ArHistory h;ar_history_init(&h,1048576);
 assert(sheet_set(s,0,0,"1")&&sheet_set(s,0,1,"=A1*2")&&sheet_set(s,0,2,"=B1+3"));
 assert(sheet_set(s,0,3,"=SUM(A1:A1048576)")&&sheet_set(s,0,4,"=IF(A1>0,B1,F2)")&&sheet_set(s,0,6,"=\"unrelated\""));
 assert(value(s,0,2)==5&&value(s,0,3)==1&&value(s,0,4)==2);text_is(s,0,6,"unrelated");
 SheetCell *unrelated=find_cell(s,0,6);const char *str=unrelated->text_cache;struct SheetFormula *ast=unrelated->formula;
 assert(sheet_dependency_bytes(s)>0&&sheet_dependency_bytes(s)<8192);
 assert(sheet_set(s,0,0,"4"));assert(find_cell(s,0,1)->state==0&&find_cell(s,0,2)->state==0&&find_cell(s,0,3)->state==0);
 assert(find_cell(s,0,6)->state==2&&find_cell(s,0,6)->text_cache==str&&find_cell(s,0,6)->formula==ast);
 assert(value(s,0,2)==11&&value(s,0,3)==4&&value(s,0,4)==8);
 assert(sheet_set(s,99999,0,"5")&&find_cell(s,0,3)->state==0&&find_cell(s,0,1)->state==2&&value(s,0,3)==9);
 assert(sheet_set(s,1,5,"7")&&find_cell(s,0,4)->state==0&&value(s,0,4)==8); /* conservative inactive branch */
 assert(change_cells(&d,&h,(ArCellEdit[]){{0,0,"-1"},{1,5,"20"}},2)&&value(s,0,4)==20&&value(s,0,3)==4);
 assert(ar_history_undo(&h,&d)&&value(s,0,4)==8&&value(s,0,3)==9);
 assert(ar_history_redo(&h,&d)&&value(s,0,4)==20&&find_cell(s,0,6)->text_cache==str);
 assert(!sheet_batch_prepare(s,(SheetEdit[]){{0,0,"3"},{0,0,"4"}},2)&&value(s,0,0)==-1);
 assert(sheet_set(s,0,1,"=C1")&&sheet_value(s,0,2).error==SE_CYCLE);
 assert(sheet_set(s,0,1,"=F2")&&value(s,0,2)==23);
 assert(sheet_set(s,0,0,"9")&&find_cell(s,0,1)->state==2&&value(s,0,2)==23);
 assert(sheet_set(s,1,5,"")&&value(s,0,2)==3); /* deleted reference */
 s->dep_failed=1;assert(sheet_set(s,0,0,"10")&&find_cell(s,0,6)->state==0);text_is(s,0,6,"unrelated");
 assert(page_save(&d,"dependencies.arp"));PageDoc loaded;page_init(&loaded);assert(page_load(&loaded,"dependencies.arp"));assert(value(&loaded.data.sheet,0,3)==15);
 assert(sheet_set(&loaded.data.sheet,0,0,"20")&&value(&loaded.data.sheet,0,3)==25);
 page_free(&loaded);ar_history_clear(&h);page_free(&d);
 puts("PASS: selective reverse dependencies, sparse full-column ranges, lazy IF, cycles, deleted references and atomic batch undo/redo");
}
static void pieces(void){
 ArPieceText *t=ar_piece_create("abcdef");assert(t);char expected[2048]="abcdef";size_t n=6;unsigned seed=23;
 for(unsigned i=0;i<600;i++){
  seed=seed*1664525u+1013904223u;size_t at=seed%(n+1);
  seed=seed*1664525u+1013904223u;size_t del=(n-at<3?n-at:3);del=seed%(del+1);
  char ins[3]={'X','y','z'};size_t add=(seed>>8)%4;
  assert(ar_piece_splice(t,at,del,ins,add));memmove(expected+at+add,expected+at+del,n-at-del+1);memcpy(expected+at,ins,add);n=n-del+add;
  assert(ar_piece_length(t)==n);if(i%9==0)assert(!strcmp(ar_piece_view(t),expected));
 }
 assert(!strcmp(ar_piece_view(t),expected));assert(!ar_piece_splice(t,n+1,0,"x",1));ar_piece_free(t);
 t=ar_piece_create("");assert(t);for(unsigned i=0;i<500;i++)assert(ar_piece_splice(t,i,0,"a",1));
 assert(ar_piece_count(t)==1&&ar_piece_length(t)==500);
 const char *view=ar_piece_view(t);assert(ar_piece_splice(t,1,0,view,500));assert(ar_piece_length(t)==1000&&strlen(ar_piece_view(t))==1000);
 ar_piece_free(t);
 puts("PASS: piece-table random edits, lazy views, aliased paste, adjacent-piece coalescing");
}
typedef struct {unsigned colors[8];size_t n;} DrawColors;
static void color_fill(void *ctx,ArRect r,unsigned c){(void)ctx;(void)r;(void)c;}
static void color_text(void *ctx,int x,int y,const char *t,size_t n,ArTextStyle s){(void)ctx;(void)x;(void)y;(void)t;(void)n;(void)s;}
static void color_img(void *ctx,const ArImage *i,ArTransform t){(void)ctx;(void)i;(void)t;}
static void color_shape(void *ctx,int e,ArTransform t,unsigned c){(void)e;(void)t;DrawColors *a=ctx;assert(a->n<8);a->colors[a->n++]=c;}
static void layers(void){
 PageDoc d;page_init(&d);ArHistory h;ar_history_init(&h,1048576);
 Frame *f=page_add(&d,0,F_RECT,(ArRect){10,10,60,60});assert(f);f->color=0x123456;
 f=page_add(&d,0,F_RECT,(ArRect){10,10,60,60});assert(f);f->color=0x987654;
 assert(page_hit(&d,0,30,30)==2);
 assert(change_named_layers(&d,&h,"add Artwork")&&change_named_layers(&d,&h,"assign 1 1"));
 assert(page_hit(&d,0,30,30)==1&&page_layer_info(&d,1)->id==1);
 assert(change_named_layers(&d,&h,"add Guides")&&change_named_layers(&d,&h,"assign 2 2"));
 assert(change_named_layers(&d,&h,"flags 2 1 0 0"));
 DrawColors colors={0};ArPainter painter={.ctx=&colors,.fill=color_fill,.text=color_text,.image=color_img,.shape=color_shape};
 assert(page_render(&d,0,&painter,1)&&colors.n==2&&colors.colors[0]==0x123456&&colors.colors[1]==0x987654);
 colors.n=0;assert(page_render(&d,0,&painter,0)&&colors.n==1&&colors.colors[0]==0x123456);
 assert(change_named_layers(&d,&h,"flags 2 1 1 0")&&page_hit(&d,0,30,30)==0);
 assert(!page_delete(&d,2)&&!change_arrange_objects(&d,&h,0,"left 2")&&!change_named_layers(&d,&h,"assign 1 2"));
 assert(change_named_layers(&d,&h,"flags 2 0 0 0")&&page_hit(&d,0,30,30)==1);
 assert(ar_history_undo(&h,&d)&&page_hit(&d,0,30,30)==0);
 assert(ar_history_redo(&h,&d)&&page_hit(&d,0,30,30)==1);
 assert(change_named_layers(&d,&h,"rename 1 Cover")&&!change_named_layers(&d,&h,"add Cover"));
 assert(change_named_layers(&d,&h,"flags 2 1 0 1")&&change_named_layers(&d,&h,"down 2")&&page_hit(&d,0,30,30)==1);
 assert(page_save(&d,"layers.arp"));PageDoc loaded;page_init(&loaded);assert(page_load(&loaded,"layers.arp"));
 assert(page_layers_count(&loaded)==3&&page_hit(&loaded,0,30,30)==1&&!strcmp(page_layer_info(&loaded,1)->name,"Cover")&&page_find(&loaded,2)->layer==2);
 assert(page_pdf(&loaded,"layers.pdf"));
 FILE *fp=fopen("layers.arp","rb");assert(fp);char magic[8];assert(fread(magic,1,8,fp)==8&&!memcmp(magic,"ARDPG10\n",8));fclose(fp);
 page_find(&loaded,1)->layer=999;assert(!page_mode_valid(&loaded));page_free(&loaded);
 ar_history_clear(&h);page_free(&d);puts("PASS: named layer order, assignment, visibility, lock, print filter, ARP10 and undo/redo");
}

typedef struct {uint32_t *pixels;int w,h;ArRect clip;} DamageSurface;
static void damage_fill(void *v,ArRect r,unsigned color){
 DamageSurface *s=v;ArRect q;if(!ar_intersect(r,s->clip,&q))return;
 for(int y=q.y;y<q.y+q.h;y++)for(int x=q.x;x<q.x+q.w;x++)s->pixels[(size_t)y*s->w+x]=color;
}
static void damage_text(void *v,int x,int y,const char *s,size_t n,ArTextStyle style){(void)v;(void)x;(void)y;(void)s;(void)n;(void)style;assert(0);}
static void damage_image(void *v,const ArImage *im,ArTransform t){(void)v;(void)im;(void)t;assert(0);}
static void damage_shape(void *v,int ellipse,ArTransform t,unsigned color){assert(!ellipse&&!t.angle);damage_fill(v,t.rect,color);}
static void incremental_arrange(void){
 PageDoc d;page_init(&d);ArHistory h;ar_history_init(&h,1024*1024);
 Frame *f=page_add(&d,0,F_RECT,(ArRect){20,20,80,80});assert(f);f->color=0x225599;
 f=page_add(&d,0,F_RECT,(ArRect){120,60,70,60});assert(f);f->color=0xAACC22;
 f=page_add(&d,0,F_RECT,(ArRect){55,65,120,120});assert(f);f->color=0x992255;
 int w=page_canvas_width(&d),height=page_canvas_height(&d);size_t bytes=(size_t)w*height*sizeof(uint32_t);
 DamageSurface a={malloc(bytes),w,height,{0,0,w,height}},b={malloc(bytes),w,height,{0,0,w,height}};
 assert(a.pixels&&b.pixels);
 ArPainter p={.ctx=&a,.fill=damage_fill,.text=damage_text,.image=damage_image,.shape=damage_shape};
 assert(page_render(&d,0,&p,1));
 ArDtpSelection sel={0};assert(ar_dtp_selection_toggle(&d,&sel,1)&&ar_dtp_selection_toggle(&d,&sel,2));
 ArDtpArrangePlan *plan=NULL;ArRect damage;
 assert(ar_dtp_arrange_prepare(&d,&sel,AR_ARR_LEFT,&plan)==AR_DTP_CHANGED);
 assert(ar_dtp_arrange_damage(plan,&damage)&&damage.x==20&&damage.y==60&&damage.w==170&&damage.h==60);
 assert(ar_dtp_arrange_commit(&d,&h,plan)==AR_DTP_CHANGED);
 a.clip=damage;assert(page_render_rect_damage(&d,0,&p,damage));
 p.ctx=&b;assert(page_render(&d,0,&p,1));
 assert(!memcmp(a.pixels,b.pixels,bytes)); /* Includes unaffected overlapping foreground rectangle. */
 assert(page_add(&d,0,F_TEXT,(ArRect){300,100,100,80}));
 assert(!page_render_rect_damage(&d,0,&p,damage)&&!memcmp(a.pixels,b.pixels,bytes));
 free(a.pixels);free(b.pixels);ar_history_clear(&h);page_free(&d);
 puts("PASS: incremental Arrange rectangle redraw exactly equals full render, mixed page fallback");
}

static void resource_profiles(void){
 assert(ar_resource_profile(NULL)==AR_RESOURCE_BALANCED&&ar_resource_profile("bad")==AR_RESOURCE_BALANCED);
 assert(ar_resource_history_budget(ar_resource_profile("low"),4u*1024*1024)==1024u*1024);
 assert(ar_resource_history_budget(ar_resource_profile("high"),4u*1024*1024)==8u*1024*1024);
 assert(ar_resource_history_budget(AR_RESOURCE_HIGH,SIZE_MAX)==SIZE_MAX);
 assert(!ar_resource_keep_preview(AR_RESOURCE_LOW)&&ar_resource_keep_preview(AR_RESOURCE_BALANCED));
}
static void prepared_arrange(void){
 PageDoc d;page_init(&d);ArHistory h;ar_history_init(&h,1024*1024);
 assert(page_add(&d,0,F_RECT,(ArRect){20,20,40,40}));
 assert(page_add(&d,0,F_RECT,(ArRect){100,80,40,40}));
 assert(page_add(&d,0,F_RECT,(ArRect){220,120,40,40}));
 ArDtpSelection s={0};ar_dtp_selection_reset(&s,0);
 assert(ar_dtp_action_info(AR_DTP_ARRANGE)&&ar_dtp_selection_all(&d,&s)&&s.count==3);
 ArDtpArrangePlan *p=NULL;ArDtpGeometryChange delta[3];
 assert(ar_dtp_arrange_prepare(&d,&s,AR_ARR_LEFT,&p)==AR_DTP_CHANGED&&p);
 assert(ar_dtp_arrange_changes(p,NULL,0)==2&&ar_dtp_arrange_changes(p,delta,3)==2);
 assert(delta[0].id==2&&delta[0].before.x==100&&delta[0].after.x==20);
 assert(!h.count&&page_find(&d,2)->transform.rect.x==100);
 /* A moved anchor invalidates every dependent primitive. */
 page_find(&d,1)->transform.rect.x=30;
 assert(ar_dtp_arrange_commit(&d,&h,p)==AR_DTP_REJECTED&&!h.count&&page_find(&d,2)->transform.rect.x==100);
 page_find(&d,1)->transform.rect.x=20;
 assert(ar_dtp_arrange_prepare(&d,&s,AR_ARR_LEFT,&p)==AR_DTP_CHANGED);
 assert(ar_dtp_arrange_commit(&d,&h,p)==AR_DTP_CHANGED&&h.count==1);
 assert(page_find(&d,3)->transform.rect.x==20);
 assert(ar_dtp_action_arrange(&d,&h,&s,AR_ARR_LEFT)==AR_DTP_UNCHANGED&&h.count==1);
 assert(ar_history_undo(&h,&d)&&page_find(&d,3)->transform.rect.x==220);
 assert(ar_history_redo(&h,&d)&&page_find(&d,3)->transform.rect.x==20);
 s.ids[1]=s.ids[0];assert(ar_dtp_action_arrange(&d,&h,&s,AR_ARR_TOP)==AR_DTP_REJECTED&&h.count==1);
 ar_dtp_selection_reset(&s,0);assert(ar_dtp_selection_toggle(&d,&s,1)&&s.count==1);
 assert(!ar_dtp_arrange_available(&d,&s,AR_ARR_DIST_X));
 assert(ar_dtp_arrange_prepare(&d,&s,AR_ARR_RIGHT,&p)==AR_DTP_CHANGED);ar_dtp_arrange_discard(p);
 assert(page_find(&d,1)->transform.rect.x==20&&h.count==1);
 /* Reject a batch if history cannot account for it; do not destroy redo. */
 assert(ar_history_undo(&h,&d));size_t saved=h.bytes;
 assert(page_add(&d,0,F_RECT,(ArRect){300,140,40,40}));
 assert(ar_dtp_selection_all(&d,&s)&&s.count==4);h.bytes=SIZE_MAX;
 assert(ar_dtp_arrange_prepare(&d,&s,AR_ARR_TOP,&p)==AR_DTP_CHANGED);
 assert(ar_dtp_arrange_commit(&d,&h,p)==AR_DTP_REJECTED&&h.count==1&&h.cursor==0);
 h.bytes=saved;assert(ar_history_redo(&h,&d)&&page_find(&d,1)->transform.rect.x==20);
 ar_dtp_selection_reset(&s,0);assert(ar_dtp_selection_toggle(&d,&s,1));
 for(size_t i=4;i<=AR_DTP_SELECTION_MAX;i++)assert(page_add(&d,0,F_RECT,(ArRect){20,20,40,40}));
 assert(!ar_dtp_selection_all(&d,&s)&&s.count==1&&s.ids[0]==1);
 s.count=AR_DTP_SELECTION_MAX+1;assert(ar_dtp_action_arrange(&d,&h,&s,AR_ARR_LEFT)==AR_DTP_REJECTED);
 ar_history_clear(&h);page_free(&d);
 puts("PASS: typed selection, prepared change bounds, stale-plan rejection, cancellation, no-op and one-step undo/redo");
}
static void integrated_dtp(void){
 PageDoc d;page_init(&d);ArHistory h;ar_history_init(&h,1024*1024);
 Frame *rect=page_add(&d,0,F_RECT,(ArRect){20,20,80,80});assert(rect);uint32_t rid=rect->id;
 Frame *ellipse=page_add(&d,0,F_ELLIPSE,(ArRect){20,20,80,80});assert(ellipse);uint32_t eid=ellipse->id;
 assert(page_hit(&d,0,20,20)==rid&&page_hit(&d,0,60,60)==eid);
 ArTransform rotation={{20,30,80,40},90,0};ArRect b=ar_bounds(rotation);
 assert(b.x==40&&b.y==10&&b.w==40&&b.h==80);
 /* Shapes on the same page align and distribute without touching another page. */
 Frame *f=page_add(&d,0,F_RECT,(ArRect){220,130,40,40});assert(f);uint32_t cid=f->id;
 assert(change_arrange_objects(&d,&h,0,"top 1 2 3"));assert(h.count==1&&page_find(&d,cid)->transform.rect.y==20);
 assert(ar_history_undo(&h,&d)&&page_find(&d,cid)->transform.rect.y==130);
 assert(ar_history_redo(&h,&d)&&page_find(&d,cid)->transform.rect.y==20);
 assert(!change_arrange_objects(&d,&h,0,"left 1 999")&&!change_arrange_objects(&d,&h,0,"left 1 1"));
 assert(page_find(&d,cid)->transform.rect.x==220&&h.count==1);
 assert(change_arrange_objects(&d,&h,0,"distribute-x 1 2 3"));assert(page_find(&d,eid)->transform.rect.x==120);
 assert(ar_history_undo(&h,&d)&&page_find(&d,eid)->transform.rect.x==20);
 assert(change_arrange_objects(&d,&h,0,"right 3")&&page_find(&d,cid)->transform.rect.x==PAGE_W-40);
 assert(ar_history_undo(&h,&d)&&page_find(&d,cid)->transform.rect.x==220);
 assert(change_arrange_objects(&d,&h,0,"snap 1 2 3"));
 d.page_count=2;f=page_add(&d,1,F_RECT,(ArRect){20,20,40,40});assert(f);
 assert(!change_arrange_objects(&d,&h,0,"left 1 4"));
 /* Linked story styles applied through a non-root frame share the Word API. */
 Frame *a=page_add(&d,0,F_TEXT,(ArRect){20,120,100,60});assert(a);uint32_t root=a->id;
 Frame *z=page_add(&d,1,F_TEXT,(ArRect){20,20,100,60});assert(z);uint32_t tail=z->id;
 assert(page_set_text(&d,root,"Title\nBody")&&page_link(&d,root,tail));
 assert(change_paragraph_preset(&d,&h,tail,2,2,AR_P_TITLE));
 ArFormat q=ar_rich_at(&page_find(&d,root)->rich,0);assert(q.size==28&&q.bold&&q.align==1);
 assert(!ar_rich_at(&page_find(&d,root)->rich,6).mask);
 assert(ar_history_undo(&h,&d)&&!ar_rich_at(&page_find(&d,root)->rich,0).mask);
 assert(ar_history_redo(&h,&d));assert(page_save(&d,"integrated.arp"));PageDoc next;page_init(&next);assert(page_load(&next,"integrated.arp"));
 assert(ar_rich_at(&page_find(&next,root)->rich,0).size==28&&page_hit(&next,0,20,20)==rid);
 page_free(&next);ar_history_clear(&h);page_free(&d);
}

static void vector_workspace(void){
 PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_VECTOR));ArHistory h;ar_history_init(&h,1024*1024);
 assert(!change_cell(&d,&h,0,0,"1")&&!change_cells(&d,&h,(ArCellEdit[]){{0,0,"2"}},1));
 assert(!page_add(&d,0,F_TEXT,(ArRect){10,10,50,50})&&!page_add(&d,0,F_TABLE,(ArRect){10,10,50,50}));
 Frame *f=page_add(&d,0,F_RECT,(ArRect){20,20,81,60});assert(f);uint32_t a=f->id;
 f=page_add(&d,0,F_ELLIPSE,(ArRect){200,100,95,73});assert(f);uint32_t b=f->id;
 f->transform.angle=15;
 assert(change_shape_color(&d,&h,b,0xCA1234)&&page_find(&d,b)->color==0xCA1234);
 assert(ar_history_undo(&h,&d)&&page_find(&d,b)->color!=0xCA1234);
 assert(ar_history_redo(&h,&d)&&page_find(&d,b)->color==0xCA1234);
 assert(change_arrange_objects(&d,&h,0,"top 1 2"));
 assert(change_named_layers(&d,&h,"add Artwork")&&change_named_layers(&d,&h,"assign 1 2"));
 assert(page_save(&d,"vector.arp")&&page_svg(&d,"vector.svg")&&!page_svg(&d,"vector.svg")&&page_pdf(&d,"vector.pdf"));
 PageDoc z;page_init(&z);assert(page_load(&z,"vector.arp")&&z.mode==AR_MODE_VECTOR&&z.count==2&&page_find(&z,a)->kind==F_RECT&&page_find(&z,b)->color==0xCA1234&&page_find(&z,b)->transform.angle==15);
 assert(page_layers_count(&z)==2&&page_find(&z,b)->layer==1);
 assert(sheet_set(&z.data.sheet,0,0,"1")&&!page_mode_valid(&z));
 page_free(&z);page_free(&d);ar_history_clear(&h);
 puts("PASS: fourth vector document, layer/arrange reuse, undoable fill, ARP, real SVG/PDF and forbidden data guards");
}
static void path_span(void *ctx,ArRect r,unsigned color){unsigned char *pixels=ctx;assert(color==0x112233&&r.x>=0&&r.y>=0&&r.x+r.w<=140&&r.y+r.h<=140);for(int y=r.y;y<r.y+r.h;y++)for(int x=r.x;x<r.x+r.w;x++)pixels[y*140+x]=1;}
static void vector_paths(void){
 ArPath p={0};ArTransform t={{20,20,100,100},0,0};ArRect r;
 assert(ar_path_parse(&p,"fill M 0 0 C 0 10000 10000 10000 10000 0 Z"));
 assert(ar_path_bounds(&p,t,&r)&&r.x==20&&r.y==20&&r.w==100&&r.h==75);
 assert(ar_path_hit(&p,t,70,55)&&!ar_path_hit(&p,t,70,105));
 char fmt[8192];assert(ar_path_format(&p,fmt,sizeof fmt));
 assert(!ar_path_parse(&p,"fill M 0 0 L 10001 1")&&p.count==3);
 ArPathLines edges={0};assert(ar_path_flatten(&p,t,.25,&edges)&&edges.count>5);ar_path_lines_free(&edges);
 unsigned char pixels[140*140]={0};assert(ar_path_raster(&p,t,(ArRect){0,0,140,140},0x112233,path_span,pixels));assert(pixels[55*140+70]&&!pixels[105*140+70]);
 assert(ar_path_parse(&p,"fill M 0 0 L 10000 0 L 10000 10000 L 0 10000 Z M 2500 2500 L 7500 2500 L 7500 7500 L 2500 7500 Z"));
 assert(ar_path_hit(&p,t,25,25)&&!ar_path_hit(&p,t,70,70));
 assert(ar_path_parse(&p,fmt));
 PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_VECTOR));
 Frame *f=page_add_path(&d,0,t.rect,&p);assert(f);uint32_t id=f->id;f->color=0x112233;
 assert(page_hit(&d,0,70,55)==id&&page_hit(&d,0,70,105)==0);
 assert(page_add_path_gesture(&d,0,160,150,260,150,0));Frame *curve=page_add_path_gesture(&d,0,330,160,430,220,1);assert(curve&&curve->path.items[1].op==AR_PATH_CUBIC);curve->transform.angle=30;curve->transform.flip=1;
 assert(page_save(&d,"paths.arp")&&page_svg(&d,"paths.svg")&&page_pdf(&d,"paths.pdf"));
 PageDoc e;page_init(&e);assert(page_load(&e,"paths.arp")&&e.count==3&&e.frames[0].kind==F_PATH&&e.frames[0].path.style==AR_PATH_FILL&&e.frames[2].transform.angle==30&&e.frames[2].transform.flip==1);assert(ar_path_format(&e.frames[0].path,fmt,sizeof fmt)&&!strcmp(fmt,"fill M 0 0 C 0 10000 10000 10000 10000 0 Z"));
 FILE *file=fopen("paths.svg","rb");assert(file);char buf[16384];size_t n=fread(buf,1,sizeof buf-1,file);buf[n]=0;fclose(file);assert(strstr(buf,"<path d=\"M")&&strstr(buf," C ")&&strstr(buf,"fill-rule=\"evenodd\"")&&strstr(buf,"stroke-width=\"2\""));
 file=fopen("paths.pdf","rb");assert(file);n=fread(buf,1,sizeof buf-1,file);buf[n]=0;fclose(file);assert(strstr(buf," c\n")&&strstr(buf,"f* Q")&&strstr(buf,"S Q"));
 assert(page_new(&e,AR_MODE_DTP)&&page_add_path(&e,0,t.rect,&p)&&page_save(&e,"dtp-path.arp")&&page_pdf(&e,"dtp-path.pdf"));
 assert(page_load(&d,"dtp-path.arp")&&d.mode==AR_MODE_DTP&&d.count==1&&d.frames[0].kind==F_PATH);
 Frame *oval=page_add(&d,0,F_ELLIPSE,(ArRect){40,40,100,80});assert(oval);uint32_t oval_id=oval->id;oval->color=0x876543;assert(page_convert_path(&d,oval_id)&&oval->kind==F_PATH&&oval->color==0x876543&&oval->path.count==6&&!page_convert_path(&d,oval_id));
 ar_path_free(&p);page_free(&e);page_free(&d);puts("PASS: normalized vector paths, cubic extrema, true hit/raster, even-odd fill, ARDPG11, real PDF/SVG and DTP");
}
static void vector_edit(void){
 ArPath p={0};ArPen pen={0};ArRect box;int close;unsigned style;
 assert(ar_pen_parse(&pen,&close,&style,"open 30 30 30 30 120 50 160 80 200 120 200 120",560,400)&&!close&&pen.count==3);
 assert(!ar_pen_parse(&pen,&close,&style,"fill 1 1 1 1",560,400)&&pen.count==3);
 assert(ar_pen_build(&pen,560,400,FRAME_MIN,close,style,&box,&p)&&p.count==3&&p.items[1].op==AR_PATH_CUBIC&&p.items[2].op==AR_PATH_CUBIC);
 ArTransform t={box,90,1};uint16_t x,y;ArPathPoint q=ar_path_point(t,2123,6789);
 assert(ar_path_unpoint(t,q.x,q.y,&x,&y)&&x==2123&&y==6789);
 PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_VECTOR));ArHistory h;ar_history_init(&h,1<<20);
 uint32_t id=change_add_path(&d,&h,0,box,&p);assert(id&&d.count==1&&h.count==1);
 Frame *f=page_find(&d,id);assert(ar_path_equal(&p,&f->path));
 assert(change_path_handle(&d,&h,id,(ArPathHandle){1,1},3456,6789)&&h.count==2&&f->path.items[1].x1==3456);
 assert(!change_path_handle(&d,&h,id,(ArPathHandle){0,1},1,2)&&!change_path_handle(&d,&h,id,(ArPathHandle){1,1},10001,1)&&h.count==2);
 assert(ar_history_undo(&h,&d)&&ar_path_equal(&f->path,&p)&&ar_history_redo(&h,&d)&&f->path.items[1].x1==3456);
 assert(change_path_width(&d,&h,id,12)&&ar_path_width(&f->path)==12&&!change_path_width(&d,&h,id,41));
 assert(ar_history_undo(&h,&d)&&ar_path_width(&f->path)==2&&ar_history_redo(&h,&d)&&ar_path_width(&f->path)==12);
 assert(ar_history_undo(&h,&d)&&ar_history_undo(&h,&d)&&ar_history_undo(&h,&d)&&d.count==0&&d.next_id==id+1);
 assert(ar_history_redo(&h,&d)&&page_find(&d,id)&&ar_history_redo(&h,&d)&&ar_history_redo(&h,&d));f=page_find(&d,id);assert(f&&f->path.items[1].x1==3456&&ar_path_width(&f->path)==12);
 assert(ar_path_parse(&p,"stroke 10 M 0 5000 L 10000 5000"));char spec[8192];assert(ar_path_format(&p,spec,sizeof spec)&&!strcmp(spec,"stroke 10 M 0 5000 L 10000 5000"));
 assert(!ar_path_parse(&p,"stroke 41 M 0 0 L 0 0")&&ar_path_width(&p)==10);
 t=(ArTransform){{20,20,100,100},0,0};ArRect b;assert(ar_path_bounds(&p,t,&b)&&b.x==15&&b.y==65&&b.w==110&&b.h==10);
 unsigned char pixels[140*140]={0};assert(ar_path_raster(&p,t,(ArRect){0,0,140,140},0x112233,path_span,pixels)&&pixels[74*140+70]&&!pixels[75*140+70]&&ar_path_hit(&p,t,70,76)&&!ar_path_hit(&p,t,70,80));
 assert(change_path(&d,&h,id,&p)&&ar_history_undo(&h,&d)&&ar_path_width(&f->path)==12);
 assert(page_save(&d,"edit-path.arp")&&page_svg(&d,"edit-path.svg")&&page_pdf(&d,"edit-path.pdf"));
 FILE *in=fopen("edit-path.arp","rb");assert(in);char magic[9]={0};assert(fread(magic,1,8,in)==8&&!strcmp(magic,"ARDPG12\n"));fclose(in);
 PageDoc e;page_init(&e);assert(page_load(&e,"edit-path.arp")&&ar_path_equal(&e.frames[0].path,&f->path));
 in=fopen("edit-path.svg","rb");assert(in);size_t n=fread(spec,1,sizeof spec-1,in);spec[n]=0;fclose(in);assert(strstr(spec,"stroke-width=\"12\""));
 in=fopen("edit-path.pdf","rb");assert(in);n=fread(spec,1,sizeof spec-1,in);spec[n]=0;fclose(in);assert(strstr(spec,"12 w 1 J 1 j"));
 in=fopen("edit-path.arp","rb");assert(in);n=fread(spec,1,sizeof spec,in);fclose(in);FILE *bad=fopen("bad-path.arp","wb");assert(bad&&fwrite(spec,1,n-1,bad)==n-1&&!fclose(bad));assert(!page_load(&e,"bad-path.arp")&&ar_path_width(&e.frames[0].path)==12);
 assert(change_named_layers(&d,&h,"add Locked")&&change_named_layers(&d,&h,"assign 1 1")&&change_named_layers(&d,&h,"flags 1 1 1 1"));
 assert(!change_path_width(&d,&h,id,3)&&!change_path_handle(&d,&h,id,(ArPathHandle){1,1},12,13));
 ar_path_free(&p);ar_history_clear(&h);page_free(&d);page_free(&e);
 puts("PASS: Pen tangents, inverse transformed controls, node/width deltas, atomic path creation undo/redo, locked guards, variable-width raster/PDF/SVG, ARDPG12 and truncated-file isolation");
}
int main(void){vector_paths();vector_edit();
 ArWorkspace ws=AR_WORKSPACE_INIT(AR_WS_LEFT|AR_WS_RIGHT,52,222,8);
 assert(ar_ws_extent(&ws,AR_WS_LEFT,300,100,52)==52);
 assert(ar_ws_extent(&ws,AR_WS_RIGHT,300,100,120)==200);
 assert(!ar_ws_extent(&ws,AR_WS_RIGHT,200,100,120));
 ar_ws_resize(&ws,AR_WS_RIGHT,40,80,250);assert(ws.preferred[1]==250);
 ar_ws_toggle(&ws,AR_WS_LEFT);assert(!ar_ws_visible(&ws,AR_WS_LEFT));
 ar_ws_focus(&ws);assert(!ar_ws_visible(&ws,AR_WS_RIGHT));
 ar_ws_focus(&ws);assert(ar_ws_visible(&ws,AR_WS_RIGHT)&&!ar_ws_visible(&ws,AR_WS_LEFT)&&ws.preferred[1]==250);
 ar_ws_focus(&ws);ar_ws_show(&ws,AR_WS_BOTTOM);assert(ar_ws_visible(&ws,AR_WS_BOTTOM)&&ar_ws_visible(&ws,AR_WS_RIGHT));
 ar_ws_reset(&ws);assert(ar_ws_visible(&ws,AR_WS_LEFT)&&ar_ws_visible(&ws,AR_WS_RIGHT)&&!ar_ws_visible(&ws,AR_WS_BOTTOM)&&ws.preferred[1]==222);

 ArWorkspaceResize drag={0};assert(ar_ws_drag_begin(&drag,&ws,AR_WS_RIGHT,500,222));
 assert(ar_ws_drag_update(&drag,&ws,410,222,420)&&ws.preferred[1]==312);
 assert(ar_ws_drag_update(&drag,&ws,900,222,420)&&ws.preferred[1]==222);
 assert(ar_ws_drag_update(&drag,&ws,-500,222,420)&&ws.preferred[1]==420);
 ar_ws_drag_end(&drag,&ws,1);assert(ws.preferred[1]==222&&!drag.pane);
 for(int n=0;n<211;n++)assert(ar_ws_unmap_axis(ar_ws_map_axis(n,211,409),211,409)==n);
 assert(ar_ws_drag_begin(&drag,&ws,AR_WS_LEFT,50,52));assert(ar_ws_drag_update(&drag,&ws,70,52,140)&&ws.preferred[0]==72);ar_ws_drag_end(&drag,&ws,0);assert(ws.preferred[0]==72);
 dependencies();pieces();layers();resource_profiles();vector_workspace();incremental_arrange();prepared_arrange();integrated_dtp();
 const ArMenuItem a[]={{"Open",1},{"Save",2},{"Exit",3}},b[]={{"Find",4}};const ArMenuGroup groups[]={{"File",a,3},{"Edit",b,1}};ArMenu menu;ar_menu_init(&menu,groups,2);int cmd;assert(ar_menu_key(&menu,68,0,enabled,&cmd)&&menu.hover==0);assert(ar_menu_key(&menu,80,0,enabled,&cmd)&&menu.hover==2);assert(ar_menu_key(&menu,77,0,enabled,&cmd)&&menu.open==1&&menu.hover==0);assert(ar_menu_key(&menu,28,13,enabled,&cmd)&&cmd==4&&menu.open<0);
 size_t at,n;ArWordStats st=ar_word_stats("Stock stock\n\nStockroom, ten.\n");assert(st.words==4&&st.paragraphs==2&&st.lines==4);
 assert(ar_word_find("Stock stock STOCKROOM","stock",1,0,1,&at)&&at==6);assert(!ar_word_find("Stockroom","stock",0,0,1,&at));assert(!ar_word_find("Stock","stock",0,1,0,&at));
 char *p=ar_word_replace_all("Stock stock stockroom","stock","Asset",0,1,&n);assert(p&&n==2&&!strcmp(p,"Asset Asset stockroom"));free(p);
 formula("=SUM(A1:B2)+$C3+D$4+$E$5+1E3+LOG10(100)",2,1,"=SUM(B3:C4)+$C5+E$4+$E$5+1E3+LOG10(100)");
 formula("=A1",-1,0,"=#REF!");formula("plain A1",8,9,"plain A1");
 uint32_t r,c;assert(ar_cell_address(" $XFD$1048576 ",&r,&c)&&r==SHEET_ROWS-1&&c==SHEET_COLS-1);assert(!ar_cell_address("XFE1",&r,&c)&&!ar_cell_address("A0",&r,&c));
 PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_SHEET));Sheet *s=&d.data.sheet;ArHistory h;ar_history_init(&h,1024*1024);
 assert(sheet_set(s,0,0,"10")&&sheet_set(s,0,1,"=A1*$A$1")&&sheet_set(s,1,0,"20")&&sheet_set(s,2,0,"30"));
 assert(ar_sheet_fill(&d,&h,(ArCellRange){0,1,2,1},0));assert(h.count==1&&value(s,1,1)==200&&value(s,2,1)==300);
 assert(ar_history_undo(&h,&d)&&!*sheet_input(s,2,1));assert(ar_history_redo(&h,&d)&&value(s,2,1)==300);
 ArSheetClip clip={0};assert(ar_sheet_copy(&clip,s,(ArCellRange){0,0,1,1}));assert(ar_sheet_paste(&d,&h,&clip,3,0));assert(value(s,3,1)==100&&value(s,4,1)==200&&!strcmp(sheet_input(s,4,1),"=A5*$A$1"));
 assert(ar_sheet_clear(&d,&h,(ArCellRange){3,0,4,1})&&!*sheet_input(s,4,0));assert(ar_history_undo(&h,&d)&&value(s,4,1)==200);
 assert(ar_sheet_fill(&d,&h,(ArCellRange){0,1,0,3},1));assert(!strcmp(sheet_input(s,0,3),"=C1*$A$1"));assert(value(s,0,3)==10000);
 ArRangeStats stats=ar_sheet_stats(s,(ArCellRange){0,0,2,0});assert(stats.numbers==3&&stats.total==60);
 assert(sheet_set(s,6,0,"=IF(A1>5,ROUND(2.345,2),1/0)")&&value(s,6,0)==2.35);
 assert(sheet_set(s,6,1,"=IF(A1<5,1/0,AND(A1>=10,NOT(A1=5)))")&&logical(s,6,1)==1);
 assert(sheet_set(s,6,2,"=IF(1,3,IF(0,1/0,2))")&&value(s,6,2)==3);
 assert(sheet_set(s,6,3,"=#REF!")&&sheet_value(s,6,3).error==SE_REF);
 assert(sheet_set(s,6,4,"=IF(0,A7,7)")&&value(s,6,4)==7);
 assert(sheet_set(s,7,0,"=MOD(-5,3)")&&value(s,7,0)==1);
 assert(sheet_set(s,7,1,"=MOD(5,-3)")&&value(s,7,1)==-1);
 assert(sheet_set(s,7,2,"=MOD(-6,3)")&&value(s,7,2)==0);
 assert(sheet_set(s,7,3,"=MOD(5,0)")&&sheet_value(s,7,3).error==SE_DIV0);
 /* Typed formula values: identifiers and UTF-8 are text end-to-end. */
 assert(sheet_set(s,10,0,"'000123"));
 assert(sheet_set(s,10,1,"=A11"));text_is(s,10,1,"000123");
 assert(sheet_set(s,10,2,"=\"Code \"&B11&\" / \"&(1+2)"));text_is(s,10,2,"Code 000123 / 3");
 assert(sheet_set(s,10,3,"=IF(A11=\"000123\",\"OK\",\"BAD\")"));text_is(s,10,3,"OK");
 assert(sheet_set(s,10,4,"=IF(1,\"x,y(\"\"q\"\")\",1/0)"));text_is(s,10,4,"x,y(\"q\")");
 assert(sheet_set(s,10,5,"=IF(0,\"ignored,(\" , \"good\")"));text_is(s,10,5,"good");
 assert(sheet_set(s,10,6,"=\"A1\"&A11"));text_is(s,10,6,"A1000123");
 assert(sheet_set(s,10,7,"=A11+1")&&sheet_value(s,10,7).error==SE_VALUE);
 assert(sheet_set(s,10,8,"=SUM(A11:B11)")&&value(s,10,8)==0);
 assert(sheet_set(s,10,9,"=\"\""));text_is(s,10,9,"");
 assert(sheet_set(s,10,10,"=\"x")&&sheet_value(s,10,10).error==SE_PARSE);
 assert(sheet_set(s,10,11,"=\"AbC\"=\"abc\"")&&logical(s,10,11)==1);
 assert(sheet_set(s,10,12,"=\"1\"=1")&&logical(s,10,12)==0);
 assert(sheet_set(s,10,13,"=N11&\"x\"")&&sheet_value(s,10,13).error==SE_CYCLE);
 assert(sheet_set(s,10,14,"=\"Türkçe \"&\"metin\""));text_is(s,10,14,"Türkçe metin");
 assert(sheet_set(s,10,15,"=\"x\"&A99"));text_is(s,10,15,"x");
 assert(sheet_set(s,11,0,"=TRUE()")&&logical(s,11,0));
 assert(sheet_set(s,11,1,"=FALSE")&&!logical(s,11,1));
 assert(sheet_set(s,11,2,"=ISLOGICAL(A12)")&&logical(s,11,2));
 assert(sheet_set(s,11,3,"=A12+2")&&value(s,11,3)==3);
 assert(sheet_set(s,11,4,"=IF(1,4,1+)")&&sheet_value(s,11,4).error==SE_PARSE);
 assert(sheet_set(s,11,5,"=IF(TRUE,4,1/0)")&&value(s,11,5)==4);
 assert(sheet_set(s,11,6,"=ISERROR(1/0)")&&logical(s,11,6));
 assert(sheet_set(s,11,7,"=ISERROR(H12)")&&sheet_value(s,11,7).error==SE_CYCLE);
 assert(sheet_set(s,11,8,"=ISBLANK(XFD1048576)")&&logical(s,11,8));
 assert(sheet_set(s,11,9,"=SUM(A12:B12)")&&value(s,11,9)==0);
 assert(sheet_set(s,11,10,"=SUM(TRUE(),2)")&&value(s,11,10)==3);
 assert(sheet_set(s,11,11,"=TRUE&\"!\""));text_is(s,11,11,"TRUE!");
 assert(sheet_set(s,11,12,"=IF(0,#REF!,7)")&&value(s,11,12)==7);
 assert(sheet_set(s,11,13,"=IF(1,7, SUM(A1:#REF!))")&&value(s,11,13)==7);
 /* Syntax tree survives dependency edits, but a changed formula recompiles. */
 struct SheetFormula *tree=NULL;for(size_t i=0;i<s->count;i++)if(s->cells[i].row==11&&s->cells[i].col==3)tree=s->cells[i].formula;
 assert(tree);assert(sheet_set(s,11,0,"=FALSE()")&&value(s,11,3)==2);
 for(size_t i=0;i<s->count;i++)if(s->cells[i].row==11&&s->cells[i].col==3)assert(s->cells[i].formula==tree);
 assert(sheet_set(s,11,3,"=A12+5")&&value(s,11,3)==5);

 formula("=\"A1 \"\"B2\"\"\"&A11&$B$2",2,1,"=\"A1 \"\"B2\"\"\"&B13&$B$2");
 assert(ar_sheet_copy(&clip,s,(ArCellRange){10,6,10,6}));
 assert(ar_sheet_paste(&d,&h,&clip,11,6));assert(!strcmp(sheet_input(s,11,6),"=\"A1\"&A12"));
 assert(sheet_set(s,10,0,"'000999"));text_is(s,10,2,"Code 000999 / 3");text_is(s,10,3,"BAD");
 assert(sheet_set(s,10,0,""));assert(value(s,10,1)==0);text_is(s,10,2,"Code 0 / 3");
 assert(sheet_set(s,10,1,"=\"replacement\""));text_is(s,10,2,"Code replacement / 3");
 char displayed[64];sheet_format(s,10,2,displayed,sizeof displayed);assert(!strcmp(displayed,"Code replacement / 3"));
 /* Bound intermediate text growth and recover after an edit. */
 char *large=malloc(1024*1024+2);assert(large);large[0]='\'';memset(large+1,'x',1024*1024);large[1024*1024+1]=0;
 assert(sheet_set(s,20,0,large));free(large);assert(sheet_set(s,20,1,"=A21&\"x\"")&&sheet_value(s,20,1).error==SE_NUM);
 assert(sheet_set(s,20,0,"short"));text_is(s,20,1,"shortx");
 ar_sheet_clip_free(&clip);ar_history_clear(&h);
 writef("input.csv","Item,Quantity,Unit,Total\r\n\"Spare, part\",3,10,=B2*C2\r\n\"Quote \"\"a\"\"\",,5,\r\n\"Two\nlines\",1,8,8\r\n");
 assert(ar_csv_load(s,"input.csv"));assert(s->count==14);assert(!strcmp(sheet_input(s,1,0),"Spare, part")&&value(s,1,3)==30);assert(!strcmp(sheet_input(s,2,0),"Quote \"a\""));assert(!strcmp(sheet_input(s,3,0),"Two\nlines"));
 assert(ar_csv_export(s,"output.csv")&&!ar_csv_export(s,"output.csv"));Sheet round;sheet_init(&round);assert(ar_csv_load(&round,"output.csv")&&value(&round,1,3)==30&&!strcmp(sheet_input(&round,3,0),"Two\nlines"));sheet_free(&round);
 writef("bad.csv","Malformed,\"unterminated");assert(!ar_csv_load(s,"bad.csv")&&value(s,1,3)==30);
 /* Inbound identifiers, a quoted formula, and a literal apostrophe survive
    export/import and the native project format. Normal amounts still calculate. */
 writef("ids.csv","\xef\xbb\xbf" "Code,ID,Note,Amount,Calc,Name,Date\r\n000123,123456789012345678,\"=A1+1\",12.3400,=D2*2,'Alice,2027-01-01\r\n\"001\",42,plain,3,=1/7,Bob,2027-01-02");
 assert(ar_csv_load(s,"ids.csv"));
 assert(!strcmp(sheet_input(s,0,0),"Code"));
 assert(sheet_value(s,1,0).type==SV_TEXT&&!strcmp(sheet_text_value(s,1,0),"000123"));
 assert(sheet_value(s,1,1).type==SV_TEXT&&!strcmp(sheet_text_value(s,1,1),"123456789012345678"));
 assert(sheet_value(s,1,2).type==SV_TEXT&&!strcmp(sheet_text_value(s,1,2),"=A1+1"));
 assert(!strcmp(sheet_text_value(s,1,5),"'Alice")&&!strcmp(sheet_text_value(s,1,6),"2027-01-01"));
 assert(value(s,1,3)==12.34&&value(s,1,4)==24.68&&value(s,2,1)==42);
 assert(sheet_value(s,2,0).type==SV_TEXT&&!strcmp(sheet_text_value(s,2,0),"001"));
 char shown[64];sheet_format(s,1,0,shown,sizeof shown);assert(!strcmp(shown,"000123"));
 assert(sheet_set(s,1,7,"=A2"));text_is(s,1,7,"000123");assert(sheet_set(s,1,8, "=\"=literal\""));text_is(s,1,8,"=literal");assert(sheet_set(s,1,9,"=TRUE()")&&logical(s,1,9));
 assert(page_save(&d,"ids.arp"));PageDoc loaded;page_init(&loaded);assert(page_load(&loaded,"ids.arp"));assert(!strcmp(sheet_text_value(&loaded.data.sheet,1,1),"123456789012345678"));text_is(&loaded.data.sheet,1,7,"000123");text_is(&loaded.data.sheet,1,8,"=literal");assert(logical(&loaded.data.sheet,1,9));page_free(&loaded);
 assert(ar_csv_export(s,"ids-out.csv"));sheet_init(&round);assert(ar_csv_load(&round,"ids-out.csv"));
 assert(!strcmp(sheet_text_value(&round,1,0),"000123")&&!strcmp(sheet_text_value(&round,1,1),"123456789012345678"));
 assert(!strcmp(sheet_text_value(&round,1,2),"=A1+1")&&!strcmp(sheet_text_value(&round,1,5),"'Alice"));
 text_is(&round,1,7,"000123");text_is(&round,1,8,"=literal");text_is(&round,1,9,"TRUE");
 assert(!strcmp(sheet_input(&round,1,3),"12.3400")&&value(&round,2,4)==value(s,2,4));sheet_free(&round);
 writef("empty.csv","");sheet_init(&round);assert(ar_csv_load(&round,"empty.csv")&&!round.count);sheet_free(&round);
 writef("utf8.txt","\xef\xbb\xbf" "Türkçe\r\n");p=ar_text_load("utf8.txt");assert(p&&!strcmp(p,"Türkçe\n"));free(p);

 writef("doc.txt","Inventory\r\nFirst item\rSecond item\n");p=ar_text_load("doc.txt");assert(p&&!strcmp(p,"Inventory\nFirst item\nSecond item\n"));assert(ar_text_export(p,"doc-out.txt")&&!ar_text_export(p,"doc-out.txt"));free(p);
 page_free(&d);puts("PASS: whole-word find/replace, statistics, sparse range copy/fill/clear, grouped undo/redo, anchored formulas, conditional calculations, CSV and text roundtrip, malformed input isolation");return 0;
}
