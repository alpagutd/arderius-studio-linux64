#ifdef ARTSQL_PE_HELPER
#include "pe_client.inc"
#else
#include "engine.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#ifdef ARTSQL_HOST
#define HOST_SQL_API(X) \
 X(int,column_count,(ArtStmt *)) \
 X(const char *,column_name,(ArtStmt *,int)) \
 X(int,stmt_readonly,(ArtStmt *)) \
 X(int,bind_parameter_count,(ArtStmt *)) \
 X(int,total_changes,(ArtDb *)) \
 X(int,set_authorizer,(ArtDb *,int(*)(void *,int,const char *,const char *,const char *,const char *),void *)) \
 X(void,progress_handler,(ArtDb *,int,int(*)(void *),void *))
#else
#define HOST_SQL_API(X)
#endif
/* The SQLite C API is stable. Keep declarations local so the small
   KolibriOS SDK does not need host sqlite development headers. */
typedef int (*SqlCallback)(void *,int,char **,char **);
typedef void (*SqlDestructor)(void *);
#define SQL_API(X) \
 X(int,open_v2,(const char *,ArtDb **,int,const char *)) \
 X(int,close,(ArtDb *)) \
 X(int,exec,(ArtDb *,const char *,SqlCallback,void *,char **)) \
 X(int,prepare_v2,(ArtDb *,const char *,int,ArtStmt **,const char **)) \
 X(int,bind_int,(ArtStmt *,int,int)) \
 X(int,bind_text,(ArtStmt *,int,const char *,int,SqlDestructor)) \
 X(int,step,(ArtStmt *)) \
 X(int,column_int,(ArtStmt *,int)) \
 X(const unsigned char *,column_text,(ArtStmt *,int)) \
 X(int,finalize,(ArtStmt *)) \
 X(const char *,errmsg,(ArtDb *)) \
 X(const char *,libversion,(void)) \
 HOST_SQL_API(X)
#define FIELD(ret,name,args) ret (*name) args;
static struct { SQL_API(FIELD) } api;
#undef FIELD
#if defined(ARTSQL_LINKED)
#define DECL(ret,name,args) extern ret sqlite3_##name args;
SQL_API(DECL)
#undef DECL
#elif defined(ARTSQL_DYNAMIC)
#include <dlfcn.h>
static void *library;
#elif defined(ARTSQL_COFF)
typedef struct {const char *name;void *fn;} Export;
static Export *library;
static void *coff_symbol(const char *n) {
    if(!library)return NULL;
    for(size_t i=0;library[i].name;++i)
        if(!strcmp(library[i].name,n))return library[i].fn;
    return NULL;
}
#endif
static int attempted, loaded;
const char *art_sql_backend(void)
{
#if defined(ARTSQL_LINKED)
    return "linked";
#elif defined(ARTSQL_DYNAMIC)
    return "dynamic";
#elif defined(ARTSQL_COFF)
    return "coff";
#else
    return "disabled";
#endif
}
int art_sql_verified(void)
{
#ifdef ARTSQL_HOST
    return art_sql_ready();
#else
    if(!strcmp(art_sql_backend(),"disabled"))return 0;
    FILE *f=fopen("sql.ready","rb");if(!f)return 0;
    char expected[48],actual[48];snprintf(expected,sizeof(expected),"ARTSQL1 %s\n",art_sql_backend());
    int ok=fgets(actual,sizeof(actual),f)&&!strcmp(actual,expected);fclose(f);return ok;
#endif
}
int art_sql_mark_verified(void)
{
    FILE *f=fopen("sql.ready","wb");if(!f)return 0;
    int ok=fprintf(f,"ARTSQL1 %s\n",art_sql_backend())>0;
    if(fclose(f))ok=0;
    return ok;
}

