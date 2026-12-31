#ifndef ARD_DB_MODEL_H
#define ARD_DB_MODEL_H
#include "sql/engine.h"
#include <stddef.h>
#define ARD_DB_FIELDS 4
#define ARD_DB_VALUE 128
#define ARD_DB_ROWS 12
enum {ARD_DB_TEXT,ARD_DB_INTEGER};
enum {ARD_DB_BROWSE=0,ARD_DB_ADD=1,ARD_DB_EDIT=2,ARD_DB_REMOVE=4,ARD_DB_CRUD=7};
typedef struct {char ident[32],label[48];int type;} ArdDbField;
typedef struct {
 char table[32],title[48];int count,operations,layout;
 unsigned background,accent,button,text;
 ArdDbField fields[ARD_DB_FIELDS];
} ArdDbProfile;
typedef struct {char id[24],value[ARD_DB_FIELDS][ARD_DB_VALUE];} ArdDbRow;
typedef struct {ArdDbRow row[ARD_DB_ROWS];int count,more;} ArdDbRows;
typedef struct {ArtDb *db;ArdDbProfile profile;char error[160];} ArdDbModel;
int ard_db_profile_load(ArtDb *catalog,int category,ArdDbProfile *);
int ard_db_profile_valid(const ArdDbProfile *);
int ard_db_new(const char *path,ArtDb **db);
int ard_db_open(ArdDbModel *,const ArdDbProfile *,const char *path);
void ard_db_close(ArdDbModel *);
int ard_db_list(ArdDbModel *,const char *search,int offset,ArdDbRows *);
int ard_db_add(ArdDbModel *,char values[ARD_DB_FIELDS][ARD_DB_VALUE]);
int ard_db_update(ArdDbModel *,const char *id,char values[ARD_DB_FIELDS][ARD_DB_VALUE]);
int ard_db_delete(ArdDbModel *,const char *id);
int ard_db_export_c(const ArdDbProfile *,const char *path);
#endif
