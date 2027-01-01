#ifndef ARD_TUI_SESSION_H
#define ARD_TUI_SESSION_H
#include <limits.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#include "../../../studio-preview/0.01/ide/src/editor.h"
#include "../ide_host.h"
#include "../../../studio-preview/0.01/ide/src/sql/project.h"
/* One editable source at a time, plus the shared SQLite project registry.
   This session owns no UI or third-party library state. */
typedef struct {
    EditorBuffer editor;
    char path[4096];
    int language, dirty;
    size_t seen_stop;
    ArtProjectFiles files;
    RadForm form; /* retained unchanged until the terminal RAD workspace exists */
    char project_path[4096];
    int project_active,project_dirty,project_language,has_form;
    size_t project_selected;
} ArTuiSession;
int ar_tui_init(ArTuiSession *);
void ar_tui_free(ArTuiSession *);
int ar_tui_new(ArTuiSession *,int language,int discard);
int ar_tui_open(ArTuiSession *,const char *path,int discard);
int ar_tui_save(ArTuiSession *,const char *path,int replace);
int ar_tui_insert(ArTuiSession *,const char *text);
int ar_tui_erase(ArTuiSession *,int backward);
int ar_tui_history(ArTuiSession *,int redo);
int ar_tui_start(ArTuiSession *,int mode,const char *suite);
int ar_tui_poll(ArTuiSession *);
int ar_tui_project_new(ArTuiSession *,int language,int discard);
int ar_tui_project_open(ArTuiSession *,const char *path,int discard);
int ar_tui_project_save(ArTuiSession *,const char *path);
int ar_tui_project_close(ArTuiSession *,int discard);
int ar_tui_project_add(ArTuiSession *,const char *path);
int ar_tui_project_select(ArTuiSession *,size_t index,int discard);
int ar_tui_project_remove(ArTuiSession *,size_t index);
int ar_tui_project_main(ArTuiSession *,size_t index);
int ar_tui_breakpoint(ArTuiSession *,size_t line);
int ar_tui_condition(ArTuiSession *,size_t line,const char *condition);
int ar_tui_watch(ArTuiSession *,const char *expression);
void ar_tui_watch_clear(ArTuiSession *);
/* Zero normal run; -1 compile, -2 debug; positive ARD_VERIFY_* mode. */
enum { AR_TUI_RUN=0, AR_TUI_BUILD=-1, AR_TUI_DEBUG=-2 };
#ifdef __cplusplus
}
#endif
#endif
