#include "changes.h"
#include "../core/constraints.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
typedef struct {unsigned kind;uint32_t id,row,col,before_color,after_color;ArTransform before_t,after_t;ArTextStyle before_s,after_s;ArOfficeLayout before_l,after_l;char *before,*after;size_t at,before_n,after_n;ArRich before_r,after_r;} Delta;
static void release(void *v){Delta *d=v;if(d){free(d->before);free(d->after);ar_rich_free(&d->before_r);ar_rich_free(&d->after_r);free(d);}}
static char *duplicate(const char *s){size_t n=strlen(s)+1;char *p=malloc(n);if(p)memcpy(p,s,n);return p;}
static int apply(void *ctx,void *v,int forward){PageDoc *d=ctx;Delta *c=v;if(c->kind==6){d->layout=forward?c->after_l:c->before_l;return 1;}if(c->kind==5||c->kind==7){Frame *f=page_find(d,c->id);ArRich r={0};if(!f||!ar_rich_clone(&r,forward?&c->after_r:&c->before_r))return 0;
 if(c->kind==5&&!page_splice_text(d,c->id,c->at,forward?c->before_n:c->after_n,forward?c->after:c->before,forward?c->after_n:c->before_n)){ar_rich_free(&r);return 0;}
 ar_rich_free(&f->rich);f->rich=r;return 1;}if(c->kind==1)return page_set_text(d,c->id,forward?c->after:c->before);if(c->kind==2)return sheet_set(&d->data.sheet,c->row,c->col,forward?c->after:c->before);Frame *f=page_find(d,c->id);if(!f)return 0;if(c->kind==3){f->transform=forward?c->after_t:c->before_t;return 1;}if(c->kind==4){f->style=forward?c->after_s:c->before_s;return 1;}if(c->kind==8){f->color=forward?c->after_color:c->before_color;return 1;}return 0;}
static void record(ArHistory *h,Delta *c){size_t n=sizeof *c+ar_rich_bytes(&c->before_r)+ar_rich_bytes(&c->after_r);if(c->before)n+=strlen(c->before)+1;if(c->after)n+=strlen(c->after)+1;if(!ar_history_record(h,(ArChange){c,apply,release,n})){release(c);ar_history_clear(h);}}
static int text_delta(PageDoc *d,ArHistory *h,unsigned kind,uint32_t id,uint32_t r,uint32_t col,const char *before,const char *after){if(!strcmp(before,after))return 1;Delta *c=calloc(1,sizeof *c);if(!c)return 0;c->kind=kind;c->id=id;c->row=r;c->col=col;c->before=duplicate(before);c->after=duplicate(after);if(!c->before||!c->after||!apply(d,c,1)){release(c);return 0;}record(h,c);return 1;}
int change_text(PageDoc *d,ArHistory *h,uint32_t id,const char *s){Frame *f=page_find(d,id);if(!f||f->kind!=F_TEXT||!s)return 0;const char *old=page_text(d,f);size_t a=0,b=strlen(old),n=strlen(s);while(a<b&&a<n&&old[a]==s[a])a++;while(a&&((unsigned char)old[a]&0xc0)==0x80)a--;while(b>a&&n>a&&old[b-1]==s[n-1]){b--;n--;}while(((unsigned char)old[b]&0xc0)==0x80||((unsigned char)s[n]&0xc0)==0x80){b++;n++;}return change_text_range(d,h,f->id,a,b-a,s+a,n-a);}
int change_cell(PageDoc *d,ArHistory *h,uint32_t r,uint32_t c,const char *s){if(!d||d->mode==AR_MODE_VECTOR)return 0;return text_delta(d,h,2,0,r,c,sheet_input(&d->data.sheet,r,c),s);}
typedef struct {uint32_t id;ArPaint before,after;} PaintDelta;
static int paint_delta_apply(void *ctx,void *v,int forward){
 PageDoc *d=ctx;PaintDelta *c=v;Frame *f=page_find(d,c->id);ArPaint p=forward?c->after:c->before;
 if(!page_frame_editable(d,f)||!ar_vector_kind(f->kind)||!page_frame_paint_valid(f,p))return 0;f->paint=p;return 1;
}
int change_paint(PageDoc *d,ArHistory *h,uint32_t id,ArPaint p){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||!ar_vector_kind(f->kind)||!page_frame_paint_valid(f,p))return 0;
 if(!memcmp(&f->paint,&p,sizeof p))return 1;
 PaintDelta *c=malloc(sizeof *c);if(!c)return 0;*c=(PaintDelta){id,f->paint,p};
 if(!ar_history_record(h,(ArChange){c,paint_delta_apply,free,sizeof *c})){free(c);return 0;}return paint_delta_apply(d,c,1);
}
int change_shape_color(PageDoc *d,ArHistory *h,uint32_t id,unsigned color){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||!ar_vector_kind(f->kind)||color>0xffffff)return 0;
 if(f->paint.flags){ArPaint p=f->paint;if(p.flags&AR_PAINT_FILL)p.fill=color;else p.stroke=color;return change_paint(d,h,id,p);}
 if(f->color==color)return 1;Delta *c=calloc(1,sizeof *c);if(!c)return 0;
 c->kind=8;c->id=id;c->before_color=f->color;c->after_color=color;
 if(!ar_history_record(h,(ArChange){c,apply,release,sizeof *c})){release(c);return 0;}
 f->color=color;return 1;
}
/* A path edit swaps the prepared geometry with one bounded history snapshot.
 * Undo/redo never allocate and the original geometry remains valid on failure. */
typedef struct {uint32_t id;ArPath alternate;} PathDelta;
static void path_delta_free(void *v){PathDelta *c=v;if(c){ar_path_free(&c->alternate);free(c);}}
static int path_delta_apply(void *ctx,void *v,int forward){
 (void)forward;PageDoc *d=ctx;PathDelta *c=v;Frame *f=page_find(d,c->id);
 if(!page_frame_editable(d,f)||f->kind!=F_PATH)return 0;
 ArPath old=f->path;f->path=c->alternate;c->alternate=old;return 1;
}
int change_path(PageDoc *d,ArHistory *h,uint32_t id,const ArPath *path){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||f->kind!=F_PATH||!ar_path_valid(path)||(f->paint.flags&&!ar_path_paint_valid(path,f->paint)))return 0;
 if(ar_path_equal(&f->path,path))return 1;
 PathDelta *c=calloc(1,sizeof *c);if(!c)return 0;c->id=id;
 if(!ar_path_clone(&c->alternate,path)){path_delta_free(c);return 0;}
 size_t bytes=sizeof *c+(f->path.count>path->count?f->path.count:path->count)*sizeof(ArPathSegment);
 if(!ar_history_record(h,(ArChange){c,path_delta_apply,path_delta_free,bytes})){path_delta_free(c);return 0;}
 return path_delta_apply(d,c,1);
}
/* Multi-coordinate node operations use the bounded path swap, preserving
 * the precise pre-edit tangents and constraints across undo/redo. */
