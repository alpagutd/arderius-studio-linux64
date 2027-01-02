#include "changes.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
typedef struct {unsigned kind;uint32_t id,row,col;ArTransform before_t,after_t;ArTextStyle before_s,after_s;ArOfficeLayout before_l,after_l;char *before,*after;size_t at,before_n,after_n;ArRich before_r,after_r;} Delta;
static void release(void *v){Delta *d=v;if(d){free(d->before);free(d->after);ar_rich_free(&d->before_r);ar_rich_free(&d->after_r);free(d);}}
static char *duplicate(const char *s){size_t n=strlen(s)+1;char *p=malloc(n);if(p)memcpy(p,s,n);return p;}
static int apply(void *ctx,void *v,int forward){PageDoc *d=ctx;Delta *c=v;if(c->kind==6){d->layout=forward?c->after_l:c->before_l;return 1;}if(c->kind==5||c->kind==7){Frame *f=page_find(d,c->id);ArRich r={0};if(!f||!ar_rich_clone(&r,forward?&c->after_r:&c->before_r))return 0;
 if(c->kind==5&&!page_splice_text(d,c->id,c->at,forward?c->before_n:c->after_n,forward?c->after:c->before,forward?c->after_n:c->before_n)){ar_rich_free(&r);return 0;}
 ar_rich_free(&f->rich);f->rich=r;return 1;}if(c->kind==1)return page_set_text(d,c->id,forward?c->after:c->before);if(c->kind==2)return sheet_set(&d->data.sheet,c->row,c->col,forward?c->after:c->before);Frame *f=page_find(d,c->id);if(!f)return 0;if(c->kind==3){f->transform=forward?c->after_t:c->before_t;return 1;}if(c->kind==4){f->style=forward?c->after_s:c->before_s;return 1;}return 0;}
