#include "menu.h"
#include "components/component.h"

#include <string.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

#define ITEM(label, action) \
    {label, action, NULL, 0}

#define DISABLED(label) \
    {label, 0, NULL, 0}

#define SEPARATOR \
    {NULL, 0, NULL, 0}

#define SUBMENU(label, table) \
    {label, 0, table, COUNT(table)}

#define VIEW_WIDTH 800
#define VIEW_HEIGHT 560

#define BAR_Y 24
#define BAR_HEIGHT 25
#define ROW_HEIGHT 20
#define SEPARATOR_HEIGHT 8
#define PANEL_PADDING 3

/* =========================================================
 * SECOND LEVEL MENUS
 * ========================================================= */

static const MenuItem language_items[] = {
    ITEM("Pascal", ACT_LANG_PASCAL),
    ITEM("C", ACT_LANG_C),
    ITEM("Lua", ACT_LANG_LUA)
};

static const MenuItem standard_components[] = {
    ITEM("Label", ACT_COMPONENT_BASE + COMPONENT_LABEL),
    ITEM("Button", ACT_COMPONENT_BASE + COMPONENT_BUTTON),
    ITEM("Edit", ACT_COMPONENT_BASE + COMPONENT_EDIT),
    ITEM("Memo", ACT_COMPONENT_BASE + COMPONENT_MEMO),
    ITEM("CheckBox", ACT_COMPONENT_BASE + COMPONENT_CHECKBOX),
    ITEM("RadioButton",
         ACT_COMPONENT_BASE + COMPONENT_RADIOBUTTON)
};

static const MenuItem list_components[] = {
    ITEM("ListBox", ACT_COMPONENT_BASE + COMPONENT_LISTBOX),
    ITEM("ComboBox", ACT_COMPONENT_BASE + COMPONENT_COMBOBOX)
};

static const MenuItem container_components[] = {
    ITEM("Panel", ACT_COMPONENT_BASE + COMPONENT_PANEL),
    DISABLED("GroupBox"),
    DISABLED("TabControl")
};

static const MenuItem align_items[] = {
#ifdef ARD_LINUX_IDE
    ITEM("Left of Form",ACT_RAD_ALIGN_LEFT), ITEM("Right of Form",ACT_RAD_ALIGN_RIGHT),
    ITEM("Top of Form",ACT_RAD_ALIGN_TOP), ITEM("Bottom of Form",ACT_RAD_ALIGN_BOTTOM),
    ITEM("Center Horizontally",ACT_RAD_ALIGN_HCENTER), ITEM("Center Vertically",ACT_RAD_ALIGN_VCENTER)
#else
    DISABLED("Left"),DISABLED("Right"),DISABLED("Top"),DISABLED("Bottom"),DISABLED("Center Horizontally"),DISABLED("Center Vertically")
#endif
};
static const MenuItem order_items[] = {
#ifdef ARD_LINUX_IDE
    ITEM("Bring to Front",ACT_RAD_FRONT), ITEM("Send to Back",ACT_RAD_BACK)
#else
    DISABLED("Bring to Front"),DISABLED("Send to Back")
#endif
};

/* =========================================================
 * MAIN MENUS
 * ========================================================= */

static const MenuItem file_items[] = {
    ITEM("New File", ACT_NEW),
    ITEM("Open File...", ACT_OPEN),
    DISABLED("Recent Files"),

    SEPARATOR,

    ITEM("Save", ACT_SAVE),
    ITEM("Save As...", ACT_SAVE_AS),
    DISABLED("Save All"),
    ITEM("Discard Changes", ACT_SOURCE_DISCARD),

    SEPARATOR,

    ITEM("Close File", ACT_CLOSE),
    DISABLED("Close All"),
    ITEM("Exit", ACT_EXIT)
};

