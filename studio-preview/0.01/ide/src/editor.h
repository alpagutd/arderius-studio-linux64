#ifndef IDE_EDITOR_H
#define IDE_EDITOR_H

#include <stddef.h>

#define EDITOR_CAPACITY (1024u * 1024u) /* source file guard, not preallocated */

typedef struct {
    char *data;
    size_t capacity;
    size_t length;
    size_t cursor;
    size_t preferred_column;
    int preferred_column_valid;
    size_t selection_anchor;
    int selection_active;
} EditorBuffer;

/* Initialize with {0}; failed load preserves previous data. */
int editor_init(EditorBuffer *, const char *);
void editor_free(EditorBuffer *);
/* Prepare capacity without changing contents, cursor or history. */
int editor_reserve(EditorBuffer *,size_t);
int editor_validate(const EditorBuffer *);
int editor_insert(EditorBuffer *, char);
int editor_insert_text(EditorBuffer *, const char *);
int editor_backspace(EditorBuffer *);
int editor_delete(EditorBuffer *);

void editor_selection_begin(EditorBuffer *);
void editor_selection_clear(EditorBuffer *);
void editor_selection_extend(EditorBuffer *);
size_t editor_selection_start(const EditorBuffer *);
size_t editor_selection_end(const EditorBuffer *);
int editor_selection_delete(EditorBuffer *);

void editor_left(EditorBuffer *);
void editor_right(EditorBuffer *);
void editor_home(EditorBuffer *);
void editor_end(EditorBuffer *);
void editor_up(EditorBuffer *);
void editor_down(EditorBuffer *);

size_t editor_line_count(const EditorBuffer *);
size_t editor_current_line(const EditorBuffer *);
size_t editor_current_column(const EditorBuffer *);
size_t editor_line_start(const EditorBuffer *, size_t);
size_t editor_line_end(const EditorBuffer *, size_t);

void editor_history_reset(const EditorBuffer *);
void editor_history_begin(const EditorBuffer *);
int editor_undo(EditorBuffer *);
int editor_redo(EditorBuffer *);


#endif
