#include "sql/project.h"
#include "sql/engine.h"
#include "rad/document.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static void v1_fixture(const char *p)
{
    ArtDb *db=NULL;
    assert(art_sql_open(p,1,&db));
    assert(art_sql_exec(db,
        "PRAGMA application_id=1095910228;PRAGMA user_version=1;"
        "CREATE TABLE project(id INTEGER PRIMARY KEY CHECK(id=1),language INTEGER NOT NULL);"
        "CREATE TABLE form(id INTEGER PRIMARY KEY,title TEXT NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,background INTEGER NOT NULL,accent INTEGER NOT NULL,button INTEGER NOT NULL,text INTEGER NOT NULL);"
        "CREATE TABLE component(form_id INTEGER NOT NULL REFERENCES form(id),ordinal INTEGER NOT NULL,id INTEGER NOT NULL,kind INTEGER NOT NULL,x INTEGER NOT NULL,y INTEGER NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,name TEXT NOT NULL,caption TEXT NOT NULL,PRIMARY KEY(form_id,id),UNIQUE(form_id,ordinal));"
        "CREATE TABLE binding(form_id INTEGER NOT NULL REFERENCES form(id),sender INTEGER NOT NULL,event_type INTEGER NOT NULL,handler TEXT NOT NULL,PRIMARY KEY(form_id,sender,event_type));"
        "CREATE TABLE project_file(path TEXT PRIMARY KEY,language INTEGER NOT NULL);"
        "INSERT INTO project VALUES(1,0);"
        "INSERT INTO form VALUES(1,'Legacy',420,320,16777215,3701177,15263976,2105376);"
        "INSERT INTO project_file VALUES('legacy.pas',0);"));
    art_sql_close(db);
}
int main(int argc,char **argv)
{
    assert(argc==2);
    char p[512],legacy[512],invalid[512];
    snprintf(p,sizeof(p),"%s/mixed.db",argv[1]);
    snprintf(legacy,sizeof(legacy),"%s/legacy.db",argv[1]);
    snprintf(invalid,sizeof(invalid),"%s/invalid.db",argv[1]);
    ArtProjectFiles files={0},loaded={0};RadForm form={0},out={0};
    int lang=-1,present=-1;
    assert(art_file_language("Main.PAS")==0&&art_file_language("src/main.c")==1&&art_file_language("x.lua")==2);
    assert(art_file_language("x.h")==1&&art_file_language("x.inc")==0&&!art_file_is_executable("x.h"));
    assert(art_file_language("bad/")==-1);
    assert(art_files_add(&files,"Main.PAS",0));
    assert(!art_files_add(&files,"main.pas",0)&&!art_files_add(&files,"x.c",0));
    assert(art_files_add(&files,"helper.c",1)&&art_files_add(&files,"include.h",1)&&art_files_add(&files,"script.lua",2));
    assert(!art_files_set_main(&files,2)&&art_files_set_main(&files,3));
    assert(art_files_find(&files,"MAIN.PAS")==0&&art_files_find(&files,"none")==SIZE_MAX);
    assert(art_project_save_full(p,NULL,0,&files,0));
    assert(!art_project_save_full(p,NULL,0,&files,0));
    assert(art_project_load_full(p,&out,&present,&lang,&loaded));
    assert(!present&&lang==0&&loaded.count==4&&art_files_main(&loaded)->language==2);
    assert(!strcmp(loaded.items[0].path,"Main.PAS"));
    assert(rad_form_init(&form)&&rad_form_add(&form,RAD_BUTTON));
    assert(art_files_remove(&files,3)&&!art_files_main(&files)&&art_files_set_main(&files,1));
    assert(art_project_save_full(p,&form,1,&files,1));
    assert(art_project_load_full(p,&out,&present,&lang,&loaded)&&present&&out.count==1&&lang==1&&loaded.count==3);
    assert(!strcmp(art_files_main(&loaded)->path,"helper.c"));
    /* Legacy save API must not erase registry entries. */
    assert(art_project_save(p,&form,0,1));
    assert(art_project_load_full(p,&out,&present,&lang,&loaded)&&loaded.count==3);
    v1_fixture(legacy);
    assert(art_project_load_full(legacy,&out,&present,&lang,&loaded)&&present&&loaded.count==1&&lang==0);
    assert(!art_files_main(&loaded)&&art_files_set_main(&loaded,0));
    assert(art_project_save_full(legacy,&out,lang,&loaded,1));
    ArtDb *db=NULL;ArtStmt *st=NULL;
    assert(art_sql_open(legacy,0,&db)&&art_sql_prepare(db,"PRAGMA user_version",&st)&&art_sql_step(st)==ARTSQL_ROW&&art_sql_col_int(st,0)==2);
    art_sql_finish(st);art_sql_close(db);
    assert(art_project_load_full(legacy,&out,&present,&lang,&loaded)&&art_files_main(&loaded));
    assert(art_project_save_full(invalid,NULL,0,&files,0));
    assert(art_sql_open(invalid,1,&db)&&art_sql_exec(db,"UPDATE project SET main_path='missing.lua'"));
    art_sql_close(db);
    assert(!art_project_load_full(invalid,&out,&present,&lang,&loaded));
    assert(loaded.count==1&&present&&art_files_main(&loaded));
    art_files_free(&files);art_files_free(&loaded);rad_form_free(&form);rad_form_free(&out);
    puts("PASS: mixed source registry, main selection, source-only and form project, v1 migration, invalid project isolation");
    return 0;
}
