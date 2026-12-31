#ifndef ARD_RAD_DESIGN_H
#define ARD_RAD_DESIGN_H
#include "form.h"
#include "history.h"
typedef struct {RadForm *form;int *selected;} RadDesign;
typedef struct {RadForm form;int selected;} RadSnapshot;
int rad_snapshot(RadSnapshot *,const RadForm *,int selected);
void rad_snapshot_free(RadSnapshot *);
int rad_design_record(ArHistory *,RadDesign,RadSnapshot *,int changed);
int rad_design_undo(ArHistory *,RadDesign,int redo);
int rad_design_geometry(RadForm *,size_t,int x,int y,int w,int h,int grid);
int rad_design_align(RadForm *,size_t,int alignment);
int rad_design_order(RadForm *,int *selected,int front);
int rad_design_duplicate(RadForm *,int *selected);
#endif
