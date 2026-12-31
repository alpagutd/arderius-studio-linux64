#include "editor.h"
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

static size_t position_line_start(const EditorBuffer *e, size_t p)
{
    if (p > e->length) p = e->length;
    while (p > 0 && e->data[p - 1] != '\n') --p;
    return p;
}

static size_t position_line_end(const EditorBuffer *e, size_t p)
{
    if (p > e->length) p = e->length;
    while (p < e->length && e->data[p] != '\n') ++p;
    return p;
}

int editor_validate(const EditorBuffer *e)
{
    if (!e || !e->data || !e->capacity || e->capacity > EDITOR_CAPACITY) return 0;
    if (e->length >= e->capacity) return 0;
    if (e->cursor > e->length || (e->selection_active && e->selection_anchor > e->length)) return 0;
    if (e->data[e->length] != '\0') return 0;
    return 1;
}

static void reset_preferred_column(EditorBuffer *e)
{
    e->preferred_column_valid = 0;
}

void editor_selection_begin(EditorBuffer *e)
{
    e->selection_anchor = e->cursor;
    e->selection_active = 1;
}

void editor_selection_clear(EditorBuffer *e)
{
    e->selection_active = 0;
}

void editor_selection_extend(EditorBuffer *e)
{
    if (!e->selection_active)
        editor_selection_begin(e);
}

size_t editor_selection_start(const EditorBuffer *e)
{
    if (!e->selection_active || e->selection_anchor == e->cursor)
        return e->cursor;

    return e->selection_anchor < e->cursor
        ? e->selection_anchor : e->cursor;
}

size_t editor_selection_end(const EditorBuffer *e)
{
    if (!e->selection_active || e->selection_anchor == e->cursor)
        return e->cursor;

    return e->selection_anchor > e->cursor
        ? e->selection_anchor : e->cursor;
}

int editor_selection_delete(EditorBuffer *e)
{
    size_t start, end, count;

    if (!e->selection_active || e->selection_anchor == e->cursor)
        return 0;

    start = editor_selection_start(e);
    end = editor_selection_end(e);
    count = end - start;

    memmove(e->data + start, e->data + end,
            e->length - end + 1);

    e->length -= count;
    e->cursor = start;
    editor_selection_clear(e);
    reset_preferred_column(e);
    return 1;
}

static int editor_reserve(EditorBuffer *e,size_t need)
{
    if(!e||!need||need>EDITOR_CAPACITY)return 0;
    if(need<=e->capacity)return 1;
    size_t capacity=e->capacity?e->capacity:1024;
    while(capacity<need)capacity*=2;
    char *data=realloc(e->data,capacity);
    if(!data)return 0;
    e->data=data;e->capacity=capacity;return 1;
}
int editor_init(EditorBuffer *e, const char *text)
{
    size_t n=text?strlen(text):0;
    if(n>=EDITOR_CAPACITY||!editor_reserve(e,n+1))return 0;
    if(n)memmove(e->data,text,n);
    e->data[n]=0;
    e->length=n;e->cursor=0;e->preferred_column=0;e->preferred_column_valid=0;
    e->selection_anchor=0;e->selection_active=0;
    editor_history_reset(e);
    /* Drop unused capacity on loading a substantially smaller document. */
    size_t cap=1024;
    while(cap<n+1)cap*=2;
    if(cap<e->capacity/2){
        char *data=realloc(e->data,cap);
        if(data){e->data=data;e->capacity=cap;}
    }
    return 1;
}
void editor_free(EditorBuffer *e)
{
    if(!e)return;
    editor_history_reset(e);free(e->data);memset(e,0,sizeof(*e));
}
int editor_insert_text(EditorBuffer *e,const char *text)
{
    if(!text||!editor_validate(e))return 0;
    size_t n=strlen(text);
    size_t selected=editor_selection_end(e)-editor_selection_start(e);
    size_t base=e->length-selected;
    if(n>=EDITOR_CAPACITY-base)return 0;
    char *copy=NULL;
    /* Insertion may reference the document itself. Preserve it across growth/move. */
    uintptr_t address=(uintptr_t)text,first=(uintptr_t)e->data;
    if(address>=first&&address-first<e->capacity&&n){
        copy=malloc(n+1);if(!copy)return 0;memcpy(copy,text,n+1);text=copy;
    }
    if(!editor_reserve(e,base+n+1)){free(copy);return 0;}
    if(selected)editor_selection_delete(e);
    else editor_selection_clear(e);
    if(!n){free(copy);return 1;}
    memmove(e->data+e->cursor+n,e->data+e->cursor,e->length-e->cursor+1);
    memcpy(e->data+e->cursor,text,n);free(copy);
    e->cursor+=n;e->length+=n;reset_preferred_column(e);
    return 1;
}

int editor_insert(EditorBuffer *e, char ch)
{
    char text[2] = { ch, '\0' };
    return editor_insert_text(e, text);
}

int editor_backspace(EditorBuffer *e)
{
    if (editor_selection_delete(e)) return 1;
    if (e->cursor == 0) return 0;

    memmove(e->data + e->cursor - 1,
            e->data + e->cursor,
            e->length - e->cursor + 1);

    --e->cursor;
    --e->length;
    reset_preferred_column(e);
    return 1;
}

int editor_delete(EditorBuffer *e)
{
    if (editor_selection_delete(e)) return 1;
    if (e->cursor >= e->length) return 0;

    memmove(e->data + e->cursor,
            e->data + e->cursor + 1,
            e->length - e->cursor);

    --e->length;
    reset_preferred_column(e);
    return 1;
}

