#include "export.h"
#include "../core/pdf.h"
#include "../core/fileio.h"
#include "../core/story.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static int print_page(void *ctx,uint32_t page,ArPainter *p){return page_render(ctx,page,p,0);}
typedef struct {PageDoc *doc;ArStory lines;unsigned rows,columns,width,height,margin;ArTextStyle style;const char *text;} WordPrint;
static int print_word(void *ctx,uint32_t page,ArPainter *p){
 WordPrint *w=ctx;unsigned cw=AR_GLYPH_W*w->style.scale,lh=AR_GLYPH_H*w->style.scale+4;
 size_t start=(size_t)page*w->rows;
 for(unsigned i=0;i<w->rows&&start+i<w->lines.count;i++){ArStoryLine line=w->lines.lines[start+i];size_t n=line.end-line.start;unsigned used=(unsigned)n*cw;int x=(int)w->margin;int usable=(int)(w->width-2*w->margin);
  if(w->style.align==AR_TEXT_CENTER)x+=(usable-(int)used)/2;else if(w->style.align==AR_TEXT_RIGHT)x+=usable-(int)used;
  p->text(p->ctx,x,(int)w->margin+(int)(i*lh),w->text+line.start,n,w->style);
 }
 char b[32];snprintf(b,sizeof b,"%u",page+1);p->text(p->ctx,(int)w->width/2-10,(int)w->height-25,b,strlen(b),(ArTextStyle){0x536A77,1,0,0});return 1;
}
#ifdef ARD_LINUX_TYPOGRAPHY
typedef struct {ArTypeLayout text;unsigned width,height,margin;size_t *starts;} TypedPrint;
static int print_typed_word(void *ctx,uint32_t page,ArPainter *p){
 TypedPrint *w=ctx;size_t start=w->starts[page],end=w->starts[page+1];
 for(size_t i=start;i<end;i++)p->shaped(p->ctx,w->margin,w->margin+ar_type_line_y(&w->text,start,i),&w->text,i);
 char b[32];snprintf(b,sizeof b,"%u",page+1);p->text(p->ctx,(int)w->width/2-10,(int)w->height-25,b,strlen(b),(ArTextStyle){0x536A77,1,0,0});return 1;
}
static int typed_word_pdf(PageDoc *d,const char *path,Frame *f){
 TypedPrint w={0};w.width=d->layout.word_landscape?790:560;w.height=d->layout.word_landscape?560:790;w.margin=d->layout.word_margin;
 double scale=d->layout.word_landscape?790./841.8898:560./595.2756;
 if(!ar_type_build_rich(&w.text,page_text(d,f),0,(int)(w.width-2*w.margin),f->style,4,&f->rich,scale)){ar_io_fail("Cannot shape document text.");return 0;}
 int height=(int)(w.height-2*w.margin-20);size_t n=ar_type_pages(&w.text,height);
 if(!n||n>UINT32_MAX||n>=SIZE_MAX/sizeof(size_t)){ar_type_free(&w.text);return 0;}
 w.starts=malloc((n+1)*sizeof(size_t));if(!w.starts){ar_type_free(&w.text);return 0;}w.starts[0]=0;
 for(size_t i=0;i<n;i++)w.starts[i+1]=w.starts[i]+ar_type_fit(&w.text,w.starts[i],height);
 int ok=n&&n<=UINT32_MAX&&ar_type_pdf(path,w.width,w.height,(uint32_t)n,d->layout.word_landscape?841.8898:595.2756,d->layout.word_landscape?595.2756:841.8898,print_typed_word,&w);free(w.starts);ar_type_free(&w.text);return ok;
}
#endif
static int word_pdf(PageDoc *d,const char *path){Frame *f=page_word(d);if(!f)return 0;
#ifdef ARD_LINUX_TYPOGRAPHY
 if(ar_type_available())return typed_word_pdf(d,path,f);
#endif
 if(f->rich.count){ar_io_fail("Rich text PDF needs Pango/Cairo; document kept.");return 0;}WordPrint w={0};w.doc=d;w.style=f->style;w.text=page_text(d,f);w.width=d->layout.word_landscape?790:560;w.height=d->layout.word_landscape?560:790;w.margin=d->layout.word_margin;w.columns=(w.width-2*w.margin)/(AR_GLYPH_W*f->style.scale);w.rows=(w.height-2*w.margin-20)/(AR_GLYPH_H*f->style.scale+4);
 if(!ar_story_build(&w.lines,w.text,w.columns)){ar_story_free(&w.lines);return 0;}size_t n=(w.lines.count-1)/w.rows+1;int ok=n<=UINT32_MAX&&ar_pdf_write(path,w.width,w.height,(uint32_t)n,d->layout.word_landscape?841.8898:595.2756,d->layout.word_landscape?595.2756:841.8898,NULL,0,print_word,&w);ar_story_free(&w.lines);return ok;
}
typedef struct {uint32_t row,col;} Tile;
typedef struct {PageDoc *doc;Tile *tiles;unsigned cols,rows,cw,rh;} SheetPrint;
static int cmp_tile(const void *a,const void *b){const Tile *x=a,*y=b;return x->row<y->row?-1:x->row>y->row?1:x->col<y->col?-1:x->col>y->col?1:0;}
static int print_sheet(void *ctx,uint32_t page,ArPainter *p){
 SheetPrint *s=ctx;Tile t=s->tiles[page];ArTextStyle style={0x24343D,1,0,0};ArTextStyle head={0x24343D,1,1,0};
 for(unsigned c=0;c<s->cols&&t.col+c<SHEET_COLS;c++){int x=45+(int)c*s->cw;char b[20];sheet_column(t.col+c,b,sizeof b);p->fill(p->ctx,(ArRect){x,12,(int)s->cw-1,17},0xDCE6E8);p->text(p->ctx,x+3,12,b,strlen(b),head);}
 for(unsigned r=0;r<s->rows&&t.row+r<SHEET_ROWS;r++){int y=30+(int)r*s->rh;char b[128];snprintf(b,sizeof b,"%u",t.row+r+1);p->fill(p->ctx,(ArRect){3,y,41,(int)s->rh-1},0xDCE6E8);ar_text_fit(p,5,y,40,b,strlen(b),style);
 for(unsigned c=0;c<s->cols&&t.col+c<SHEET_COLS;c++){int x=45+(int)c*s->cw;if(s->doc->layout.sheet_grid)ar_border(p,(ArRect){x,y,(int)s->cw,(int)s->rh},0xBDC9CD);sheet_format(&s->doc->data.sheet,t.row+r,t.col+c,b,sizeof b);
#ifdef ARD_LINUX_TYPOGRAPHY
 ArSheetFont sf=page_sheet_font(s->doc,t.row+r,t.col+c);if((sf.font||sf.point)&&!ar_type_pdf_cell_font(p,b,x+2,y,(int)s->cw-4,(int)s->rh-1,style,sf.font,sf.point?sf.point:13))return 0;
 if(!sf.font&&!sf.point)
#endif
 ar_text_fit(p,x+2,y,(int)s->cw-4,b,strlen(b),style);}}
 return 1;
}
static int sheet_pdf(PageDoc *d,const char *path){
 if(d->sheet_style_count){
#ifdef ARD_LINUX_TYPOGRAPHY
  if(!ar_type_available())
#endif
  {ar_io_fail("Formatted spreadsheet PDF needs Pango/Cairo; document kept.");return 0;}
 }
 unsigned cw=d->layout.sheet_width,rh=d->layout.sheet_height,cols=510/cw,rows=365/rh;size_t n=d->data.sheet.count;if(n>SIZE_MAX/sizeof(Tile))return 0;Tile *tiles=malloc((n?n:1)*sizeof *tiles);if(!tiles)return 0;
 for(size_t i=0;i<n;i++){const SheetCell *c=d->data.sheet.cells+i;tiles[i]=(Tile){c->row/rows*rows,c->col/cols*cols};}
 if(!n){tiles[0]=(Tile){0,0};n=1;}qsort(tiles,n,sizeof *tiles,cmp_tile);size_t distinct=1;for(size_t i=1;i<n;i++)if(cmp_tile(tiles+i,tiles+distinct-1))tiles[distinct++]=tiles[i];
 SheetPrint s={d,tiles,cols,rows,cw,rh};int ok;
#ifdef ARD_LINUX_TYPOGRAPHY
 if(ar_type_available())ok=distinct<=UINT32_MAX&&ar_type_pdf(path,560,400,(uint32_t)distinct,841.8898,595.2756,print_sheet,&s);else
#endif
 ok=distinct<=UINT32_MAX&&ar_pdf_write(path,560,400,(uint32_t)distinct,841.8898,595.2756,NULL,0,print_sheet,&s);free(tiles);return ok;
}
int page_pdf(PageDoc *d,const char *path){if(d->mode==AR_MODE_WORD)return word_pdf(d,path);if(d->mode==AR_MODE_SHEET)return sheet_pdf(d,path);
#ifdef ARD_LINUX_TYPOGRAPHY
 if(ar_type_available())return ar_type_pdf(path,PAGE_W,PAGE_H,d->page_count,841.8898,595.2756,print_page,d);
#endif
 size_t count=0;for(size_t i=0;i<d->count;i++){if(d->frames[i].rich.count){ar_io_fail("Rich text PDF needs Pango/Cairo; document kept.");return 0;}if(d->frames[i].kind==F_IMAGE)count++;}if(count>SIZE_MAX/sizeof(ArImage *))return 0;const ArImage **im=count?malloc(count*sizeof *im):NULL;if(count&&!im)return 0;size_t j=0;for(size_t i=0;i<d->count;i++)if(d->frames[i].kind==F_IMAGE)im[j++]=&d->frames[i].image;int ok=ar_pdf_write(path,PAGE_W,PAGE_H,d->page_count,841.8898,595.2756,im,count,print_page,d);free(im);return ok;}
