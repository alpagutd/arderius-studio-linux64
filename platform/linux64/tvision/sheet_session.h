#ifndef ARD_TVISION_SHEET_H
#define ARD_TVISION_SHEET_H
#ifdef __cplusplus
extern "C" {
#endif
#include "office_session.h"
#include "../db_workspace.h"
#include "../db_sheet.h"
void ar_cells_select(ArOfficeSession *,uint32_t row,uint32_t col,int extend);
ArCellRange ar_cells_range(const ArOfficeSession *);
int ar_cells_set(ArOfficeSession *,const char *);
int ar_cells_copy(ArOfficeSession *);
int ar_cells_cut(ArOfficeSession *);
int ar_cells_paste(ArOfficeSession *);
int ar_cells_clear(ArOfficeSession *);
int ar_cells_fill(ArOfficeSession *,int right);
int ar_cells_csv_open(ArOfficeSession *,const char *,int discard);
int ar_cells_csv_save(ArOfficeSession *,const char *);
int ar_cells_import_sql(ArOfficeSession *,const ArtSqlGrid *,const ArdPivotTable *,char *,size_t);
#ifdef __cplusplus
}
#endif
#endif
