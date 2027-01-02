#include "../app/changes.h"
#include "../app/export.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static double cubic(double a,double b,double c,double d,double t){double u=1-t;return u*u*u*a+3*u*u*t*b+3*u*t*t*c+t*t*t*d;}
static void geometry(void){
 ArPath p={0},q={0},old={0};size_t n;
 assert(ar_path_parse(&p,"stroke 7 M 1000 1000 C 2000 4000 3500 3000 4500 4500 C 5500 6000 7000 8000 9000 9000"));
 assert(ar_path_clone(&old,&p));
 // De Casteljau halves preserve the original curve, within 1 normalized unit.
 assert(ar_path_split_after(&p,0,&q,&n)&&n==1&&q.count==4&&q.items[1].node==AR_NODE_SMOOTH&&ar_path_width(&q)==7);
 for(int k=0;k<=100;k++){
  double t=k/100.,u=t<=.5?t*2:(t-.5)*2;size_t i=t<=.5?1:2;
  ArPathSegment a=q.items[i-1],b=q.items[i],o=p.items[1];
  assert(fabs(cubic(a.x,b.x1,b.x2,b.x,u)-cubic(p.items[0].x,o.x1,o.x2,o.x,t))<1.1);
  assert(fabs(cubic(a.y,b.y1,b.y2,b.y,u)-cubic(p.items[0].y,o.y1,o.y2,o.y,t))<1.1);
 }
 assert(ar_path_equal(&p,&old));ar_path_free(&q);
 assert(ar_path_set_node_kind(&p,1,AR_NODE_SYMMETRIC));
 assert(ar_path_move_handle(&p,(ArPathHandle){2,1},5700,6000));
 assert(p.items[1].x2==3300&&p.items[1].y2==3000);
 assert(ar_path_move_handle(&p,(ArPathHandle){1,2},3900,3900));
 assert(p.items[2].x1==5100&&p.items[2].y1==5100);
 assert(ar_path_set_node_kind(&p,1,AR_NODE_SMOOTH));
 double len=hypot((double)p.items[1].x2-p.items[1].x,(double)p.items[1].y2-p.items[1].y);
 assert(ar_path_move_handle(&p,(ArPathHandle){2,1},6500,5000));
 assert(fabs(hypot((double)p.items[1].x2-p.items[1].x,(double)p.items[1].y2-p.items[1].y)-len)<1.);
 assert(ar_path_clone(&old,&p));
 ArNodeSelection s={0};assert(ar_path_node_toggle(&p,&s,0)&&ar_path_node_toggle(&p,&s,1));
 assert(ar_path_move_nodes(&p,&s,100,200)&&p.items[0].x==1100&&p.items[1].x==4600&&p.items[1].x1==old.items[1].x1+100&&p.items[1].x2==old.items[1].x2+100&&p.items[2].x1==old.items[2].x1+100);
 assert(ar_path_clone(&old,&p)&&!ar_path_move_nodes(&p,&s,10000,0)&&ar_path_equal(&p,&old));
 assert(ar_path_set_node_kind(&p,1,AR_NODE_CORNER));unsigned prior=p.items[1].x2;
 assert(ar_path_move_handle(&p,(ArPathHandle){2,1},6400,5200)&&p.items[1].x2==prior);
 assert(ar_path_delete_node(&p,1,&q)&&q.count==2&&q.items[1].op==AR_PATH_CUBIC);
 assert(!ar_path_delete_node(&q,0,&q));ar_path_free(&q);ar_path_free(&p);ar_path_free(&old);
 // Line splits/joins, closed seam alias, minimum contours, invalid mode.
 assert(ar_path_parse(&p,"fill M 1000 1000 L 8000 1000 L 8000 8000 L 1000 8000 Z"));
 assert(ar_path_split_after(&p,3,&q,&n)&&q.count==6&&n==4&&q.items[n].y==4500);
 assert(ar_path_delete_node(&q,n,&p)&&p.count==5);
 assert(ar_path_delete_node(&p,1,&q)&&q.count==4&&!ar_path_delete_node(&q,1,&q));ar_path_free(&p);ar_path_free(&q);
 assert(ar_path_parse(&p,"fill M 3000 3000 C 4000 3000 6000 3000 7000 3000 C 7000 5000 6000 7000 5000 7000 C 4000 7000 2000 3000 3000 3000 Z"));
 assert(ar_path_anchor(&p,3)==0&&ar_path_set_node_kind(&p,0,AR_NODE_SYMMETRIC));
 assert(ar_path_move_handle(&p,(ArPathHandle){0,0},3500,3500)&&p.items[3].x==3500&&p.items[3].y==3500&&p.items[3].x2==2500&&p.items[1].x1==4500);
 assert(ar_path_split_after(&p,2,&q,&n)&&q.items[0].node==AR_NODE_SMOOTH&&ar_path_anchor(&q,4)==0);
 ar_path_free(&p);ar_path_free(&q);
 assert(!ar_path_parse(&p,"stroke M 0 0 S L 10000 10000"));
}
static void history(void){
 PageDoc d,l;page_init(&d);page_init(&l);assert(page_new(&d,AR_MODE_VECTOR));ArHistory h;ar_history_init(&h,1<<20);
 ArPath p={0};assert(ar_path_parse(&p,"stroke M 1000 2000 L 5000 5000 L 9000 8000"));
 Frame *f=page_add_path(&d,0,(ArRect){30,40,160,120},&p);assert(f);uint32_t id=f->id;ArNodeSelection s={0};assert(ar_path_node_toggle(&p,&s,1));
 assert(change_path_node_kind(&d,&h,id,&s,AR_NODE_SYMMETRIC)&&f->path.items[1].node==AR_NODE_SYMMETRIC&&f->path.items[1].op==AR_PATH_CUBIC);
 char spec[8192];ArPath q={0};assert(ar_path_format(&f->path,spec,sizeof spec)&&ar_path_parse(&q,spec)&&ar_path_equal(&q,&f->path)&&strstr(spec," Y "));
 assert(page_save(&d,"nodes.arp")&&page_svg(&d,"nodes.svg")&&page_pdf(&d,"nodes.pdf")&&page_load(&l,"nodes.arp")&&ar_path_equal(&l.frames[0].path,&f->path));
 char magic[8];FILE *file=fopen("nodes.arp","rb");assert(file&&fread(magic,1,8,file)==8&&!memcmp(magic,"ARDPG14\n",8));fclose(file);
 assert(ar_history_undo(&h,&d)&&ar_path_equal(&f->path,&p)&&ar_history_redo(&h,&d)&&ar_path_equal(&f->path,&q));
 size_t next;assert(change_path_topology(&d,&h,id,0,1,&next)&&next==1&&f->path.count==4);
 assert(ar_history_undo(&h,&d)&&ar_path_equal(&f->path,&q));
 assert(ar_history_redo(&h,&d)&&f->path.count==4);
 assert(change_path_topology(&d,&h,id,1,0,&next)&&f->path.count==3&&next==SIZE_MAX);
 assert(ar_history_undo(&h,&d)&&f->path.count==4);
 ar_path_free(&p);ar_path_free(&q);ar_history_clear(&h);page_free(&d);page_free(&l);
}
int main(void){geometry();history();puts("PASS: De Casteljau, node constraints, multi-anchor translation, closed seam, atomic topology, ARDPG14, SVG/PDF and exact undo");return 0;}