int change_path_handle(PageDoc *d,ArHistory *h,uint32_t id,ArPathHandle ref,unsigned x,unsigned y){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||f->kind!=F_PATH||!ar_path_valid(&f->path))return 0;
 ArPathSegment copy[AR_PATH_MAX];ArPath p=f->path;memcpy(copy,p.items,p.count*sizeof *copy);p.items=copy;
 return ar_path_move_handle(&p,ref,x,y)&&change_path(d,h,id,&p);
}
int change_path_nodes(PageDoc *d,ArHistory *h,uint32_t id,const ArNodeSelection *s,int dx,int dy){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||f->kind!=F_PATH||!ar_path_valid(&f->path))return 0;
 ArPathSegment copy[AR_PATH_MAX];ArPath p=f->path;memcpy(copy,p.items,p.count*sizeof *copy);p.items=copy;
 return ar_path_move_nodes(&p,s,dx,dy)&&change_path(d,h,id,&p);
}
int change_path_node_kind(PageDoc *d,ArHistory *h,uint32_t id,const ArNodeSelection *s,ArNodeKind kind){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||f->kind!=F_PATH||!ar_path_valid(&f->path)||!ar_path_node_count(s))return 0;
 ArPathSegment copy[AR_PATH_MAX];ArPath p=f->path;memcpy(copy,p.items,p.count*sizeof *copy);p.items=copy;
 for(size_t i=0;i<AR_PATH_MAX;i++)if(s->chosen[i]&&!ar_path_set_node_kind(&p,i,kind))return 0;
 return change_path(d,h,id,&p);
}
int change_path_topology(PageDoc *d,ArHistory *h,uint32_t id,size_t anchor,int split,size_t *next){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||f->kind!=F_PATH||!next)return 0;
 ArPath p={0};size_t n=0;
 int ok=split?ar_path_split_after(&f->path,anchor,&p,&n):ar_path_delete_node(&f->path,anchor,&p);
 if(ok)ok=change_path(d,h,id,&p);
 if(ok)*next=split?n:SIZE_MAX;ar_path_free(&p);return ok;
}
typedef struct {uint32_t id;unsigned before,after;} WidthDelta;
static int width_delta_apply(void *ctx,void *v,int forward){
 PageDoc *d=ctx;WidthDelta *c=v;Frame *f=page_find(d,c->id);
 if(!page_frame_editable(d,f)||f->kind!=F_PATH||f->path.style!=AR_PATH_STROKE)return 0;
 f->path.width=forward?c->after:c->before;return 1;
}
int change_path_width(PageDoc *d,ArHistory *h,uint32_t id,unsigned w){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||!ar_vector_kind(f->kind)||!w||w>AR_PATH_WIDTH_MAX)return 0;
 if(f->paint.flags){ArPaint p=f->paint;if(!(p.flags&AR_PAINT_STROKE))return 0;p.width=w;return change_paint(d,h,id,p);}
 if(f->kind!=F_PATH||f->path.style!=AR_PATH_STROKE)return 0;
 if(ar_path_width(&f->path)==w)return 1;WidthDelta *c=malloc(sizeof *c);if(!c)return 0;*c=(WidthDelta){id,f->path.width,w};
 if(!ar_history_record(h,(ArChange){c,width_delta_apply,free,sizeof *c})){free(c);return 0;}return width_delta_apply(d,c,1);
}
typedef struct {uint32_t id,page;ArRect rect;ArPath path;} PathAdd;
static void path_add_free(void *v){PathAdd *c=v;if(c){ar_path_free(&c->path);free(c);}}
static int path_add_apply(void *ctx,void *v,int forward){
 PageDoc *d=ctx;PathAdd *c=v;if(!forward)return page_delete(d,c->id);
 if(page_find(d,c->id)||d->next_id<=c->id)return 0;
 uint32_t next=d->next_id;d->next_id=c->id;Frame *f=page_add_path(d,c->page,c->rect,&c->path);d->next_id=next;return f!=NULL;
}
uint32_t change_add_path(PageDoc *d,ArHistory *h,uint32_t page,ArRect r,const ArPath *path){
 if(!d||!h||!ar_path_valid(path))return 0;
 PathAdd *c=calloc(1,sizeof *c);if(!c)return 0;
 if(!ar_path_clone(&c->path,path)){path_add_free(c);return 0;}
 Frame *f=page_add_path(d,page,r,path);if(!f){path_add_free(c);return 0;}
 c->id=f->id;c->page=page;c->rect=f->transform.rect;uint32_t id=c->id;
 if(!ar_history_record(h,(ArChange){c,path_add_apply,path_add_free,sizeof *c+c->path.count*sizeof(ArPathSegment)})){
  page_delete(d,id);d->next_id=id;path_add_free(c);return 0;
 }
 return id;
}
void record_transform(ArHistory *h,const Frame *f,ArTransform before){if(!memcmp(&before,&f->transform,sizeof before))return;Delta *c=calloc(1,sizeof *c);if(!c){ar_history_clear(h);return;}c->kind=3;c->id=f->id;c->before_t=before;c->after_t=f->transform;record(h,c);}
void record_style(ArHistory *h,const Frame *f,ArTextStyle before){if(!memcmp(&before,&f->style,sizeof before))return;Delta *c=calloc(1,sizeof *c);if(!c){ar_history_clear(h);return;}c->kind=4;c->id=f->id;c->before_s=before;c->after_s=f->style;record(h,c);}

int change_text_with_rich(PageDoc *d,ArHistory *h,uint32_t id,size_t at,size_t remove,const char *new_text,size_t n,const ArRich *result){
 Frame *f=page_find(d,id);if(!page_frame_editable(d,f)||f->kind!=F_TEXT||(!new_text&&n))return 0;
 const char *s=page_text(d,f);size_t len=strlen(s);if(at>len||remove>len-at||n==SIZE_MAX||remove==SIZE_MAX)return 0;if(!remove&&!n)return 1;
 Delta *c=calloc(1,sizeof *c);if(!c)return 0;c->kind=5;c->id=f->text_root;c->at=at;c->before_n=remove;c->after_n=n;
 c->before=malloc(remove+1);c->after=malloc(n+1);if(!c->before||!c->after){release(c);return 0;}
 memcpy(c->before,s+at,remove);c->before[remove]=0;if(n)memcpy(c->after,new_text,n);c->after[n]=0;
 if(result){if(n>SIZE_MAX-(len-remove)-1){release(c);return 0;}char *tmp=malloc(len-remove+n+1);if(!tmp){release(c);return 0;}memcpy(tmp,s,at);memcpy(tmp+at,c->after,n);memcpy(tmp+at+n,s+at+remove,len-at-remove+1);
 int valid=ar_rich_valid(result,tmp);free(tmp);if(!valid){release(c);return 0;}}
 Frame *root=page_find(d,c->id);if(!root||!ar_rich_clone(&c->before_r,&root->rich)||!ar_rich_clone(&c->after_r,result?result:&root->rich)||(!result&&!ar_rich_splice(&c->after_r,at,remove,n))||!apply(d,c,1)){release(c);return 0;}record(h,c);return 1;
}
int change_text_range(PageDoc *d,ArHistory *h,uint32_t id,size_t at,size_t remove,const char *text,size_t n){return change_text_with_rich(d,h,id,at,remove,text,n,NULL);}
static int change_format_name(PageDoc *d,ArHistory *h,uint32_t id,size_t a,size_t b,ArFormat patch,unsigned clear,const char *name){
 Frame *f=page_find(d,id);if(!page_frame_editable(d,f)||f->kind!=F_TEXT)return 0;f=page_find(d,f->text_root);if(!page_frame_editable(d,f)||!f->story||a>b||b>ar_piece_length(f->story))return 0;
 Delta *c=calloc(1,sizeof *c);if(!c)return 0;c->kind=7;c->id=f->id;
 if(!ar_rich_clone(&c->before_r,&f->rich)||!ar_rich_clone(&c->after_r,&f->rich)||(name&&!ar_rich_font_intern(&c->after_r,name,&patch.font))||!ar_rich_apply(&c->after_r,a,b,patch,clear)||!ar_rich_valid(&c->after_r,frame_text(f))||!apply(d,c,1)){release(c);return 0;}
 if(ar_rich_equal(&c->before_r,&c->after_r)){release(c);return 1;}record(h,c);return 1;
}

int change_format(PageDoc *d,ArHistory *h,uint32_t id,size_t a,size_t b,ArFormat patch,unsigned clear){return change_format_name(d,h,id,a,b,patch,clear,NULL);}
int change_font(PageDoc *d,ArHistory *h,uint32_t id,size_t a,size_t b,const char *name){return name&&a<b&&change_format_name(d,h,id,a,b,(ArFormat){.mask=AR_R_FONT},0,name);}

int change_layout(PageDoc *d,ArHistory *h,ArOfficeLayout layout){if(!page_layout_fits(d,layout))return 0;if(!memcmp(&d->layout,&layout,sizeof layout))return 1;Delta *c=calloc(1,sizeof *c);if(!c)return 0;c->kind=6;c->before_l=d->layout;c->after_l=layout;d->layout=layout;record(h,c);return 1;}

/* Prepare a replacement sparse table before committing. No grid-size array,
   no partial write when allocation fails. History holds only changed cells. */
