#ifndef ARD_DEBUG_MODEL_H
#define ARD_DEBUG_MODEL_H
#include <stddef.h>
typedef enum {ARD_DBG_IDLE,ARD_DBG_RUNNING,ARD_DBG_PAUSED,ARD_DBG_EXITED} ArDebugState;
typedef struct {char *name,*value,*path;size_t line;} ArDebugRow;
typedef struct {ArDebugRow *rows;size_t count,capacity;} ArDebugList;
typedef struct {ArDebugState state;int exit_known,exit_code;char *path,*reason,*function;size_t line,revision,stop_revision,selected_frame;ArDebugList locals,stack,watches,breakpoints,trace,memory,registers,register_names,threads;} ArDebugModel;
void ar_debug_model_clear(ArDebugModel *);
void ar_debug_model_reset(ArDebugModel *);
int ar_debug_row_add(ArDebugList *,const char *,const char *,const char *,size_t);
void ar_debug_row_remove(ArDebugList *,size_t);
void ar_debug_list_clear(ArDebugList *);
int ar_debug_row_value(ArDebugRow *,const char *);
int ar_debug_model_record(ArDebugModel *,const char *);
char *ar_debug_quote(const char *);
#endif