static const MenuItem edit_items[] = {
    ITEM("Undo", ACT_UNDO),
    ITEM("Redo", ACT_REDO),

    SEPARATOR,

    ITEM("Cut", ACT_CUT),
    ITEM("Copy", ACT_COPY),
    ITEM("Paste", ACT_PASTE),

    ITEM("Delete", ACT_DELETE_TEXT),
    ITEM("Select All", ACT_SELECT_ALL),

    SEPARATOR,

    ITEM("Find...", ACT_FIND),
    ITEM("Replace All...", ACT_REPLACE_TEXT),
    ITEM("Go to Line...", ACT_GOTO_LINE),

    SEPARATOR,

    ITEM("Indent Current Line", ACT_INDENT_LINE),
    ITEM("Unindent Current Line", ACT_UNINDENT_LINE),
    DISABLED("Comment / Uncomment")
#ifdef ARD_LINUX_IDE
    ,ITEM("Code Completion",ACT_CODE_COMPLETE),ITEM("Document Symbols",ACT_DOCUMENT_SYMBOLS)
#endif
};

static const MenuItem view_items[] = {
    ITEM("Source Editor", ACT_EDITOR),
    ITEM("Form Designer", ACT_FORM_PREVIEW),
    ITEM("Project Explorer", ACT_PROJECT),
    ITEM("Object Inspector", ACT_VIEW_INSPECTOR),
    DISABLED("Component Palette"),

    SEPARATOR,

    #ifdef ARD_LINUX_IDE
    ITEM("Compiler Messages", ACT_BUILD_MESSAGES),
#else
    DISABLED("Compiler Messages"),
#endif
    DISABLED("Find Results"),
    DISABLED("Lua Output"),

    SEPARATOR,

    DISABLED("Toolbar"),
    DISABLED("Status Bar")
};

#ifdef ARD_LINUX_IDE
static const MenuItem team_items[] = {
    ITEM("Status", ACT_GIT_STATUS),
    ITEM("Branches", ACT_GIT_BRANCHES),
    ITEM("Diff", ACT_GIT_DIFF),
    ITEM("Staged Diff", ACT_GIT_STAGED),
    ITEM("History", ACT_GIT_HISTORY)
};
#endif
static const MenuItem project_items[] = {
    ITEM("New Project Wizard...", ACT_WIZARD),
    ITEM("New Empty Project", ACT_PROJECT_NEW),
    ITEM("Open Project...", ACT_PROJECT_OPEN),
    DISABLED("Recent Projects"),

    SEPARATOR,

    ITEM("Save Project", ACT_PROJECT_SAVE),
    ITEM("Save Project As...", ACT_PROJECT_SAVE_AS),
    ITEM("Close Project", ACT_PROJECT_CLOSE),

    SEPARATOR,

    ITEM("Add File...", ACT_PROJECT_ADD),
    ITEM("Remove Selected File", ACT_PROJECT_REMOVE),
    ITEM("Set Main File", ACT_PROJECT_MAIN),
    ITEM("Open Selected File", ACT_PROJECT_OPEN_SELECTED),

    SEPARATOR,

    DISABLED("Project Properties"),
#ifdef ARD_LINUX_IDE
    SUBMENU("Team / Git", team_items),
#endif
    SUBMENU("Language", language_items)
};

static const MenuItem form_items[] = {
    ITEM("New Form", ACT_FORM_NEW),
    ITEM("Open Form...", ACT_FORM_OPEN),
    ITEM("Save Form", ACT_FORM_SAVE),
    ITEM("Save Form As...", ACT_FORM_SAVE_AS),
    ITEM("Close Form", ACT_FORM_CLOSE),

    SEPARATOR,
    ITEM("Source Editor", ACT_EDITOR),
    ITEM("Preview Form", ACT_FORM_PREVIEW),
    ITEM("Generate Source...", ACT_FORM_GENERATE),

    SEPARATOR,

    ITEM("Form Properties", ACT_FORM_PROPERTIES),
    ITEM("Event Editor", ACT_FORM_EVENTS),
    DISABLED("Tab Order"),

    SEPARATOR,

    SUBMENU("Align Components", align_items),
    SUBMENU("Component Order", order_items),

    ITEM("Delete Component", ACT_COMPONENT_DELETE)
#ifdef ARD_LINUX_IDE
    ,ITEM("Duplicate Component",ACT_RAD_DUPLICATE)
#endif
};