typedef struct {uint32_t row,col;char *before,*after;} CellDelta;
typedef struct {size_t count;CellDelta *items;} CellBatch;
static void batch_free(void *v){CellBatch *b=v;if(!b)return;for(size_t i=0;i<b->count;i++){free(b->items[i].before);free(b->items[i].after);}free(b->items);free(b);}
static struct SheetBatch *batch_prepare(Sheet *current,const CellBatch *b,int forward){
 if(b->count>SIZE_MAX/sizeof(SheetEdit))return NULL;
 SheetEdit *edits=malloc(b->count*sizeof *edits);if(b->count&&!edits)return NULL;
 for(size_t i=0;i<b->count;i++){const CellDelta *c=b->items+i;edits[i]=(SheetEdit){c->row,c->col,forward?c->after:c->before};}
 struct SheetBatch *next=sheet_batch_prepare(current,edits,b->count);free(edits);return next;
}
static int batch_apply(void *ctx,void *v,int forward){PageDoc *d=ctx;struct SheetBatch *next=batch_prepare(&d->data.sheet,v,forward);if(!next)return 0;sheet_batch_commit(&d->data.sheet,next);return 1;}
int change_cells(PageDoc *d,ArHistory *h,const ArCellEdit *edits,size_t n){
 if(!d||!h||d->mode==AR_MODE_VECTOR||(!edits&&n)||n>SIZE_MAX/sizeof(CellDelta))return 0;
 if(!n)return 1;
 CellBatch *b=calloc(1,sizeof *b);if(!b)return 0;b->items=calloc(n,sizeof *b->items);if(!b->items){batch_free(b);return 0;}
 size_t bytes=sizeof *b+n*sizeof(CellDelta);
 for(size_t i=0;i<n;i++){const ArCellEdit *e=edits+i;if(e->row>=SHEET_ROWS||e->col>=SHEET_COLS||!e->text)goto bad;
  const char *old=sheet_input(&d->data.sheet,e->row,e->col);if(!strcmp(old,e->text))continue;
  CellDelta *c=b->items+b->count++;c->row=e->row;c->col=e->col;c->before=duplicate(old);c->after=duplicate(e->text);if(!c->before||!c->after)goto bad;
  size_t a=strlen(c->before)+1,z=strlen(c->after)+1;if(a>SIZE_MAX-bytes||z>SIZE_MAX-bytes-a)goto bad;bytes+=a+z;
 }
 if(!b->count){batch_free(b);return 1;}
 struct SheetBatch *next=batch_prepare(&d->data.sheet,b,1);if(!next)goto bad;
 if(!ar_history_record(h,(ArChange){b,batch_apply,batch_free,bytes})){sheet_batch_discard(next);goto bad;}
 sheet_batch_commit(&d->data.sheet,next);return 1;
 bad:batch_free(b);return 0;
}

typedef struct {size_t at;ArSheetStyle style;} SheetStyleDelta;
static int sheet_style_delta(void *ctx,void *payload,int forward){PageDoc *d=ctx;SheetStyleDelta *a=payload;
 if(forward)return d->sheet_style_count==a->at&&page_sheet_style_append(d,a->style);
 if(d->sheet_style_count!=a->at+1)return 0;d->sheet_style_count--;return 1;
}
int change_sheet_style(PageDoc *d,ArHistory *h,ArSheetStyle style){
 SheetStyleDelta *a=malloc(sizeof *a);if(!a)return 0;*a=(SheetStyleDelta){d->sheet_style_count,style};
 if(!page_sheet_style_append(d,style)){free(a);return 0;}
 if(!ar_history_record(h,(ArChange){a,sheet_style_delta,free,sizeof *a})){d->sheet_style_count--;free(a);return 0;}return 1;
}

int change_paragraph_preset(PageDoc *d,ArHistory *h,uint32_t id,size_t a,size_t b,ArParagraphPreset preset){
 Frame *f=page_find(d,id);if(!f||f->kind!=F_TEXT)return 0;
 const char *text=page_text(d,f);ArFormat patch;if(!ar_paragraph_preset(preset,&patch))return 0;
 ar_paragraph_range(text,&a,&b);
 return a<b&&change_format(d,h,id,a,b,patch,0);
}

/* Xara-inspired object operations: validate a complete set of changes
   before modifying the document; one undo entry restores all positions. */
