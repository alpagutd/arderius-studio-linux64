#define _XOPEN_SOURCE 700
#include "session.h"
#include "../../../studio-preview/0.01/ide/src/sourcefile.h"
#include "../../../studio-preview/0.01/ide/src/compiler.h"
#include "../../../studio-preview/0.01/ide/src/sql/project.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdint.h>

int ar_tui_init(ArTuiSession *s)
{
    memset(s,0,sizeof *s);
    s->language=2;s->project_selected=SIZE_MAX;
    return editor_init(&s->editor,"");
}
void ar_tui_free(ArTuiSession *s)
{
    art_files_free(&s->files);rad_form_free(&s->form);editor_free(&s->editor);
}

static int can_switch(const ArTuiSession *s,int discard)
{
    return !ard_ide_running() && (!s->dirty || discard);
}
static int language(const char *path)
{
    int lang=art_file_language(path);
    return lang>=0 && lang<=2 ? lang : -1;
}
int ar_tui_new(ArTuiSession *s,int lang,int discard)
{
    if(lang<0 || lang>2 || !can_switch(s,discard))return 0;
    if(!editor_init(&s->editor,""))return 0;
    s->path[0]=0;s->language=lang;s->dirty=0;s->seen_stop=0;
    return 1;
}
int ar_tui_open(ArTuiSession *s,const char *path,int discard)
{
    struct stat st;
    if(!can_switch(s,discard)||!path||stat(path,&st)||!S_ISREG(st.st_mode))return 0;
    int lang=language(path);
    char *abs=realpath(path,NULL);
    if(lang<0 || !abs || strlen(abs)>=sizeof s->path){free(abs);return 0;}
    char *text=sourcefile_read(abs,EDITOR_CAPACITY);
    int ok=text && editor_init(&s->editor,text);
    if(ok){strcpy(s->path,abs);s->language=lang;s->dirty=0;s->seen_stop=0;}
    free(text);free(abs);return ok;
}
static int destination(const char *path,char *full,size_t cap)
{
    if(!path||!*path||strlen(path)>=4096)return 0;
    char copy[4096];strcpy(copy,path);
    char *slash=strrchr(copy,'/');
    const char *name=slash?slash+1:copy;
    if(!*name||!strcmp(name,".")||!strcmp(name,".."))return 0;
    if(slash)*slash=0;
    char *dir=realpath(slash?(*copy?copy:"/"):".",NULL);
    if(!dir)return 0;
    int n=snprintf(full,cap,"%s%s%s",dir,!strcmp(dir,"/")?"":"/",name);
    free(dir);
    if(n<0||(size_t)n>=cap)return 0;
    struct stat st;
    return lstat(full,&st)!=0||S_ISREG(st.st_mode);
}
int ar_tui_save(ArTuiSession *s,const char *path,int replace)
{
    if(ard_ide_running()||!path||!*path)return 0;
    int lang=language(path);
    if(lang<0)return 0;
    char full[sizeof s->path];
    if(!destination(path,full,sizeof full))return 0;
    int ok=sourcefile_write(full,s->editor.data,s->editor.length,replace);
    if(ok==1){strcpy(s->path,full);s->language=lang;s->dirty=0;}
    return ok;
}
int ar_tui_insert(ArTuiSession *s,const char *text)
{
    if(ard_ide_running()||!text||!*text)return 0;
    editor_history_begin(&s->editor);
    if(!editor_insert_text(&s->editor,text))return 0;
    s->dirty=1;return 1;
}
int ar_tui_erase(ArTuiSession *s,int backward)
{
    if(ard_ide_running())return 0;
    editor_history_begin(&s->editor);
    if(!(backward?editor_backspace(&s->editor):editor_delete(&s->editor)))return 0;
    s->dirty=1;return 1;
}
int ar_tui_history(ArTuiSession *s,int redo)
{
    if(ard_ide_running())return 0;
    if(!(redo?editor_redo(&s->editor):editor_undo(&s->editor)))return 0;
    s->dirty=1;return 1;
}
static void clear_project(ArTuiSession *s)
{
    art_files_free(&s->files);rad_form_free(&s->form);
    s->project_path[0]=0;s->project_active=s->project_dirty=s->has_form=0;
    s->project_selected=SIZE_MAX;ard_ide_debug_project_clear();
}
static int project_switch(const ArTuiSession *s,int discard)
{
    return can_switch(s,discard)&&(!s->project_dirty||discard);
}
/* Existing X11 files may use cwd-relative paths. Prefer the project directory,
   then the legacy cwd if that file exists. On save, absolute references keep
   their meaning even when Save As moves the database. Missing files survive. */
