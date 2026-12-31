#ifndef ARD_DB_WORKSPACE_H
#define ARD_DB_WORKSPACE_H
#include "db_model.h"
#define ARD_SQL_QUERY 4096
typedef struct {
 ArtDb *db;char path[1024],query[ARD_SQL_QUERY],status[160];
 ArtSqlGrid grid;int col_offset;
} ArdDbWorkspace;
int ard_workspace_open(ArdDbWorkspace *,const char *path,int create);
void ard_workspace_close(ArdDbWorkspace *);
int ard_workspace_statement(ArdDbWorkspace *,const char *);
int ard_workspace_run(ArdDbWorkspace *);
const char *ard_workspace_template(int kind);
/* Pivot query is a validated grouped summary, not arbitrary SQL interpolation.
   Optional second dimension becomes a cross-tab at import time. */
enum {ARD_PIVOT_SUM,ARD_PIVOT_COUNT,ARD_PIVOT_AVG,ARD_PIVOT_MIN,ARD_PIVOT_MAX};
typedef struct {char table[64],row[64],column[64],value[64],filter_field[64],filter_value[128];int aggregate;} ArdPivotSpec;
#define ARD_PIVOT_SIZE (ARTSQL_USER_ROWS+1)
typedef struct {int rows,cols;char cell[ARD_PIVOT_SIZE][ARD_PIVOT_SIZE][ARTSQL_USER_CELL];} ArdPivotTable;
int ard_workspace_pivot(ArdDbWorkspace *,const ArdPivotSpec *,ArdPivotTable *);
#endif