int art_sql_ready(void)
{
    if (attempted) return loaded;
    attempted=1;
#if defined(ARTSQL_LINKED)
#define RESOLVE(ret,name,args) api.name=sqlite3_##name;
    SQL_API(RESOLVE)
#undef RESOLVE
    loaded=1;
#elif defined(ARTSQL_DYNAMIC)
#ifdef ARTSQL_HOST
    library=dlopen("libsqlite3.so.0",RTLD_NOW|RTLD_LOCAL);
#else
    const char *paths[]={"library/sqlite3.dll","/sys/lib/sqlite3.dll","/kolibrios/lib/sqlite3.dll"};
    for(size_t i=0;i<sizeof(paths)/sizeof(paths[0])&&!library;++i)
        library=dlopen(paths[i],RTLD_NOW|RTLD_LOCAL);
#endif
    if (!library) return 0;
#define RESOLVE(ret,name,args) do { void *symbol=dlsym(library,"sqlite3_" #name); \
    if (!symbol || sizeof(api.name)!=sizeof(symbol)) goto failed; \
    memcpy(&api.name,&symbol,sizeof(symbol)); } while(0);
    SQL_API(RESOLVE)
#undef RESOLVE
    loaded=1;
    return 1;
failed:
    dlclose(library); library=NULL;
    memset(&api,0,sizeof(api));
#elif defined(ARTSQL_COFF)
    const char *paths[]={"library/sqlite3.dll","/sys/lib/sqlite3.dll","/kolibrios/lib/sqlite3.dll"};
    for(size_t i=0;i<sizeof(paths)/sizeof(paths[0])&&!library;++i){
        const char *path=paths[i];
        __asm__ volatile("int $0x40" : "=a"(library) : "a"(68),"b"(19),"c"(path) : "memory");
    }
    /* Do not guess a private initialization ABI. */
    if (!library || coff_symbol("lib_init")) return 0;
#define RESOLVE(ret,name,args) do {void *symbol=coff_symbol("sqlite3_" #name); \
    if(!symbol||sizeof(api.name)!=sizeof(symbol))return 0; \
    memcpy(&api.name,&symbol,sizeof(symbol));}while(0);
    SQL_API(RESOLVE)
#undef RESOLVE
    loaded=1;
