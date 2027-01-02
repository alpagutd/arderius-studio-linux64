#ifndef ARD_CHANGES_H
#define ARD_CHANGES_H
#include "page.h"
#include "../core/history.h"
/* Delta history: no copying image assets. Structural edits are history barriers in this revision. */
int change_sheet_style(PageDoc *,ArHistory *,ArSheetStyle);
int change_font(PageDoc *,ArHistory *,uint32_t,size_t,size_t,const char *);
int change_format(PageDoc *,ArHistory *,uint32_t,size_t,size_t,ArFormat,unsigned);
int change_paragraph_preset(PageDoc *,ArHistory *,uint32_t,size_t,size_t,ArParagraphPreset);
/* Explicit object IDs on one page. See change_arrange_objects for syntax. */
int change_named_layers(PageDoc *,ArHistory *,const char *);
int change_arrange_objects(PageDoc *,ArHistory *,uint32_t,const char *);
int change_text_with_rich(PageDoc *,ArHistory *,uint32_t,size_t,size_t,const char *,size_t,const ArRich *);
int change_text_range(PageDoc *,ArHistory *,uint32_t,size_t,size_t,const char *,size_t);
int change_text(PageDoc *d,ArHistory *h,uint32_t id,const char *s);
int change_cell(PageDoc *d,ArHistory *h,uint32_t row,uint32_t col,const char *s);
/* One atomic undo/redo entry for a set of distinct cells. */
typedef struct {uint32_t row,col;const char *text;} ArCellEdit;
int change_cells(PageDoc *,ArHistory *,const ArCellEdit *,size_t);
void record_transform(ArHistory *h,const Frame *f,ArTransform before);
void record_style(ArHistory *h,const Frame *f,ArTextStyle before);
int change_layout(PageDoc *d,ArHistory *h,ArOfficeLayout layout);
#endif
