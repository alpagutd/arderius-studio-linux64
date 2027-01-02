#include "../core/fileio.h"
#include "page.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int put32(ArFile *f,uint32_t x){unsigned char b[4]={(unsigned char)x,(unsigned char)(x>>8),(unsigned char)(x>>16),(unsigned char)(x>>24)};return ar_fwrite(b,1,4,f)==4;}
static int get32(ArFile *f,uint32_t *x){unsigned char b[4];if(ar_fread(b,1,4,f)!=4)return 0;*x=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;return 1;}
static int fits(ArFile *f,long len,size_t n){long p=ar_ftell(f);return p>=0&&p<=len&&n<=(unsigned long)(len-p);}
static char *strread(ArFile *f,long len,uint32_t n){if(!fits(f,len,n)||(uint64_t)n+1>SIZE_MAX)return NULL;char *p=malloc((size_t)n+1);if(!p)return NULL;if(ar_fread(p,1,n,f)!=n||memchr(p,0,n)){free(p);return NULL;}p[n]=0;return p;}
static int write_doc(ArFile *f,const PageDoc *d){
 if(!page_mode_valid(d)||d->count>UINT32_MAX||d->data.sheet.count>UINT32_MAX)return 0;
 int v15=0;for(size_t i=0;i<d->count;i++)if(d->frames[i].paint.flags)v15=1;int v14=v15;for(size_t i=0;i<d->count;i++)if(d->frames[i].kind==F_PATH)for(size_t j=0;j<d->frames[i].path.count;j++)if(d->frames[i].path.items[j].node)v14=1;
 int v13=v14||d->group_count!=0,v12=v13,v11=v13;for(size_t i=0;i<d->count;i++)if(d->frames[i].kind==F_PATH){v11=1;if(d->frames[i].path.style==AR_PATH_STROKE&&ar_path_width(&d->frames[i].path)!=2)v12=1;}int v10=d->layer_count!=0||v11;int v9=v10||d->mode==AR_MODE_VECTOR||d->layout.paper!=AR_PAPER_A4||d->layout.dtp_portrait;int rich=v9,named=v9;for(size_t i=0;i<d->count;i++){const Frame *p=d->frames+i;if(p->rich.count){if(!p->story||p->text_root!=p->id||p->rich.count>UINT32_MAX||!ar_rich_valid(&p->rich,frame_text(p)))return 0;rich=1;if(p->rich.font_count)named=1;}}
 if(ar_fwrite(v15?"ARDPG15\n":v14?"ARDPG14\n":v13?"ARDPG13\n":v12?"ARDPG12\n":v11?"ARDPG11\n":v10?"ARDPG10\n":v9?"ARDPG09\n":d->sheet_style_count?"ARDPG08\n":named?"ARDPG07\n":rich?"ARDPG06\n":"ARDPG05\n",1,8,f)!=8||!put32(f,(uint32_t)d->mode)||!put32(f,d->page_count)||!put32(f,d->next_id)||!put32(f,(uint32_t)d->count)||!put32(f,d->data.chart_row)||!put32(f,d->data.chart_col)||!put32(f,(uint32_t)d->data.sheet.count)||!put32(f,d->layout.word_margin)||!put32(f,d->layout.word_landscape)||!put32(f,d->layout.sheet_width)||!put32(f,d->layout.sheet_height)||!put32(f,d->layout.sheet_grid))return 0;
 if(v9&&(!put32(f,d->layout.paper)||!put32(f,d->layout.custom_w10)||!put32(f,d->layout.custom_h10)||!put32(f,d->layout.dtp_portrait)))return 0;
 if(v10){if(!put32(f,(uint32_t)d->layer_count))return 0;for(size_t i=0;i<d->layer_count;i++){const ArLayer *q=d->layers+i;size_t n=strlen(q->name);if(!put32(f,q->id)||!put32(f,q->flags)||!put32(f,(uint32_t)n)||ar_fwrite(q->name,1,n,f)!=n)return 0;}}
 if(v13){if(!put32(f,(uint32_t)d->group_count))return 0;for(size_t i=0;i<d->group_count;i++){const ArGroup *g=d->groups+i;if(!put32(f,g->id)||!put32(f,g->parent)||!put32(f,g->page)||!put32(f,g->layer))return 0;}}
 for(size_t i=0;i<d->data.sheet.count;i++){const SheetCell *s=d->data.sheet.cells+i;size_t n=strlen(s->input);if(n>UINT32_MAX||!put32(f,s->row)||!put32(f,s->col)||!put32(f,(uint32_t)n)||ar_fwrite(s->input,1,n,f)!=n)return 0;}
 if(d->sheet_style_count){if(!put32(f,(uint32_t)d->sheet_style_count))return 0;for(size_t i=0;i<d->sheet_style_count;i++){const ArSheetStyle *q=d->sheet_styles+i;size_t n=strlen(q->font);if(!put32(f,q->r0)||!put32(f,q->c0)||!put32(f,q->r1)||!put32(f,q->c1)||!put32(f,q->point)||!put32(f,(uint32_t)n)||(n&&ar_fwrite(q->font,1,n,f)!=n))return 0;}}
 for(size_t i=0;i<d->count;i++){const Frame *p=d->frames+i;ArRect r=p->transform.rect;size_t n=ar_piece_length(p->story);size_t bytes=ar_image_bytes(p->image.w,p->image.h);if(n>UINT32_MAX||(p->kind==F_IMAGE&&(!bytes||!p->image.bgr)))return 0;
 uint32_t v[]={p->id,p->page,p->kind,(uint32_t)r.x,(uint32_t)r.y,(uint32_t)r.w,(uint32_t)r.h,(uint32_t)p->transform.angle,p->transform.flip,p->color,p->row,p->col,p->next,p->text_root,(uint32_t)n,p->image.w,p->image.h,p->style.color,p->style.scale,p->style.bold,p->style.align};for(size_t j=0;j<sizeof v/sizeof *v;j++)if(!put32(f,v[j]))return 0;if(v10&&!put32(f,p->layer))return 0;if(v13&&!put32(f,p->parent))return 0;
 if(v15){ArPaint a=p->paint;uint32_t v[]={a.flags,a.fill,a.stroke,a.width,a.dash,a.cap,a.join};for(size_t k=0;k<7;k++)if(!put32(f,v[k]))return 0;}if(n&&ar_fwrite(frame_text(p),1,n,f)!=n)return 0;if(bytes&&ar_fwrite(p->image.bgr,1,bytes,f)!=bytes)return 0;
 if(named){if(!put32(f,(uint32_t)p->rich.font_count))return 0;for(size_t j=0;j<p->rich.font_count;j++){size_t z=strlen(p->rich.fonts[j]);if(z>UINT32_MAX||!put32(f,(uint32_t)z)||ar_fwrite(p->rich.fonts[j],1,z,f)!=z)return 0;}}
 if(rich){if(!put32(f,(uint32_t)p->rich.count))return 0;for(size_t j=0;j<p->rich.count;j++){ArRichRun a=p->rich.runs[j];ArFormat q=a.format;uint32_t v[]={a.start,a.end,q.mask,q.font,q.size,q.bold,q.italic,q.under,q.color,q.align,q.indent,q.space,q.after};for(size_t k=0;k<sizeof v/sizeof *v;k++)if(!put32(f,v[k]))return 0;}}
 if(p->kind==F_PATH){if(!put32(f,p->path.style)||(v12&&!put32(f,ar_path_width(&p->path)))||!put32(f,(uint32_t)p->path.count))return 0;for(size_t j=0;j<p->path.count;j++){ArPathSegment a=p->path.items[j];uint32_t v[]={a.op,a.x1,a.y1,a.x2,a.y2,a.x,a.y,a.node};for(size_t k=0;k<(v14?8u:7u);k++)if(!put32(f,v[k]))return 0;}}
 }
 return 1;
}
int page_save(const PageDoc *d,const char *path){
 ArFile *f=ar_stage_open(path,1);if(!f)return 0;return ar_stage_finish(f,path,write_doc(f,d),1);
}
static int links_ok(PageDoc *d){
 for(size_t i=0;i<d->count;i++){Frame *p=d->frames+i;if(p->kind!=F_TEXT){if(p->next||p->text_root||p->story)return 0;continue;}Frame *head=page_find(d,p->text_root);if(!head||head->kind!=F_TEXT||head->text_root!=head->id||!head->story)return 0;if((p==head)!=(p->story!=NULL))return 0;
 size_t seen=0,count=0;int found=0;Frame *cur=head;while(cur){if(++count>d->count||cur->kind!=F_TEXT||cur->text_root!=head->id)return 0;if(cur==p)found=1;uint32_t next=cur->next;cur=page_find(d,next);if(next&&!cur)return 0;}
 if(!found)return 0;for(size_t j=0;j<d->count;j++)if(d->frames[j].next==p->id)seen++;if(seen!=(p==head?0u:1u))return 0;}
 return 1;
}
int page_load(PageDoc *d,const char *path){
 ar_io_clear();
 ArFile *f=ar_fopen(path,"rb");if(!f)return 0;PageDoc t;page_init(&t);int ok=0;char magic[8];uint32_t pages,next_id,frames,cells,mode=AR_MODE_DTP;
 if(ar_fseek(f,0,SEEK_END))goto done;long len=ar_ftell(f);if(len<32||ar_fseek(f,0,SEEK_SET)||ar_fread(magic,1,8,f)!=8|| (memcmp(magic,"ARDPG02\n",8)&&memcmp(magic,"ARDPG03\n",8)&&memcmp(magic,"ARDPG04\n",8)&&memcmp(magic,"ARDPG05\n",8)&&memcmp(magic,"ARDPG06\n",8)&&memcmp(magic,"ARDPG07\n",8)&&memcmp(magic,"ARDPG08\n",8)&&memcmp(magic,"ARDPG09\n",8)&&memcmp(magic,"ARDPG10\n",8)&&memcmp(magic,"ARDPG11\n",8)&&memcmp(magic,"ARDPG12\n",8)&&memcmp(magic,"ARDPG13\n",8)&&memcmp(magic,"ARDPG14\n",8)&&memcmp(magic,"ARDPG15\n",8)) ||((!memcmp(magic,"ARDPG04\n",8)||!memcmp(magic,"ARDPG05\n",8)||!memcmp(magic,"ARDPG06\n",8)||!memcmp(magic,"ARDPG07\n",8)||!memcmp(magic,"ARDPG08\n",8)||!memcmp(magic,"ARDPG09\n",8)||!memcmp(magic,"ARDPG10\n",8)||!memcmp(magic,"ARDPG11\n",8)||!memcmp(magic,"ARDPG12\n",8)||!memcmp(magic,"ARDPG13\n",8)||!memcmp(magic,"ARDPG14\n",8)||!memcmp(magic,"ARDPG15\n",8))&&!get32(f,&mode))||!get32(f,&pages)||!get32(f,&next_id)||!get32(f,&frames)||!get32(f,&t.data.chart_row)||!get32(f,&t.data.chart_col)||!get32(f,&cells))goto done;
 unsigned fields=!memcmp(magic,"ARDPG02\n",8)?17:21;
 int v15=!memcmp(magic,"ARDPG15\n",8),v14=v15||!memcmp(magic,"ARDPG14\n",8),v13=v14||!memcmp(magic,"ARDPG13\n",8),v12=v13||!memcmp(magic,"ARDPG12\n",8),v11=v12||!memcmp(magic,"ARDPG11\n",8),v10=v11||!memcmp(magic,"ARDPG10\n",8),v9=v10||!memcmp(magic,"ARDPG09\n",8),v8=!memcmp(magic,"ARDPG08\n",8),v7=v9||!memcmp(magic,"ARDPG07\n",8),v6=v7||!memcmp(magic,"ARDPG06\n",8),v5=v8||v6||!memcmp(magic,"ARDPG05\n",8);long header=v9?72:v5?56:!memcmp(magic,"ARDPG04\n",8)?36:32;if(v5&&(!get32(f,&t.layout.word_margin)||!get32(f,&t.layout.word_landscape)||!get32(f,&t.layout.sheet_width)||!get32(f,&t.layout.sheet_height)||!get32(f,&t.layout.sheet_grid)))goto done;if(v9&&(!get32(f,&t.layout.paper)||!get32(f,&t.layout.custom_w10)||!get32(f,&t.layout.custom_h10)||!get32(f,&t.layout.dtp_portrait)||mode==AR_MODE_SHEET))goto done;if(!page_layout_valid(t.layout)||len<header||mode<AR_MODE_DTP||mode>AR_MODE_VECTOR)goto done;t.mode=(ArOfficeMode)mode;
 if(v10){uint32_t n;if(!ar_graphics_mode((ArOfficeMode)mode)||!get32(f,&n)||(!n&&!v11)||n>AR_LAYER_LIMIT||!fits(f,len,(size_t)n*13))goto done;
 t.layers=n?calloc(n,sizeof *t.layers):NULL;if(n&&!t.layers)goto done;t.layer_count=n;
 for(uint32_t i=0;i<n;i++){ArLayer *q=t.layers+i;uint32_t z;if(!get32(f,&q->id)||!get32(f,&q->flags)||!get32(f,&z)||!z||z>=sizeof q->name||!fits(f,len,z)||ar_fread(q->name,1,z,f)!=z||memchr(q->name,0,z))goto done;}}

 if(v13){uint32_t n;if(!get32(f,&n)||(!n&&!v14)||n>AR_GROUP_LIMIT||!fits(f,len,(size_t)n*16))goto done;
 t.groups=n?calloc(n,sizeof *t.groups):NULL;if(n&&!t.groups)goto done;t.group_count=n;
 for(uint32_t i=0;i<n;i++){ArGroup *g=t.groups+i;if(!get32(f,&g->id)||!get32(f,&g->parent)||!get32(f,&g->page)||!get32(f,&g->layer))goto done;}}
 if(!pages||!next_id||t.data.chart_row>=SHEET_ROWS||t.data.chart_col>=SHEET_COLS||frames>(unsigned long)(len-header)/(fields*4)||cells>(unsigned long)(len-header)/13)goto done;t.page_count=pages;
 for(uint32_t i=0;i<cells;i++){uint32_t r,c,n;if(!get32(f,&r)||!get32(f,&c)||!get32(f,&n)||!n||r>=SHEET_ROWS||c>=SHEET_COLS||*sheet_input(&t.data.sheet,r,c))goto done;char *s=strread(f,len,n);if(!s)goto done;int good=sheet_set(&t.data.sheet,r,c,s);free(s);if(!good)goto done;}
 if(v8){uint32_t n;if(mode!=AR_MODE_SHEET||frames||!get32(f,&n)||!n||n>AR_SHEET_STYLE_LIMIT||!fits(f,len,(size_t)n*24))goto done;for(uint32_t i=0;i<n;i++){ArSheetStyle q={0};uint32_t z;if(!get32(f,&q.r0)||!get32(f,&q.c0)||!get32(f,&q.r1)||!get32(f,&q.c1)||!get32(f,&q.point)||!get32(f,&z)||z>=sizeof q.font||!fits(f,len,z)||ar_fread(q.font,1,z,f)!=z||memchr(q.font,0,z)||!page_sheet_style_append(&t,q))goto done;}}
 uint32_t pw=(uint32_t)page_canvas_width(&t),ph=(uint32_t)page_canvas_height(&t);
 for(uint32_t i=0;i<frames;i++){uint32_t v[21]={0};for(size_t j=0;j<fields;j++)if(!get32(f,&v[j]))goto done;
 if(!v[0]||v[0]>=next_id||page_find(&t,v[0])||v[1]>=pages||v[2]<F_TEXT||v[2]>(v11?F_PATH:F_ELLIPSE)||v[3]>pw||v[4]>ph||v[5]<FRAME_MIN||v[5]>pw-v[3]||v[6]<FRAME_MIN||v[6]>ph-v[4]||v[7]>=360||v[8]>3||v[9]>0xffffff||v[10]>=SHEET_ROWS||v[11]>=SHEET_COLS||(v[2]<=F_CHART&&(v[7]||v[8])))goto done;
 Frame *p=page_add(&t,v[1],(FrameKind)v[2],(ArRect){(int)v[3],(int)v[4],(int)v[5],(int)v[6]});if(!p)goto done;p->id=v[0];p->transform.angle=(int)v[7];p->transform.flip=v[8];p->color=v[9];p->row=v[10];p->col=v[11];p->next=v[12];p->text_root=v[13];if(fields==21){p->style=(ArTextStyle){v[17],v[18],v[19],v[20]};if(!ar_style_valid(p->style))goto done;}ar_piece_free(p->story);p->story=NULL;
 if(v10&&!get32(f,&p->layer))goto done;if(v13&&!get32(f,&p->parent))goto done;
 if(v15){ArPaint *a=&p->paint;if(!get32(f,&a->flags)||!get32(f,&a->fill)||!get32(f,&a->stroke)||!get32(f,&a->width)||!get32(f,&a->dash)||!get32(f,&a->cap)||!get32(f,&a->join)||!ar_paint_valid(*a))goto done;}
 if(p->kind==F_TEXT&&p->text_root==p->id){char *text=strread(f,len,v[14]);if(!text)goto done;p->story=ar_piece_create(text);free(text);if(!p->story)goto done;}else if(v[14])goto done;
 if(p->kind==F_IMAGE){size_t bytes=ar_image_bytes(v[15],v[16]);if(!bytes||!fits(f,len,bytes))goto done;p->image.w=v[15];p->image.h=v[16];p->image.bgr=malloc(bytes);if(!p->image.bgr||ar_fread(p->image.bgr,1,bytes,f)!=bytes)goto done;}else if(v[15]||v[16])goto done;
 if(v7){uint32_t count;if(!get32(f,&count)||count>UINT32_MAX-AR_FONT_PRESETS||(uint64_t)count*5>SIZE_MAX||!fits(f,len,(size_t)count*5)||(count&&!p->story))goto done;
 for(uint32_t j=0;j<count;j++){uint32_t n,id;if(!get32(f,&n)||!n)goto done;char *name=strread(f,len,n);if(!name)goto done;int good=ar_rich_font_intern(&p->rich,name,&id)&&id==j+AR_FONT_PRESETS;free(name);if(!good)goto done;}}
 if(v6){uint32_t n;if(!get32(f,&n)||(uint64_t)n*52>SIZE_MAX||!fits(f,len,(size_t)n*52))goto done;
 if(n){if(!p->story||p->text_root!=p->id)goto done;p->rich.runs=calloc(n,sizeof(ArRichRun));if(!p->rich.runs)goto done;p->rich.count=p->rich.capacity=n;
 for(uint32_t j=0;j<n;j++){uint32_t w[13];for(size_t k=0;k<13;k++)if(!get32(f,&w[k]))goto done;p->rich.runs[j]=(ArRichRun){w[0],w[1],{w[2],w[3],w[4],w[5],w[6],w[7],w[8],w[9],w[10],w[11],w[12]}};}
 if(!ar_rich_valid(&p->rich,frame_text(p)))goto done;}else if(p->rich.font_count)goto done;}
 if(p->kind==F_PATH){uint32_t style,n,width=0;if(!v11||!get32(f,&style)||(v12&&!get32(f,&width))||!get32(f,&n)||n<2||n>AR_PATH_MAX||!fits(f,len,(size_t)n*(v14?32:28)))goto done;
 ArPathSegment segs[AR_PATH_MAX];for(uint32_t j=0;j<n;j++){uint32_t v[8]={0};for(size_t k=0;k<(v14?8u:7u);k++)if(!get32(f,&v[k])||v[k]>UINT16_MAX)goto done;segs[j]=(ArPathSegment){v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]};}
 ArPath path={segs,n,style,width};if(!ar_path_clone(&p->path,&path))goto done;}
 }
 t.next_id=next_id;ok=ar_ftell(f)==len&&links_ok(&t)&&page_mode_valid(&t);
 done:ar_fclose(f);if(!ok){page_free(&t);return 0;}page_free(d);*d=t;return 1;
}