void editor_left(EditorBuffer *e)
{
    if (e->cursor > 0) --e->cursor;
    reset_preferred_column(e);
}

void editor_right(EditorBuffer *e)
{
    if (e->cursor < e->length) ++e->cursor;
    reset_preferred_column(e);
}

void editor_home(EditorBuffer *e)
{
    e->cursor = position_line_start(e, e->cursor);
    reset_preferred_column(e);
}

void editor_end(EditorBuffer *e)
{
    e->cursor = position_line_end(e, e->cursor);
    reset_preferred_column(e);
}

size_t editor_line_count(const EditorBuffer *e)
{
    size_t count = 1;
    for (size_t i = 0; i < e->length; ++i)
        if (e->data[i] == '\n') ++count;
    return count;
}

size_t editor_current_line(const EditorBuffer *e)
{
    size_t line = 0;
    size_t p = e->cursor < e->length ? e->cursor : e->length;

    for (size_t i = 0; i < p; ++i)
        if (e->data[i] == '\n') ++line;

    return line;
}

size_t editor_current_column(const EditorBuffer *e)
{
    return e->cursor - position_line_start(e, e->cursor);
}

size_t editor_line_start(const EditorBuffer *e, size_t line)
{
    size_t current = 0;

    if (line == 0) return 0;

    for (size_t i = 0; i < e->length; ++i) {
        if (e->data[i] == '\n' && ++current == line)
            return i + 1;
    }

    return e->length;
}

size_t editor_line_end(const EditorBuffer *e, size_t line)
{
    size_t start = editor_line_start(e, line);
    return position_line_end(e, start);
}

void editor_up(EditorBuffer *e)
{
    size_t start = position_line_start(e, e->cursor);
    size_t column = e->preferred_column_valid
        ? e->preferred_column
        : e->cursor - start;

    if (start == 0) return;

    size_t previous_end = start - 1;
    size_t previous_start = position_line_start(e, previous_end);
    size_t previous_length = previous_end - previous_start;

    e->preferred_column = column;
    e->preferred_column_valid = 1;
    e->cursor = previous_start +
        (column < previous_length ? column : previous_length);
}

void editor_down(EditorBuffer *e)
{
    size_t start = position_line_start(e, e->cursor);
    size_t column = e->preferred_column_valid
        ? e->preferred_column
        : e->cursor - start;
    size_t end = position_line_end(e, e->cursor);

    if (end >= e->length) return;

    size_t next_start = end + 1;
    size_t next_end = position_line_end(e, next_start);
    size_t next_length = next_end - next_start;

    e->preferred_column = column;
    e->preferred_column_valid = 1;
    e->cursor = next_start +
        (column < next_length ? column : next_length);
}


#define EDITOR_HISTORY_LIMIT 64
#define EDITOR_HISTORY_BUDGET (1024u * 1024u) /* per undo/redo stack */
typedef struct {
    char *data;
    size_t length,cursor,selection_anchor;
    int selection_active;
} EditorSnapshot;
static EditorSnapshot undo_history[EDITOR_HISTORY_LIMIT],redo_history[EDITOR_HISTORY_LIMIT];
static unsigned undo_count,redo_count;
static void history_clear(EditorSnapshot *stack,unsigned *count)
{
    while(*count)free(stack[--*count].data);
}
static int history_push(EditorSnapshot *stack,unsigned *count,const EditorBuffer *e)
{
    size_t bytes=0;
    for(unsigned i=0;i<*count;++i)bytes+=stack[i].length+1;
    while(*count&&(*count==EDITOR_HISTORY_LIMIT||bytes+e->length+1>EDITOR_HISTORY_BUDGET)){
        bytes-=stack[0].length+1;free(stack[0].data);
        memmove(stack,stack+1,(--*count)*sizeof(*stack));
    }
    char *data=malloc(e->length+1);
    if(!data)return 0;
    memcpy(data,e->data,e->length+1);
    stack[(*count)++]=(EditorSnapshot){data,e->length,e->cursor,e->selection_anchor,e->selection_active};
    return 1;
}
static int history_move(EditorBuffer *e,EditorSnapshot *from,unsigned *from_count,
                        EditorSnapshot *to,unsigned *to_count)
{
    if(!e||!*from_count)return 0;
    EditorSnapshot *s=&from[*from_count-1];
    if(!editor_reserve(e,s->length+1)||!history_push(to,to_count,e))return 0;
    memcpy(e->data,s->data,s->length+1);
    e->length=s->length;e->cursor=s->cursor;e->selection_anchor=s->selection_anchor;
    e->selection_active=s->selection_active;e->preferred_column=0;e->preferred_column_valid=0;
    free(s->data);--*from_count;return 1;
}
void editor_history_reset(const EditorBuffer *e)
{
    (void)e;history_clear(undo_history,&undo_count);history_clear(redo_history,&redo_count);
}
void editor_history_begin(const EditorBuffer *e)
{
    if(!e||!e->data)return;
    history_clear(redo_history,&redo_count);
    if(!history_push(undo_history,&undo_count,e))history_clear(undo_history,&undo_count);
}
int editor_undo(EditorBuffer *e){return history_move(e,undo_history,&undo_count,redo_history,&redo_count);}
int editor_redo(EditorBuffer *e){return history_move(e,redo_history,&redo_count,undo_history,&undo_count);}
