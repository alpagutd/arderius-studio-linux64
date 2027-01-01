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

int ar_tui_init(ArTuiSession *s)
{
    memset(s,0,sizeof *s);
    s->language=2;
    return editor_init(&s->editor,"");
}
void ar_tui_free(ArTuiSession *s) { editor_free(&s->editor); }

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
int ar_tui_save(ArTuiSession *s,const char *path,int replace)
{
    if(ard_ide_running()||!path||!*path||strlen(path)>=sizeof s->path)return 0;
    int lang=language(path);
    if(lang<0)return 0;
    /* Resolve the parent once, before writing; do not silently change to a
       different directory if a relative path or symlink is used. */
    char copy[sizeof s->path];strcpy(copy,path);
    char *slash=strrchr(copy,'/');
    const char *name=slash?slash+1:copy;
    if(!*name||!strcmp(name,".")||!strcmp(name,".."))return 0;
    if(slash)*slash=0;
    char *dir=realpath(slash?(*copy?copy:"/"):".",NULL);
    if(!dir)return 0;
    char full[sizeof s->path];
    int n=snprintf(full,sizeof full,"%s/%s",dir,name);
    free(dir);
    if(n<0||(size_t)n>=sizeof full)return 0;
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
int ar_tui_start(ArTuiSession *s,int mode,const char *suite)
{
    if(ard_ide_running()||s->dirty||!s->path[0]||!art_file_is_executable(s->path))return 0;
    s->seen_stop=0;
    if(mode==AR_TUI_RUN)return ard_ide_run_file(s->language,s->path);
    if(mode==AR_TUI_DEBUG)return ard_ide_debug_file(s->language,s->path,0);
    if(mode==AR_TUI_BUILD)return s->language==2?ard_ide_check_lua(s->editor.data,s->editor.length):compiler_compile_file(s->language,s->path)==COMPILER_OK;
    return ard_ide_verify_file(s->language,s->path,mode,suite);
}
int ar_tui_poll(ArTuiSession *s)
{
    int changed=ard_ide_poll();
    const ArDebugModel *m=ard_ide_debug_model();
    if(m->state==ARD_DBG_PAUSED && m->stop_revision!=s->seen_stop){
        s->seen_stop=m->stop_revision;
        if(m->path && !strcmp(m->path,s->path) && m->line){
            s->editor.cursor=editor_line_start(&s->editor,m->line-1);
            editor_selection_clear(&s->editor);
            s->editor.preferred_column_valid=0;
        }
        changed=1;
    }
    return changed;
}
