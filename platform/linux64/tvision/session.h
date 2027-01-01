#ifndef ARD_TUI_SESSION_H
#define ARD_TUI_SESSION_H
#include <limits.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#include "../../../studio-preview/0.01/ide/src/editor.h"
#include "../ide_host.h"
/* A single source document, sharing the Studio editor, source I/O and debug
   host. This session owns no UI or third-party library state. */
typedef struct {
    EditorBuffer editor;
    char path[4096];
    int language, dirty;
    size_t seen_stop;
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
/* Zero normal run; -1 compile, -2 debug; positive ARD_VERIFY_* mode. */
enum { AR_TUI_RUN=0, AR_TUI_BUILD=-1, AR_TUI_DEBUG=-2 };
#ifdef __cplusplus
}
#endif
#endif
