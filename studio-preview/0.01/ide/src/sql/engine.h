#ifndef ARTCRAFT_SQL_ENGINE_H
#define ARTCRAFT_SQL_ENGINE_H
#include <stddef.h>
typedef struct sqlite3 ArtDb;
typedef struct sqlite3_stmt ArtStmt;
enum { ARTSQL_OK=0, ARTSQL_ROW=100, ARTSQL_DONE=101 };
/* All database calls go through this API; no SQL engine is loaded at startup. */
int art_sql_ready(void);
const char *art_sql_backend(void);
int art_sql_verified(void);
int art_sql_mark_verified(void);
const char *art_sql_version(void);
int art_sql_open(const char *path, int writable, ArtDb **db);
void art_sql_close(ArtDb *db);
int art_sql_exec(ArtDb *db, const char *sql);
int art_sql_prepare(ArtDb *db, const char *sql, ArtStmt **stmt);
int art_sql_int(ArtStmt *stmt, int index, int value);
int art_sql_text(ArtStmt *stmt, int index, const char *value);
int art_sql_step(ArtStmt *stmt);
int art_sql_col_int(ArtStmt *stmt, int index);
const char *art_sql_col_text(ArtStmt *stmt, int index);
void art_sql_finish(ArtStmt *stmt);
const char *art_sql_error(ArtDb *db);
#ifdef ARTSQL_HOST
/* User-data workbench: bounded single-statement execution, separate from projects. */
#define ARTSQL_USER_COLS 8
#define ARTSQL_USER_ROWS 14
#define ARTSQL_USER_CELL 80
typedef struct {
    int columns, rows, more, changes, readonly;
    char headers[ARTSQL_USER_COLS][ARTSQL_USER_CELL];
    char cells[ARTSQL_USER_ROWS][ARTSQL_USER_COLS][ARTSQL_USER_CELL];
    char error[160];
} ArtSqlGrid;
int art_sql_open_existing(const char *path, ArtDb **db);
int art_sql_user_query(ArtDb *db,const char *sql,ArtSqlGrid *grid);
#endif
#endif