typedef struct {uint32_t id;ArTransform before,after;ArRect bounds;uint32_t parent,root;} ArrangeItem;
struct ArDtpArrangePlan {PageDoc *owner;uint32_t page,scope;int pw,ph;size_t count;ArrangeItem items[];};
typedef struct ArDtpArrangePlan ArrangeBatch;
static int arrange_apply(void *ctx,void *payload,int forward){
 PageDoc *d=ctx;ArrangeBatch *b=payload;
 for(size_t i=0;i<b->count;i++){Frame *f=page_find(d,b->items[i].id);if(!f||f->page!=b->page)return 0;}
 for(size_t i=0;i<b->count;i++)page_find(d,b->items[i].id)->transform=forward?b->items[i].after:b->items[i].before;
 return 1;
}
static int arrange_x(const void *a,const void *b){const ArrangeItem *x=a,*y=b;if(x->bounds.x!=y->bounds.x)return x->bounds.x<y->bounds.x?-1:1;return (x->id>y->id)-(x->id<y->id);}
static int arrange_y(const void *a,const void *b){const ArrangeItem *x=a,*y=b;if(x->bounds.y!=y->bounds.y)return x->bounds.y<y->bounds.y?-1:1;return (x->id>y->id)-(x->id<y->id);}
static const ArDtpActionInfo action_info[]={
 {AR_DTP_ARRANGE,AR_DTP_ARRANGE_LABEL,"dtp.arrange"},
 {AR_DTP_NAMED_LAYERS,AR_DTP_LAYERS_LABEL,"dtp.layers"}
};
static const char *const arrange_keys[]={"left","hcenter","right","top","vcenter","bottom","distribute-x","distribute-y","snap"};
static const char *const arrange_labels[]={"Left","H Ctr","Right","Top","V Ctr","Bottom","Dist X","Dist Y","Snap Grid"};
const ArDtpActionInfo *ar_dtp_action_info(ArDtpAction a){for(size_t i=0;i<sizeof action_info/sizeof *action_info;i++)if(action_info[i].id==a)return action_info+i;return NULL;}
int ar_dtp_action_available(const PageDoc *d,uint32_t page,ArDtpAction a){return d&&ar_graphics_mode(d->mode)&&page<d->page_count&&ar_dtp_action_info(a)!=NULL;}
const char *ar_arrange_label(ArArrangeMode a){return (unsigned)a<AR_ARR_COUNT?arrange_labels[a]:"";}
int ar_dtp_selection_contains(const ArDtpSelection *s,uint32_t id){if(!s||s->count>AR_DTP_SELECTION_MAX)return 0;for(size_t i=0;i<s->count;i++)if(s->ids[i]==id)return 1;return 0;}
void ar_dtp_selection_reset(ArDtpSelection *s,uint32_t page){if(s){s->count=0;s->page=page;s->scope=0;}}
static int eligible(const PageDoc *d,uint32_t page,uint32_t id){return page_object_editable(d,page,id);}
static int scope_valid(const PageDoc *d,const ArDtpSelection *s){return !s->scope||(page_group(d,s->scope)&&eligible(d,s->page,s->scope));}
int ar_dtp_selection_valid(const PageDoc *d,const ArDtpSelection *s){
 if(!s||!ar_dtp_action_available(d,s->page,AR_DTP_ARRANGE)||s->count>AR_DTP_SELECTION_MAX||!scope_valid(d,s))return 0;
 for(size_t i=0;i<s->count;i++){if(!eligible(d,s->page,s->ids[i])||page_object_in_scope(d,s->ids[i],s->scope)!=s->ids[i])return 0;for(size_t j=0;j<i;j++)if(s->ids[j]==s->ids[i])return 0;}return 1;
}
int ar_dtp_selection_toggle(const PageDoc *d,ArDtpSelection *s,uint32_t id){
 if(!s||s->count>AR_DTP_SELECTION_MAX||!scope_valid(d,s)||!eligible(d,s->page,id))return 0;
 id=page_object_in_scope(d,id,s->scope);if(!id)return 0;
 for(size_t i=0;i<s->count;i++)if(s->ids[i]==id){memmove(s->ids+i,s->ids+i+1,(--s->count-i)*sizeof *s->ids);return 1;}
 if(s->count==AR_DTP_SELECTION_MAX)return 0;s->ids[s->count++]=id;return 1;
}
int ar_dtp_selection_frame(const PageDoc *d,const ArDtpSelection *s,const Frame *f){
 return f&&s&&f->page==s->page&&ar_dtp_selection_contains(s,page_frame_in_scope(d,f,s->scope));
}
int ar_dtp_selection_all(const PageDoc *d,ArDtpSelection *s){
 if(!s||!ar_dtp_action_available(d,s->page,AR_DTP_ARRANGE)||!scope_valid(d,s))return 0;
 ArDtpSelection next={0};next.page=s->page;next.scope=s->scope;
 for(size_t i=0;i<d->count;i++){const Frame *f=d->frames+i;if(f->page==s->page&&page_frame_editable(d,f)){
  uint32_t id=page_frame_in_scope(d,f,s->scope);if(id&&!ar_dtp_selection_contains(&next,id)){if(next.count==AR_DTP_SELECTION_MAX)return 0;next.ids[next.count++]=id;}}}
 *s=next;return 1;
}
void ar_dtp_selection_prune(const PageDoc *d,ArDtpSelection *s){
 if(!s)return;if(s->count>AR_DTP_SELECTION_MAX||!scope_valid(d,s)){s->count=0;s->scope=0;return;}size_t n=0;
 for(size_t i=0;i<s->count;i++)if(eligible(d,s->page,s->ids[i])){
  uint32_t id=page_object_in_scope(d,s->ids[i],s->scope);int seen=0;for(size_t j=0;j<n;j++)if(s->ids[j]==id)seen=1;
  if(id&&!seen)s->ids[n++]=id;
 }s->count=n;
}
int ar_dtp_selection_similar(const PageDoc *d,ArDtpSelection *s,uint32_t id){
 if(!ar_dtp_selection_valid(d,s)||!eligible(d,s->page,id))return 0;
 id=page_object_in_scope(d,id,s->scope);if(!id)return 0;
 const ArGroup *g=page_group(d,id);const Frame *sample=NULL;
 if(!g)for(size_t i=0;i<d->count;i++)if(d->frames[i].id==id){sample=d->frames+i;break;}
 if(!g&&!sample)return 0;ArDtpSelection next=*s;next.count=0;
 for(size_t i=0;i<d->count;i++){const Frame *f=d->frames+i;if(f->page!=s->page||!page_frame_editable(d,f))continue;
  uint32_t k=page_frame_in_scope(d,f,s->scope);if(!k||ar_dtp_selection_contains(&next,k))continue;
  if(g?!page_group(d,k):(k!=f->id||f->kind!=sample->kind))continue;
  if(next.count==AR_DTP_SELECTION_MAX)return 0;next.ids[next.count++]=k;
 }
 *s=next;return 1;
}
int ar_dtp_selection_box(const PageDoc *d,ArDtpSelection *s,int x0,int y0,int x1,int y1,int append){
 if(!ar_dtp_selection_valid(d,s))return 0;int cross=x1<x0;
 int pw=page_canvas_width(d),ph=page_canvas_height(d);
 if(x0<0)x0=0;if(x0>pw)x0=pw;if(x1<0)x1=0;if(x1>pw)x1=pw;
 if(y0<0)y0=0;if(y0>ph)y0=ph;if(y1<0)y1=0;if(y1>ph)y1=ph;
 ArRect box={x0<x1?x0:x1,y0<y1?y0:y1,abs(x1-x0),abs(y1-y0)};
 ArDtpSelection next=*s;if(!append)next.count=0;
 if(!box.w||!box.h){*s=next;return 1;}
 for(size_t i=0;i<d->count;i++){const Frame *f=d->frames+i;if(f->page!=s->page||!page_frame_editable(d,f))continue;
  uint32_t id=page_frame_in_scope(d,f,s->scope);if(!id||ar_dtp_selection_contains(&next,id))continue;
  ArRect b,z;if(!page_object_bounds(d,id,&b))continue;
  int hit=cross?ar_intersect(box,b,&z):(b.x>=box.x&&b.y>=box.y&&b.x+b.w<=box.x+box.w&&b.y+b.h<=box.y+box.h);
  if(hit){if(next.count==AR_DTP_SELECTION_MAX)return 0;next.ids[next.count++]=id;}
 }
 *s=next;return 1;
}
int ar_dtp_selection_enter(const PageDoc *d,ArDtpSelection *s,uint32_t id){
 if(!s||!page_group(d,id)||!eligible(d,s->page,id)||page_object_in_scope(d,id,s->scope)!=id)return 0;
 s->scope=id;s->count=0;return 1;
}
int ar_dtp_selection_leave(const PageDoc *d,ArDtpSelection *s){
 if(!s||!s->scope)return 0;uint32_t id=s->scope;s->scope=page_object_parent(d,id);s->count=0;
 if(eligible(d,s->page,id))s->ids[s->count++]=id;return 1;
}
int ar_dtp_arrange_available(const PageDoc *d,const ArDtpSelection *s,ArArrangeMode action){
 return ar_dtp_selection_valid(d,s)&&s->count&&(unsigned)action<AR_ARR_COUNT&&((action!=AR_ARR_DIST_X&&action!=AR_ARR_DIST_Y)||s->count>=3);
}
ArDtpActionResult ar_dtp_arrange_prepare(PageDoc *d,const ArDtpSelection *s,ArArrangeMode action,ArDtpArrangePlan **out){
 if(!out)return AR_DTP_REJECTED;*out=NULL;
 if(!ar_dtp_arrange_available(d,s,action))return AR_DTP_REJECTED;
 uint32_t page=s->page;const uint32_t *ids=s->ids;size_t n=s->count;
 ArrangeItem objects[AR_DTP_SELECTION_MAX]={0};
 int pw=page_canvas_width(d),ph=page_canvas_height(d);
 int left=INT_MAX,top=INT_MAX,right=INT_MIN,bottom=INT_MIN;
 for(size_t i=0;i<n;i++){
  ArRect b;if(!page_object_bounds(d,ids[i],&b))return AR_DTP_REJECTED;
  Frame *f=page_find(d,ids[i]);ArTransform t=f?f->transform:(ArTransform){b,0,0};objects[i]=(ArrangeItem){ids[i],t,t,b,0,0};
  if(b.x<left)left=b.x;if(b.y<top)top=b.y;if(b.x+b.w>right)right=b.x+b.w;if(b.y+b.h>bottom)bottom=b.y+b.h;
 }
 if(n==1){left=top=0;right=pw;bottom=ph;}
 if(action==AR_ARR_DIST_X||action==AR_ARR_DIST_Y){
  int horizontal=action==AR_ARR_DIST_X;qsort(objects,n,sizeof(ArrangeItem),horizontal?arrange_x:arrange_y);
  int occupied=0;for(size_t i=0;i<n;i++)occupied+=horizontal?objects[i].bounds.w:objects[i].bounds.h;
  int span=horizontal?right-left:bottom-top;if(occupied>span)return AR_DTP_REJECTED;
  int base=horizontal?left:top,space=span-occupied,used=0;
  for(size_t i=0;i<n;i++){ArrangeItem *p=objects+i;int dest=base+used+(int)((int64_t)space*i/(n-1));
   if(horizontal){p->after.rect.x+=dest-p->bounds.x;used+=p->bounds.w;}else{p->after.rect.y+=dest-p->bounds.y;used+=p->bounds.h;}}
 }else for(size_t i=0;i<n;i++){
  ArrangeItem *p=objects+i;ArRect b=p->bounds;
  switch(action){
   case AR_ARR_LEFT:p->after.rect.x+=ar_constraint_anchor(left,right-left,b.w,AR_ANCHOR_START)-b.x;break;
   case AR_ARR_HCENTER:p->after.rect.x+=ar_constraint_anchor(left,right-left,b.w,AR_ANCHOR_CENTER)-b.x;break;
   case AR_ARR_RIGHT:p->after.rect.x+=ar_constraint_anchor(left,right-left,b.w,AR_ANCHOR_END)-b.x;break;
   case AR_ARR_TOP:p->after.rect.y+=ar_constraint_anchor(top,bottom-top,b.h,AR_ANCHOR_START)-b.y;break;
   case AR_ARR_VCENTER:p->after.rect.y+=ar_constraint_anchor(top,bottom-top,b.h,AR_ANCHOR_CENTER)-b.y;break;
   case AR_ARR_BOTTOM:p->after.rect.y+=ar_constraint_anchor(top,bottom-top,b.h,AR_ANCHOR_END)-b.y;break;
   case AR_ARR_SNAP:p->after.rect.x=ar_constraint_snap_i(p->after.rect.x,10);p->after.rect.y=ar_constraint_snap_i(p->after.rect.y,10);break;
   default:return AR_DTP_REJECTED;
  }
 }
 size_t leaves=0;for(size_t i=0;i<d->count;i++)if(ar_dtp_selection_frame(d,s,d->frames+i))leaves++;
 if(!leaves||leaves>(SIZE_MAX-sizeof(ArrangeBatch))/sizeof(ArrangeItem))return AR_DTP_REJECTED;
 ArrangeBatch *batch=calloc(1,sizeof *batch+leaves*sizeof(ArrangeItem));if(!batch)return AR_DTP_REJECTED;
 batch->owner=d;batch->page=page;batch->scope=s->scope;batch->pw=pw;batch->ph=ph;batch->count=leaves;size_t j=0;
 for(size_t i=0;i<d->count;i++){Frame *f=d->frames+i;uint32_t id=page_frame_in_scope(d,f,s->scope);
  for(size_t k=0;k<n;k++)if(f->page==page&&objects[k].id==id){
   ArrangeItem *p=batch->items+j++;*p=(ArrangeItem){f->id,f->transform,f->transform,ar_bounds(f->transform),0,0};
   p->parent=f->parent;p->root=id;
   p->after.rect.x+=objects[k].after.rect.x-objects[k].before.rect.x;p->after.rect.y+=objects[k].after.rect.y-objects[k].before.rect.y;break;
  }
 }
 n=leaves;
 int changed=0;
 for(size_t i=0;i<n;i++){ArrangeItem *p=batch->items+i;ArRect r=p->after.rect,b=ar_bounds(p->after);
  /* Reject rather than silently clamp a group (which would break alignment). */
  if(r.x<0||r.y<0||r.x+r.w>pw||r.y+r.h>ph||b.x<0||b.y<0||b.x+b.w>pw||b.y+b.h>ph)goto bad;
  changed|=p->before.rect.x!=r.x||p->before.rect.y!=r.y;
 }
 if(!changed){free(batch);return AR_DTP_UNCHANGED;}
 *out=batch;return AR_DTP_CHANGED;
 bad:free(batch);return AR_DTP_REJECTED;
}
static int same_transform(ArTransform a,ArTransform b){
 return a.rect.x==b.rect.x&&a.rect.y==b.rect.y&&a.rect.w==b.rect.w&&a.rect.h==b.rect.h&&a.angle==b.angle&&a.flip==b.flip;
}
size_t ar_dtp_arrange_changes(const ArDtpArrangePlan *plan,ArDtpGeometryChange *out,size_t cap){
 if(!plan)return 0;size_t n=0;
 for(size_t i=0;i<plan->count;i++){const ArrangeItem *p=plan->items+i;if(same_transform(p->before,p->after))continue;
  if(out&&n<cap)out[n]=(ArDtpGeometryChange){p->id,p->bounds,ar_bounds(p->after)};n++;
 }return n;
}
int ar_dtp_arrange_damage(const ArDtpArrangePlan *plan,ArRect *damage){
 if(!plan||!damage)return 0;int left=plan->pw,top=plan->ph,right=0,bottom=0;
 for(size_t i=0;i<plan->count;i++){const ArrangeItem *p=plan->items+i;
  if(same_transform(p->before,p->after))continue;
  ArRect bounds[2]={p->bounds,ar_bounds(p->after)};
  for(size_t j=0;j<2;j++){ArRect b=bounds[j];if(b.x<left)left=b.x;if(b.y<top)top=b.y;
   if(b.x+b.w>right)right=b.x+b.w;if(b.y+b.h>bottom)bottom=b.y+b.h;}
 }
 if(right<=left||bottom<=top)return 0;
 *damage=(ArRect){left,top,right-left,bottom-top};return 1;
}
void ar_dtp_arrange_discard(ArDtpArrangePlan *plan){free(plan);}
ArDtpActionResult ar_dtp_arrange_commit(PageDoc *d,ArHistory *h,ArDtpArrangePlan *plan){
 if(!plan)return AR_DTP_REJECTED;
 if(!h||!d||plan->owner!=d||!ar_graphics_mode(d->mode)||plan->page>=d->page_count||
    plan->pw!=page_canvas_width(d)||plan->ph!=page_canvas_height(d))goto bad;
 /* Recheck the complete read set, including unchanged anchor frames.
    A changed transform or protection state invalidates the plan. */
 for(size_t i=0;i<plan->count;i++){const ArrangeItem *p=plan->items+i;Frame *f=page_find(d,p->id);
  if(!f||f->page!=plan->page||!page_frame_editable(d,f)||!same_transform(f->transform,p->before)||f->parent!=p->parent||page_frame_in_scope(d,f,plan->scope)!=p->root)goto bad;
 }
 size_t bytes=sizeof *plan+plan->count*sizeof(ArrangeItem);
 if(!ar_history_record(h,(ArChange){plan,arrange_apply,free,bytes}))goto bad;
 for(size_t i=0;i<plan->count;i++)page_find(d,plan->items[i].id)->transform=plan->items[i].after;
 return AR_DTP_CHANGED;
 bad:free(plan);return AR_DTP_REJECTED;
}
ArDtpActionResult ar_dtp_action_arrange(PageDoc *d,ArHistory *h,const ArDtpSelection *s,ArArrangeMode action){
 if(!h)return AR_DTP_REJECTED;
 ArDtpArrangePlan *plan=NULL;ArDtpActionResult r=ar_dtp_arrange_prepare(d,s,action,&plan);
 return r==AR_DTP_CHANGED?ar_dtp_arrange_commit(d,h,plan):r;
}