#endif
    return loaded;
}
const char *art_sql_version(void) {return art_sql_ready()?api.libversion():"unavailable";}
int art_sql_open(const char *path,int writable,ArtDb **db)
{
    if (!db) return 0;
    *db=NULL;
    if (!path || !art_sql_ready()) return 0;
    int rc=api.open_v2(path,db,writable?6:1,NULL);
    if (rc!=0) {if (*db) api.close(*db); *db=NULL; return 0;}
    if (!art_sql_exec(*db,"PRAGMA foreign_keys=ON")) {
        art_sql_close(*db); *db=NULL;return 0;
    }
    return 1;
}
void art_sql_close(ArtDb *db){if(db)api.close(db);}
int art_sql_exec(ArtDb *db,const char *sql){return db && api.exec(db,sql,NULL,NULL,NULL)==0;}
int art_sql_prepare(ArtDb *db,const char *sql,ArtStmt **stmt)
{if (!stmt)return 0;*stmt=NULL;return db&&api.prepare_v2(db,sql,-1,stmt,NULL)==0&&*stmt;}
int art_sql_int(ArtStmt *s,int i,int v){return s&&api.bind_int(s,i,v)==0;}
int art_sql_text(ArtStmt *s,int i,const char *v){return s&&v&&api.bind_text(s,i,v,-1,(SqlDestructor)-1)==0;}
int art_sql_step(ArtStmt *s){return s?api.step(s):-1;}
int art_sql_col_int(ArtStmt *s,int i){return api.column_int(s,i);}
const char *art_sql_col_text(ArtStmt *s,int i){return (const char *)api.column_text(s,i);}
void art_sql_finish(ArtStmt *s){if(s)api.finalize(s);}
const char *art_sql_error(ArtDb *db){return db?api.errmsg(db):"SQLite unavailable";}
#ifdef ARTSQL_HOST
int art_sql_open_existing(const char *path,ArtDb **db)
{
    if(!db)return 0;*db=NULL;
    if(!path||!art_sql_ready())return 0;
    if(api.open_v2(path,db,2,NULL)!=0){if(*db)api.close(*db);*db=NULL;return 0;}
    if(!art_sql_exec(*db,"PRAGMA foreign_keys=ON")){art_sql_close(*db);*db=NULL;return 0;}
    return 1;
}
static int user_authorize(void *ctx,int action,const char *a,const char *b,const char *c,const char *d)
{
    (void)ctx;(void)c;(void)d;
    /* No cross-database operations, transaction control or dangerous pragmas.
       Workbench runs individual statements; SQL views with SELECT remain valid. */
    if(action==24||action==25||action==22||action==32)return 1;
    if(action==19 && (!a||strcmp(a,"table_info")))return 1;
    if(action==31 && b && (!strcmp(b,"load_extension")||!strcmp(b,"writefile")||!strcmp(b,"readfile")))return 1;
    return 0;
}
static int user_progress(void *p){int *count=p;return --*count<=0;}
static int user_cell(char out[ARTSQL_USER_CELL],const char *in){
    if(!in){strcpy(out,"NULL");return 0;}unsigned i=0;
    for(;i<ARTSQL_USER_CELL-1&&in[i];++i){unsigned char c=(unsigned char)in[i];out[i]=(c<32||c==127)?' ':c;}
    out[i]=0;return in[i]!=0;
}
int art_sql_user_query(ArtDb *db,const char *sql,ArtSqlGrid *grid)
{
    if(!grid)return 0;memset(grid,0,sizeof *grid);
    if(!db||!sql||!*sql){strcpy(grid->error,"Open a user database and enter SQL");return 0;}
    ArtStmt *st=NULL;const char *tail=NULL;int budget=2000,ok=0,before=api.total_changes(db);
    if(api.set_authorizer(db,user_authorize,NULL)!=0){strcpy(grid->error,"Cannot protect query");return 0;}
    api.progress_handler(db,1000,user_progress,&budget);
    if(api.prepare_v2(db,sql,-1,&st,&tail)!=0||!st){snprintf(grid->error,sizeof grid->error,"%s",art_sql_error(db));goto done;}
    while(tail&&isspace((unsigned char)*tail))++tail;
    if(tail&&*tail){strcpy(grid->error,"Execute one SQL statement at a time");goto done;}
    if(api.bind_parameter_count(st)){strcpy(grid->error,"Use literal values in the query console");goto done;}
    int columns=api.column_count(st);grid->columns=columns>ARTSQL_USER_COLS?ARTSQL_USER_COLS:columns;
    grid->readonly=api.stmt_readonly(st);
    if(columns>ARTSQL_USER_COLS)grid->more=1;
    for(int i=0;i<grid->columns;++i)if(user_cell(grid->headers[i],api.column_name(st,i)))grid->more=1;
    int rc;
    while((rc=api.step(st))==ARTSQL_ROW){
        if(grid->rows<ARTSQL_USER_ROWS){
            for(int i=0;i<grid->columns;++i)if(user_cell(grid->cells[grid->rows][i],(const char *)api.column_text(st,i)))grid->more=1;
            ++grid->rows;
        }else {grid->more=1;if(grid->readonly){rc=ARTSQL_DONE;break;}}
    }
    if(rc!=ARTSQL_DONE){snprintf(grid->error,sizeof grid->error,"%s",art_sql_error(db));goto done;}
    if(!grid->readonly)grid->changes=api.total_changes(db)-before;ok=1;
done:
    if(st)api.finalize(st);
    api.progress_handler(db,0,NULL,NULL);api.set_authorizer(db,NULL,NULL);
    return ok;
}
#endif


#endif
