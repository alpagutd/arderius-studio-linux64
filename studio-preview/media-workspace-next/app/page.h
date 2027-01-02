#ifndef ARD_PAGE_H
#define ARD_PAGE_H
#include "document.h"
#include "../core/story.h"
#include "../core/raster.h"
#include "../core/flow.h"
#include "../core/render.h"
#define PAGE_W 560
#define PAGE_H 400
#define FRAME_MIN 24
#define TEXT_PAD 5
#define TEXT_CHAR_W AR_GLYPH_W
#define TEXT_LINE_H AR_GLYPH_H
#define DTP_FIRST_ID 1u
typedef enum { F_TEXT=1,F_TABLE,F_CHART,F_IMAGE,F_RECT,F_ELLIPSE,F_PATH } FrameKind;
typedef struct {
 uint32_t id,page,next,text_root,layer,parent; FrameKind kind; ArTransform transform;
 unsigned color; ArTextStyle style; uint32_t row,col; ArPieceText *story; ArImage image; ArRich rich; ArPath path; ArPaint paint;
} Frame;
typedef enum { AR_MODE_DTP=1, AR_MODE_WORD=2, AR_MODE_SHEET=3, AR_MODE_VECTOR=4 } ArOfficeMode;
static inline int ar_graphics_mode(ArOfficeMode mode){return mode==AR_MODE_DTP||mode==AR_MODE_VECTOR;}
static inline int ar_vector_kind(FrameKind kind){return kind==F_RECT||kind==F_ELLIPSE||kind==F_PATH;}
typedef enum { AR_PAPER_A4=0,AR_PAPER_A3,AR_PAPER_A5,AR_PAPER_A6,AR_PAPER_LETTER,AR_PAPER_LEGAL,AR_PAPER_CUSTOM,AR_PAPER_COUNT } ArPaper;
typedef struct {uint32_t word_margin,word_landscape,sheet_width,sheet_height,sheet_grid,paper,custom_w10,custom_h10,dtp_portrait;} ArOfficeLayout;
typedef struct {int w,h;uint32_t mm_w10,mm_h10;double pt_w,pt_h,point_scale;} ArPaperGeometry;
const char *page_paper_name(unsigned paper);
int page_paper_geometry(ArOfficeMode,ArOfficeLayout,ArPaperGeometry *);
int page_paper_custom(ArOfficeLayout *,const char *width_height);

/* Sparse ordered style patches. Huge selections allocate one range, not
 * millions of cells. Each attribute resolves independently, newest first. */
#define AR_SHEET_STYLE_LIMIT 16384u
typedef struct {uint32_t r0,c0,r1,c1,point;char font[256];} ArSheetStyle;
typedef struct {const char *font;unsigned point;} ArSheetFont;
#define AR_LAYER_LIMIT 64u
enum { AR_LAYER_VISIBLE=1,AR_LAYER_LOCKED=2,AR_LAYER_PRINT=4 };
typedef struct {uint32_t id,flags;char name[64];} ArLayer;
/* Logical containers, sharing the monotonic ID namespace with frames.
 * Paint order remains the flat leaf order; every group is a contiguous
 * interval within its own page/layer. */