static ArDtpActionResult arrange_text(PageDoc *d,ArHistory *h,uint32_t page,const char *spec){
 if(!spec)return AR_DTP_REJECTED;
 while(isspace((unsigned char)*spec))spec++;const char *end=spec;while(*end&&!isspace((unsigned char)*end))end++;
 size_t len=(size_t)(end-spec);int action=-1;for(int k=0;k<AR_ARR_COUNT;k++)if(strlen(arrange_keys[k])==len&&!strncmp(spec,arrange_keys[k],len)){action=k;break;}
 if(action<0)return AR_DTP_REJECTED;spec=end;ArDtpSelection selection={0};selection.page=page;
 while(*spec){while(isspace((unsigned char)*spec))spec++;if(!*spec)break;
  if(!isdigit((unsigned char)*spec)||selection.count==AR_DTP_SELECTION_MAX)return AR_DTP_REJECTED;char *q;errno=0;unsigned long v=strtoul(spec,&q,10);
  if(errno||!v||v>UINT32_MAX||(*q&&!isspace((unsigned char)*q))||ar_dtp_selection_contains(&selection,(uint32_t)v))return AR_DTP_REJECTED;
  if(ar_dtp_selection_contains(&selection,page_object_in_scope(d,(uint32_t)v,0))||!ar_dtp_selection_toggle(d,&selection,(uint32_t)v))return AR_DTP_REJECTED;spec=q;
 }
 return ar_dtp_action_arrange(d,h,&selection,(ArArrangeMode)action);
}
int change_arrange_objects(PageDoc *d,ArHistory *h,uint32_t page,const char *spec){return ar_dtp_action_text(d,h,page,AR_DTP_ARRANGE,spec)!=AR_DTP_REJECTED;}