static char *resolve_file(const char *project,const char *path)
{
    if(!path||!*path)return NULL;
    if(*path=='/'){char *r=realpath(path,NULL);return r?r:strdup(path);}
    const char *slash=strrchr(project,'/');
    size_t dir=slash?(size_t)(slash-project):0,n=strlen(path);
    if(dir>SIZE_MAX-n-2)return NULL;
    char *candidate=malloc(dir+n+2);
    if(!candidate)return NULL;
    memcpy(candidate,project,dir);candidate[dir]='/';memcpy(candidate+dir+1,path,n+1);
    char *actual=realpath(candidate,NULL);
    if(!actual)actual=realpath(path,NULL);
    if(actual){free(candidate);return actual;}
    return candidate;
}
int ar_tui_project_new(ArTuiSession *s,int lang,int discard)
{
    if(!project_switch(s,discard)||!ar_tui_new(s,lang,discard))return 0;
    clear_project(s);s->project_active=s->project_dirty=1;s->project_language=lang;return 1;
}
int ar_tui_project_close(ArTuiSession *s,int discard)
{
    if(!project_switch(s,discard)||!ar_tui_new(s,s->language,discard))return 0;
    clear_project(s);return 1;
}
int ar_tui_project_open(ArTuiSession *s,const char *path,int discard)
{
    if(!project_switch(s,discard)||!path)return 0;
    struct stat st;
    if(stat(path,&st)||!S_ISREG(st.st_mode))return 0;
    char *absolute=realpath(path,NULL);
    if(!absolute||strlen(absolute)>=sizeof s->project_path){free(absolute);return 0;}
    ArtProjectFiles loaded={0},next={0};RadForm form={0};int lang=0,present=0,ok=0;
    char *text=NULL;
    if(!art_project_load_full(absolute,&form,&present,&lang,&loaded))goto done;
    for(size_t i=0;i<loaded.count;i++){
        char *resolved=resolve_file(absolute,loaded.items[i].path);
        int added=resolved&&art_files_add(&next,resolved,loaded.items[i].language);
        free(resolved);if(!added)goto done;
        if(loaded.items[i].main&&!art_files_set_main(&next,i))goto done;
    }
    const ArtProjectFile *main=art_files_main(&next);
    if(main&&!stat(main->path,&st)&&S_ISREG(st.st_mode))text=sourcefile_read(main->path,EDITOR_CAPACITY);
    /* Reserve before the debugger transaction, without changing current
       text/history. After successful load, editor_init cannot need growth. */
    if(!editor_reserve(&s->editor,text?strlen(text)+1:1))goto done;
    /* Invalid debugger settings must not replace the current project. */
    if(!ard_ide_debug_project_load(absolute))goto done;
    /* Read the next buffer before swapping model ownership. Missing main
       source does not prevent opening the project and its remaining files. */
    if(!editor_init(&s->editor,text?text:""))goto done;
    art_files_free(&s->files);rad_form_free(&s->form);
    s->files=next;memset(&next,0,sizeof next);s->form=form;memset(&form,0,sizeof form);
    s->project_active=1;s->project_dirty=0;s->project_language=lang;s->has_form=present;
    strcpy(s->project_path,absolute);s->seen_stop=0;s->path[0]=0;s->dirty=0;s->language=lang;
    s->project_selected=s->files.count?0:SIZE_MAX;
    main=art_files_main(&s->files);
    if(main){s->project_selected=(size_t)(main-s->files.items);
        if(text&&strlen(main->path)<sizeof s->path){strcpy(s->path,main->path);s->language=main->language;}}
    ok=1;
done:
    free(text);free(absolute);art_files_free(&loaded);art_files_free(&next);rad_form_free(&form);return ok;
}
int ar_tui_project_save(ArTuiSession *s,const char *path)
{
    if(!s->project_active||ard_ide_running())return 0;
    char full[sizeof s->project_path];
    if(!destination(path,full,sizeof full))return 0;
    int replace=s->project_path[0]&&!strcmp(full,s->project_path);
    if(!art_project_save_extended(full,s->has_form?&s->form:NULL,s->project_language,&s->files,replace,ard_ide_debug_project_save,NULL))return 0;
    strcpy(s->project_path,full);s->project_dirty=0;return 1;
}
int ar_tui_project_add(ArTuiSession *s,const char *path)
{
    struct stat st;
    if(!s->project_active||ard_ide_running()||!path||stat(path,&st)||!S_ISREG(st.st_mode))return 0;
    char *abs=realpath(path,NULL);if(!abs)return 0;
    int lang=language(abs);
    if(lang<0){free(abs);return 0;}
    size_t i=art_files_find(&s->files,abs);
    if(i!=SIZE_MAX){s->project_selected=i;free(abs);return 1;}
    char *text=sourcefile_read(abs,EDITOR_CAPACITY);
    if(!text){free(abs);return 0;}free(text);
    int ok=art_files_add(&s->files,abs,lang);
    if(ok){
        s->project_selected=s->files.count-1;s->project_dirty=1;
        if(!art_files_main(&s->files)&&art_file_is_executable(abs))art_files_set_main(&s->files,s->project_selected);
    }
    free(abs);return ok;
}
int ar_tui_project_select(ArTuiSession *s,size_t i,int discard)
{
    if(!s->project_active||i>=s->files.count)return 0;
    if(!strcmp(s->path,s->files.items[i].path)){s->project_selected=i;return 1;}
    if(!ar_tui_open(s,s->files.items[i].path,discard))return 0;
    s->project_selected=i;return 1;
}
int ar_tui_project_remove(ArTuiSession *s,size_t i)
{
    if(!s->project_active||ard_ide_running()||!art_files_remove(&s->files,i))return 0;
    s->project_dirty=1;s->project_selected=s->files.count?(i<s->files.count?i:s->files.count-1):SIZE_MAX;
    return 1; /* external source file is never deleted */
}
int ar_tui_project_main(ArTuiSession *s,size_t i)
{
    if(!s->project_active||ard_ide_running()||!art_files_set_main(&s->files,i))return 0;
    s->project_dirty=1;s->project_selected=i;return 1;
}
int ar_tui_breakpoint(ArTuiSession *s,size_t line)
{
    int ok=!s->dirty&&s->path[0]&&ard_ide_breakpoint_toggle(s->path,line);
    if(ok&&s->project_active)s->project_dirty=1;return ok;
}
int ar_tui_condition(ArTuiSession *s,size_t line,const char *condition)
{
    int ok=s->language!=2&&!s->dirty&&s->path[0]&&ard_ide_breakpoint_condition(s->path,line,condition);
    if(ok&&s->project_active)s->project_dirty=1;return ok;
}
int ar_tui_watch(ArTuiSession *s,const char *expression)
{
    int ok=ard_ide_watch_add(expression);
    if(ok&&s->project_active)s->project_dirty=1;return ok;
}
void ar_tui_watch_clear(ArTuiSession *s)
{
    if(ard_ide_debug_model()->watches.count&&s->project_active)s->project_dirty=1;
    ard_ide_watch_clear();
}
int ar_tui_start(ArTuiSession *s,int mode,const char *suite)
{
    if(ard_ide_running()||s->dirty)return 0;
    const char *path=s->path;int lang=s->language;
    if(s->project_active){
        const ArtProjectFile *main=art_files_main(&s->files);
        if(!main)return 0;path=main->path;lang=main->language;
    }
    if(!*path||!art_file_is_executable(path))return 0;
    s->seen_stop=0;
    if(mode==AR_TUI_RUN)return ard_ide_run_file(lang,path);
    if(mode==AR_TUI_DEBUG)return ard_ide_debug_file(lang,path,0);
    if(mode==AR_TUI_BUILD){
        if(lang!=2)return compiler_compile_file(lang,path)==COMPILER_OK;
        char *text=sourcefile_read(path,EDITOR_CAPACITY);
        int ok=text&&ard_ide_check_lua(text,strlen(text));free(text);return ok;
    }
    return ard_ide_verify_file(lang,path,mode,suite);
}
int ar_tui_poll(ArTuiSession *s)
{
    int changed=ard_ide_poll();
    const ArDebugModel *m=ard_ide_debug_model();
    if(m->state==ARD_DBG_PAUSED && m->stop_revision!=s->seen_stop){
        s->seen_stop=m->stop_revision;
        /* Read-only navigation while paused, only to registered project
           sources. Never replace an unsaved source or an unrelated file. */
        if(s->project_active&&!s->dirty&&m->path&&strcmp(m->path,s->path)){
            size_t i=art_files_find(&s->files,m->path);
            if(i!=SIZE_MAX&&strlen(s->files.items[i].path)<sizeof s->path){
                struct stat st;
                char *text=!stat(s->files.items[i].path,&st)&&S_ISREG(st.st_mode)?
                    sourcefile_read(s->files.items[i].path,EDITOR_CAPACITY):NULL;
                if(text&&editor_init(&s->editor,text)){
                    strcpy(s->path,s->files.items[i].path);s->language=s->files.items[i].language;s->project_selected=i;
                }
                free(text);
            }
        }
        if(m->path && !strcmp(m->path,s->path) && m->line){
            s->editor.cursor=editor_line_start(&s->editor,m->line-1);
            editor_selection_clear(&s->editor);s->editor.preferred_column_valid=0;
        }
        changed=1;
    }
    return changed;
}