#define AR_GROUP_LIMIT 1024u
#define AR_GROUP_DEPTH 16u
typedef struct {uint32_t id,parent,page,layer;} ArGroup;
typedef struct {OfficeDoc data; ArOfficeLayout layout; ArOfficeMode mode; Frame *frames; size_t count,capacity;uint32_t page_count,next_id;ArSheetStyle *sheet_styles;size_t sheet_style_count,sheet_style_cap;ArLayer *layers;size_t layer_count;ArGroup *groups;size_t group_count;} PageDoc;
int page_sheet_style_append(PageDoc *,ArSheetStyle);
ArSheetFont page_sheet_font(const PageDoc *,uint32_t,uint32_t);
void page_init(PageDoc *d);
void page_free(PageDoc *d);
int page_new(PageDoc *d,ArOfficeMode mode);
int page_layout_valid(ArOfficeLayout value);
int page_layout_fits(const PageDoc *,ArOfficeLayout);
int page_canvas_width(const PageDoc *);
int page_canvas_height(const PageDoc *);
int page_mode_valid(const PageDoc *d);
Frame *page_word(PageDoc *d);
int page_splice_text(PageDoc *d,uint32_t id,size_t at,size_t remove,const char *insert,size_t n);
Frame *page_find(PageDoc *d,uint32_t id);
Frame *page_add(PageDoc *d,uint32_t page,FrameKind kind,ArRect rect);
Frame *page_add_path(PageDoc *,uint32_t,ArRect,const ArPath *);
int page_convert_path(PageDoc *,uint32_t);
ArPaint page_frame_paint(const Frame *);
int page_frame_paint_valid(const Frame *,ArPaint);
int page_frame_path(const Frame *,ArPathSegment items[6],ArPath *);
int page_frame_visual_bounds(const Frame *,ArRect *);
Frame *page_add_path_gesture(PageDoc *,uint32_t,int,int,int,int,int);
void page_normalize(const PageDoc *,Frame *f);
int page_set_text(PageDoc *d,uint32_t id,const char *text);
const char *frame_text(const Frame *f);
const char *page_text(PageDoc *d,const Frame *f);
int page_link(PageDoc *d,uint32_t from,uint32_t to);
size_t page_flow_basic(PageDoc *d,const Frame *f,ArLine draw,void *ctx,int *overset);
size_t page_flow(PageDoc *d,const Frame *f,ArLine draw,void *ctx,int *overset);
#ifdef ARD_LINUX_TYPOGRAPHY
#include "typography.h"
/* Layout the target frame after all its linked predecessors; offsets are
 * relative to its substring. Returns 0 for the unchanged portable fallback. */
int page_type_frame(PageDoc *,const Frame *,ArTypeLayout *,size_t *start,size_t *rows,int *overset);
#endif
int page_delete(PageDoc *d,uint32_t id);
size_t page_layers_count(const PageDoc *);
const ArLayer *page_layer_at(const PageDoc *,size_t);
const ArLayer *page_layer_info(const PageDoc *,uint32_t);
int page_frame_editable(const PageDoc *,const Frame *);
int page_frame_visible(const PageDoc *,const Frame *,int print);
int page_layer_step(PageDoc *d,uint32_t id,int forward);
int page_layer(PageDoc *d,uint32_t id,int front);
uint32_t page_hit(PageDoc *d,uint32_t page,int x,int y);
const ArGroup *page_group(const PageDoc *,uint32_t);
int page_groups_valid(const PageDoc *);
uint32_t page_object_parent(const PageDoc *,uint32_t);
uint32_t page_object_in_scope(const PageDoc *,uint32_t id,uint32_t scope);
uint32_t page_frame_in_scope(const PageDoc *,const Frame *,uint32_t scope);
int page_object_contains(const PageDoc *,uint32_t id,const Frame *);
int page_object_bounds(const PageDoc *,uint32_t id,ArRect *);
int page_object_editable(const PageDoc *,uint32_t page,uint32_t id);
uint32_t page_object_hit(const PageDoc *,uint32_t page,uint32_t scope,int x,int y);
uint32_t page_object_hit_cycle(const PageDoc *,uint32_t page,uint32_t scope,int x,int y,uint32_t after);
int page_demo(PageDoc *d);
int page_import_image(PageDoc *d,uint32_t page,const char *path,uint32_t *id);
int page_save(const PageDoc *d,const char *path);
int page_load(PageDoc *d,const char *path);
/* Logical table geometry is shared by the renderer and the cell editor. */
typedef struct {int rows,cols,cw,rh;} ArTableGrid;
int page_table_grid(const Frame *f,ArTableGrid *g);
int page_table_rect(const Frame *f,uint32_t row,uint32_t col,ArRect *cell);
int page_table_hit(const Frame *f,int x,int y,uint32_t *row,uint32_t *col);
int page_render(PageDoc *d,uint32_t pg,ArPainter *p,int guides);
/* Incremental preview for axis-aligned rectangle-only pages. The caller must clip every rectangle
 * to damage and retain the previous full preview outside damage. Returns 0
 * without painting when a visible non-rectangle or rotated object requires full rendering. */
int page_render_rect_damage(PageDoc *,uint32_t,ArPainter *,ArRect damage);
#endif