static const MenuItem component_items[] = {
    SUBMENU("Standard", standard_components),
    SUBMENU("Lists", list_components),
    SUBMENU("Containers", container_components),

    SEPARATOR,

    ITEM("Component Properties", ACT_COMPONENT_PROPERTIES),
    ITEM("Component Events", ACT_COMPONENT_EVENTS)
};

#ifdef ARD_LINUX_IDE
static const MenuItem profile_items[]={ITEM("Release (-O2)",ACT_PROFILE_RELEASE),ITEM("Debug (symbols)",ACT_PROFILE_DEBUG)};
static const MenuItem inspect_items[]={ITEM("Execution Stop Trace",ACT_DEBUG_TRACE),ITEM("Read Memory...",ACT_DEBUG_MEMORY),ITEM("Registers",ACT_DEBUG_REGISTERS),ITEM("Threads",ACT_DEBUG_THREADS)};
static const MenuItem verify_items[]={ITEM("Execution Benchmark",ACT_VERIFY_MEASURE),ITEM("Runtime Memory Checks",ACT_VERIFY_MEMORY),ITEM("Valgrind Memcheck",ACT_VERIFY_VALGRIND),ITEM("Source Coverage",ACT_VERIFY_COVERAGE),ITEM("Function Profile",ACT_VERIFY_PROFILE),ITEM("Lua Line Trace",ACT_VERIFY_TRACE),SEPARATOR,ITEM("Run Regression Suite...",ACT_VERIFY_TEST),ITEM("Create Suite Template...",ACT_VERIFY_TEMPLATE),SEPARATOR,ITEM("Export LLM Debug Report...",ACT_DEBUG_REPORT)};
static const MenuItem debug_items[]={
 ITEM("Run to Cursor",ACT_DEBUG_START),ITEM("Run with Breakpoints",ACT_DEBUG_START_BREAKS),ITEM("Run and Catch Error",ACT_DEBUG_CATCH),
 ITEM("Continue (F5)",ACT_DEBUG_CONTINUE),ITEM("Step Into (F7)",ACT_DEBUG_STEP),
 ITEM("Step Over (F8)",ACT_DEBUG_NEXT),ITEM("Step Out (F6)",ACT_DEBUG_FINISH),
 ITEM("Pause",ACT_DEBUG_INTERRUPT),ITEM("End Session",ACT_DEBUG_END),SEPARATOR,
 ITEM("Toggle Breakpoint",ACT_DEBUG_TOGGLE),ITEM("Breakpoint Condition...",ACT_DEBUG_CONDITION),
 ITEM("Add Watch...",ACT_DEBUG_WATCH_ADD),ITEM("Clear Watches",ACT_DEBUG_WATCH_CLEAR),
 ITEM("Local Variables (F9)",ACT_DEBUG_LOCALS),ITEM("Call Stack (F10)",ACT_DEBUG_STACK),
 ITEM("Debugger Panel",ACT_DEBUG_PANEL),SUBMENU("Inspect",inspect_items)};

#endif
static const MenuItem build_items[] = {
    ITEM("Compile", ACT_COMPILE),
    ITEM("Build / Run Main", ACT_BUILD_MAIN),
    DISABLED("Rebuild"),
    DISABLED("Clean"),

    SEPARATOR,

    ITEM("Run", ACT_RUN),
    #ifdef ARD_LINUX_IDE
    ITEM("Stop", ACT_STOP_BUILD),
#else
    DISABLED("Stop"),
#endif

    SEPARATOR,

    #ifdef ARD_LINUX_IDE
    ITEM("Compiler Messages", ACT_BUILD_MESSAGES), SUBMENU("Build Profile",profile_items), SUBMENU("Debugger",debug_items), SUBMENU("Verify",verify_items),
#else
    DISABLED("Compiler Messages"),
#endif
};

static const MenuItem tools_items[] = {
    ITEM("Application Wizard", ACT_WIZARD),
    ITEM("Rescan Toolchains", ACT_TOOLCHAIN_RESCAN),
    DISABLED("Compiler Settings"),
    ITEM("Toggle Line Numbers", ACT_TOGGLE_NUMBERS),
    ITEM("Toggle Syntax Colors", ACT_TOGGLE_SYNTAX),
    DISABLED("Lua Settings"),
    DISABLED("Environment Settings"),

    SEPARATOR,

    DISABLED("Resource Management"),
    DISABLED("Locale")
};