static void record(ArHistory *h,Delta *c){size_t n=sizeof *c+ar_rich_bytes(&c->before_r)+ar_rich_bytes(&c->after_r);if(c->before)n+=strlen(c->before)+1;if(c->after)n+=strlen(c->after)+1;if(!ar_history_record(h,(ArChange){c,apply,release,n})){release(c);ar_history_clear(h);}}
static int text_delta(PageDoc *d,ArHistory *h,unsigned kind,uint32_t id,uint32_t r,uint32_t col,const char *before,const char *after){if(!strcmp(before,after))return 1;Delta *c=calloc(1,sizeof *c);if(!c)return 0;c->kind=kind;c->id=id;c->row=r;c->col=col;c->before=duplicate(before);c->after=duplicate(after);if(!c->before||!c->after||!apply(d,c,1)){release(c);return 0;}record(h,c);return 1;}
int change_text(PageDoc *d,ArHistory *h,uint32_t id,const char *s){Frame *f=page_find(d,id);if(!f||f->kind!=F_TEXT||!s)return 0;const char *old=page_text(d,f);size_t a=0,b=strlen(old),n=strlen(s);while(a<b&&a<n&&old[a]==s[a])a++;while(a&&((unsigned char)old[a]&0xc0)==0x80)a--;while(b>a&&n>a&&old[b-1]==s[n-1]){b--;n--;}while(((unsigned char)old[b]&0xc0)==0x80||((unsigned char)s[n]&0xc0)==0x80){b++;n++;}return change_text_range(d,h,f->id,a,b-a,s+a,n-a);}
int change_cell(PageDoc *d,ArHistory *h,uint32_t r,uint32_t c,const char *s){return text_delta(d,h,2,0,r,c,sheet_input(&d->data.sheet,r,c),s);}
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
 if(!d||!h||(!edits&&n)||n>SIZE_MAX/sizeof(CellDelta))return 0;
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
typedef struct {uint32_t page;size_t count;ArrangeItem items[];} ArrangeBatch;
static int arrange_apply(void *ctx,void *payload,int forward){
 PageDoc *d=ctx;ArrangeBatch *b=payload;
 for(size_t i=0;i<b->count;i++){Frame *f=page_find(d,b->items[i].id);if(!f||f->page!=b->page)return 0;}
 for(size_t i=0;i<b->count;i++)page_find(d,b->items[i].id)->transform=forward?b->items[i].after:b->items[i].before;
 return 1;
}
static int arrange_x(const void *a,const void *b){const ArrangeItem *x=a,*y=b;if(x->bounds.x!=y->bounds.x)return x->bounds.x<y->bounds.x?-1:1;return (x->id>y->id)-(x->id<y->id);}
static int arrange_y(const void *a,const void *b){const ArrangeItem *x=a,*y=b;if(x->bounds.y!=y->bounds.y)return x->bounds.y<y->bounds.y?-1:1;return (x->id>y->id)-(x->id<y->id);}
int change_arrange_objects(PageDoc *d,ArHistory *h,uint32_t page,const char *spec){
 if(!d||!h||!spec||d->mode!=AR_MODE_DTP||page>=d->page_count)return 0;
 static const char *const names[]={"left","hcenter","right","top","vcenter","bottom","distribute-x","distribute-y","snap"};
 enum { LEFT,HCENTER,RIGHT,TOP,VCENTER,BOTTOM,DIST_X,DIST_Y,SNAP };
 while(isspace((unsigned char)*spec))spec++;const char *end=spec;while(*end&&!isspace((unsigned char)*end))end++;
 size_t len=(size_t)(end-spec);int action=-1;for(int k=0;k<9;k++)if(strlen(names[k])==len&&!strncmp(spec,names[k],len)){action=k;break;}
 if(action<0)return 0;spec=end;uint32_t ids[128];size_t n=0;
 while(*spec){while(isspace((unsigned char)*spec))spec++;if(!*spec)break;
  if(!isdigit((unsigned char)*spec)||n==128)return 0;char *q;errno=0;unsigned long v=strtoul(spec,&q,10);
  if(errno||!v||v>UINT32_MAX||(*q&&!isspace((unsigned char)*q)))return 0;
  for(size_t i=0;i<n;i++)if(ids[i]==v)return 0;ids[n++]=(uint32_t)v;spec=q;
 }
 if(!n||((action==DIST_X||action==DIST_Y)&&n<3))return 0;
 size_t bytes=sizeof(ArrangeBatch)+n*sizeof(ArrangeItem);ArrangeBatch *batch=calloc(1,bytes);if(!batch)return 0;
 batch->page=page;batch->count=n;int pw=page_canvas_width(d),ph=page_canvas_height(d);
 int left=INT_MAX,top=INT_MAX,right=INT_MIN,bottom=INT_MIN;
 for(size_t i=0;i<n;i++){
  Frame *f=page_find(d,ids[i]);if(!page_frame_editable(d,f)||f->page!=page)goto bad;
  ArRect b=ar_bounds(f->transform);batch->items[i]=(ArrangeItem){f->id,f->transform,f->transform,b};
  if(b.x<left)left=b.x;if(b.y<top)top=b.y;if(b.x+b.w>right)right=b.x+b.w;if(b.y+b.h>bottom)bottom=b.y+b.h;
 }
 if(n==1){left=top=0;right=pw;bottom=ph;}
 if(action==DIST_X||action==DIST_Y){
  int horizontal=action==DIST_X;qsort(batch->items,n,sizeof(ArrangeItem),horizontal?arrange_x:arrange_y);
  int occupied=0;for(size_t i=0;i<n;i++)occupied+=horizontal?batch->items[i].bounds.w:batch->items[i].bounds.h;
  int span=horizontal?right-left:bottom-top;if(occupied>span)goto bad;
  int base=horizontal?left:top,space=span-occupied,used=0;
  for(size_t i=0;i<n;i++){ArrangeItem *p=batch->items+i;int dest=base+used+(int)((int64_t)space*i/(n-1));
   if(horizontal){p->after.rect.x+=dest-p->bounds.x;used+=p->bounds.w;}else{p->after.rect.y+=dest-p->bounds.y;used+=p->bounds.h;}}
 }else for(size_t i=0;i<n;i++){
  ArrangeItem *p=batch->items+i;ArRect b=p->bounds;
  switch(action){
   case LEFT:p->after.rect.x+=left-b.x;break;
   case HCENTER:p->after.rect.x+=left+(right-left-b.w)/2-b.x;break;
   case RIGHT:p->after.rect.x+=right-b.x-b.w;break;
   case TOP:p->after.rect.y+=top-b.y;break;
   case VCENTER:p->after.rect.y+=top+(bottom-top-b.h)/2-b.y;break;
   case BOTTOM:p->after.rect.y+=bottom-b.y-b.h;break;
   case SNAP:p->after.rect.x=(p->after.rect.x+5)/10*10;p->after.rect.y=(p->after.rect.y+5)/10*10;break;
  }
 }
 int changed=0;
 for(size_t i=0;i<n;i++){ArrangeItem *p=batch->items+i;ArRect r=p->after.rect,b=ar_bounds(p->after);
  /* Reject rather than silently clamp a group (which would break alignment). */
  if(r.x<0||r.y<0||r.x+r.w>pw||r.y+r.h>ph||b.x<0||b.y<0||b.x+b.w>pw||b.y+b.h>ph)goto bad;
  changed|=p->before.rect.x!=r.x||p->before.rect.y!=r.y;
 }
 if(!changed){free(batch);return 1;}
 if(!ar_history_record(h,(ArChange){batch,arrange_apply,free,bytes}))goto bad;
 return arrange_apply(d,batch,1);
 bad:free(batch);return 0;
}

/* Layer metadata and assignments are a single reversible operation. The
 * snapshot contains no images, story buffers or worksheet data. */
typedef struct {uint32_t id,layer;} LayerAssignment;
typedef struct {ArLayer *layers;size_t count,n;LayerAssignment items[];} LayerDelta;
static void layer_free(void *v){LayerDelta *a=v;free(a->layers);free(a);}
static int layer_swap(void *ctx,void *payload,int forward){
 (void)forward;PageDoc *d=ctx;LayerDelta *a=payload;
 if(d->mode!=AR_MODE_DTP||d->count!=a->n)return 0;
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
 if(!d||!h||!spec||d->mode!=AR_MODE_DTP||d->count>(SIZE_MAX-sizeof(LayerDelta))/sizeof(LayerAssignment))return 0;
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