/* Layer metadata and assignments are a single reversible operation. The
 * snapshot contains no images, story buffers or worksheet data. */
typedef struct {uint32_t id,layer;} LayerAssignment;
typedef struct {ArLayer *layers;size_t count,n;LayerAssignment items[];} LayerDelta;
static void layer_free(void *v){LayerDelta *a=v;free(a->layers);free(a);}
static int layer_swap(void *ctx,void *payload,int forward){
 (void)forward;PageDoc *d=ctx;LayerDelta *a=payload;
 if(!ar_graphics_mode(d->mode)||d->count!=a->n)return 0;
 for(size_t i=0;i<a->n;i++)if(!page_find(d,a->items[i].id))return 0;
 ArLayer *layers=d->layers;size_t n=d->layer_count;d->layers=a->layers;d->layer_count=a->count;a->layers=layers;a->count=n;
 for(size_t i=0;i<a->n;i++){Frame *f=page_find(d,a->items[i].id);uint32_t id=f->layer;f->layer=a->items[i].layer;a->items[i].layer=id;}
 return 1;
}
static int layer_number(const char **p,uint32_t *out){
 while(isspace((unsigned char)**p))(*p)++;if(!isdigit((unsigned char)**p))return 0;
 char *end;errno=0;unsigned long v=strtoul(*p,&end,10);if(errno||v>UINT32_MAX||(*end&&!isspace((unsigned char)*end)))return 0;*p=end;*out=(uint32_t)v;return 1;
}
static int layer_end(const char *p){while(isspace((unsigned char)*p))p++;return !*p;}
int change_named_layers(PageDoc *d,ArHistory *h,const char *spec){
 if(!d||!h||!spec||!ar_graphics_mode(d->mode)||d->count>(SIZE_MAX-sizeof(LayerDelta))/sizeof(LayerAssignment))return 0;
 while(isspace((unsigned char)*spec))spec++;const char *end=spec;while(*end&&!isspace((unsigned char)*end))end++;
 size_t len=(size_t)(end-spec);int op=-1;static const char *const cmds[]={"add","assign","flags","up","down","rename"};
 for(int i=0;i<6;i++)if(strlen(cmds[i])==len&&!strncmp(spec,cmds[i],len)){op=i;break;}
 if(op<0)return 0;spec=end;
 size_t n=page_layers_count(d),bytes=sizeof(LayerDelta)+d->count*sizeof(LayerAssignment);
 LayerDelta *a=calloc(1,bytes);if(!a)return 0;a->n=d->count;a->count=n;
 a->layers=calloc(AR_LAYER_LIMIT,sizeof *a->layers);if(!a->layers){free(a);return 0;}
 for(size_t i=0;i<n;i++)a->layers[i]=*page_layer_at(d,i);
 for(size_t i=0;i<d->count;i++)a->items[i]=(LayerAssignment){d->frames[i].id,d->frames[i].layer};
 uint32_t id=0;size_t idx=0;
 if(op){if(!layer_number(&spec,&id))goto bad;while(idx<n&&a->layers[idx].id!=id)idx++;if(idx==n)goto bad;}
 if(op==0||op==5){
  if(op==0){if(n==AR_LAYER_LIMIT)goto bad;for(size_t i=0;i<n;i++)if(a->layers[i].id>=id){if(a->layers[i].id==UINT32_MAX)goto bad;id=a->layers[i].id+1;}idx=n;a->count++;}
  else if(!id)goto bad;
  while(isspace((unsigned char)*spec))spec++;size_t z=strlen(spec);while(z&&isspace((unsigned char)spec[z-1]))z--;
  if(!z||z>=sizeof a->layers[idx].name)goto bad;
  char name[64]={0};memcpy(name,spec,z);if(!ar_font_name_valid(name))goto bad;
  for(size_t i=0;i<n;i++)if(i!=idx&&!strcmp(a->layers[i].name,name))goto bad;
  if(op==0)a->layers[idx]=(ArLayer){id,AR_LAYER_VISIBLE|AR_LAYER_PRINT,{0}};memcpy(a->layers[idx].name,name,sizeof name);
 }else if(op==1){
  /* Moving into or out of a protected layer requires unlocking first. */
  if(!(a->layers[idx].flags&AR_LAYER_VISIBLE)||(a->layers[idx].flags&AR_LAYER_LOCKED))goto bad;
  size_t edits=0;while(!layer_end(spec)){uint32_t object;if(!layer_number(&spec,&object))goto bad;Frame *f=page_find(d,object);if(!page_frame_editable(d,f)||f->parent)goto bad;a->items[f-d->frames].layer=id;edits++;}
  if(!edits)goto bad;
 }else if(op==2){
  uint32_t v,l,p;if(!id||!layer_number(&spec,&v)||!layer_number(&spec,&l)||!layer_number(&spec,&p)||v>1||l>1||p>1||!layer_end(spec))goto bad;
  a->layers[idx].flags=v*AR_LAYER_VISIBLE+l*AR_LAYER_LOCKED+p*AR_LAYER_PRINT;
 }else{
  if(!layer_end(spec)||(op==3?idx+1==n:!idx))goto bad;size_t j=op==3?idx+1:idx-1;ArLayer q=a->layers[idx];a->layers[idx]=a->layers[j];a->layers[j]=q;
 }
 if(!ar_history_record(h,(ArChange){a,layer_swap,layer_free,bytes+2*AR_LAYER_LIMIT*sizeof(ArLayer)}))goto bad;
 return layer_swap(d,a,1);
bad:layer_free(a);return 0;
}

ArDtpActionResult ar_dtp_action_text(PageDoc *d,ArHistory *h,uint32_t page,ArDtpAction action,const char *spec){
 if(!h||!spec||!ar_dtp_action_available(d,page,action))return AR_DTP_REJECTED;
 if(action==AR_DTP_ARRANGE)return arrange_text(d,h,page,spec);
 if(action==AR_DTP_NAMED_LAYERS)return change_named_layers(d,h,spec)?AR_DTP_CHANGED:AR_DTP_REJECTED;
 return AR_DTP_REJECTED;
}

/* Group edits store only ID/parent pairs and a small container table.
 * Swap twice for preflight; history ownership transfers only on success. */
