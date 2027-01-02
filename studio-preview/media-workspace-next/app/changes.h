#ifndef ARD_CHANGES_H
#define ARD_CHANGES_H
#include "page.h"
#include "../core/history.h"
/* Delta history: no copying image assets. Structural edits are history barriers in this revision. */
int change_sheet_style(PageDoc *,ArHistory *,ArSheetStyle);
int change_font(PageDoc *,ArHistory *,uint32_t,size_t,size_t,const char *);
int change_format(PageDoc *,ArHistory *,uint32_t,size_t,size_t,ArFormat,unsigned);
int change_paragraph_preset(PageDoc *,ArHistory *,uint32_t,size_t,size_t,ArParagraphPreset);
/* First Unified Engine command family: stable action ID and typed payload.
 * UI selection is transient; no model mutation occurs while editing it. */
typedef enum { AR_ARR_LEFT,AR_ARR_HCENTER,AR_ARR_RIGHT,AR_ARR_TOP,AR_ARR_VCENTER,AR_ARR_BOTTOM,AR_ARR_DIST_X,AR_ARR_DIST_Y,AR_ARR_SNAP,AR_ARR_COUNT } ArArrangeMode;
enum { AR_DTP_SELECTION_MAX=128 };
typedef struct { uint32_t ids[AR_DTP_SELECTION_MAX]; size_t count; uint32_t page,scope; } ArDtpSelection;
enum { AR_SNAP_GRID=1,AR_SNAP_PAGE=2,AR_SNAP_OBJECTS=4,AR_SNAP_ALL=7 };
enum { AR_SNAP_X=1,AR_SNAP_Y=2 };
typedef struct {int dx,dy,x,y;unsigned axes;unsigned source_x,source_y;} ArSnapResult;
/* Read-only translation proposal, with independent X/Y guide positions. */
int ar_dtp_snap_translation(const PageDoc *,const ArDtpSelection *,int dx,int dy,unsigned flags,int grid,int tolerance,ArSnapResult *);
int ar_dtp_boolean_available(const PageDoc *,const ArDtpSelection *);
typedef enum { AR_DTP_ARRANGE=1, AR_DTP_NAMED_LAYERS=2 } ArDtpAction;
#define AR_DTP_ARRANGE_LABEL "Arrange Objects..."
#define AR_DTP_LAYERS_LABEL "Named Layers..."
typedef struct { ArDtpAction id; const char *label; const char *key; } ArDtpActionInfo;
typedef enum { AR_DTP_REJECTED=0, AR_DTP_UNCHANGED=1, AR_DTP_CHANGED=2 } ArDtpActionResult;
ArDtpActionResult ar_dtp_boolean(PageDoc *,ArHistory *,ArDtpSelection *,ArBoolean);
const ArDtpActionInfo *ar_dtp_action_info(ArDtpAction);
int ar_dtp_action_available(const PageDoc *,uint32_t page,ArDtpAction);
const char *ar_arrange_label(ArArrangeMode);
int ar_dtp_selection_contains(const ArDtpSelection *,uint32_t);
void ar_dtp_selection_reset(ArDtpSelection *,uint32_t page);
int ar_dtp_selection_toggle(const PageDoc *,ArDtpSelection *,uint32_t id);
int ar_dtp_selection_all(const PageDoc *,ArDtpSelection *);
void ar_dtp_selection_prune(const PageDoc *,ArDtpSelection *);
int ar_dtp_selection_frame(const PageDoc *,const ArDtpSelection *,const Frame *);
int ar_dtp_selection_similar(const PageDoc *,ArDtpSelection *,uint32_t id);
int ar_dtp_selection_box(const PageDoc *,ArDtpSelection *,int x0,int y0,int x1,int y1,int append);
int ar_dtp_selection_enter(const PageDoc *,ArDtpSelection *,uint32_t group);
int ar_dtp_selection_leave(const PageDoc *,ArDtpSelection *);
int ar_dtp_selection_valid(const PageDoc *,const ArDtpSelection *);
ArDtpActionResult ar_dtp_group(PageDoc *,ArHistory *,ArDtpSelection *);
ArDtpActionResult ar_dtp_ungroup(PageDoc *,ArHistory *,ArDtpSelection *);
ArDtpActionResult ar_dtp_transform_selection(PageDoc *,ArHistory *,const ArDtpSelection *,int dx,int dy,double scale,int angle);
int ar_dtp_arrange_available(const PageDoc *,const ArDtpSelection *,ArArrangeMode);
/* A prepared operation is a bounded, read-only plan until commit.
 * Commit consumes the plan on either result; discard cancels it.
 * Inspect only the actually moved frames for preview/invalidation. */
