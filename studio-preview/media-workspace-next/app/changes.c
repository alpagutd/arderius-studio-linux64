#include "changes.h"
#include "../core/constraints.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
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
int change_shape_color(PageDoc *d,ArHistory *h,uint32_t id,unsigned color){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||!ar_vector_kind(f->kind)||color>0xffffff)return 0;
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
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||f->kind!=F_PATH||!ar_path_valid(path))return 0;
 if(ar_path_equal(&f->path,path))return 1;
 PathDelta *c=calloc(1,sizeof *c);if(!c)return 0;c->id=id;
 if(!ar_path_clone(&c->alternate,path)){path_delta_free(c);return 0;}
 size_t bytes=sizeof *c+(f->path.count>path->count?f->path.count:path->count)*sizeof(ArPathSegment);
 if(!ar_history_record(h,(ArChange){c,path_delta_apply,path_delta_free,bytes})){path_delta_free(c);return 0;}
 return path_delta_apply(d,c,1);
}
/* Single node/handle edits store coordinates, not the whole path. */
typedef struct {uint32_t id;ArPathHandle handle;uint16_t bx,by,ax,ay;} NodeDelta;
static int node_delta_apply(void *ctx,void *v,int forward){
 PageDoc *d=ctx;NodeDelta *c=v;Frame *f=page_find(d,c->id);
 return page_frame_editable(d,f)&&f->kind==F_PATH&&ar_path_move_handle(&f->path,c->handle,forward?c->ax:c->bx,forward?c->ay:c->by);
}
int change_path_handle(PageDoc *d,ArHistory *h,uint32_t id,ArPathHandle ref,unsigned x,unsigned y){
 Frame *f=page_find(d,id);uint16_t a,b;
 if(!h||!page_frame_editable(d,f)||f->kind!=F_PATH||!ar_path_valid(&f->path)||x>AR_PATH_SCALE||y>AR_PATH_SCALE||!ar_path_handle(&f->path,ref,&a,&b))return 0;
 if(a==x&&b==y)return 1;NodeDelta *c=malloc(sizeof *c);if(!c)return 0;*c=(NodeDelta){id,ref,a,b,x,y};
 if(!ar_history_record(h,(ArChange){c,node_delta_apply,free,sizeof *c})){free(c);return 0;}return node_delta_apply(d,c,1);
}
typedef struct {uint32_t id;unsigned before,after;} WidthDelta;
static int width_delta_apply(void *ctx,void *v,int forward){
 PageDoc *d=ctx;WidthDelta *c=v;Frame *f=page_find(d,c->id);
 if(!page_frame_editable(d,f)||f->kind!=F_PATH||f->path.style!=AR_PATH_STROKE)return 0;
 f->path.width=forward?c->after:c->before;return 1;
}
int change_path_width(PageDoc *d,ArHistory *h,uint32_t id,unsigned w){
 Frame *f=page_find(d,id);if(!h||!page_frame_editable(d,f)||f->kind!=F_PATH||f->path.style!=AR_PATH_STROKE||!w||w>AR_PATH_WIDTH_MAX)return 0;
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
typedef struct {uint32_t id;ArTransform before,after;ArRect bounds;} ArrangeItem;
struct ArDtpArrangePlan {PageDoc *owner;uint32_t page;int pw,ph;size_t count;ArrangeItem items[];};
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
void ar_dtp_selection_reset(ArDtpSelection *s,uint32_t page){if(s){s->count=0;s->page=page;}}
static int eligible(const PageDoc *d,uint32_t page,uint32_t id){if(!d||!id||!ar_graphics_mode(d->mode)||page>=d->page_count)return 0;for(size_t i=0;i<d->count;i++){const Frame *f=d->frames+i;if(f->id==id)return f->page==page&&page_frame_editable(d,f);}return 0;}
int ar_dtp_selection_toggle(const PageDoc *d,ArDtpSelection *s,uint32_t id){
 if(!s||s->count>AR_DTP_SELECTION_MAX||!eligible(d,s->page,id))return 0;
 for(size_t i=0;i<s->count;i++)if(s->ids[i]==id){memmove(s->ids+i,s->ids+i+1,(--s->count-i)*sizeof *s->ids);return 1;}
 if(s->count==AR_DTP_SELECTION_MAX)return 0;s->ids[s->count++]=id;return 1;
}
int ar_dtp_selection_all(const PageDoc *d,ArDtpSelection *s){
 if(!s||!ar_dtp_action_available(d,s->page,AR_DTP_ARRANGE))return 0;
 ArDtpSelection next={0};next.page=s->page;
 for(size_t i=0;i<d->count;i++){const Frame *f=d->frames+i;if(f->page==s->page&&page_frame_editable(d,f)){if(next.count==AR_DTP_SELECTION_MAX)return 0;next.ids[next.count++]=f->id;}}
 *s=next;return 1;
}
void ar_dtp_selection_prune(const PageDoc *d,ArDtpSelection *s){
 if(!s)return;if(s->count>AR_DTP_SELECTION_MAX){s->count=0;return;}size_t n=0;
 for(size_t i=0;i<s->count;i++)if(eligible(d,s->page,s->ids[i]))s->ids[n++]=s->ids[i];s->count=n;
}
int ar_dtp_arrange_available(const PageDoc *d,const ArDtpSelection *s,ArArrangeMode action){
 if(!s||!ar_dtp_action_available(d,s->page,AR_DTP_ARRANGE)||(unsigned)action>=AR_ARR_COUNT||!s->count||s->count>AR_DTP_SELECTION_MAX||((action==AR_ARR_DIST_X||action==AR_ARR_DIST_Y)&&s->count<3))return 0;
 for(size_t i=0;i<s->count;i++){if(!eligible(d,s->page,s->ids[i]))return 0;for(size_t j=0;j<i;j++)if(s->ids[j]==s->ids[i])return 0;}return 1;
}
ArDtpActionResult ar_dtp_arrange_prepare(PageDoc *d,const ArDtpSelection *s,ArArrangeMode action,ArDtpArrangePlan **out){
 if(!out)return AR_DTP_REJECTED;*out=NULL;
 if(!ar_dtp_arrange_available(d,s,action))return AR_DTP_REJECTED;
 uint32_t page=s->page;const uint32_t *ids=s->ids;size_t n=s->count;
 size_t bytes=sizeof(ArrangeBatch)+n*sizeof(ArrangeItem);ArrangeBatch *batch=calloc(1,bytes);if(!batch)return AR_DTP_REJECTED;
 batch->owner=d;batch->page=page;batch->count=n;int pw=batch->pw=page_canvas_width(d),ph=batch->ph=page_canvas_height(d);
 int left=INT_MAX,top=INT_MAX,right=INT_MIN,bottom=INT_MIN;
 for(size_t i=0;i<n;i++){
  Frame *f=page_find(d,ids[i]);if(!page_frame_editable(d,f)||f->page!=page)goto bad;
  ArRect b=ar_bounds(f->transform);batch->items[i]=(ArrangeItem){f->id,f->transform,f->transform,b};
  if(b.x<left)left=b.x;if(b.y<top)top=b.y;if(b.x+b.w>right)right=b.x+b.w;if(b.y+b.h>bottom)bottom=b.y+b.h;
 }
 if(n==1){left=top=0;right=pw;bottom=ph;}
 if(action==AR_ARR_DIST_X||action==AR_ARR_DIST_Y){
  int horizontal=action==AR_ARR_DIST_X;qsort(batch->items,n,sizeof(ArrangeItem),horizontal?arrange_x:arrange_y);
  int occupied=0;for(size_t i=0;i<n;i++)occupied+=horizontal?batch->items[i].bounds.w:batch->items[i].bounds.h;
  int span=horizontal?right-left:bottom-top;if(occupied>span)goto bad;
  int base=horizontal?left:top,space=span-occupied,used=0;
  for(size_t i=0;i<n;i++){ArrangeItem *p=batch->items+i;int dest=base+used+(int)((int64_t)space*i/(n-1));
   if(horizontal){p->after.rect.x+=dest-p->bounds.x;used+=p->bounds.w;}else{p->after.rect.y+=dest-p->bounds.y;used+=p->bounds.h;}}
 }else for(size_t i=0;i<n;i++){
  ArrangeItem *p=batch->items+i;ArRect b=p->bounds;
  switch(action){
   case AR_ARR_LEFT:p->after.rect.x+=ar_constraint_anchor(left,right-left,b.w,AR_ANCHOR_START)-b.x;break;
   case AR_ARR_HCENTER:p->after.rect.x+=ar_constraint_anchor(left,right-left,b.w,AR_ANCHOR_CENTER)-b.x;break;
   case AR_ARR_RIGHT:p->after.rect.x+=ar_constraint_anchor(left,right-left,b.w,AR_ANCHOR_END)-b.x;break;
   case AR_ARR_TOP:p->after.rect.y+=ar_constraint_anchor(top,bottom-top,b.h,AR_ANCHOR_START)-b.y;break;
   case AR_ARR_VCENTER:p->after.rect.y+=ar_constraint_anchor(top,bottom-top,b.h,AR_ANCHOR_CENTER)-b.y;break;
   case AR_ARR_BOTTOM:p->after.rect.y+=ar_constraint_anchor(top,bottom-top,b.h,AR_ANCHOR_END)-b.y;break;
   case AR_ARR_SNAP:p->after.rect.x=ar_constraint_snap_i(p->after.rect.x,10);p->after.rect.y=ar_constraint_snap_i(p->after.rect.y,10);break;
   default:goto bad;
  }
 }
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
  if(!f||f->page!=plan->page||!page_frame_editable(d,f)||!same_transform(f->transform,p->before))goto bad;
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
  selection.ids[selection.count++]=(uint32_t)v;spec=q;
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
  size_t edits=0;while(!layer_end(spec)){uint32_t object;if(!layer_number(&spec,&object))goto bad;Frame *f=page_find(d,object);if(!page_frame_editable(d,f))goto bad;a->items[f-d->frames].layer=id;edits++;}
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
