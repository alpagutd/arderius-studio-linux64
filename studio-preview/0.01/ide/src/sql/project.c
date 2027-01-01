#include "project.h"
#include "engine.h"
#include "../rad/document.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <ctype.h>
#define ART_PROJECT_ID 1095910228 /* ARCT */
static int scalar(ArtDb *db,const char *sql,int *out){ArtStmt *s=NULL;int ok=art_sql_prepare(db,sql,&s)&&art_sql_step(s)==ARTSQL_ROW;if(ok)*out=art_sql_col_int(s,0);art_sql_finish(s);return ok;}
static int db_version(ArtDb *db)
{
    int id,version;
    return scalar(db,"PRAGMA application_id",&id)&&id==ART_PROJECT_ID&&
           scalar(db,"PRAGMA user_version",&version)&&(version==1||version==2)?version:0;
}
static int path_equal(const char *a,const char *b)
{
    while(*a&&*b){
        if(tolower((unsigned char)*a++)!=tolower((unsigned char)*b++))return 0;
    }
    return *a==*b;
}
static int valid_path(const char *path)
{
    if(!path||!*path)return 0;
    for(const char *p=path;*p;++p)
        if((unsigned char)*p<32||*p=='\\')return 0;
    return path[strlen(path)-1]!='/';
}
int art_file_language(const char *path)
{
    if(!valid_path(path))return -1;
    const char *e=strrchr(path,'.');
    if(!e)return -1;
    if(path_equal(e,".pas")||path_equal(e,".pp")||path_equal(e,".inc"))return 0;
    if(path_equal(e,".c")||path_equal(e,".h"))return 1;
    if(path_equal(e,".lua"))return 2;
    return -1;
}
int art_file_is_executable(const char *path)
{
    if(art_file_language(path)<0)return 0;
    const char *e=strrchr(path,'.');
    return !path_equal(e,".h")&&!path_equal(e,".inc");
}
size_t art_files_find(const ArtProjectFiles *files,const char *path)
{
    if(files&&path)for(size_t i=0;i<files->count;++i)
        if(path_equal(files->items[i].path,path))return i;
    return SIZE_MAX;
}
int art_files_add(ArtProjectFiles *f,const char *path,int language)
{
    if(!f||art_file_language(path)!=language||language<0||language>2||
       art_files_find(f,path)!=SIZE_MAX)return 0;
    size_t n=strlen(path)+1;
    char *copy=malloc(n);
    if(!copy)return 0;
    memcpy(copy,path,n);
    if(f->count==f->capacity){
        size_t c=f->capacity?f->capacity*2:8;
        if(c<f->capacity||c>SIZE_MAX/sizeof(*f->items)){free(copy);return 0;}
        void *next=realloc(f->items,c*sizeof(*f->items));
        if(!next){free(copy);return 0;}
        f->items=next;f->capacity=c;
    }
    f->items[f->count++]=(ArtProjectFile){copy,language,0};
    return 1;
}
int art_files_remove(ArtProjectFiles *f,size_t i)
{
    if(!f||i>=f->count)return 0;
    free(f->items[i].path);
    memmove(f->items+i,f->items+i+1,(f->count-i-1)*sizeof(*f->items));
    --f->count;return 1;
}
int art_files_set_main(ArtProjectFiles *f,size_t at)
{
    if(!f||at>=f->count||!art_file_is_executable(f->items[at].path))return 0;
    for(size_t i=0;i<f->count;++i)f->items[i].main=i==at;
    return 1;
}
const ArtProjectFile *art_files_main(const ArtProjectFiles *f)
{
    if(f)for(size_t i=0;i<f->count;++i)if(f->items[i].main)return &f->items[i];
    return NULL;
}
void art_files_free(ArtProjectFiles *f)
{
    if(!f)return;
    for(size_t i=0;i<f->count;++i)free(f->items[i].path);
    free(f->items);memset(f,0,sizeof(*f));
}
static int valid_files(const ArtProjectFiles *f)
{
    if(!f||f->count>f->capacity||f->count>2147483647u||(f->count&&!f->items))return 0;
    int main=0;
    for(size_t i=0;i<f->count;++i){
        const ArtProjectFile *it=&f->items[i];
        if(it->language<0||it->language>2||art_file_language(it->path)!=it->language||
           art_files_find(f,it->path)!=i)return 0;
        if(it->main&&(!art_file_is_executable(it->path)||++main>1))return 0;
    }
    return 1;
}
static int supported_form_layout(ArtDb *db)
{
    int n;
    return scalar(db,"SELECT count(*) FROM form WHERE id<>1",&n)&&n==0&&
        scalar(db,"SELECT count(*) FROM component WHERE form_id<>1 OR NOT EXISTS (SELECT 1 FROM form WHERE id=1)",&n)&&n==0&&
        scalar(db,"SELECT count(*) FROM binding WHERE form_id<>1 OR NOT EXISTS (SELECT 1 FROM form WHERE id=1)",&n)&&n==0;
}
static int file_exists(const char *path){FILE *f=fopen(path,"rb");if(!f)return 0;fclose(f);return 1;}
static int statement_done(ArtStmt *s,int ok){if(ok)ok=art_sql_step(s)==ARTSQL_DONE;art_sql_finish(s);return ok;}
static const char *schema=
 "PRAGMA application_id=1095910228;PRAGMA user_version=2;"
 "CREATE TABLE project(id INTEGER PRIMARY KEY CHECK(id=1),language INTEGER NOT NULL,main_path TEXT NOT NULL DEFAULT '');"
 "CREATE TABLE form(id INTEGER PRIMARY KEY,title TEXT NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,background INTEGER NOT NULL,accent INTEGER NOT NULL,button INTEGER NOT NULL,text INTEGER NOT NULL);"
 "CREATE TABLE component(form_id INTEGER NOT NULL REFERENCES form(id),ordinal INTEGER NOT NULL,id INTEGER NOT NULL,kind INTEGER NOT NULL,x INTEGER NOT NULL,y INTEGER NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,name TEXT NOT NULL,caption TEXT NOT NULL,PRIMARY KEY(form_id,id),UNIQUE(form_id,ordinal));"
 "CREATE TABLE binding(form_id INTEGER NOT NULL REFERENCES form(id),sender INTEGER NOT NULL,event_type INTEGER NOT NULL,handler TEXT NOT NULL,PRIMARY KEY(form_id,sender,event_type));"
 "CREATE TABLE project_file(path TEXT PRIMARY KEY,language INTEGER NOT NULL,ordinal INTEGER NOT NULL);";