#ifdef ARD_LINUX_IDE
static const MenuItem database_items[] = {
    ITEM("Database Palette",ACT_SQL_WORKSPACE),
    ITEM("New Database...",ACT_SQL_NEW), ITEM("Open Database...",ACT_SQL_OPEN),
    ITEM("Close Database",ACT_SQL_CLOSE),SEPARATOR,
    ITEM("Edit SQL...",ACT_SQL_EDIT),ITEM("Execute SQL",ACT_SQL_RUN),
    ITEM("Tables / Views",ACT_SQL_TABLES),ITEM("Table Fields...",ACT_SQL_FIELDS)
};
#endif
static const MenuItem help_items[] = {
    DISABLED("IDE Documentation"),
    DISABLED("Pascal Reference"),
    DISABLED("C Reference"),
    DISABLED("Lua Reference"),
    DISABLED("KolibriOS API"),

    SEPARATOR,

    DISABLED("Keyboard Shortcuts"),
    ITEM("About Arderius IDE", ACT_ABOUT)
};

#define GROUP(label, table) \
    {label, table, COUNT(table)}

static const MenuGroup groups[] = {
    GROUP("File", file_items),
    GROUP("Edit", edit_items),
    GROUP("View", view_items),

    GROUP("Project", project_items),
    GROUP("Form", form_items),
    GROUP("Components", component_items),

    GROUP("Build", build_items),
    GROUP("Tools", tools_items),
#ifdef ARD_LINUX_IDE
    GROUP("Database", database_items),
#endif
    GROUP("Help", help_items)
};

/* =========================================================
 * MENU GEOMETRY
 * ========================================================= */

static int contains(MenuRect r, int x, int y)
{
    return x >= r.x && x < r.x + r.w &&
           y >= r.y && y < r.y + r.h;
}

size_t menu_group_count(void)
{
    return COUNT(groups);
}

const MenuGroup *menu_group(size_t index)
{
    if (index >= COUNT(groups))
        return NULL;

    return &groups[index];
}

MenuRect menu_header_rect(size_t index)
{
    MenuRect r = { 8, BAR_Y, 0, BAR_HEIGHT };

    if (index >= COUNT(groups))
        return r;

    for (size_t i = 0; i < index; ++i)
        r.x += (int)strlen(groups[i].label) * 8 + 16;

    r.w = (int)strlen(groups[index].label) * 8 + 16;

    return r;
}

int menu_top_at(int x, int y)
{
    for (size_t i = 0; i < COUNT(groups); ++i)
        if (contains(menu_header_rect(i), x, y))
            return (int)i;

    return -1;
}

static int item_height(const MenuItem *item)
{
    return item->label ? ROW_HEIGHT : SEPARATOR_HEIGHT;
}

static int panel_width(
    const MenuItem *items,
    size_t count
)
{
    int width = 160;

    for (size_t i = 0; i < count; ++i) {

        if (!items[i].label)
            continue;

        int candidate =
            (int)strlen(items[i].label) * 8 + 32;

        if (candidate > width)
            width = candidate;
    }

    return width;
}

static int panel_height(
    const MenuItem *items,
    size_t count
)
{
    int height = PANEL_PADDING * 2;

    for (size_t i = 0; i < count; ++i)
        height += item_height(&items[i]);

    return height;
}

static MenuLevel make_level(
    const MenuItem *items,
    size_t count,
    int x,
    int y
)
{
    MenuLevel level;

    level.items = items;
    level.count = count;
    level.hover = -1;
    level.child_row = -1;

    level.bounds.w = panel_width(items, count);
    level.bounds.h = panel_height(items, count);

    if (x + level.bounds.w > VIEW_WIDTH - 2)
        x = VIEW_WIDTH - level.bounds.w - 2;

    if (y + level.bounds.h > VIEW_HEIGHT - 2)
        y = VIEW_HEIGHT - level.bounds.h - 2;

    if (x < 1)
        x = 1;

    if (y < BAR_Y + BAR_HEIGHT)
        y = BAR_Y + BAR_HEIGHT;

    level.bounds.x = x;
    level.bounds.y = y;

    return level;
}