typedef struct {uint32_t id,parent;} ParentPair;
typedef struct {ArGroup *groups;size_t count,n;ParentPair items[];} GroupDelta;
static void group_free(void *v){GroupDelta *g=v;free(g->groups);free(g);}
static int group_swap(void *ctx,void *v,int forward){
 (void)forward;PageDoc *d=ctx;GroupDelta *g=v;
 if(d->count!=g->n)return 0;
 for(size_t i=0;i<g->n;i++)if(d->frames[i].id!=g->items[i].id)return 0;
 ArGroup *a=d->groups;size_t n=d->group_count;d->groups=g->groups;d->group_count=g->count;g->groups=a;g->count=n;
 for(size_t i=0;i<g->n;i++){uint32_t p=d->frames[i].parent;d->frames[i].parent=g->items[i].parent;g->items[i].parent=p;}
 return 1;
}
static GroupDelta *group_copy(const PageDoc *d,size_t extra){
 if(d->count>(SIZE_MAX-sizeof(GroupDelta))/sizeof(ParentPair))return NULL;
 GroupDelta *v=calloc(1,sizeof *v+d->count*sizeof(ParentPair));if(!v)return NULL;
 v->count=d->group_count;v->n=d->count;
 if(v->count+extra){v->groups=calloc(v->count+extra,sizeof *v->groups);if(!v->groups){free(v);return NULL;}}
 if(v->count)memcpy(v->groups,d->groups,v->count*sizeof *v->groups);
 for(size_t i=0;i<d->count;i++)v->items[i]=(ParentPair){d->frames[i].id,d->frames[i].parent};
 return v;
}
static int group_commit(PageDoc *d,ArHistory *h,GroupDelta *g,uint32_t next){
 uint32_t old=d->next_id;size_t bytes=sizeof *g+g->n*sizeof(ParentPair)+(d->group_count+g->count)*sizeof(ArGroup);
 if(!group_swap(d,g,1))return 0;d->next_id=next;
 int ok=page_groups_valid(d);group_swap(d,g,0);d->next_id=old;
 if(!ok||!ar_history_record(h,(ArChange){g,group_swap,group_free,bytes}))return 0;
 d->next_id=next;return group_swap(d,g,1);
}
ArDtpActionResult ar_dtp_group(PageDoc *d,ArHistory *h,ArDtpSelection *s){
 if(!h||!ar_dtp_selection_valid(d,s)||s->count<2||d->group_count==AR_GROUP_LIMIT||d->next_id==UINT32_MAX)return AR_DTP_REJECTED;
 uint32_t id=d->next_id,layer=UINT32_MAX;
 for(size_t i=0;i<s->count;i++){const ArGroup *g=page_group(d,s->ids[i]);Frame *f=page_find(d,s->ids[i]);uint32_t l=g?g->layer:f->layer;if(i&&layer!=l)return AR_DTP_REJECTED;layer=l;}
 GroupDelta *g=group_copy(d,1);if(!g)return AR_DTP_REJECTED;
 g->groups[g->count++]=(ArGroup){id,s->scope,s->page,layer};
 for(size_t i=0;i<g->count-1;i++)if(ar_dtp_selection_contains(s,g->groups[i].id))g->groups[i].parent=id;
 for(size_t i=0;i<g->n;i++)if(ar_dtp_selection_contains(s,g->items[i].id))g->items[i].parent=id;
 /* Grouping every child of an existing group would leave it unary.
  * Reject; the user can simply keep the original parent. */
 if(!group_commit(d,h,g,id+1)){group_free(g);return AR_DTP_REJECTED;}
 s->count=1;s->ids[0]=id;return AR_DTP_CHANGED;
}
ArDtpActionResult ar_dtp_ungroup(PageDoc *d,ArHistory *h,ArDtpSelection *s){
 if(!h||!ar_dtp_selection_valid(d,s)||!s->count)return AR_DTP_REJECTED;
 GroupDelta *g=group_copy(d,0);if(!g)return AR_DTP_REJECTED;
 ArDtpSelection next=*s;next.count=0;size_t n=0;
 for(size_t i=0;i<g->count;i++){
  ArGroup a=g->groups[i];if(ar_dtp_selection_contains(s,a.id))continue;
  if(ar_dtp_selection_contains(s,a.parent)){a.parent=s->scope;if(next.count==AR_DTP_SELECTION_MAX)goto bad;next.ids[next.count++]=a.id;}
  g->groups[n++]=a;
 }
 if(n==g->count)goto bad;g->count=n;
 for(size_t i=0;i<g->n;i++)if(ar_dtp_selection_contains(s,g->items[i].parent)){g->items[i].parent=s->scope;if(next.count==AR_DTP_SELECTION_MAX)goto bad;next.ids[next.count++]=g->items[i].id;}
 if(!group_commit(d,h,g,d->next_id))goto bad;
 *s=next;return AR_DTP_CHANGED;
 bad:group_free(g);return AR_DTP_REJECTED;
}
ArDtpActionResult ar_dtp_transform_selection(PageDoc *d,ArHistory *h,const ArDtpSelection *s,int dx,int dy,double scale,int angle){
 if(!h||!ar_dtp_selection_valid(d,s)||!s->count||!isfinite(scale)||scale<.05||scale>20||angle<-360||angle>360)return AR_DTP_REJECTED;
 size_t n=0;ArRect box={0};
 for(size_t i=0;i<s->count;i++){ArRect b;if(!page_object_bounds(d,s->ids[i],&b))return AR_DTP_REJECTED;
  if(!i)box=b;else{int x=box.x<b.x?box.x:b.x,y=box.y<b.y?box.y:b.y,z=box.x+box.w>b.x+b.w?box.x+box.w:b.x+b.w,w=box.y+box.h>b.y+b.h?box.y+box.h:b.y+b.h;box=(ArRect){x,y,z-x,w-y};}}
 for(size_t i=0;i<d->count;i++)if(ar_dtp_selection_frame(d,s,d->frames+i))n++;
 if(!n||n>(SIZE_MAX-sizeof(ArrangeBatch))/sizeof(ArrangeItem))return AR_DTP_REJECTED;
 ArrangeBatch *b=calloc(1,sizeof *b+n*sizeof(ArrangeItem));if(!b)return AR_DTP_REJECTED;
 b->owner=d;b->page=s->page;b->scope=s->scope;b->pw=page_canvas_width(d);b->ph=page_canvas_height(d);b->count=n;
 double cx=box.x+box.w/2.,cy=box.y+box.h/2.,rad=angle*3.141592653589793/180.,c=cos(rad),sn=sin(rad);
 size_t j=0;int changed=0;
 for(size_t i=0;i<d->count;i++){Frame *f=d->frames+i;if(!ar_dtp_selection_frame(d,s,f))continue;
  if(angle&&f->kind<=F_CHART)goto bad;
  ArTransform t=f->transform;ArRect r=t.rect;
  if(scale!=1.||angle){double x=(r.x+r.w/2.-cx)*scale,y=(r.y+r.h/2.-cy)*scale;
   t.rect.w=(int)lround(r.w*scale);t.rect.h=(int)lround(r.h*scale);
   t.rect.x=(int)lround(cx+x*c-y*sn-t.rect.w/2.);t.rect.y=(int)lround(cy+x*sn+y*c-t.rect.h/2.);
   t.angle=ar_angle(t.angle+angle);
  }
  int64_t x=(int64_t)t.rect.x+dx,y=(int64_t)t.rect.y+dy;
  if(x<0||y<0||x+t.rect.w>b->pw||y+t.rect.h>b->ph||t.rect.w<FRAME_MIN||t.rect.h<FRAME_MIN)goto bad;
  t.rect.x=(int)x;t.rect.y=(int)y;ArRect z=ar_bounds(t);
  if(z.x<0||z.y<0||z.x+z.w>b->pw||z.y+z.h>b->ph)goto bad;
  b->items[j++]=(ArrangeItem){f->id,f->transform,t,ar_bounds(f->transform),f->parent,page_frame_in_scope(d,f,s->scope)};
  changed|=!same_transform(f->transform,t);
 }
 if(!changed){free(b);return AR_DTP_UNCHANGED;}
 return ar_dtp_arrange_commit(d,h,b);
 bad:free(b);return AR_DTP_REJECTED;
}

/* Read-only snap solver: nearest eligible guide, stable tie preference
 * (object > page > grid); the whole selection moves by the same delta. */
