#include "../app/changes.h"
#include "../app/export.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t add(PageDoc *d,FrameKind k,int x,int y){Frame *f=page_add(d,0,k,(ArRect){x,y,40,35});assert(f);return f->id;}
static void toggle(PageDoc *d,ArDtpSelection *s,uint32_t id){assert(ar_dtp_selection_toggle(d,s,id));}
static int x(PageDoc *d,uint32_t id){return page_find(d,id)->transform.rect.x;}
int main(void){
 PageDoc d,l;page_init(&d);page_init(&l);assert(page_new(&d,AR_MODE_VECTOR));ArHistory h;ar_history_init(&h,1<<20);ArDtpSelection s={0};
 uint32_t a=add(&d,F_RECT,40,40),b=add(&d,F_ELLIPSE,110,40),c=add(&d,F_RECT,180,40),e=add(&d,F_RECT,250,40);
 assert(ar_dtp_selection_similar(&d,&s,a)&&s.count==3);
 assert(ar_dtp_selection_box(&d,&s,30,30,130,85,0)&&s.count==1&&s.ids[0]==a);
 assert(ar_dtp_selection_box(&d,&s,130,80,30,30,0)&&s.count==2);
 s.count=0;toggle(&d,&s,a);toggle(&d,&s,c);assert(ar_dtp_group(&d,&h,&s)==AR_DTP_REJECTED&&!d.group_count&&!h.count&&d.next_id==e+1);
 s.count=0;toggle(&d,&s,a);toggle(&d,&s,b);assert(ar_dtp_group(&d,&h,&s)==AR_DTP_CHANGED&&s.count==1&&h.count==1);
 uint32_t g=s.ids[0];assert(page_group(&d,g)&&page_find(&d,a)->parent==g&&page_groups_valid(&d));
 assert(page_object_hit(&d,0,0,45,45)==g&&page_object_hit(&d,0,g,45,45)==a);
 assert(!page_delete(&d,a)&&!page_layer_step(&d,c,0)&&!page_layer(&d,a,1));
 assert(ar_history_undo(&h,&d)&&!d.group_count&&page_find(&d,a)->parent==0);
 assert(ar_history_redo(&h,&d)&&page_group(&d,g));
 s.count=0;toggle(&d,&s,b);assert(s.count==1&&s.ids[0]==g);toggle(&d,&s,c);
 assert(ar_dtp_group(&d,&h,&s)==AR_DTP_CHANGED);uint32_t outer=s.ids[0];assert(page_group(&d,g)->parent==outer&&page_groups_valid(&d));
 assert(ar_dtp_transform_selection(&d,&h,&s,10,20,1.,0)==AR_DTP_CHANGED&&x(&d,a)==50&&x(&d,b)==120&&x(&d,c)==190&&x(&d,e)==250);
 assert(ar_history_undo(&h,&d)&&x(&d,a)==40&&x(&d,c)==180);assert(ar_history_redo(&h,&d));
 assert(ar_dtp_transform_selection(&d,&h,&s,-999,0,1.,0)==AR_DTP_REJECTED&&x(&d,a)==50);
 assert(ar_dtp_transform_selection(&d,&h,&s,0,0,1.1,15)==AR_DTP_CHANGED&&page_find(&d,a)->transform.angle==15);
 assert(ar_history_undo(&h,&d)&&page_find(&d,a)->transform.angle==0);
 assert(ar_dtp_action_arrange(&d,&h,&s,AR_ARR_LEFT)==AR_DTP_CHANGED&&x(&d,a)==0&&x(&d,b)==70);
 assert(ar_history_undo(&h,&d)&&x(&d,a)==50);
 assert(ar_dtp_selection_enter(&d,&s,outer));assert(ar_dtp_selection_all(&d,&s)&&s.count==2);
 assert(ar_dtp_selection_enter(&d,&s,g));assert(ar_dtp_selection_all(&d,&s)&&s.count==2);
 s.count=0;toggle(&d,&s,b);assert(ar_dtp_transform_selection(&d,&h,&s,0,8,1.,0)==AR_DTP_CHANGED);
 assert(ar_dtp_selection_leave(&d,&s)&&s.ids[0]==g);assert(ar_dtp_selection_leave(&d,&s)&&s.ids[0]==outer);
 assert(page_save(&d,"groups.arp")&&page_load(&l,"groups.arp")&&l.group_count==2&&page_group(&l,g)->parent==outer);
 assert(page_svg(&l,"groups.svg")&&page_pdf(&l,"groups.pdf"));
 FILE *f=fopen("groups.svg","rb");assert(f);char txt[4096];size_t n=fread(txt,1,sizeof txt-1,f);txt[n]=0;fclose(f);
 assert(strstr(txt,"<g id=\"group-")&&strstr(txt,"</g>")&&strstr(txt,"<ellipse"));
 assert(ar_dtp_ungroup(&d,&h,&s)==AR_DTP_CHANGED&&d.group_count==1&&page_group(&d,g)->parent==0);
 assert(ar_history_undo(&h,&d)&&d.group_count==2&&page_group(&d,g)->parent==outer);
 assert(ar_history_redo(&h,&d)&&d.group_count==1);
 s.count=0;toggle(&d,&s,g);assert(ar_dtp_ungroup(&d,&h,&s)==AR_DTP_CHANGED&&!d.group_count);
 assert(page_groups_valid(&d));
 /* Cross-layer rejection, layer protection, and stale selection pruning. */
 assert(change_named_layers(&d,&h,"add Art"));char spec[64];snprintf(spec,sizeof spec,"assign 1 %u",b);assert(change_named_layers(&d,&h,spec));
 s.count=0;toggle(&d,&s,a);toggle(&d,&s,b);assert(ar_dtp_group(&d,&h,&s)==AR_DTP_REJECTED);
 assert(change_named_layers(&d,&h,"flags 1 1 1 1"));ar_dtp_selection_prune(&d,&s);assert(s.count==1&&s.ids[0]==a);
 assert(!page_group(&l,99999));l.groups[0].parent=l.groups[0].id;assert(!page_groups_valid(&l));assert(!page_save(&l,"bad.arp"));
 ar_history_clear(&h);page_free(&d);page_free(&l);
 page_init(&d);ar_history_init(&h,1<<20);ar_dtp_selection_reset(&s,0);
 a=add(&d,F_TEXT,50,50);b=add(&d,F_TEXT,50,50);assert(page_set_text(&d,a,"Linked story")&&page_link(&d,a,b));
 assert(page_object_hit(&d,0,0,60,60)==b&&page_object_hit_cycle(&d,0,0,60,60,b)==a&&page_object_hit_cycle(&d,0,0,60,60,a)==b);
 toggle(&d,&s,a);toggle(&d,&s,b);assert(ar_dtp_group(&d,&h,&s)==AR_DTP_CHANGED);
 assert(ar_dtp_transform_selection(&d,&h,&s,10,0,1.,0)==AR_DTP_CHANGED&&x(&d,a)==60&&x(&d,b)==60);
 assert(ar_dtp_transform_selection(&d,&h,&s,0,0,1.,15)==AR_DTP_REJECTED&&page_find(&d,a)->next==b&&page_find(&d,b)->text_root==a&&!strcmp(page_text(&d,page_find(&d,b)),"Linked story"));
 ar_history_clear(&h);page_free(&d);
 puts("PASS: directional selection, atomic contiguous grouping, hierarchy scopes, group transformations, protection, undo/redo, ARDPG13, SVG groups and PDF");
}