typedef struct ArDtpArrangePlan ArDtpArrangePlan;
typedef struct {uint32_t id; ArRect before,after;} ArDtpGeometryChange;
ArDtpActionResult ar_dtp_arrange_prepare(PageDoc *,const ArDtpSelection *,ArArrangeMode,ArDtpArrangePlan **);
size_t ar_dtp_arrange_changes(const ArDtpArrangePlan *,ArDtpGeometryChange *,size_t);
int ar_dtp_arrange_damage(const ArDtpArrangePlan *,ArRect *);
void ar_dtp_arrange_discard(ArDtpArrangePlan *);
ArDtpActionResult ar_dtp_arrange_commit(PageDoc *,ArHistory *,ArDtpArrangePlan *);
ArDtpActionResult ar_dtp_action_arrange(PageDoc *,ArHistory *,const ArDtpSelection *,ArArrangeMode);
ArDtpActionResult ar_dtp_action_text(PageDoc *,ArHistory *,uint32_t page,ArDtpAction,const char *);
 /* Compatibility adapters for the existing CLI/Lua/dialog callers. */
int change_named_layers(PageDoc *,ArHistory *,const char *);
int change_arrange_objects(PageDoc *,ArHistory *,uint32_t,const char *);
int change_text_with_rich(PageDoc *,ArHistory *,uint32_t,size_t,size_t,const char *,size_t,const ArRich *);
int change_text_range(PageDoc *,ArHistory *,uint32_t,size_t,size_t,const char *,size_t);
int change_text(PageDoc *d,ArHistory *h,uint32_t id,const char *s);
int change_cell(PageDoc *d,ArHistory *h,uint32_t row,uint32_t col,const char *s);
/* One atomic undo/redo entry for a set of distinct cells. */
typedef struct {uint32_t row,col;const char *text;} ArCellEdit;
int change_cells(PageDoc *,ArHistory *,const ArCellEdit *,size_t);
uint32_t change_add_path(PageDoc *,ArHistory *,uint32_t,ArRect,const ArPath *);
int change_path(PageDoc *,ArHistory *,uint32_t,const ArPath *);
int change_path_handle(PageDoc *,ArHistory *,uint32_t,ArPathHandle,unsigned,unsigned);
int change_path_nodes(PageDoc *,ArHistory *,uint32_t,const ArNodeSelection *,int,int);
int change_path_node_kind(PageDoc *,ArHistory *,uint32_t,const ArNodeSelection *,ArNodeKind);
int change_path_topology(PageDoc *,ArHistory *,uint32_t,size_t,int,size_t *);
int change_path_width(PageDoc *,ArHistory *,uint32_t,unsigned);
int change_paint(PageDoc *,ArHistory *,uint32_t,ArPaint);
int change_shape_color(PageDoc *,ArHistory *,uint32_t,unsigned);
void record_transform(ArHistory *h,const Frame *f,ArTransform before);
void record_style(ArHistory *h,const Frame *f,ArTextStyle before);
int change_layout(PageDoc *d,ArHistory *h,ArOfficeLayout layout);
#endif