MenuRect menu_row_rect(
    const MenuLevel *level,
    size_t index
)
{
    MenuRect r = {
        level->bounds.x + 1,
        level->bounds.y + PANEL_PADDING,
        level->bounds.w - 2,
        0
    };

    if (index >= level->count)
        return r;

    for (size_t i = 0; i < index; ++i)
        r.y += item_height(&level->items[i]);

    r.h = item_height(&level->items[index]);

    return r;
}

/* =========================================================
 * MENU STATE
 * ========================================================= */

void menu_reset(MenuState *state)
{
    memset(state, 0, sizeof(*state));
    state->top = -1;
}

static void open_top(
    MenuState *state,
    int index
)
{
    const MenuGroup *group = menu_group((size_t)index);
    MenuRect header;

    if (!group)
        return;

    menu_reset(state);

    header = menu_header_rect((size_t)index);

    state->top = index;
    state->depth = 1;

    state->levels[0] = make_level(
        group->items,
        group->count,
        header.x,
        BAR_Y + BAR_HEIGHT
    );
}

static void open_child(
    MenuState *state,
    int parent,
    int row
)
{
    MenuLevel *level = &state->levels[parent];

    const MenuItem *item =
        &level->items[row];

    MenuRect anchor =
        menu_row_rect(level, (size_t)row);

    int x;
    int width;

    if (!item->children || !item->child_count)
        return;

    if (parent + 1 >= MENU_MAX_DEPTH)
        return;

    if (level->child_row == row &&
        state->depth > parent + 1) {

        level->child_row = -1;
        state->depth = parent + 1;

        return;
    }

    width = panel_width(
        item->children,
        item->child_count
    );

    x = level->bounds.x + level->bounds.w - 1;

    if (x + width > VIEW_WIDTH - 2)
        x = level->bounds.x - width + 1;

    level->child_row = row;

    state->levels[parent + 1] = make_level(
        item->children,
        item->child_count,
        x,
        anchor.y
    );

    state->depth = parent + 2;
}

int menu_item_enabled(
    const MenuItem *item,
    MenuActionEnabled enabled
)
{
    if (!item || !item->label)
        return 0;

    if (item->children && item->child_count)
        return 1;

    if (!item->action)
        return 0;

    return !enabled || enabled(item->action);
}

/* =========================================================
 * SHARED MOUSE EVENT ENGINE
 * ========================================================= */

int menu_handle_mouse(
    MenuState *state,
    int x,
    int y,
    int pressed,
    MenuActionEnabled enabled,
    int *action
)
{
    int top = menu_top_at(x, y);

    if (action)
        *action = 0;

    /* A top-level menu opens only on a click. */

    if (pressed && top >= 0) {

        if (state->top == top)
            menu_reset(state);
        else
            open_top(state, top);

        return 1;
    }

    if (state->depth == 0)
        return 0;

    /* The deepest visible submenu has priority. */

    for (int depth = state->depth - 1;
         depth >= 0;
         --depth) {

        MenuLevel *level = &state->levels[depth];

        if (!contains(level->bounds, x, y))
            continue;

        int row = -1;

        for (size_t i = 0; i < level->count; ++i) {

            if (contains(menu_row_rect(level, i), x, y) &&
                level->items[i].label) {

                row = (int)i;
                break;
            }
        }

        int redraw = level->hover != row;

        level->hover = row;

        if (!pressed || row < 0)
            return redraw;

        const MenuItem *item = &level->items[row];

        if (!menu_item_enabled(item, enabled))
            return redraw;

        if (item->children && item->child_count) {

            open_child(state, depth, row);

            return 1;
        }

        if (action)
            *action = item->action;

        menu_reset(state);

        return 1;
    }

    /* Click outside closes the complete menu chain. */

    if (pressed) {
        menu_reset(state);
        return 1;
    }

    return 0;
}