static ArRect visual_bounds(const Frame *f){
 ArRect r;if(page_frame_visual_bounds(f,&r))return r;return ar_bounds(f->transform);
}
static ArRect union_rect(ArRect a,ArRect b){
 int l=a.x<b.x?a.x:b.x,t=a.y<b.y?a.y:b.y,r=a.x+a.w>b.x+b.w?a.x+a.w:b.x+b.w,z=a.y+a.h>b.y+b.h?a.y+a.h:b.y+b.h;
 return (ArRect){l,t,r-l,z-t};
}
typedef struct {int best,guide,correction;unsigned source;} SnapAxis;
static void snap_candidate(SnapAxis *axis,int anchor,int requested,int target,int lo,int hi,unsigned source){
 int64_t v=(int64_t)target-anchor-requested;if(v< -axis->best||v>axis->best||(int64_t)requested+v<lo||(int64_t)requested+v>hi)return;
 int n=(int)v,dist=abs(n);if(dist==axis->best&&axis->source&&(source<axis->source||(source==axis->source&&target>=axis->guide)))return;
 *axis=(SnapAxis){dist,target,n,source};
}
static void snap_rect(SnapAxis *x,SnapAxis *y,ArRect moving,ArRect fixed,int dx,int dy,int lx,int hx,int ly,int hy,unsigned type){
 int ax[]={moving.x,moving.x+moving.w/2,moving.x+moving.w},ay[]={moving.y,moving.y+moving.h/2,moving.y+moving.h};
 int bx[]={fixed.x,fixed.x+fixed.w/2,fixed.x+fixed.w},by[]={fixed.y,fixed.y+fixed.h/2,fixed.y+fixed.h};
 for(int i=0;i<3;i++)for(int j=0;j<3;j++){snap_candidate(x,ax[i],dx,bx[j],lx,hx,type);snap_candidate(y,ay[i],dy,by[j],ly,hy,type);}
}
int ar_dtp_snap_translation(const PageDoc *d,const ArDtpSelection *s,int dx,int dy,unsigned flags,int grid,int tolerance,ArSnapResult *out){
 if(!out||!ar_dtp_selection_valid(d,s)||!s->count||(flags&~AR_SNAP_ALL)||grid<1||grid>10000||tolerance<0||tolerance>100)return 0;
 int pw=page_canvas_width(d),ph=page_canvas_height(d);
 ArSnapResult result={dx,dy,0,0,0,0,0};ArRect moving={0},limit={0};int have=0;
 for(size_t i=0;i<d->count;i++){const Frame *f=d->frames+i;if(!ar_dtp_selection_frame(d,s,f))continue;
  ArRect r=visual_bounds(f),bounds=union_rect(union_rect(ar_bounds(f->transform),f->transform.rect),r);
  if(!have){moving=r;limit=bounds;have=1;}else{moving=union_rect(moving,r);limit=union_rect(limit,bounds);}
 }
 if(!have)return 0;int lx=-limit.x,hx=pw-limit.x-limit.w,ly=-limit.y,hy=ph-limit.y-limit.h;
 SnapAxis x={tolerance,0,0,0},y={tolerance,0,0,0};
 if(flags&AR_SNAP_GRID){
  int64_t ax=(int64_t)moving.x+dx,ay=(int64_t)moving.y+dy;
  if(ax>=0&&ax<=pw)snap_candidate(&x,moving.x,dx,ar_constraint_snap_i((int)ax,grid),lx,hx,AR_SNAP_GRID);
  if(ay>=0&&ay<=ph)snap_candidate(&y,moving.y,dy,ar_constraint_snap_i((int)ay,grid),ly,hy,AR_SNAP_GRID);
 }
 if(flags&AR_SNAP_PAGE)snap_rect(&x,&y,moving,(ArRect){0,0,pw,ph},dx,dy,lx,hx,ly,hy,AR_SNAP_PAGE);
 if(flags&AR_SNAP_OBJECTS){
  unsigned char seen[AR_GROUP_LIMIT]={0};
  for(size_t i=0;i<d->count;i++){
   const Frame *f=d->frames+i;if(f->page!=s->page||!page_frame_visible(d,f,0))continue;
   uint32_t id=page_frame_in_scope(d,f,s->scope);if(!id||ar_dtp_selection_contains(s,id))continue;
   ArRect r=visual_bounds(f);const ArGroup *g=page_group(d,id);
   if(g){size_t k=(size_t)(g-d->groups);if(seen[k])continue;seen[k]=1;
    for(size_t j=0;j<d->count;j++)if(j!=i&&page_object_contains(d,id,d->frames+j))r=union_rect(r,visual_bounds(d->frames+j));
   }
   snap_rect(&x,&y,moving,r,dx,dy,lx,hx,ly,hy,AR_SNAP_OBJECTS);
  }
 }
 if(x.source){result.dx+=x.correction;result.x=x.guide;result.axes|=AR_SNAP_X;result.source_x=x.source;}
 if(y.source){result.dy+=y.correction;result.y=y.guide;result.axes|=AR_SNAP_Y;result.source_y=y.source;}
 *out=result;return 1;
}

/* Boolean operation replaces two root vector leaves by one result at the
 * back operand's stacking slot, inheriting its ID/color. Only the three
 * small shape payloads are owned by the history record, never other assets. */
typedef struct {size_t lo,hi,count;uint32_t a,b;Frame original[2],result;} BooleanDelta;
static void boolean_free(void *v){BooleanDelta *c=v;ar_path_free(&c->original[0].path);ar_path_free(&c->original[1].path);ar_path_free(&c->result.path);free(c);}
static int boolean_apply(void *ctx,void *v,int forward){
 PageDoc *d=ctx;BooleanDelta *c=v;
 if(forward){
  if(d->count!=c->count||d->frames[c->lo].id!=c->a||d->frames[c->hi].id!=c->b||!c->result.path.items)return 0;
  c->original[0]=d->frames[c->lo];c->original[1]=d->frames[c->hi];d->frames[c->lo]=c->result;c->result=(Frame){0};
  memmove(d->frames+c->hi,d->frames+c->hi+1,(d->count-c->hi-1)*sizeof(Frame));d->count--;
  d->frames[d->count]=(Frame){0};
 }else{
  if(d->count+1!=c->count||d->capacity<c->count||d->frames[c->lo].id!=c->a||!c->original[0].id||!c->original[1].id)return 0;
  c->result=d->frames[c->lo];memmove(d->frames+c->hi+1,d->frames+c->hi,(d->count-c->hi)*sizeof(Frame));
  d->frames[c->lo]=c->original[0];d->frames[c->hi]=c->original[1];c->original[0]=c->original[1]=(Frame){0};d->count++;
 }
 return 1;
}
static int fill_operand(const Frame *f){return f&&ar_vector_kind(f->kind)&&!f->parent&&(page_frame_paint(f).flags&AR_PAINT_FILL);}
int ar_dtp_boolean_available(const PageDoc *d,const ArDtpSelection *s){
 if(!ar_dtp_selection_valid(d,s)||s->count!=2||s->scope)return 0;
 const Frame *a=NULL,*b=NULL;for(size_t i=0;i<d->count;i++){if(d->frames[i].id==s->ids[0])a=d->frames+i;if(d->frames[i].id==s->ids[1])b=d->frames+i;}
 return fill_operand(a)&&fill_operand(b)&&a->layer==b->layer;
}
static int operand_path(const Frame *f,ArPath *p){
 if(f->kind==F_PATH){ArPath q=f->path;q.style=AR_PATH_FILL;q.width=0;return ar_path_clone(p,&q);}
 return ar_path_parse(p,f->kind==F_RECT?"fill M 0 0 L 10000 0 L 10000 10000 L 0 10000 Z":
 "fill M 10000 5000 C 10000 7761 7761 10000 5000 10000 C 2239 10000 0 7761 0 5000 C 0 2239 2239 0 5000 0 C 7761 0 10000 2239 10000 5000 Z");
}
ArDtpActionResult ar_dtp_boolean(PageDoc *d,ArHistory *h,ArDtpSelection *s,ArBoolean op){
 if(!h||(unsigned)op>=AR_BOOL_COUNT||!ar_dtp_boolean_available(d,s))return AR_DTP_REJECTED;
 Frame *a=page_find(d,s->ids[0]),*b=page_find(d,s->ids[1]);if(a>b){Frame *q=a;a=b;b=q;}
 BooleanDelta *c=calloc(1,sizeof *c);if(!c)return AR_DTP_REJECTED;
 c->lo=(size_t)(a-d->frames);c->hi=(size_t)(b-d->frames);c->count=d->count;c->a=a->id;c->b=b->id;
 ArPath pa={0},pb={0},result={0};ArRect box;int ok=operand_path(a,&pa)&&operand_path(b,&pb)&&ar_path_boolean(&pa,a->transform,&pb,b->transform,op,page_canvas_width(d),page_canvas_height(d),FRAME_MIN,&box,&result);
 ar_path_free(&pa);ar_path_free(&pb);
 if(!ok){boolean_free(c);return AR_DTP_REJECTED;}
 c->result=*a;c->result.kind=F_PATH;c->result.path=result;c->result.transform=(ArTransform){box,0,0};
 size_t bytes=sizeof *c+(a->path.count+b->path.count+result.count)*sizeof(ArPathSegment);
 if(!ar_history_record(h,(ArChange){c,boolean_apply,boolean_free,bytes})){boolean_free(c);return AR_DTP_REJECTED;}
 boolean_apply(d,c,1);s->ids[0]=c->a;s->count=1;return AR_DTP_CHANGED;
}
