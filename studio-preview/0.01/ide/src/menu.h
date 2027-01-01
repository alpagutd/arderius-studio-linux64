#ifndef ARTCRAFT_MENU_H
#define ARTCRAFT_MENU_H

#include <stddef.h>

enum {
    ACT_NEW = 1,
    ACT_OPEN,
    ACT_SAVE,
    ACT_SAVE_AS,
    ACT_CLOSE,
    ACT_EXIT,

    ACT_UNDO,
    ACT_REDO,
    ACT_CUT,
    ACT_COPY,
    ACT_PASTE,
    ACT_SELECT_ALL,
    ACT_FIND,

    ACT_PROJECT,
    ACT_EDITOR,
    ACT_STATUS_BAR,

    ACT_COMPILE,
    ACT_RUN,
    ACT_BUILD_ALL,

    ACT_OPTIONS,
    ACT_SETTINGS,
    ACT_ABOUT,

    ACT_FORM_NEW,
    ACT_FORM_PROPERTIES,
    ACT_FORM_PREVIEW,

    ACT_LANG_PASCAL,
    ACT_LANG_C,
    ACT_LANG_LUA,
    ACT_FORM_GENERATE,
    ACT_FORM_OPEN,
    ACT_FORM_SAVE,
    ACT_FORM_SAVE_AS,
    ACT_FORM_CLOSE,
    ACT_VIEW_INSPECTOR,
    ACT_COMPONENT_PROPERTIES,
    ACT_COMPONENT_DELETE,

    ACT_FORM_EVENTS,
    ACT_COMPONENT_EVENTS,
    ACT_SOURCE_DISCARD,

    ACT_WIZARD, ACT_WIZARD_APPLY,
    ACT_PROJECT_OPEN, ACT_PROJECT_SAVE, ACT_PROJECT_SAVE_AS,
    ACT_PROJECT_NEW, ACT_PROJECT_CLOSE, ACT_PROJECT_ADD, ACT_PROJECT_REMOVE,
    ACT_PROJECT_MAIN, ACT_PROJECT_OPEN_SELECTED, ACT_BUILD_MAIN,

    ACT_TOOLCHAIN_RESCAN,
    ACT_DELETE_TEXT, ACT_REPLACE_TEXT, ACT_GOTO_LINE, ACT_INDENT_LINE, ACT_UNINDENT_LINE,
    ACT_TOGGLE_NUMBERS, ACT_TOGGLE_SYNTAX, ACT_BUILD_MESSAGES, ACT_STOP_BUILD,
    ACT_SQL_WORKSPACE, ACT_SQL_NEW, ACT_SQL_OPEN, ACT_SQL_CLOSE, ACT_SQL_EDIT, ACT_SQL_RUN, ACT_SQL_TABLES, ACT_SQL_FIELDS, ACT_COMPONENT_BASE = 100,
    ACT_RAD_ALIGN_LEFT=200,ACT_RAD_ALIGN_RIGHT,ACT_RAD_ALIGN_TOP,ACT_RAD_ALIGN_BOTTOM,ACT_RAD_ALIGN_HCENTER,ACT_RAD_ALIGN_VCENTER,ACT_RAD_FRONT,ACT_RAD_BACK,ACT_RAD_DUPLICATE, ACT_CODE_COMPLETE=220, ACT_DOCUMENT_SYMBOLS, ACT_PROFILE_RELEASE, ACT_PROFILE_DEBUG, ACT_DEBUG_START, ACT_DEBUG_CONTINUE, ACT_DEBUG_STEP, ACT_DEBUG_NEXT, ACT_DEBUG_LOCALS, ACT_DEBUG_STACK, ACT_DEBUG_INTERRUPT, ACT_DEBUG_END, ACT_DEBUG_FINISH, ACT_DEBUG_START_BREAKS, ACT_DEBUG_TOGGLE, ACT_DEBUG_CONDITION, ACT_DEBUG_WATCH_ADD, ACT_DEBUG_WATCH_CLEAR, ACT_DEBUG_PANEL, ACT_DEBUG_TRACE, ACT_DEBUG_MEMORY, ACT_DEBUG_REGISTERS, ACT_DEBUG_THREADS, ACT_DEBUG_REPORT, ACT_VERIFY_MEASURE, ACT_VERIFY_MEMORY, ACT_VERIFY_VALGRIND, ACT_VERIFY_COVERAGE, ACT_VERIFY_PROFILE, ACT_VERIFY_TEST, ACT_VERIFY_TEMPLATE, ACT_VERIFY_TRACE, ACT_DEBUG_CATCH,
    ACT_GIT_STATUS, ACT_GIT_BRANCHES, ACT_GIT_DIFF, ACT_GIT_STAGED, ACT_GIT_HISTORY
};

typedef struct MenuItem MenuItem;

struct MenuItem {
    const char *label;
    int action;
    const MenuItem *children;
    size_t child_count;
};

typedef struct {
    const char *label;
    const MenuItem *items;
    size_t count;
} MenuGroup;

typedef struct {
    int x;
    int y;
    int w;
    int h;
} MenuRect;

typedef struct {
    const MenuItem *items;
    size_t count;

    MenuRect bounds;

    int hover;
    int child_row;
} MenuLevel;

#define MENU_MAX_DEPTH 4

typedef struct {
    int top;
    int depth;
    MenuLevel levels[MENU_MAX_DEPTH];
} MenuState;

#define MENU_STATE_INIT { .top = -1 }

typedef int (*MenuActionEnabled)(int action);

size_t menu_group_count(void);

const MenuGroup *menu_group(size_t index);

MenuRect menu_header_rect(size_t index);

MenuRect menu_row_rect(
    const MenuLevel *level,
    size_t index
);

int menu_top_at(int x, int y);

int menu_item_enabled(
    const MenuItem *item,
    MenuActionEnabled enabled
);

void menu_reset(MenuState *state);

int menu_handle_mouse(
    MenuState *state,
    int x,
    int y,
    int pressed,
    MenuActionEnabled enabled,
    int *action
);

#endif
