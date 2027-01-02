#include "design.h"
#include "constraints.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static char *copy(const char *s){size_t n=strlen(s)+1;char *p=malloc(n);if(p)memcpy(p,s,n);return p;}
void rad_snapshot_free(RadSnapshot *s){rad_form_free(&s->form);s->selected=-1;}
int rad_snapshot(RadSnapshot *out,const RadForm *src,int selected){
 RadSnapshot t={0};t.form=*src;t.form.title=NULL;t.form.components=NULL;t.form.count=t.form.capacity=0;t.form.events=(RadEvents){0};t.selected=selected;
 if(!src->title||!(t.form.title=copy(src->title)))goto bad;
 if(src->count){if(src->count>SIZE_MAX/sizeof(RadComponent))goto bad;t.form.components=calloc(src->count,sizeof(RadComponent));if(!t.form.components)goto bad;t.form.capacity=src->count;}
 for(size_t i=0;i<src->count;i++){RadComponent *c=&t.form.components[i];*c=src->components[i];c->name=NULL;c->caption=NULL;t.form.count++;if(!(c->name=copy(src->components[i].name))||!(c->caption=copy(src->components[i].caption)))goto bad;}
 for(size_t i=0;i<src->events.count;i++){const RadEventBinding *e=src->events.items+i;if(!rad_events_set(&t.form.events,e->component_id,e->type,e->handler))goto bad;}
 rad_snapshot_free(out);*out=t;return 1;
bad:rad_snapshot_free(&t);return 0;
}
static size_t bytes(const RadForm *f){size_t n=sizeof *f+strlen(f->title)+1+f->capacity*sizeof(RadComponent)+f->events.capacity*sizeof(RadEventBinding);for(size_t i=0;i<f->count;i++)n+=strlen(f->components[i].name)+strlen(f->components[i].caption)+2;for(size_t i=0;i<f->events.count;i++)n+=strlen(f->events.items[i].handler)+1;return n;}
static int swap(void *ctx,void *payload,int forward){(void)forward;RadDesign *d=ctx;RadSnapshot *s=payload;RadForm old=*d->form;int sel=*d->selected;*d->form=s->form;*d->selected=s->selected;s->form=old;s->selected=sel;return 1;}
static void dispose(void *p){rad_snapshot_free(p);free(p);}
int rad_design_record(ArHistory *h,RadDesign d,RadSnapshot *s,int changed){
 if(!changed){rad_snapshot_free(s);return 1;}if(!s->form.title)return 0;
 RadSnapshot *p=malloc(sizeof *p);if(p){*p=*s;size_t a=bytes(&s->form),b=bytes(d.form);if(ar_history_record(h,(ArChange){p,swap,dispose,sizeof *p+(a>b?a:b)})){memset(s,0,sizeof *s);return 1;}free(p);}
 /* An edit without a history record must not destroy the existing form. */
 swap(&d,s,0);rad_snapshot_free(s);return 0;
}
int rad_design_undo(ArHistory *h,RadDesign d,int redo){return redo?ar_history_redo(h,&d):ar_history_undo(h,&d);}
static int bounded(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
int rad_design_geometry(RadForm *f,size_t i,int x,int y,int w,int h,int grid){
 if(!f||i>=f->count||grid<1||grid>1024)return 0;RadComponent *c=f->components+i;
 w=bounded(ar_constraint_snap_i(bounded(w,1,f->width),grid),1,f->width);h=bounded(ar_constraint_snap_i(bounded(h,1,f->height),grid),1,f->height);
 x=bounded(ar_constraint_snap_i(bounded(x,0,f->width),grid),0,f->width-w);y=bounded(ar_constraint_snap_i(bounded(y,0,f->height),grid),0,f->height-h);
 if(c->x==x&&c->y==y&&c->width==w&&c->height==h)return 0;c->x=x;c->y=y;c->width=w;c->height=h;return 1;
}
int rad_design_align(RadForm *f,size_t i,int a){if(!f||i>=f->count||a<0||a>5)return 0;RadComponent *c=f->components+i;int x=c->x,y=c->y;
 switch(a){case 0:x=ar_constraint_anchor(0,f->width,c->width,AR_ANCHOR_START);break;case 1:x=ar_constraint_anchor(0,f->width,c->width,AR_ANCHOR_END);break;case 2:y=ar_constraint_anchor(0,f->height,c->height,AR_ANCHOR_START);break;case 3:y=ar_constraint_anchor(0,f->height,c->height,AR_ANCHOR_END);break;case 4:x=ar_constraint_anchor(0,f->width,c->width,AR_ANCHOR_CENTER);break;case 5:y=ar_constraint_anchor(0,f->height,c->height,AR_ANCHOR_CENTER);break;}return rad_design_geometry(f,i,x,y,c->width,c->height,1);
}
int rad_design_order(RadForm *f,int *selected,int front){if(!f||!selected||*selected<0||(size_t)*selected>=f->count)return 0;size_t i=(size_t)*selected,j=front?f->count-1:0;if(i==j)return 0;RadComponent c=f->components[i];if(front)memmove(f->components+i,f->components+i+1,(j-i)*sizeof c);else memmove(f->components+1,f->components,i*sizeof c);f->components[j]=c;*selected=(int)j;return 1;}
int rad_design_duplicate(RadForm *f,int *selected){if(!f||!selected||*selected<0||(size_t)*selected>=f->count)return 0;RadComponent c=f->components[*selected];char *caption=copy(c.caption);if(!caption)return 0;
 if(!rad_form_add(f,c.kind)){free(caption);return 0;}RadComponent *n=f->components+f->count-1;free(n->caption);n->caption=caption;
 rad_design_geometry(f,f->count-1,c.x+8,c.y+8,c.width,c.height,1);*selected=(int)(f->count-1);return 1;
}
