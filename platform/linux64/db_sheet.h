#ifndef ARD_DB_SHEET_H
#define ARD_DB_SHEET_H
#include "db_workspace.h"
#include "../../studio-preview/media-workspace-next/app/changes.h"
/* Import one complete query or pivot result into a blank range, as one undo
   transaction. Literal formula-looking data stays literal in spreadsheets. */
int ard_db_sheet_import(PageDoc *,ArHistory *,uint32_t,uint32_t,const ArtSqlGrid *,const ArdPivotTable *,char *,size_t);
#endif