int art_project_save_extended(const char *path,const RadForm *form,int lang,const ArtProjectFiles *files,int replace,ArtProjectSaveExtension extension,void *context)
{
    if(!path||!*path||lang<0||lang>2||(form&&!rad_form_validate(form))||!valid_files(files))return 0;
    int exists=file_exists(path);if(exists&&!replace)return 0;
    ArtDb *db=NULL;ArtStmt *s=NULL;int ok=0,transaction=0;
    if(!art_sql_open(path,1,&db))return 0;
    int version=exists?db_version(db):2;
    if(!version)goto end;
    if(!art_sql_exec(db,"BEGIN IMMEDIATE"))goto end;
    transaction=1;
    if(!exists&&!art_sql_exec(db,schema))goto end;
    if(!supported_form_layout(db))goto end;
    if(version==1&&!art_sql_exec(db,"ALTER TABLE project ADD COLUMN main_path TEXT NOT NULL DEFAULT '';ALTER TABLE project_file ADD COLUMN ordinal INTEGER NOT NULL DEFAULT 0;PRAGMA user_version=2"))goto end;
    if(!art_sql_exec(db,"DELETE FROM binding WHERE form_id=1;DELETE FROM component WHERE form_id=1;DELETE FROM form WHERE id=1;DELETE FROM project WHERE id=1;DELETE FROM project_file"))goto end;
    if(!art_sql_prepare(db,"INSERT INTO project VALUES(1,?,?)",&s))goto end;
    const ArtProjectFile *main=art_files_main(files);
    if(!statement_done(s,art_sql_int(s,1,lang)&&art_sql_text(s,2,main?main->path:""))){s=NULL;goto end;}s=NULL;
    for(size_t i=0;i<files->count;++i){
        if(!art_sql_prepare(db,"INSERT INTO project_file(path,language,ordinal) VALUES(?,?,?)",&s))goto end;
        ok=statement_done(s,art_sql_text(s,1,files->items[i].path)&&art_sql_int(s,2,files->items[i].language)&&art_sql_int(s,3,(int)i));
        s=NULL;if(!ok)goto end;
    }
    if(form){
    if(!art_sql_prepare(db,"INSERT INTO form VALUES(1,?,?,?,?,?,?,?)",&s))goto end;
    ok=art_sql_text(s,1,form->title)&&art_sql_int(s,2,form->width)&&art_sql_int(s,3,form->height)&&art_sql_int(s,4,(int)form->background)&&art_sql_int(s,5,(int)form->accent)&&art_sql_int(s,6,(int)form->button)&&art_sql_int(s,7,(int)form->text);
    ok=statement_done(s,ok);s=NULL;if(!ok)goto end;
    for(size_t i=0;i<form->count;++i){
        const RadComponent *c=&form->components[i];ok=0;
        if(!art_sql_prepare(db,"INSERT INTO component VALUES(1,?,?,?,?,?,?,?,?,?)",&s))goto end;
        ok=art_sql_int(s,1,(int)i)&&art_sql_int(s,2,(int)c->id)&&art_sql_int(s,3,c->kind)&&art_sql_int(s,4,c->x)&&art_sql_int(s,5,c->y)&&art_sql_int(s,6,c->width)&&art_sql_int(s,7,c->height)&&art_sql_text(s,8,c->name)&&art_sql_text(s,9,c->caption);
        ok=statement_done(s,ok);s=NULL;if(!ok)goto end;
    }
    for(size_t i=0;i<form->events.count;++i){
        const RadEventBinding *b=&form->events.items[i];ok=0;
        if(!art_sql_prepare(db,"INSERT INTO binding VALUES(1,?,?,?)",&s))goto end;
        ok=art_sql_int(s,1,(int)b->component_id)&&art_sql_int(s,2,b->type)&&art_sql_text(s,3,b->handler);
        ok=statement_done(s,ok);s=NULL;if(!ok)goto end;
    }
    }
    if(extension&&!extension(db,context))goto end;
    ok=art_sql_exec(db,"COMMIT");if(ok)transaction=0;
end:
    art_sql_finish(s);
    if(transaction){art_sql_exec(db,"ROLLBACK");ok=0;}
    art_sql_close(db);
    /* A failed newly created database must not appear to be a saved project. */
    if(!ok&&!exists)remove(path);
    return ok;
}
int art_project_save_full(const char *path,const RadForm *form,int lang,const ArtProjectFiles *files,int replace){
    return art_project_save_extended(path,form,lang,files,replace,NULL,NULL);
}
int art_project_load_full(const char *path,RadForm *form,int *has_form,int *language,ArtProjectFiles *files)
{
    if(!path||!form||!has_form||!language||!files)return 0;
    ArtDb *db=NULL;ArtStmt *s=NULL;RadForm f={0};ArtProjectFiles next={0};
    int ok=0,lang=-1,rc,present=0,version;char *main_path=NULL;
    if(!art_sql_open(path,0,&db)||(version=db_version(db))==0||!supported_form_layout(db))goto end;
    if(!art_sql_prepare(db,version==1?"SELECT language,'' FROM project WHERE id=1":"SELECT language,main_path FROM project WHERE id=1",&s)||art_sql_step(s)!=ARTSQL_ROW)goto end;
    lang=art_sql_col_int(s,0);
    const char *main=art_sql_col_text(s,1);
    if(lang<0||lang>2||!main)goto end;
    main_path=malloc(strlen(main)+1);if(!main_path)goto end;strcpy(main_path,main);
    art_sql_finish(s);s=NULL;
    if(!art_sql_prepare(db,version==1?"SELECT path,language FROM project_file ORDER BY path":"SELECT path,language FROM project_file ORDER BY ordinal,path",&s))goto end;
    while((rc=art_sql_step(s))==ARTSQL_ROW)
        if(!art_files_add(&next,art_sql_col_text(s,0),art_sql_col_int(s,1)))goto end;
    if(rc!=ARTSQL_DONE)goto end;
    art_sql_finish(s);s=NULL;
    if(*main_path&&!art_files_set_main(&next,art_files_find(&next,main_path)))goto end;
    if(!art_sql_prepare(db,"SELECT title,width,height,background,accent,button,text FROM form WHERE id=1",&s))goto end;
    rc=art_sql_step(s);
    if(rc==ARTSQL_DONE&&version==2){
        art_sql_finish(s);s=NULL;
        int count;
        if(!scalar(db,"SELECT count(*) FROM form",&count)||count)goto end;
        goto success;
    }
    if(rc!=ARTSQL_ROW||!rad_form_init(&f))goto end;
    present=1;
    f.width=art_sql_col_int(s,1);f.height=art_sql_col_int(s,2);
    f.background=(unsigned)art_sql_col_int(s,3);f.accent=(unsigned)art_sql_col_int(s,4);f.button=(unsigned)art_sql_col_int(s,5);f.text=(unsigned)art_sql_col_int(s,6);
    if(!rad_property_set(&f,-1,RAD_PROP_TITLE,art_sql_col_text(s,0))||!rad_form_validate(&f))goto end;
    art_sql_finish(s);s=NULL;
    if(!art_sql_prepare(db,"SELECT id,kind,x,y,width,height,name,caption FROM component WHERE form_id=1 ORDER BY ordinal",&s))goto end;
    while((rc=art_sql_step(s))==ARTSQL_ROW){
        int id=art_sql_col_int(s,0),kind=art_sql_col_int(s,1);
        if(id<100||id>0xFFFFFF||id==65535||kind<0||kind>=RAD_KIND_COUNT||!rad_form_add(&f,(RadKind)kind))goto end;
        int i=(int)f.count-1;RadComponent *c=&f.components[i];c->id=(unsigned)id;
        c->x=art_sql_col_int(s,2);c->y=art_sql_col_int(s,3);c->width=art_sql_col_int(s,4);c->height=art_sql_col_int(s,5);
        if(!rad_property_set(&f,i,RAD_PROP_NAME,art_sql_col_text(s,6))||!rad_property_set(&f,i,RAD_PROP_CAPTION,art_sql_col_text(s,7)))goto end;
    }
    if(rc!=ARTSQL_DONE)goto end;
    art_sql_finish(s);s=NULL;
    if(!art_sql_prepare(db,"SELECT sender,event_type,handler FROM binding WHERE form_id=1 ORDER BY sender,event_type",&s))goto end;
    while((rc=art_sql_step(s))==ARTSQL_ROW){
        int id=art_sql_col_int(s,0),type=art_sql_col_int(s,1);
        const char *name=art_sql_col_text(s,2);
        if(id<0||type<0||type>=RAD_EV_COUNT||!name||!*name||!rad_form_event_set(&f,(unsigned)id,(RadEventType)type,name))goto end;
    }
    if(rc!=ARTSQL_DONE||!rad_form_validate(&f))goto end;
success:
    rad_form_free(form);*form=f;memset(&f,0,sizeof(f));
    art_files_free(files);*files=next;memset(&next,0,sizeof(next));
    *has_form=present;*language=lang;ok=1;
end:
    art_sql_finish(s);art_sql_close(db);rad_form_free(&f);art_files_free(&next);free(main_path);return ok;
}


int art_project_save(const char *path,const RadForm *form,int language,int replace)
{
    ArtProjectFiles files={0};RadForm old={0};int present,lang;
    if(!form)return 0;
    if(replace&&file_exists(path)&&!art_project_load_full(path,&old,&present,&lang,&files))return 0;
    rad_form_free(&old);
    int ok=art_project_save_full(path,form,language,&files,replace);
    art_files_free(&files);return ok;
}
int art_project_load(const char *path,RadForm *form,int *language)
{
    ArtProjectFiles files={0};RadForm next={0};int present,lang;
    if(!form||!language)return 0;
    int ok=art_project_load_full(path,&next,&present,&lang,&files)&&present;
    art_files_free(&files);
    if(ok){rad_form_free(form);*form=next;*language=lang;}
    else rad_form_free(&next);
    return ok;
}
