#include "sql/engine.h"
#include <kolibrios/syscall.h>
#include <stdio.h>
#include <string.h>

static int test_disk(void)
{
    char path[80]; ArtDb *db=NULL;ArtStmt *s=NULL;int ok=0;
    for(unsigned i=0;i<1000;++i){
        snprintf(path,sizeof(path),"sql-probe-test-%u.db",i);
        FILE *f=fopen(path,"rb");
        if(!f)break;
        fclose(f);
        if(i==999)return 0;
    }
    if(art_sql_open(path,1,&db)&&
       art_sql_exec(db,"BEGIN;CREATE TABLE t(n INTEGER,v TEXT);COMMIT")&&
       art_sql_exec(db,"BEGIN;INSERT INTO t VALUES(99,'discard');ROLLBACK")&&
       art_sql_exec(db,"BEGIN")&&art_sql_prepare(db,"INSERT INTO t VALUES(?,?)",&s)&&
       art_sql_int(s,1,42)&&art_sql_text(s,2,"Kolibri SQL")&&art_sql_step(s)==ARTSQL_DONE){
        art_sql_finish(s);s=NULL;ok=art_sql_exec(db,"COMMIT");
    }
    art_sql_finish(s);art_sql_close(db);db=NULL;s=NULL;
    if(ok)ok=art_sql_open(path,0,&db)&&art_sql_prepare(db,"SELECT n,v FROM t",&s)&&art_sql_step(s)==ARTSQL_ROW&&
       art_sql_col_int(s,0)==42&&art_sql_col_text(s,1)&&!strcmp(art_sql_col_text(s,1),"Kolibri SQL")&&art_sql_step(s)==ARTSQL_DONE;
    art_sql_finish(s);art_sql_close(db);remove(path);return ok;
}
int main(void)
{
    char info[96]; remove("sql.ready");ArtDb *db=NULL;ArtStmt *s=NULL;
    int ok=art_sql_ready()&&art_sql_open("library/catalog.db",0,&db)&&
        art_sql_prepare(db,"SELECT count(*) FROM category",&s)&&art_sql_step(s)==ARTSQL_ROW&&art_sql_col_int(s,0)==18;
    art_sql_finish(s);art_sql_close(db);
    if(ok)ok=test_disk();
    if(ok)ok=art_sql_mark_verified();
    else remove("sql.ready");
    snprintf(info,sizeof(info),"%s: %s (%s)",ok?"PASS":"FAIL",art_sql_version(),art_sql_backend());
    FILE *log=fopen("sql-probe.txt","wb");if(log){fprintf(log,"%s\n",info);fclose(log);}
    _ksys1(SF_SET_EVENTS_MASK,5);
    for(;;){
        _ksys1(SF_REDRAW,SSF_BEGIN_DRAW);
        _ksys5(SF_CREATE_WINDOW,(70UL<<16)|500,(70UL<<16)|100,0x13E8E8E8UL,(unsigned long)"Arderius SQL Probe",0);
        _ksys5(SF_DRAW_TEXT,(12UL<<16)|40,0x90000000UL,(unsigned long)info,0,0);
        _ksys1(SF_REDRAW,SSF_END_DRAW);
        unsigned long e=_ksys0(SF_WAIT_EVENT);
        if(e==3&&(_ksys0(SF_GET_BUTTON)>>8)==1)return 0;
    }
}
