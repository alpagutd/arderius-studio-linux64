#if defined(ARD_LINUX_IDE) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include <ctype.h>
#include <stdint.h>
#include <kolibrios/syscall.h>
#include <string.h>
#include "pascal.h"
#include "config.h"
#include "menu.h"
#include "rad/form.h"
#include "rad/document.h"
#include "sourcefile.h"
#include "wizard/catalog.h"
#include "sql/project.h"
#include <stdio.h>
#include <stdlib.h>
#include "compiler.h"
#include "platform/toolchains.h"
#include "editor.h"
#include "../../../media-workspace-next/core/toolbar.h"
#include "components/component.h"
#include "lua/runtime.h"
#ifdef ARD_LINUX_IDE
#include "ide_host.h"
#include "team/git_service.h"
#include "db_workspace.h"
#include "rad/design.h"
#include "filebrowse.h"
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>
#endif

#define BG       0xE8E8E8
#define MENU     0xD5D5D5
#define PANEL    0xF4F4F4
#define WHITE    0xFFFFFF
#define BORDER  0x999999
#define TEXT     0x202020
#define MUTED    0x777777
#define BLUE     0x3879B9
#define GUTTER   0xEEEEEE
#define TOOL     0xE2E2E2

#ifdef ARD_LINUX_IDE
static const char title[] = "Arderius IDE Linux64 Preview";
#else
static const char title[] = "Arderius IDE 0.01 Preview";
#endif
static const char initial_source[] =
    "program HelloWorld;\n"
    "var count: Integer;\n"
    "begin\n"
    "  count := 42;\n"
    "  WriteLn('Hello, KolibriOS!');\n"
    "end.";

static EditorBuffer editor;

static RadForm rad_form;
static int rad_ready = 0;
static int rad_visible = 0;
static int rad_selected = -1;
static int rad_dragging = 0;
static int rad_drag_x = 0;
static int rad_drag_y = 0;

static int rad_dirty = 0;
#ifdef ARD_LINUX_IDE
static ArHistory design_history={.soft_budget=8u*1024u*1024u};
static RadSnapshot design_before;
static int design_drag_changed,design_resize,design_grid=1;
static size_t design_list_first;
static RadDesign design_ctx(void){return (RadDesign){&rad_form,&rad_selected};}
static int design_begin(void){return rad_snapshot(&design_before,&rad_form,rad_selected);}
static int design_finish(int changed){int ok=rad_design_record(&design_history,design_ctx(),&design_before,changed);if(ok&&changed)rad_dirty=1;return ok&&changed;}
#endif

static int rad_inspector_visible = 1;
static int rad_events_tab = 0;
static RadEventType rad_edit_event = RAD_EV_COUNT;
static unsigned rad_edit_event_id = 0;
static char *rad_generated_paths[3];

static char *rad_filename = NULL;
static char *project_db_path = NULL;
static ArtProjectFiles project_files;
static int project_active, project_dirty, project_language;
static size_t project_selected = SIZE_MAX, project_scroll;
#define PROJECT_ROWS 15
static WizardCatalog wiz_catalog;
static WizardList wiz_choices[3]; /* category, palette, layout */
static WizardChoice wiz_choice;
static RadForm wiz_preview;
static int wizard_visible, wizard_dropdown = -1;
#ifdef ARD_LINUX_IDE
static ArdDbWorkspace user_sql;
static int sql_visible;
static ArdDbProfile wiz_db_profile;
static int wiz_data,wiz_ops=ARD_DB_CRUD,wiz_fields=0;
#endif

static int rad_confirm_action = 0;
static int rad_after_save = 0;

enum {
    RAD_INPUT_NONE,
    RAD_INPUT_PROPERTY,
    RAD_INPUT_OPEN,
    RAD_INPUT_SAVE,
    RAD_INPUT_EVENT,
    RAD_INPUT_GENERATE,
    RAD_INPUT_SOURCE_OPEN,
    RAD_INPUT_SOURCE_SAVE,
    RAD_INPUT_WIZARD_QUERY,
    RAD_INPUT_PROJECT_OPEN,
    RAD_INPUT_PROJECT_SAVE,
    RAD_INPUT_PROJECT_ADD, RAD_INPUT_GOTO_LINE, RAD_INPUT_REPLACE_FIND, RAD_INPUT_REPLACE_WITH, RAD_INPUT_SQL_NEW, RAD_INPUT_SQL_OPEN, RAD_INPUT_SQL_EDIT, RAD_INPUT_DB_GENERATE, RAD_INPUT_DEBUG_WATCH, RAD_INPUT_DEBUG_CONDITION, RAD_INPUT_DEBUG_MEMORY, RAD_INPUT_VERIFY_SUITE, RAD_INPUT_VERIFY_TEMPLATE, RAD_INPUT_DEBUG_REPORT
};
static char *replace_find;

static int rad_input_mode = RAD_INPUT_NONE;

static char *rad_input = NULL;
static size_t rad_input_length = 0;
static size_t rad_input_capacity = 0;
static int rad_input_all = 0;
#ifdef ARD_LINUX_IDE
static ArFileBrowser ide_browser;
static int ide_browse;
static int ide_path_mode(int mode){
 return mode==RAD_INPUT_OPEN||mode==RAD_INPUT_SAVE||mode==RAD_INPUT_GENERATE||mode==RAD_INPUT_SOURCE_OPEN||mode==RAD_INPUT_SOURCE_SAVE||mode==RAD_INPUT_PROJECT_OPEN||mode==RAD_INPUT_PROJECT_SAVE||mode==RAD_INPUT_PROJECT_ADD||mode==RAD_INPUT_SQL_NEW||mode==RAD_INPUT_SQL_OPEN||mode==RAD_INPUT_DB_GENERATE;
}
static int ide_path_save(int mode){
 return mode==RAD_INPUT_SAVE||mode==RAD_INPUT_GENERATE||mode==RAD_INPUT_SOURCE_SAVE||mode==RAD_INPUT_PROJECT_SAVE||mode==RAD_INPUT_SQL_NEW||mode==RAD_INPUT_DB_GENERATE;
}
#endif

static RadProperty rad_edit_property;
static int rad_edit_target = -1;
static IDEConfig ide_config;
#ifndef ARD_LINUX_IDE
static char lua_output[256];
#endif
static size_t editor_top_line = 0;
#ifdef ARD_LINUX_IDE
static int debug_panel,debug_tab;
static size_t debug_first,debug_last_stop;
static int same_file(const char *,const char *);
#endif
static size_t editor_visible_rows(void){
#ifdef ARD_LINUX_IDE
    if(debug_panel)return 12;
#endif
    return 20;
}

static PascalLibrary pascal_lib;
static int pascal_lib_ready = 0;
static const char *language_names[] = {"Pascal", "C", "Lua"};
static int active_language = 0;
static const char project[] = "PROJECT EXPLORER";
static char filename[16] = "main.pas";
static char *source_path = NULL;
static char *source_clean = NULL;



static void draw_interface(void);
static void set_status(const char *message);
#ifdef ARD_LINUX_IDE
static int design_start(void){if(design_begin())return 1;set_status("Not enough memory; form kept");return 0;}
static void design_end(int changed){if(changed&&!design_finish(changed))set_status("History allocation failed; edit reverted");else if(!changed)design_finish(0);}
static void design_end_drag(void){if(design_before.form.title)design_end(design_drag_changed);rad_dragging=design_drag_changed=design_resize=0;}
static void design_undo(int redo){design_end_drag();if(rad_design_undo(&design_history,design_ctx(),redo)){rad_dirty=1;set_status(redo?"Form redo":"Form undo");}else set_status(redo?"Nothing to redo":"Nothing to undo");}
static int design_add(int kind){if(!design_start())return 0;int ok=rad_form_add(&rad_form,(RadKind)kind);if(ok)rad_selected=(int)rad_form.count-1;return design_finish(ok);}
static void design_action(int action);
#endif
static int select_language(int language);
static void generate_rad_file(const char *path);
static void rad_goto_handler(void);
static int source_dirty(void);
static int source_open(const char *path);
static int source_save(const char *path);
static void wizard_close(void);
static void wizard_apply(void);
static int project_save_form(const char *path);
static int project_open_form(const char *path);
static void project_clear(void);
static int project_register(const char *path);
static void project_open_selected(void);
static void project_add_file(const char *path);
#ifdef ARD_LINUX_IDE
static void draw_sql_workspace(void);
static int sql_mouse(int x,int y,int pressed);
static void sql_open_user(const char *path,int create);
static void sql_execute(void);
static void sql_action(int action);
static void wizard_data_generate(const char *path);
#endif

static int exit_requested = 0;
static MenuState menu_state = MENU_STATE_INIT;
static char status_message[96] = "Ready";
static char find_query[64];
static int find_mode = 0;



static void rect(int x, int y, int w, int h, unsigned color)
{
    if (w <= 0 || h <= 0) return;
    _ksys4(SF_DRAW_RECT,
           ((unsigned long)x << 16) | (unsigned)(w - 1),
           ((unsigned long)y << 16) | (unsigned)(h - 1),
           color, 0);
}

static void txt(int x, int y, unsigned color,
                const char *s, unsigned n)
{
    if (!n || !s) return;
    _ksys5(SF_DRAW_TEXT,
           ((unsigned long)x << 16) | (unsigned)y,
           0x10000000UL | (color & 0x00FFFFFFUL),
           (unsigned long)s, 0, n);
}


#define T(x,y,c,s) txt(x,y,c,s,(unsigned)strlen(s))

static unsigned token_color(PasTokenType type)
{
    switch (type) {
    case PAS_CONTROL:
    case PAS_DECLARATION: return 0x356EAD;
    case PAS_TYPE:        return 0x25858A;
    case PAS_OBJECT:      return 0x8050A0;
    case PAS_EXCEPTION:   return 0xB05A35;
    case PAS_BUILTIN:     return 0x087F8C;
    case PAS_STRING:      return 0x278347;
    case PAS_NUMBER:      return 0xB66A20;
    case PAS_COMMENT:     return 0x858585;
    case PAS_SYMBOL:      return 0x505050;
    default:              return TEXT;
    }
}


typedef struct {
    int block_comment;
    int long_comment;
} GenericLexerState;

static int word_in_list(const char *word, size_t length,
                        const char *const *list, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (strlen(list[i]) != length)
            continue;
        size_t j = 0;
        while (j < length &&
               tolower((unsigned char)word[j]) ==
               tolower((unsigned char)list[i][j]))
            ++j;
        if (j == length)
            return 1;
    }
    return 0;
}

static void add_token(PasToken *tokens, size_t *count,
                      size_t capacity, size_t start,
                      size_t length, PasTokenType type)
{
    if (*count >= capacity || length == 0)
        return;
    tokens[*count].start = start;
    tokens[*count].length = length;
    tokens[*count].type = type;
    ++*count;
}

static size_t generic_lex_line(int language, const char *source,
                               size_t length, GenericLexerState *state,
                               PasToken *tokens, size_t capacity)
{
    static const char *const c_control[] = {
        "if","else","for","while","do","switch","case","default",
        "break","continue","return","goto"
    };
    static const char *const c_types[] = {
        "void","char","short","int","long","float","double",
        "signed","unsigned","size_t","const","volatile","struct",
        "union","enum","typedef"
    };
    static const char *const c_decl[] = {
        "static","extern","register","auto","inline"
    };
    static const char *const c_builtin[] = {
        "sizeof","NULL","true","false"
    };
    static const char *const lua_control[] = {
        "if","then","else","elseif","end","for","while","repeat",
        "until","do","break","return","in","goto"
    };
    static const char *const lua_types[] = {
        "nil","boolean","number","string","table","function",
        "userdata","thread"
    };
    static const char *const lua_builtin[] = {
        "local","function","and","or","not","true","false",
        "pairs","ipairs","print","type","tostring","tonumber",
        "require","assert","pcall","math","string","table","io"
    };

    size_t count = 0;
    size_t i = 0;

    while (i < length && count < capacity) {
        size_t start = i;
        unsigned char c = (unsigned char)source[i];

        if (language == 1 && state->block_comment) {
            while (i < length) {
                if (i + 1 < length && source[i] == '*' &&
                    source[i + 1] == '/') {
                    i += 2;
                    state->block_comment = 0;
                    break;
                }
                ++i;
            }
            add_token(tokens, &count, capacity, start, i - start, PAS_COMMENT);
            continue;
        }

        if (language == 2 && state->long_comment) {
            while (i < length) {
                if (i + 1 < length && source[i] == ']' &&
                    source[i + 1] == ']') {
                    i += 2;
                    state->long_comment = 0;
                    break;
                }
                ++i;
            }
            add_token(tokens, &count, capacity, start, i - start, PAS_COMMENT);
            continue;
        }

        if (isspace(c)) {
            ++i;
            while (i < length && isspace((unsigned char)source[i]))
                ++i;
            continue;
        }

        if (language == 1 && i + 1 < length &&
            source[i] == '/' && source[i + 1] == '/') {
            i = length;
            add_token(tokens, &count, capacity, start, i - start, PAS_COMMENT);
            continue;
        }

        if (language == 1 && i + 1 < length &&
            source[i] == '/' && source[i + 1] == '*') {
            i += 2;
            state->block_comment = 1;
            while (i < length) {
                if (i + 1 < length && source[i] == '*' &&
                    source[i + 1] == '/') {
                    i += 2;
                    state->block_comment = 0;
                    break;
                }
                ++i;
            }
            add_token(tokens, &count, capacity, start, i - start, PAS_COMMENT);
            continue;
        }

        if (language == 2 && i + 3 < length &&
            source[i] == '-' && source[i + 1] == '-' &&
            source[i + 2] == '[' && source[i + 3] == '[') {
            i += 4;
            state->long_comment = 1;
            while (i < length) {
                if (i + 1 < length && source[i] == ']' &&
                    source[i + 1] == ']') {
                    i += 2;
                    state->long_comment = 0;
                    break;
                }
                ++i;
            }
            add_token(tokens, &count, capacity, start, i - start, PAS_COMMENT);
            continue;
        }

        if (language == 2 && i + 1 < length &&
            source[i] == '-' && source[i + 1] == '-') {
            i = length;
            add_token(tokens, &count, capacity, start, i - start, PAS_COMMENT);
            continue;
        }

        if (c == '"' || (language == 1 && c == '\'') ||
            (language == 2 && c == '\'')) {
            unsigned char quote = c;
            ++i;
            while (i < length) {
                if (source[i] == '\\' && i + 1 < length) {
                    i += 2;
                    continue;
                }
                if ((unsigned char)source[i++] == quote)
                    break;
            }
            add_token(tokens, &count, capacity, start, i - start, PAS_STRING);
            continue;
        }

        if (isdigit(c)) {
            ++i;
            while (i < length &&
                   (isalnum((unsigned char)source[i]) ||
                    source[i] == '.' || source[i] == '_'))
                ++i;
            add_token(tokens, &count, capacity, start, i - start, PAS_NUMBER);
            continue;
        }

        if (isalpha(c) || c == '_') {
            ++i;
            while (i < length &&
                   (isalnum((unsigned char)source[i]) || source[i] == '_'))
                ++i;

            PasTokenType type = PAS_TEXT;
            if (language == 1) {
                if (word_in_list(source + start, i - start,
                                 c_control, sizeof(c_control)/sizeof(c_control[0])))
                    type = PAS_CONTROL;
                else if (word_in_list(source + start, i - start,
                                      c_types, sizeof(c_types)/sizeof(c_types[0])))
                    type = PAS_TYPE;
                else if (word_in_list(source + start, i - start,
                                      c_decl, sizeof(c_decl)/sizeof(c_decl[0])))
                    type = PAS_DECLARATION;
                else if (word_in_list(source + start, i - start,
                                      c_builtin, sizeof(c_builtin)/sizeof(c_builtin[0])))
                    type = PAS_BUILTIN;
            } else {
                if (word_in_list(source + start, i - start,
                                 lua_control, sizeof(lua_control)/sizeof(lua_control[0])))
                    type = PAS_CONTROL;
                else if (word_in_list(source + start, i - start,
                                      lua_types, sizeof(lua_types)/sizeof(lua_types[0])))
                    type = PAS_TYPE;
                else if (word_in_list(source + start, i - start,
                                      lua_builtin, sizeof(lua_builtin)/sizeof(lua_builtin[0])))
                    type = PAS_BUILTIN;
            }

            add_token(tokens, &count, capacity, start, i - start, type);
            continue;
        }

        ++i;
        add_token(tokens, &count, capacity, start, 1, PAS_SYMBOL);
    }

    return count;
}

static void draw_source(void)
{
    size_t line_no;
    size_t total = editor_line_count(&editor);
    PascalLexerState state = {0, 0};
    GenericLexerState generic_state = {0, 0};
#ifdef ARD_LINUX_IDE
    const ArDebugModel *dbg=ard_ide_debug_model();
    int saved=source_path&&!source_dirty();
    int current=saved&&dbg->state==ARD_DBG_PAUSED&&same_file(source_path,dbg->path);
#endif

    for (line_no = 0; line_no < total; ++line_no) {
        size_t start = editor_line_start(&editor, line_no);
        size_t end = editor_line_end(&editor, line_no);
        size_t length = end - start;
        const char *p = editor.data + start;
        PasToken tokens[PAS_MAX_TOKENS];
        size_t count = 0, pos = 0, i;
        int y = 132 + ((int)line_no - (int)editor_top_line) * 18;
        char number[8];
        size_t digits = 0, value = line_no + 1;

        do {
            number[digits++] = (char)('0' + value % 10);
            value /= 10;
        } while (value && digits < sizeof(number) - 1);

        for (i = 0; i < digits / 2; ++i) {
            char t = number[i];
            number[i] = number[digits - 1 - i];
            number[digits - 1 - i] = t;
        }
        number[digits] = '\0';

        if (line_no >= editor_top_line + editor_visible_rows())
            break;
        if (line_no >= editor_top_line && ide_config.line_numbers)
            txt(199, y, MUTED, number, (unsigned)digits);

        if(!ide_config.syntax_highlight) { count=0; }
        else if (active_language == 0) {
            if (pascal_lib_ready)
                count = pascal_lex_line(&pascal_lib, p, length,
                                        &state, tokens, PAS_MAX_TOKENS);
        } else {
            count = generic_lex_line(active_language, p, length,
                                     &generic_state, tokens, PAS_MAX_TOKENS);
        }

        if (line_no < editor_top_line)
            continue;
#ifdef ARD_LINUX_IDE
        if(current&&line_no+1==dbg->line){
            rect(233,y-1,560,18,0xFFF1B5);
            rect(232,y,8,15,0xD09B23);
        }
        if(saved&&ard_ide_has_breakpoint(source_path,line_no+1))rect(190,y+4,7,7,0xC73B39);
#endif
        /* Clip to the visible editor width without changing lexer state. */
        if (length > 68) length = 68;

        if (count == 0 && length != 0) {
            txt(244, y, TEXT, p, (unsigned)length);
            continue;
        }

        for (i = 0; i < count; ++i) {
            size_t ts = tokens[i].start;
            size_t te = ts + tokens[i].length;

            if (ts >= length) break;
            if (te > length) te = length;
            if (ts > pos)
                txt(244 + (int)pos * 8, y, TEXT,
                    p + pos, (unsigned)(ts - pos));

            if (te > ts && te <= length) {
                txt(244 + (int)ts * 8, y,
                    token_color(tokens[i].type),
                    p + ts, (unsigned)(te - ts));
                pos = te;
            }
        }

        if (pos < length)
            txt(244 + (int)pos * 8, y, TEXT,
                p + pos, (unsigned)(length - pos));
    }
}


static void draw_selection_background(void)
{
    if (!editor.selection_active)
        return;

    size_t start = editor_selection_start(&editor);
    size_t end = editor_selection_end(&editor);

    if (start == end)
        return;

    for (size_t row = 0; row < editor_visible_rows(); ++row) {
        size_t line = editor_top_line + row;
        if (line >= editor_line_count(&editor))
            break;

        size_t ls = editor_line_start(&editor, line);
        size_t le = editor_line_end(&editor, line);
        size_t a = start > ls ? start : ls;
        size_t b = end < le ? end : le;

        if (a < b)
            rect(244 + (int)(a - ls) * 8, 132 + (int)row * 18,
                 (int)(b - a) * 8, 17, 0xB8D6F5);

        if (end > le && start <= le && le < editor.length &&
            editor.data[le] == '\n' && start <= le) {
            if (end > le)
                rect(244 + (int)(le - ls) * 8,
                     132 + (int)row * 18, 8, 17, 0xB8D6F5);
        }
    }
}

static unsigned int get_control_key_state(void)
{
#ifdef ARD_LINUX_IDE
    return (unsigned)_ksys1(66,3);
#else
    unsigned int state;
    __asm__ volatile (
        "int $0x40"
        : "=a"(state)
        : "a"(66), "b"(3)
        : "memory"
    );
    return state;
#endif
}

static void move_cursor(void (*movement)(EditorBuffer *), int shift)
{
    if (shift)
        editor_selection_extend(&editor);
    else
        editor_selection_clear(&editor);

    movement(&editor);
}

static void editor_page_up(EditorBuffer *e)
{
    for (int i = 0; i < 20; ++i)
        editor_up(e);
}

static void editor_page_down(EditorBuffer *e)
{
    for (int i = 0; i < 20; ++i)
        editor_down(e);
}

static void editor_document_start(EditorBuffer *e)
{
    e->cursor = 0;
    e->preferred_column_valid = 0;
}

static void editor_document_end(EditorBuffer *e)
{
    e->cursor = e->length;
    e->preferred_column_valid = 0;
}

static void editor_ensure_cursor_visible(void)
{
    size_t line = editor_current_line(&editor);
    size_t total = editor_line_count(&editor);

    if (line < editor_top_line)
        editor_top_line = line;
    else if (line >= editor_top_line + editor_visible_rows())
        editor_top_line = line - (editor_visible_rows()-1);

    if (total <= editor_visible_rows())
        editor_top_line = 0;
    else if (editor_top_line > total - editor_visible_rows())
        editor_top_line = total - editor_visible_rows();
}

static void draw_editor_cursor(void)
{
    size_t line = editor_current_line(&editor);
    size_t row;
    size_t col = editor_current_column(&editor);

    if (line < editor_top_line)
        return;

    row = line - editor_top_line;

    if (row < editor_visible_rows() && col < 68)
        rect(244 + (int)col * 8, 130 + (int)row * 18,
             2, 17, BLUE);
}


typedef struct {
    uint32_t size;
    uint32_t content_type;
    uint32_t encoding;
    char data[];
} IdeClipBuffer;

#ifdef ARD_LINUX_IDE
static char *linux_clipboard;
static int compiler_view,compiler_follow;
static size_t compiler_scroll,compiler_total;
static char compiler_log[8192];
static ArGitResult team_result;
static char team_title[100];
static size_t output_page(size_t first,size_t rows,char *out,size_t cap){
    return compiler_view==2?ar_git_page(&team_result,first,rows,72,out,cap):ard_ide_log_page(first,rows,out,cap);
}
static void team_view(int action){
    const char *ops[]={"status","branches","diff","staged-diff","history"};
    const char *op=ops[action-ACT_GIT_STATUS];
    ar_git_free(&team_result);ar_git_view(op,&team_result);
    snprintf(team_title,sizeof team_title,"Git %s%s%s | saved files",op,team_result.code?" (failed)":"",team_result.truncated?" (truncated)":"");
    compiler_view=2;compiler_follow=0;compiler_scroll=0;compiler_total=0;
}
#endif
static int clipboard_write(const char *data, size_t length)
{
    if (!data || length == 0 || length >= EDITOR_CAPACITY)
        return 0;

    #ifdef ARD_LINUX_IDE
    char *p=malloc(length+1);if(!p)return 0;
    memcpy(p,data,length);p[length]=0;free(linux_clipboard);linux_clipboard=p;return 1;
#else
    IdeClipBuffer *clipboard_buffer=malloc(sizeof(*clipboard_buffer)+length);
    if(!clipboard_buffer)return 0;
    clipboard_buffer->size=(uint32_t)(12+length);
    clipboard_buffer->content_type=0;
    clipboard_buffer->encoding=0; /* UTF-8 */
    memcpy(clipboard_buffer->data,data,length);

    int result;
    __asm__ volatile (
        "int $0x40"
        : "=a"(result)
        : "a"(54), "b"(2),
          "c"(clipboard_buffer->size),
          "d"(clipboard_buffer)
        : "memory"
    );

    free(clipboard_buffer);
    return result==0;
#endif
}

static int clipboard_copy_selection(void)
{
    if (!editor.selection_active)
        return 0;

    size_t start = editor_selection_start(&editor);
    size_t end = editor_selection_end(&editor);

    if (start >= end)
        return 0;

    return clipboard_write(editor.data + start, end - start);
}

static void clipboard_cut_selection(void)
{
    if (!editor.selection_active)
        return;

    if(clipboard_copy_selection()){editor_selection_delete(&editor);set_status("Cut");}
    else set_status("Clipboard failed; selection kept");
}

static void clipboard_paste(void)
{
#ifdef ARD_LINUX_IDE
    if(!linux_clipboard)set_status("IDE clipboard empty");
    else set_status(editor_insert_text(&editor,linux_clipboard)?"Pasted":"Paste failed");
#else
    int count;

    __asm__ volatile (
        "int $0x40"
        : "=a"(count)
        : "a"(54), "b"(0)
        : "memory"
    );

    if (count <= 0)
        return;

    char *buffer;
    __asm__ volatile (
        "int $0x40"
        : "=a"(buffer)
        : "a"(54), "b"(1), "c"(count - 1)
        : "memory"
    );

    if (!buffer)
        return;

    uint32_t size;
    uint32_t type;
    uint32_t encoding;

    memcpy(&size, buffer, 4);
    memcpy(&type, buffer + 4, 4);
    memcpy(&encoding, buffer + 8, 4);

    if (size < 12 ||
        size >= EDITOR_CAPACITY + 12 ||
        type != 0 ||
        encoding != 0) {
        __asm__ volatile (
            "int $0x40"
            :
            : "a"(68), "b"(13), "c"(buffer)
            : "memory"
        );
        return;
    }

    size_t length = size - 12;

    char *paste=malloc(length+1);
    if(paste){memcpy(paste,buffer+12,length);paste[length]=0;}

    __asm__ volatile (
        "int $0x40"
        :
        : "a"(68), "b"(13), "c"(buffer)
        : "memory"
    );

    if(paste){
        if(memchr(paste,0,length)!=NULL)set_status("Clipboard binary data rejected");
        else if(!editor_insert_text(&editor,paste))set_status("Paste exceeds source size or memory");
        else set_status("Pasted");
        free(paste);
    } else set_status("Clipboard allocation failed");
#endif
}

/* TKeyboardInput: Flag byte 0, Code byte 1, ScanCode byte 2. */

static void find_update_status(void)
{
    const char prefix[] = "Find: ";
    size_t n = strlen(find_query);

    memcpy(status_message, prefix, sizeof(prefix) - 1);
    if (n > sizeof(status_message) - sizeof(prefix))
        n = sizeof(status_message) - sizeof(prefix);
    memcpy(status_message + sizeof(prefix) - 1, find_query, n);
    status_message[sizeof(prefix) - 1 + n] = '\0';
}

static void find_next_match(void)
{
    size_t qlen = strlen(find_query);
    size_t start;
    size_t i;

    if (qlen == 0) {
        set_status("Find: enter search text");
        return;
    }

    start = editor.cursor;
    if (editor.selection_active)
        start = editor.selection_anchor > editor.cursor ? editor.selection_anchor : editor.cursor;

    for (int pass = 0; pass < 2; ++pass) {
        size_t begin = pass == 0 ? start : 0;
        size_t end = pass == 0 ? editor.length : start;

        if (end > editor.length)
            end = editor.length;

        for (i = begin; i + qlen <= end; ++i) {
            if (memcmp(editor.data + i, find_query, qlen) == 0) {
                editor.selection_anchor = i;
                editor.selection_active = 1;
                editor.cursor = i + qlen;
                editor.preferred_column_valid = 0;
                set_status("Search match selected");
                return;
            }
        }
    }

    set_status("Text not found");
}

static int indent_token_is(const char *source, PasToken token,
                           const char *word)
{
    size_t i;
    size_t n = strlen(word);

    if (token.length != n)
        return 0;

    for (i = 0; i < n; ++i) {
        if (tolower((unsigned char)source[token.start + i]) !=
            tolower((unsigned char)word[i]))
            return 0;
    }

    return 1;
}



static void editor_insert_newline_with_indent(void)
{
    char insertion[512];
    PascalLexerState pascal_state = {0, 0};
    GenericLexerState generic_state = {0, 0};
    PasToken tokens[PAS_MAX_TOKENS];
    size_t current = editor_current_line(&editor);
    size_t depth = 0;
    size_t line;
    size_t indent;
    size_t i;
    int continuation = 0;

    for (line = 0; line <= current; ++line) {
        size_t start = editor_line_start(&editor, line);
        size_t end = editor_line_end(&editor, line);
        size_t limit = end - start;
        size_t count;
        const char *source = editor.data + start;

        if (line == current && editor.cursor >= start &&
            editor.cursor < end)
            limit = editor.cursor - start;

        if (active_language == 0) {
            count = pascal_lib_ready
                ? pascal_lex_line(&pascal_lib, source, limit,
                                  &pascal_state, tokens, PAS_MAX_TOKENS)
                : 0;
        } else {
            count = generic_lex_line(active_language, source, limit,
                                     &generic_state, tokens, PAS_MAX_TOKENS);
        }

        continuation = 0;

        for (i = 0; i < count; ++i) {
            PasToken token = tokens[i];

            if (token.type == PAS_COMMENT || token.type == PAS_STRING)
                continue;

            if (active_language == 0) {
                if (indent_token_is(source, token, "begin") ||
                    indent_token_is(source, token, "case") ||
                    indent_token_is(source, token, "record") ||
                    indent_token_is(source, token, "repeat")) {
                    if (depth < 120) ++depth;
                } else if (indent_token_is(source, token, "end") ||
                           indent_token_is(source, token, "until")) {
                    if (depth > 0) --depth;
                }

                if (line == current &&
                    (indent_token_is(source, token, "then") ||
                     indent_token_is(source, token, "do") ||
                     indent_token_is(source, token, "else")))
                    continuation = 1;
            } else if (active_language == 1) {
                if (token.type == PAS_SYMBOL &&
                    source[token.start] == '{') {
                    if (depth < 120) ++depth;
                } else if (token.type == PAS_SYMBOL &&
                           source[token.start] == '}') {
                    if (depth > 0) --depth;
                }
            } else {
                if (indent_token_is(source, token, "function") ||
                    indent_token_is(source, token, "then") ||
                    indent_token_is(source, token, "do") ||
                    indent_token_is(source, token, "repeat")) {
                    if (depth < 120) ++depth;
                } else if (indent_token_is(source, token, "end") ||
                           indent_token_is(source, token, "until")) {
                    if (depth > 0) --depth;
                }

                if (line == current &&
                    (indent_token_is(source, token, "else") ||
                     indent_token_is(source, token, "elseif")))
                    continuation = 1;
            }
        }
    }

    indent = depth * 4;
    if (continuation && indent < 480)
        indent += 4;
    if (indent > 500)
        indent = 500;

    insertion[0] = '\n';
    memset(insertion + 1, ' ', indent);
    insertion[indent + 1] = '\0';

    editor_insert_text(&editor, insertion);
}

static void editor_smart_dedent(void)
{
    size_t start = editor_line_start(&editor, editor_current_line(&editor));
    size_t indent = 0;
    size_t word_start;
    size_t word_len;
    size_t remove;
    const char *word;
    size_t cursor = editor.cursor;

    if (cursor < start)
        return;

    if (active_language == 1) {
        size_t first = start;
        while (first < cursor &&
               (editor.data[first] == ' ' || editor.data[first] == '\t'))
            ++first;

        if (first < cursor && editor.data[first] == '}' && first == start)
            return;

        if (first < cursor && editor.data[first] == '}' &&
            first - start >= 4) {
            memmove(editor.data + start, editor.data + start + 4,
                    editor.length - start - 3);
            editor.length -= 4;
            editor.cursor -= 4;
            editor.preferred_column_valid = 0;
        }
        return;
    }

    while (start + indent < cursor &&
           (editor.data[start + indent] == ' ' ||
            editor.data[start + indent] == '\t'))
        ++indent;

    word_start = start + indent;
    word_len = cursor - word_start;

    if (active_language == 2 && word_len == 6)
        word = "elseif";
    else if (word_len == 3)
        word = "end";
    else if (word_len == 5)
        word = "until";
    else if (word_len == 4)
        word = "else";
    else
        return;

    for (size_t i = 0; i < word_len; ++i) {
        if (tolower((unsigned char)editor.data[word_start + i]) != word[i])
            return;
    }

    if (indent == 0)
        return;

    remove = indent < 4 ? indent : 4;

    memmove(editor.data + start + indent - remove,
            editor.data + start + indent,
            editor.length - (start + indent) + 1);

    editor.length -= remove;
    editor.cursor -= remove;
    editor.preferred_column_valid = 0;
}

#ifdef ARD_LINUX_IDE
#include "editor_assist.inc"
#endif
static void handle_key(unsigned long key)
{
    unsigned int flag = (unsigned int)(key & 0xFF);
    unsigned int ch = (unsigned int)((key >> 8) & 0xFF);
    unsigned int scan = (unsigned int)((key >> 16) & 0xFF);

    if (flag != 0)
        return;

    unsigned int controls = get_control_key_state();
    int shift = (controls & 0x03) != 0;
    int ctrl = (controls & 0x0C) != 0;

#ifdef ARD_LINUX_IDE
    if(assist_key(scan,ch,ctrl))return;
#endif
    if (find_mode) {
        if (scan == 1) {
            find_mode = 0;
            set_status("Find cancelled");
            return;
        }
        if (scan == 28 || ch == 13) {
            find_next_match();
            return;
        }
        if (scan == 14 || ch == 8) {
            size_t n = strlen(find_query);
            if (n > 0)
                find_query[n - 1] = '\0';
            find_update_status();
            return;
        }
        if (ch >= 32 && ch <= 126) {
            size_t n = strlen(find_query);
            if (n < sizeof(find_query) - 1) {
                find_query[n] = (char)ch;
                find_query[n + 1] = '\0';
            }
            find_update_status();
            return;
        }
        return;
    }

    if (ctrl && scan == 33) {
        find_mode = 1;
        find_query[0] = '\0';
        find_update_status();
        return;
    }

    if (ctrl && scan == 44) {
        set_status(editor_undo(&editor) ? "Undo" : "Nothing to undo");
        return;
    }
    if (ctrl && scan == 21) {
        set_status(editor_redo(&editor) ? "Redo" : "Nothing to redo");
        return;
    }

    if ((ctrl && (scan == 45 || scan == 47)) ||
        (!ctrl && (scan == 83 || scan == 14 || scan == 28 ||
                   ch == 8 || ch == 13 || ch == 10 || ch == 9 ||
                   (ch >= 32 && ch <= 126))))
        editor_history_begin(&editor);

    if (ctrl) {
        switch (scan) {
        case 30: /* Ctrl+A */
            editor_selection_clear(&editor);
            editor.cursor = 0;
            editor_selection_begin(&editor);
            editor.cursor = editor.length;
            return;

        case 46: /* Ctrl+C */
            clipboard_copy_selection();
            return;

        case 45: /* Ctrl+X */
            clipboard_cut_selection();
            return;

        case 47: /* Ctrl+V */
            clipboard_paste();
            return;

        case 71: /* Ctrl+Home */
            move_cursor(editor_document_start, shift);
            return;

        case 79: /* Ctrl+End */
            move_cursor(editor_document_end, shift);
            return;

        default:
            return;
        }
    }

    switch (scan) {
    case 73: move_cursor(editor_page_up, shift); return;
    case 81: move_cursor(editor_page_down, shift); return;
    case 72: move_cursor(editor_up, shift); return;
    case 80: move_cursor(editor_down, shift); return;
    case 75: move_cursor(editor_left, shift); return;
    case 77: move_cursor(editor_right, shift); return;
    case 71: move_cursor(editor_home, shift); return;
    case 79: move_cursor(editor_end, shift); return;
    case 83: editor_delete(&editor); return;
    case 14: editor_backspace(&editor); return;
    case 28: editor_insert_newline_with_indent(); return;
    default: break;
    }

    if (ch == 8)
        editor_backspace(&editor);
    else if (ch == 13 || ch == 10)
        editor_insert_newline_with_indent();
    else if (ch == 9) {
        char indentation[33];
        size_t width = (size_t)ide_config.tab_size;

        memset(indentation, ' ', width);
        indentation[width] = '\0';

        editor_insert_text(&editor, indentation);
    }
    else if (ch >= 32 && ch <= 126) {
        if(editor_insert(&editor,(char)ch))editor_smart_dedent();
        else set_status("Source size or memory limit reached");
    }
}

static void set_ascii_keyboard_mode(void)
{
#ifdef ARD_LINUX_IDE
    _ksys2(66,1,0);
#else
    __asm__ volatile (
        "int $0x40"
        :
        : "a"(66), "b"(1), "c"(0)
        : "memory"
    );
#endif
}

#ifdef ARD_LINUX_IDE
static const char *resource_path(const char *leaf){
    static char p[4096];int n=snprintf(p,sizeof p,"%s/%s",ard_ide_assets(),leaf);
    return n>=0&&(size_t)n<sizeof p?p:leaf;
}
#else
static const char *resource_path(const char *leaf){return leaf;}
#endif
/* The same native toolbar vocabulary is used by Office and Media. */
static void ide_tool_text(int x,int y,unsigned c,const char *s,size_t n){txt(x,y,c,s,(unsigned)n);}
#ifdef ARD_LINUX_IDE
static ArToolDisplay ide_display={0,2,0};
static void ide_display_apply(void){char pt[8];snprintf(pt,sizeof pt,"%u",ar_display_points[ide_display.point]);setenv("ARDERIUS_UI_FONT",ar_display_families[ide_display.family],1);setenv("ARDERIUS_UI_POINT",pt,1);}
#endif
static int menu_action_enabled(int action);
static void toolbar_button(int x,int type)
{
    static const ArToolIcon icons[]={AR_TI_NEW,AR_TI_OPEN,AR_TI_SAVE,AR_TI_UNDO,AR_TI_BUILD,AR_TI_PLAY,AR_TI_FIND};
    static const char *const names[]={"New","Open","Save","Undo","Build","Run","Find"};
    static const int actions[]={ACT_NEW,ACT_OPEN,ACT_SAVE,ACT_UNDO,ACT_COMPILE,ACT_RUN,ACT_FIND};
    ar_tool_button(rect,ide_tool_text,x,53,29,28,names[type],icons[type],menu_action_enabled(actions[type])?type==5:-1);
}

static void set_status(const char *message)
{
    size_t n = strlen(message);
    if (n >= sizeof(status_message))
        n = sizeof(status_message) - 1;
    memcpy(status_message, message, n);
    status_message[n] = '\0';
}




#define RAD_PREVIEW_X 205
#define RAD_PREVIEW_Y 145
#define RAD_INSPECTOR_X 548
#define RAD_PROPERTY_Y 193
#define RAD_EVENT_GO_Y 425
#define RAD_PROPERTY_H 22

typedef struct {
    const char *label;
    RadProperty property;
    int editable;
} InspectorRow;

static const InspectorRow form_rows[] = {
    {"Title", RAD_PROP_TITLE, 1},
    {"Width", RAD_PROP_WIDTH, 1},
    {"Height", RAD_PROP_HEIGHT, 1},
    {"Components", RAD_PROP_COUNT, 0},
    {"Background", RAD_PROP_BACKGROUND, 1}, {"Accent", RAD_PROP_ACCENT, 1},
    {"Button", RAD_PROP_BUTTON_COLOR, 1}, {"Text", RAD_PROP_TEXT_COLOR, 1}
};

static const InspectorRow component_rows[] = {
    {"Name", RAD_PROP_NAME, 1},
    {"Caption", RAD_PROP_CAPTION, 1},
    {"Left", RAD_PROP_X, 1},
    {"Top", RAD_PROP_Y, 1},
    {"Width", RAD_PROP_WIDTH, 1},
    {"Height", RAD_PROP_HEIGHT, 1},
    {"Type", RAD_PROP_KIND, 0},
    {"ID", RAD_PROP_ID, 0}
};

static const InspectorRow *inspector_rows(
    size_t *count
)
{
    if (rad_selected < 0) {

        *count = sizeof(form_rows) /
                 sizeof(form_rows[0]);

        return form_rows;
    }

    *count = sizeof(component_rows) /
             sizeof(component_rows[0]);

    return component_rows;
}

static char *rad_copy(const char *value)
{
    size_t n = strlen(value) + 1;

    char *copy = malloc(n);

    if (copy)
        memcpy(copy, value, n);

    return copy;
}

static int source_dirty(void)
{
    return source_clean ? strcmp(editor.data, source_clean) != 0 : editor.length != 0;
}

static void source_label(const char *path)
{
    const char *name = strrchr(path, '/');
    snprintf(filename, sizeof(filename), "%s", name ? name + 1 : path);
}

static void source_reset(void)
{
#ifdef ARD_LINUX_IDE
    sql_visible=0;
#endif
    if(!editor_init(&editor,"")){set_status("Out of memory");return;}
    free(source_path); source_path = NULL;
    free(source_clean); source_clean = rad_copy("");
    static const char *names[] = {"main.pas", "main.c", "main.lua"};
    source_label(names[active_language]);
    editor_top_line = 0;
    find_mode = 0;
    rad_visible = 0;
}

static int source_open(const char *path)
{
#ifdef ARD_LINUX_IDE
    sql_visible=0;
#endif
    if (source_dirty()) {
        set_status("Save current source first");
        return 0;
    }
    char *data = sourcefile_read(path, EDITOR_CAPACITY);
    char *name = rad_copy(path);
    if (!data || !name) {
        free(data); free(name);
        set_status("Cannot open source (missing, binary or too large)");
        return 0;
    }
    int lang = art_file_language(path);
    if (lang < 0) lang = active_language;
    int previous_language=active_language;
    if (!select_language(lang)) {
        free(data); free(name); set_status("Source language disabled"); return 0;
    }
    if(!editor_init(&editor,data)){
        select_language(previous_language);
        free(data);free(name);set_status("Cannot allocate source buffer");return 0;
    }
    free(source_path); source_path = name;
    free(source_clean); source_clean = data;
    source_label(path);
    editor_top_line = 0;
    find_mode = 0;
    rad_visible = 0;
    rad_dragging = 0;
    set_status("Source opened");
    return 1;
}

static int source_save(const char *path)
{
    char *name = rad_copy(path);
    char *baseline = rad_copy(editor.data);
    if (!name || !baseline) {
        free(name); free(baseline); set_status("Out of memory"); return 0;
    }
    int replace = source_path && !strcmp(source_path, path);
    int result = sourcefile_write(path, editor.data, editor.length, replace);
    if (result != 1) {
        free(name); free(baseline);
        set_status(result < 0 ? "Existing file protected; use another name" :
                               "Source save failed; check backup or .new");
        return 0;
    }
    source_label(name);
    free(source_path); source_path = name;
    free(source_clean); source_clean = baseline;
    if(project_active&&art_file_language(name)>=0&&!project_register(name))
        set_status("Source saved; could not add to project");
    else set_status("Source saved");
    return 1;
}

#ifdef ARD_LINUX_IDE
static int same_file(const char *a,const char *b){
    struct stat x,y;return a&&b&&(!strcmp(a,b)||(stat(a,&x)==0&&stat(b,&y)==0&&x.st_dev==y.st_dev&&x.st_ino==y.st_ino));
}
static void sql_open_user(const char *path,int create){
    if(same_file(path,project_db_path)||same_file(path,resource_path("library/catalog.db"))){
        set_status("Select a user database, not the IDE project or catalog");return;
    }
    sql_visible=1;rad_visible=0;
    ard_workspace_open(&user_sql,path,create);set_status(user_sql.status);
}
static void sql_execute(void){
    ard_workspace_run(&user_sql);set_status(user_sql.status);
}
#endif
static unsigned inspector_id(void)
{
    return rad_selected >= 0 ? rad_form.components[rad_selected].id : 0;
}

static size_t inspector_events(RadEventType *rows)
{
    size_t n = 0;
    for (int i = 0; i < RAD_EV_COUNT; ++i)
        if (rad_form_event_supported(&rad_form, inspector_id(), (RadEventType)i))
            rows[n++] = (RadEventType)i;
    return n;
}

static void rad_text(
    int x, int y,
    int width,
    unsigned color,
    const char *value,
    int tail
)
{
    char buffer[128];

    if (width < 8 || !value)
        return;

    size_t n = strlen(value);
    size_t limit = (size_t)width / 8;

    if (limit >= sizeof(buffer))
        limit = sizeof(buffer) - 1;

    if (n > limit) {

        if (tail)
            value += n - limit;

        n = limit;
    }

    memcpy(buffer, value, n);
    buffer[n] = '\0';

    txt(x, y, color, buffer, (unsigned)n);
}

static void rad_cancel_input(void)
{
#ifdef ARD_LINUX_IDE
    if(ide_browse){ar_file_free(&ide_browser);ide_browse=0;}
#endif
    free(rad_input);

    rad_input = NULL;
    rad_input_length = 0;
    rad_input_capacity = 0;
    rad_input_mode = RAD_INPUT_NONE;
    rad_input_all = 0;
}

#ifdef ARD_LINUX_IDE
enum {DBG_LOCALS,DBG_WATCHES,DBG_STACK,DBG_BREAKS,DBG_TRACE,DBG_MEMORY,DBG_REGS,DBG_THREADS};
static const ArDebugList *debug_rows(void){
    const ArDebugModel *d=ard_ide_debug_model();
    return debug_tab==DBG_LOCALS?&d->locals:debug_tab==DBG_WATCHES?&d->watches:debug_tab==DBG_STACK?&d->stack:debug_tab==DBG_BREAKS?&d->breakpoints:debug_tab==DBG_TRACE?&d->trace:debug_tab==DBG_MEMORY?&d->memory:debug_tab==DBG_REGS?&d->registers:&d->threads;
}
static void debug_tab_open(int tab){debug_panel=1;compiler_view=0;debug_tab=tab;debug_first=0;}
static void debug_goto(const char *path,size_t line){
    if(!path||!*path||!line)return;
    if(source_dirty()){set_status("Save edited source before debugger navigation");return;}
    if(!same_file(source_path,path)&&!source_open(path))return;
    if(line<=editor_line_count(&editor)){editor_selection_clear(&editor);editor.cursor=editor_line_start(&editor,line-1);editor_ensure_cursor_visible();}
}
static void debug_sync(void){
    const ArDebugModel *d=ard_ide_debug_model();
    if(d->stop_revision==debug_last_stop)return;
    debug_last_stop=d->stop_revision;
    if(d->state==ARD_DBG_PAUSED){
        debug_first=0;
        if(ard_ide_debug_is_native()&&debug_panel){if(debug_tab==DBG_REGS)ard_ide_debug_inspect(ARD_INSPECT_REGISTERS);else if(debug_tab==DBG_THREADS)ard_ide_debug_inspect(ARD_INSPECT_THREADS);}
        /* Follow the current file automatically; open other files on explicit stack selection. */
        if(!source_dirty()&&same_file(source_path,d->path)&&d->line&&d->line<=editor_line_count(&editor)){
            editor_selection_clear(&editor);editor.cursor=editor_line_start(&editor,d->line-1);
        }
    }
}
static void debug_draw(void){
    const ArDebugModel *d=ard_ide_debug_model();const ArDebugList *l=debug_rows();
    const char *state=d->state==ARD_DBG_PAUSED?"Paused":d->state==ARD_DBG_RUNNING?"Running":d->state==ARD_DBG_EXITED?"Finished":"Idle";
    char head[256];if(d->line)snprintf(head,sizeof head,"%s | %s  line %zu",state,d->function?d->function:"",d->line);else snprintf(head,sizeof head,"%s",state);
    rect(187,350,611,180,WHITE);rect(187,350,611,25,0x354A61);rad_text(197,357,552,WHITE,head,0);T(770,357,WHITE,"X");
    const char *tabs[]={"Locals","Watch","Stack","Breaks","Trace","Memory","Regs","Threads"};
    for(int i=0;i<8;i++){int x=190+i*66;rect(x,378,64,21,i==debug_tab?0xDCE8F5:MENU);rad_text(x+2,384,60,TEXT,tabs[i],0);}
    rect(727,378,31,21,MENU);T(734,384,TEXT,"<");rect(762,378,31,21,MENU);T(770,384,TEXT,">");
    rect(190,402,603,18,PANEL);T(197,407,MUTED,"Name / Expression");T(441,407,MUTED,"Value / Location");
    if(debug_first>=l->count)debug_first=l->count?((l->count-1)/6)*6:0;
    for(size_t j=0;j<6&&debug_first+j<l->count;j++){
        size_t i=debug_first+j;const ArDebugRow *r=l->rows+i;int y=422+(int)j*17;
        if((debug_tab==DBG_STACK&&i==d->selected_frame)||j%2)rect(190,y,603,17,debug_tab==DBG_STACK&&i==d->selected_frame?0xDCE8F5:PANEL);
        rad_text(197,y+3,237,TEXT,debug_tab==DBG_TRACE?r->value:r->name,0);
        if(debug_tab==DBG_STACK||debug_tab==DBG_BREAKS||debug_tab==DBG_TRACE){char loc[512];snprintf(loc,sizeof loc,"%s:%zu%s%s",r->path,r->line,debug_tab==DBG_BREAKS&&*r->value?" if ":debug_tab==DBG_TRACE?" | ":"",debug_tab==DBG_BREAKS||debug_tab==DBG_TRACE?r->value:"");rad_text(441,y+3,346,TEXT,loc,0);}
        else if(debug_tab==DBG_MEMORY)rad_text(330,y+3,461,TEXT,r->value,0);else rad_text(441,y+3,346,TEXT,r->value,0);
    }
    if(!l->count)rad_text(197,428,590,MUTED,debug_tab==DBG_WATCHES?"Build > Debugger > Add Watch...":debug_tab==DBG_BREAKS?"Click the source gutter to set a breakpoint.":"No values until execution pauses.",0);
}
static int debug_mouse(int x,int y,int pressed){
    if(!debug_panel||x<187||x>=798||y<350||y>=530)return 0;
    if(!pressed)return 1;
    if(y<375&&x>=760){debug_panel=0;return 1;}
    if(y>=378&&y<400){if(x>=190&&x<718){int i=(x-190)/66;if(i<8){debug_tab_open(i);if(i==DBG_REGS)ard_ide_debug_inspect(ARD_INSPECT_REGISTERS);else if(i==DBG_THREADS)ard_ide_debug_inspect(ARD_INSPECT_THREADS);}}else if(x>=727&&x<758){debug_first=debug_first>=6?debug_first-6:0;}else if(x>=762&&debug_first+6<debug_rows()->count)debug_first+=6;return 1;}
    if(y>=422&&y<524&&(debug_tab==DBG_STACK||debug_tab==DBG_BREAKS||debug_tab==DBG_TRACE)){
        size_t i=debug_first+(size_t)(y-422)/17;const ArDebugList *rows=debug_rows();
        if(i<rows->count){const ArDebugRow *r=rows->rows+i;if(debug_tab==DBG_STACK){if(ard_ide_debug_select_frame(i))debug_goto(r->path,r->line);}else debug_goto(r->path,r->line);}
    }
    return 1;
}
static void debug_toggle_at(size_t line){
    if(!source_path||source_dirty())set_status("Save source before setting breakpoints");
    else {if(ard_ide_breakpoint_toggle(source_path,line)&&project_active)project_dirty=1;set_status(ard_ide_build_message());}
}
static int verify_begin(int mode,const char *suite){
 if(!source_path||source_dirty()){set_status("Save source before verification");return 0;}
 int ok=ard_ide_verify_file(active_language,source_path,mode,suite);set_status(ard_ide_build_message());
 if(ok){debug_panel=0;compiler_view=1;compiler_follow=1;compiler_scroll=0;compiler_total=0;}
 return ok;
}
static void debug_dispatch(int command){
    if(command==ARD_DEBUG_LOCALS)debug_tab_open(DBG_LOCALS);
    else if(command==ARD_DEBUG_STACK)debug_tab_open(DBG_STACK);
    else {debug_panel=1;compiler_view=0;}
    ard_ide_debug_command(command);set_status(ard_ide_build_message());
}
#endif

static int rad_begin_input(
    int mode,
    const char *value
)
{
    rad_cancel_input();

    rad_input = rad_copy(value);

    if (!rad_input) {

        set_status("Cannot allocate property input");

        return 0;
    }

    rad_input_length = strlen(rad_input);

    rad_input_capacity = rad_input_length + 1;

    rad_input_mode = mode;
    rad_input_all = 1;

    return 1;
}

static int rad_append_character(char ch)
{
    if (rad_input_all) {

        rad_input_length = 0;
        rad_input[0] = '\0';
        rad_input_all = 0;
    }

    if(rad_input_mode==RAD_INPUT_SQL_EDIT&&rad_input_length+1>=4096)return 0;
    if (rad_input_length + 2 > rad_input_capacity) {

        size_t capacity =
            rad_input_capacity < 32 ?
            32 : rad_input_capacity * 2;

        if (capacity < rad_input_capacity)
            return 0;

        char *next = realloc(rad_input, capacity);

        if (!next)
            return 0;

        rad_input = next;
        rad_input_capacity = capacity;
    }

    rad_input[rad_input_length++] = ch;
    rad_input[rad_input_length] = '\0';

    return 1;
}

/* =========================================================
 * DOCUMENT CONTROLLER
 * ========================================================= */

static void rad_close_document(void)
{
    rad_cancel_input();

#ifdef ARD_LINUX_IDE
    rad_snapshot_free(&design_before);ar_history_clear(&design_history);design_drag_changed=design_resize=0;design_list_first=0;
#endif
    rad_form_free(&rad_form);

    free(rad_filename);
    rad_filename = NULL;
    for (int i = 0; i < 3; ++i) {
        free(rad_generated_paths[i]);
        rad_generated_paths[i] = NULL;
    }
    rad_edit_event = RAD_EV_COUNT;
    rad_events_tab = 0;
    rad_ready = 0;
    rad_visible = 0;
    rad_dirty = 0;
    rad_selected = -1;
    rad_dragging = 0;
}

static int rad_new_document(void)
{
    RadForm next = {0};

    if (!rad_form_init(&next)) {

        set_status("Cannot allocate form document");

        return 0;
    }

    rad_close_document();

    rad_form = next;
    rad_ready = 1;
    rad_visible = 1;
    rad_dirty = 1;
    rad_inspector_visible = 1;

    if(project_active)project_dirty=1;
    set_status("New form document");

    return 1;
}

static int ensure_rad_form(void)
{
    return rad_ready || rad_new_document();
}

static int rad_open_document(const char *filename)
{
    RadForm next = {0};

    char *path = rad_copy(filename);

    if (!path)
        return 0;

    if (rad_document_load(&next, filename) != RAD_OK) {

        free(path);

        set_status("Invalid or unreadable form file");

        return 0;
    }

    rad_close_document();

    rad_form = next;
    rad_filename = path;

    rad_ready = 1;
    rad_visible = 1;
    rad_inspector_visible = 1;
    rad_dirty = 0;

    if(project_active)project_dirty=1;
    set_status("Form document opened");

    return 1;
}

static int rad_save_document(const char *filename)
{
    if (!rad_ready || !filename || !*filename)
        return 0;

    /*
     * Save As never silently overwrites another form.
     */
    if (!rad_filename ||
        strcmp(filename, rad_filename) != 0) {

        FILE *existing = fopen(filename, "rb");

        if (existing) {

            fclose(existing);

            set_status("File exists; choose another name");

            return 0;
        }
    }

    char *path = rad_copy(filename);

    if (!path)
        return 0;

    if (rad_document_save(
            &rad_form,
            filename
        ) != RAD_OK) {

        free(path);

        set_status("Save failed; check .new/.bak files");

        return 0;
    }

    free(rad_filename);

    rad_filename = path;
    if(project_active)project_dirty=1;
    rad_dirty = 0;

    set_status("Form document saved");

    return 1;
}

static void project_clear(void)
{
#ifdef ARD_LINUX_IDE
    if(project_active)ard_ide_debug_project_clear();
#endif
    free(project_db_path);project_db_path=NULL;
    art_files_free(&project_files);
    project_active=project_dirty=0;project_selected=SIZE_MAX;project_scroll=0;
}
static void project_start(void)
{
    project_clear();project_active=project_dirty=1;project_language=active_language;
}
static void project_reveal(size_t i)
{
    project_selected=i;
    if(i==SIZE_MAX)return;
    if(i<project_scroll)project_scroll=i;
    if(i>=project_scroll+PROJECT_ROWS)project_scroll=i-PROJECT_ROWS+1;
}
static int project_register(const char *path)
{
    int lang=art_file_language(path);
    if(lang<0)return 0;
    size_t i=art_files_find(&project_files,path);
    if(i!=SIZE_MAX){project_reveal(i);return 1;}
    if(!art_files_add(&project_files,path,lang))return 0;
    i=project_files.count-1;
    if(!art_files_main(&project_files)&&art_file_is_executable(path))
        art_files_set_main(&project_files,i);
    project_dirty=1;project_reveal(i);return 1;
}
static void project_add_file(const char *path)
{
    if(!project_active||art_file_language(path)<0){
        set_status("Choose a Pascal, C, Lua or include file");return;
    }
    char *data=sourcefile_read(path,EDITOR_CAPACITY);
    if(!data){set_status("Cannot read source file");return;}
    free(data);
    set_status(project_register(path)?"File registered (not copied)":"Cannot register file");
}
static void project_open_selected(void)
{
    if(project_selected>=project_files.count){set_status("Select a project file");return;}
    source_open(project_files.items[project_selected].path);
}
static int project_save_form(const char *path)
{
    if(!art_sql_verified()){
        set_status("Run sql-probe.kex first to enable project SQL");return 0;
    }
    if(source_dirty()){set_status("Save current source first");return 0;}
    if(!project_active&&!rad_ready&&!source_path){set_status("Create project or source first");return 0;}
    /* For a new project made from a source document, attach its saved file. */
    if(!project_active){
        project_start();
        if(source_path&&art_file_language(source_path)>=0&&!project_register(source_path)){
            project_clear();set_status("Cannot register current source");return 0;
        }
    }
    char *name=rad_copy(path);
    if(!name){set_status("Out of memory");return 0;}
    int replace=project_db_path&&!strcmp(path,project_db_path);
    #ifdef ARD_LINUX_IDE
    int saved=art_project_save_extended(path,rad_ready?&rad_form:NULL,project_language,&project_files,replace,ard_ide_debug_project_save,NULL);
#else
    int saved=art_project_save_full(path,rad_ready?&rad_form:NULL,project_language,&project_files,replace);
#endif
    if(!saved){
        free(name);set_status("Project save failed or existing file protected");return 0;
    }
    free(project_db_path);project_db_path=name;
    project_dirty=rad_dirty=0;
    set_status("SQLite project saved");return 1;
}
static int project_open_form(const char *path)
{
#ifdef ARD_LINUX_IDE
    if(ard_ide_running()){set_status("End current process before opening project");return 0;}
#endif
    if(!art_sql_verified()){set_status("SQLite backend unavailable");return 0;}
    if(source_dirty()){set_status("Save current source first");return 0;}
    ArtProjectFiles next_files={0};RadForm next={0};int language=0,present=0;
    char *name=rad_copy(path);
    if(!name||!art_project_load_full(path,&next,&present,&language,&next_files)){
        free(name);rad_form_free(&next);art_files_free(&next_files);
        set_status("Invalid or unreadable project database");return 0;
    }
    if(!select_language(language)){
        free(name);rad_form_free(&next);art_files_free(&next_files);
        set_status("Enable the project language first");return 0;
    }
    source_reset();rad_close_document();project_clear();
    project_files=next_files;project_db_path=name;project_active=1;project_language=language;
    rad_form=next;rad_ready=present;rad_visible=0;rad_inspector_visible=1;
    rad_dirty=project_dirty=0;
    const ArtProjectFile *main=art_files_main(&project_files);
    if(main){
        project_reveal((size_t)(main-project_files.items));
        if(!source_open(main->path)){set_status("Project opened; main source unavailable");return 1;}
    } else if(present)rad_visible=1;
    #ifdef ARD_LINUX_IDE
    if(!ard_ide_debug_project_load(path)){ard_ide_debug_project_clear();set_status("Project opened; debugger settings invalid");return 1;}
#endif
    set_status("SQLite project opened");return 1;
}
static void project_build_main(void)
{
    const ArtProjectFile *main=art_files_main(&project_files);
    if(!main){set_status("Select a main source file");return;}
    if(source_dirty()){set_status("Save current source before building");return;}
    int lang=main->language;
    if((lang==0&&!ide_config.language_pascal)||(lang==1&&!ide_config.language_c)||
       (lang==2&&!ide_config.language_lua)){set_status("Main language disabled");return;}
    if(lang==2){
#ifdef ARD_LINUX_IDE
        ard_ide_run_file(2,main->path);set_status(ard_ide_build_message());
#else
        char *code=sourcefile_read(main->path,EDITOR_CAPACITY);
        if(!code){set_status("Cannot read Lua main source");return;}
        lua_output[0]=0;
        int rc=lua_runtime_run(code,strlen(code),lua_output,sizeof(lua_output));
        free(code);
        set_status(lua_output[0]?lua_output:rc?"Lua execution failed":"Lua main executed");
#endif
    } else {
        #ifdef ARD_LINUX_IDE
        ard_ide_run_file(lang,main->path);set_status(ard_ide_build_message());
#else
        int rc=compiler_compile_file(lang,main->path);
        if(rc==COMPILER_OK)set_status("Main compiler started");
        else if(rc==COMPILER_NOT_FOUND)set_status("Compiler not found - check compiler.ini");
        else set_status("Main build could not be started");
#endif
    }
}
static int project_switch(int action)
{
    return action==ACT_PROJECT_OPEN||action==ACT_PROJECT_NEW||action==ACT_PROJECT_CLOSE||
           action==ACT_WIZARD_APPLY||action==ACT_EXIT;
}

static void rad_perform_action(int action)
{
    switch (action) {

    case ACT_FORM_NEW:
        rad_new_document();
        break;

    case ACT_FORM_OPEN:
        rad_begin_input(
            RAD_INPUT_OPEN,
            "form1.frm"
        );

        break;

    case ACT_PROJECT_NEW:
        source_reset();rad_close_document();project_start();
        set_status("New empty project");break;
    case ACT_PROJECT_CLOSE:
        source_reset();rad_close_document();project_clear();
        set_status("Project closed");break;
    case ACT_PROJECT_OPEN:
        rad_begin_input(RAD_INPUT_PROJECT_OPEN,"project.db");
        break;

    case ACT_WIZARD_APPLY:
        wizard_apply();
        break;

    case ACT_FORM_CLOSE:
        if(project_active){rad_visible=0;set_status("Form hidden; still in project");}
        else {rad_close_document();set_status("Form closed");}
        break;

    case ACT_EXIT:
        exit_requested = 1;
        break;
    }
}

static void rad_request_action(int action)
{
    menu_reset(&menu_state);
    #ifdef ARD_LINUX_IDE
    if(project_switch(action)&&ard_ide_running()){set_status("End current process before switching projects");return;}
#endif
    if (project_switch(action) && source_dirty()) {
        set_status("Save source first or File > Discard Changes");
        return;
    }

    if ((project_switch(action)&&project_active&&(project_dirty||rad_dirty)) ||
        (rad_ready&&rad_dirty&&action!=ACT_FORM_CLOSE&&ide_config.confirm_unsaved_close) ||
        (rad_ready&&rad_dirty&&action==ACT_FORM_CLOSE&&!project_active&&ide_config.confirm_unsaved_close)) {

        rad_cancel_input();

        rad_confirm_action = action;

        set_status(project_active?"Unsaved project: S / D / Esc":"Unsaved form: S / D / Esc");

        return;
    }

    rad_perform_action(action);
}

static int component_to_rad(int component)
{
    switch (component) {
    case COMPONENT_BUTTON: return RAD_BUTTON;
    case COMPONENT_LABEL: return RAD_LABEL;
    case COMPONENT_EDIT: return RAD_EDIT;
    case COMPONENT_CHECKBOX: return RAD_CHECKBOX;
    case COMPONENT_RADIOBUTTON: return RAD_RADIOBUTTON;
    case COMPONENT_LISTBOX: return RAD_LISTBOX;
    case COMPONENT_COMBOBOX: return RAD_COMBOBOX;
    case COMPONENT_PANEL: return RAD_PANEL;
    case COMPONENT_MEMO: return RAD_MEMO;
    default: return -1;
    }
}

/* =========================================================
 * SCALABLE DESIGN PREVIEW
 * ========================================================= */

static MenuRect rad_preview_bounds(void)
{
    MenuRect r = {
        RAD_PREVIEW_X,
        RAD_PREVIEW_Y,
        rad_form.width,
        rad_form.height
    };

    int max_width =
        rad_inspector_visible ? 334 : 585;

    int max_height = 378;

    if (r.w > max_width || r.h > max_height) {

        if (r.w * max_height > r.h * max_width) {

            r.h = r.h * max_width / r.w;
            r.w = max_width;
        }
        else {

            r.w = r.w * max_height / r.h;
            r.h = max_height;
        }
    }

    if (r.w < 1)
        r.w = 1;

    if (r.h < 1)
        r.h = 1;

    return r;
}

static void draw_rad_inspector(void)
{
    if (!rad_inspector_visible)
        return;

    int x = RAD_INSPECTOR_X;

    rect(x, 119, 249, 410, PANEL);
    rect(x, 119, 249, 25, MENU);

    rad_text(
        x + 7, 125,
        236, TEXT,
        "Object Inspector", 0
    );

    rect(x + 1, 145, 247, 22, 0xDCE8F5);

    const char *selected_name =
        rad_selected >= 0 ?
        rad_form.components[rad_selected].name :
        rad_form.title;

    rad_text(
        x + 6, 150,
        165, TEXT,
        selected_name, 0
    );

    rad_text(
        x + 183, 150,
        60, TEXT,
        "Form", 0
    );

    rect(x + 1, 169, 123, 22, rad_events_tab ? MENU : 0xDCE8F5);
    rect(x + 125, 169, 123, 22, rad_events_tab ? 0xDCE8F5 : MENU);
    rad_text(x + 7, 172, 112, TEXT, "Properties", 0);
    rad_text(x + 131, 172, 112, TEXT, "Events", 0);

    if (rad_events_tab) {
        RadEventType rows[RAD_EV_COUNT];
        size_t count = inspector_events(rows);
        unsigned id = inspector_id();
        for (size_t i = 0; i < count; ++i) {
            int y = RAD_PROPERTY_Y + (int)i * RAD_PROPERTY_H;
            const char *value = rad_events_get(&rad_form.events, id, rows[i]);
            int selected = rad_edit_event == rows[i] && rad_edit_event_id == id;
            int editing = selected && rad_input_mode == RAD_INPUT_EVENT;
            rect(x + 1, y, 247, RAD_PROPERTY_H - 1, WHITE);
            rect(x + 88, y, 1, RAD_PROPERTY_H - 1, BORDER);
            if (selected)
                rect(x + 90, y, 157, RAD_PROPERTY_H - 1, 0xDCE8F5);
            rad_text(x + 5, y + 3, 81, TEXT, rad_event_name(rows[i]), 0);
            rad_text(x + 94, y + 3, 149, TEXT,
                     editing ? rad_input : value ? value : "", editing);
        }
        rad_text(x + 7, 320, 236, MUTED, "Click a row to assign", 0);
        rad_text(x + 7, 340, 236, MUTED, "Enter saves / Esc cancels", 0);
        rad_text(x + 7, 360, 236, MUTED, "Empty name removes binding", 0);
        rect(x + 7, RAD_EVENT_GO_Y, 234, 24, MENU);
        rad_text(x + 12, RAD_EVENT_GO_Y + 4, 222, TEXT, "Go to handler (F4)", 0);
        return;
    }

    size_t count;

    const InspectorRow *rows =
        inspector_rows(&count);

    for (size_t i = 0; i < count; ++i) {

        int y = RAD_PROPERTY_Y +
            (int)i * RAD_PROPERTY_H;

        char number[32];

        const char *value = rad_property_text(
            &rad_form,
            rad_selected,
            rows[i].property,
            number,
            sizeof(number)
        );

        int editing =
            rad_input_mode == RAD_INPUT_PROPERTY &&
            rad_edit_target == rad_selected &&
            rad_edit_property == rows[i].property;

        rect(
            x + 1, y,
            247, RAD_PROPERTY_H - 1,
            WHITE
        );

        rect(
            x + 88, y,
            1, RAD_PROPERTY_H - 1,
            BORDER
        );

        rad_text(
            x + 5, y + 3,
            81, TEXT,
            rows[i].label, 0
        );

        if (editing) {

            rect(
                x + 90, y,
                157, RAD_PROPERTY_H - 1,
                0xDCE8F5
            );

            value = rad_input;
        }

        rad_text(
            x + 94, y + 3,
            149,
            rows[i].editable ? TEXT : MUTED,
            value,
            editing
        );
    }

#ifdef ARD_LINUX_IDE
    if(rad_selected>=0){
        rect(x+6,410,115,24,MENU);T(x+11,416,TEXT,"Duplicate");
        rect(x+128,410,114,24,MENU);T(x+133,416,TEXT,"Delete");
        rect(x+6,440,115,24,MENU);T(x+11,446,TEXT,"Front");
        rect(x+128,440,114,24,MENU);T(x+133,446,TEXT,"Back");
        rad_text(x+6,480,236,MUTED,"Drag corner to resize",0);
    }
#endif
    if (rad_input_mode == RAD_INPUT_PROPERTY) {

        rad_text(
            x + 7, 505,
            236, MUTED,
            "Enter: apply", 0
        );

        rad_text(
            x + 124, 505,
            118, MUTED,
            "Esc: cancel", 0
        );
    }
}

static void draw_rad_preview(void)
{
    rect(187, 118, 611, 412, 0xD5D5D5);

    MenuRect view = rad_preview_bounds();

    rect(
        view.x - 1,
        view.y - 21,
        view.w + 2,
        view.h + 22,
        BORDER
    );

    rect(
        view.x, view.y - 20,
        view.w, 19, rad_form.accent
    );

    rad_text(
        view.x + 5,
        view.y - 17,
        view.w - 25,
        WHITE,
        rad_form.title,
        0
    );

    if (rad_dirty)
        rad_text(
            view.x + view.w - 13,
            view.y - 17,
            12, BLUE, "*", 0
        );

    rect(
        view.x, view.y,
        view.w, view.h,
        rad_form.background
    );

#ifdef ARD_LINUX_IDE
    if(design_grid){int dx=8*view.w/rad_form.width,dy=8*view.h/rad_form.height;if(dx>=5&&dy>=5)for(int gy=dy;gy<view.h;gy+=dy)for(int gx=dx;gx<view.w;gx+=dx)rect(view.x+gx,view.y+gy,1,1,0xBBC6CE);}
#endif
    for (size_t i = 0; i < rad_form.count; ++i) {

        const RadComponent *c =
            &rad_form.components[i];

        int x = view.x +
            c->x * view.w / rad_form.width;

        int y = view.y +
            c->y * view.h / rad_form.height;

        int right = view.x +
            (c->x + c->width) *
            view.w / rad_form.width;

        int bottom = view.y +
            (c->y + c->height) *
            view.h / rad_form.height;

        int w = right - x;
        int h = bottom - y;

        if (w < 1)
            w = 1;

        if (h < 1)
            h = 1;

        unsigned background = rad_form.background;

        if (c->kind == RAD_BUTTON ||
            c->kind == RAD_PANEL)
            background = rad_form.button;

        if (c->kind != RAD_LABEL) {

            rect(x, y, w, h, rad_form.accent);

            rect(
                x + 1, y + 1,
                w - 2, h - 2,
                background
            );
        }

        if (h >= 16) {

            if ((c->kind == RAD_CHECKBOX ||
                 c->kind == RAD_RADIOBUTTON) &&
                w >= 25) {

                rect(x + 3, y + 3, 13, 13, BORDER);
                rect(x + 4, y + 4, 11, 11, WHITE);

                rad_text(
                    x + 20, y + 3,
                    w - 23, rad_form.text,
                    c->caption, 0
                );
            }

            else
                rad_text(
                    x + 4, y + 3,
                    w - 8, rad_form.text,
                    c->caption, 0
                );
        }

        if (rad_selected == (int)i) {

            rect(x, y, w, 1, BLUE);
            rect(x, y + h - 1, w, 1, BLUE);

            rect(x, y, 1, h, BLUE);
            rect(x + w - 1, y, 1, h, BLUE);
#ifdef ARD_LINUX_IDE
            int handle=w<8?w:8;if(h<handle)handle=h;
            rect(x+w-handle,y+h-handle,handle,handle,BLUE);
#endif
        }
    }

    draw_rad_inspector();
}

static void rad_preview_mouse(
    int x,
    int y,
    unsigned long event
)
{
    int pressed = (event & (1UL << 8)) != 0;

    if (rad_inspector_visible &&
        x >= RAD_INSPECTOR_X &&
        !rad_dragging) {

        if (!pressed)
            return;

        if (y >= 145 && y < 167) {

            rad_cancel_input();

            rad_selected = -1;

            draw_interface();

            return;
        }

        if (y >= 169 && y < 191) {
            rad_cancel_input();
            rad_events_tab = x >= RAD_INSPECTOR_X + 125;
            draw_interface();
            return;
        }

        if (rad_events_tab) {
            if (y >= RAD_EVENT_GO_Y && y < RAD_EVENT_GO_Y + 24) {
                if (rad_input_mode == RAD_INPUT_EVENT) {
                    set_status("Press Enter to apply event first");
                } else rad_goto_handler();
                draw_interface();
                return;
            }
            if (y >= RAD_PROPERTY_Y) {
                RadEventType rows[RAD_EV_COUNT];
                size_t count = inspector_events(rows);
                size_t i = (size_t)(y - RAD_PROPERTY_Y) / RAD_PROPERTY_H;
                if (i < count) {
                    unsigned id = inspector_id();
                    const char *value = rad_events_get(&rad_form.events, id, rows[i]);
                    rad_edit_event = rows[i]; rad_edit_event_id = id;
                    if (value) {
                        rad_begin_input(RAD_INPUT_EVENT, value);
                    } else {
                        const char *name = rad_selected < 0 ? "Form" :
                            rad_form.components[rad_selected].name;
                        const char *ev = rad_event_name(rows[i]) + 2;
                        size_t len = strlen(name) + strlen(ev) + 1;
                        char *suggestion = malloc(len);
                        if (suggestion) {
                            snprintf(suggestion, len, "%s%s", name, ev);
                            rad_begin_input(RAD_INPUT_EVENT, suggestion);
                            free(suggestion);
                        } else set_status("Out of memory");
                    }
                    draw_interface();
                }
            }
            return;
        }

#ifdef ARD_LINUX_IDE
        if(rad_selected>=0&&((y>=410&&y<434)||(y>=440&&y<464))){
            int left=x<RAD_INSPECTOR_X+125;
            design_action(y<440?(left?ACT_RAD_DUPLICATE:ACT_COMPONENT_DELETE):(left?ACT_RAD_FRONT:ACT_RAD_BACK));draw_interface();return;
        }
#endif
        if (y >= RAD_PROPERTY_Y) {

            size_t count;

            const InspectorRow *rows =
                inspector_rows(&count);

            size_t index =
                (size_t)(y - RAD_PROPERTY_Y) /
                RAD_PROPERTY_H;

            if (index < count &&
                rows[index].editable) {

                char number[32];

                const char *value = rad_property_text(
                    &rad_form,
                    rad_selected,
                    rows[index].property,
                    number,
                    sizeof(number)
                );

                /*
                 * Copy before cancelling any previous input.
                 */
                char *copy = rad_copy(value);

                if (copy) {

                    rad_edit_target = rad_selected;
                    rad_edit_property =
                        rows[index].property;

                    rad_begin_input(
                        RAD_INPUT_PROPERTY,
                        copy
                    );

                    free(copy);
                }

                draw_interface();
            }
        }

        return;
    }

    MenuRect r = rad_preview_bounds();

    int local_x =
        (x - r.x) * rad_form.width / r.w;

    int local_y =
        (y - r.y) * rad_form.height / r.h;

    int redraw = 0;
#ifdef ARD_LINUX_IDE
    if(pressed){
        design_end_drag();rad_cancel_input();int hit=-1;
        if(x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h){
            if(rad_selected>=0){RadComponent *c=&rad_form.components[rad_selected];int rx=r.x+(c->x+c->width)*r.w/rad_form.width,by=r.y+(c->y+c->height)*r.h/rad_form.height;
                if(x>=rx-8&&x<rx&&y>=by-8&&y<by){hit=rad_selected;design_resize=1;}}
            if(hit<0)hit=rad_form_hit(&rad_form,local_x,local_y);
        }
        rad_selected=hit;
        if(hit>=0){RadComponent *c=&rad_form.components[hit];if(event&1UL&&design_start()){rad_dragging=1;rad_drag_x=design_resize?local_x-c->width:local_x-c->x;rad_drag_y=design_resize?local_y-c->height:local_y-c->y;}set_status(c->name);}
        draw_interface();return;
    }
    if(rad_dragging&&rad_selected>=0){
        if(event&1UL){RadComponent *c=&rad_form.components[rad_selected];int xx=local_x-rad_drag_x,yy=local_y-rad_drag_y;
            if(design_grid){xx=xx<0?0:((xx+4)/8)*8;yy=yy<0?0:((yy+4)/8)*8;}
            int moved=design_resize?rad_design_geometry(&rad_form,(size_t)rad_selected,c->x,c->y,xx,yy,1):rad_design_geometry(&rad_form,(size_t)rad_selected,xx,yy,c->width,c->height,1);
            if(moved)design_drag_changed=1;
        }else design_end_drag();
        draw_interface();
    }
    (void)redraw;
#else
    if (pressed) {

        rad_cancel_input();

        rad_selected = rad_form_hit(
            &rad_form,
            local_x,
            local_y
        );

        rad_dragging = rad_selected >= 0;

        if (rad_selected >= 0) {

            RadComponent *c =
                &rad_form.components[rad_selected];

            rad_drag_x = local_x - c->x;
            rad_drag_y = local_y - c->y;

            set_status(c->name);
        }

        redraw = 1;
    }

    if (!(event & 1UL))
        rad_dragging = 0;

    if (rad_dragging && rad_selected >= 0) {

        if (rad_form_move(
                &rad_form,
                (size_t)rad_selected,
                local_x - rad_drag_x,
                local_y - rad_drag_y
            )) {

            rad_dirty = 1;
            redraw = 1;
        }
    }

    if (redraw)
        draw_interface();
#endif
}

/* =========================================================
 * KEYBOARD PROPERTY EDITOR AND FILE PROMPTS
 * ========================================================= */

#define WIZ_TOP 398
#define WIZ_STEP 25
#define WIZ_VALUE_X 340
#define WIZ_VALUE_W 280

static int wizard_rebuild(WizardChoice next)
{
    if(!wizard_build(&wiz_catalog,&next,&wiz_preview)) {
        set_status("Wizard recipe could not be assembled");return 0;
    }
    wiz_choice=next;
#ifdef ARD_LINUX_IDE
    if(wiz_data){
        ArdDbProfile p;
        if(next.language!=1||next.layout==4||!wiz_catalog.native||!ard_db_profile_load(wiz_catalog.db,next.category,&p)){
            wiz_data=0;set_status("SQL profile unavailable for this language / layout / category");
        }else {
            p.operations=wiz_ops;p.layout=next.layout;if(wiz_fields&&p.count>2)p.count=2;
            p.background=wiz_preview.background;p.accent=wiz_preview.accent;p.button=wiz_preview.button;p.text=wiz_preview.text;
            wiz_db_profile=p;
        }
    }
#endif
    return 1;
}

static void wizard_close(void)
{
    wizard_visible=0;wizard_dropdown=-1;
#ifdef ARD_LINUX_IDE
    wiz_data=0;
#endif
    for(int i=0;i<3;++i)wizard_list_free(&wiz_choices[i]);
    wizard_catalog_close(&wiz_catalog);rad_form_free(&wiz_preview);
}

static void wizard_open(void)
{
    if(wizard_visible)return;
#ifdef ARD_LINUX_IDE
    sql_visible=0;wiz_data=0;wiz_ops=ARD_DB_CRUD;wiz_fields=0;
#endif
    rad_cancel_input();
    static char db[4096],pack[4096];
    snprintf(db,sizeof db,"%s",resource_path("library/catalog.db"));
    snprintf(pack,sizeof pack,"%s",resource_path("library/catalog.pack"));
    if(!wizard_catalog_open(&wiz_catalog,db,pack,art_sql_verified())){
        wizard_close();set_status("Wizard catalog unavailable");return;
    }
    wizard_catalog_locale(&wiz_catalog,ide_config.locale);
    if(!wizard_list(&wiz_catalog,'C',&wiz_choices[0])||
       !wizard_list(&wiz_catalog,'P',&wiz_choices[1])||
       !wizard_list(&wiz_catalog,'L',&wiz_choices[2])){
        wizard_close();set_status("Wizard catalog unavailable");return;
    }
    const WizardOption *o=&wiz_choices[0].items[0];
    WizardChoice choice={o->id,o->extra[0],o->extra[1],active_language};
    if(!wizard_rebuild(choice)){wizard_close();return;}
    wizard_visible=1;
    rad_dragging=0;
    set_status(wiz_catalog.native?"Wizard: SQLite catalog":"Wizard: offline catalog; run SQL probe for database access");
}

static void wizard_apply(void)
{
    if(!wizard_visible||!wiz_preview.title)return;
    if(source_dirty()){set_status("Save current source first");return;}
    if(!select_language(wiz_choice.language)){set_status("Language disabled");return;}
    source_reset();
    RadForm next=wiz_preview;memset(&wiz_preview,0,sizeof(wiz_preview));
    wizard_close();rad_close_document();project_start();rad_form=next;
    rad_ready=rad_visible=rad_dirty=rad_inspector_visible=1;
    set_status("Starter created. Edit form or generate source");
}

static void wizard_suggest(const char *query)
{
    WizardChoice next=wiz_choice;int matches=0;
    if(!wizard_recommend(&wiz_catalog,query,&next,&matches)||!matches){
        set_status("No matching category or style; choose from the list");return;
    }
    if(wizard_rebuild(next))set_status("Matching category and style suggested");
}

static const char *wizard_value(int row)
{
    if(row==1)return language_names[wiz_choice.language];
    const WizardOption *o=wizard_find(&wiz_choices[row==0?0:row==2?1:2],
                                    row==0?wiz_choice.category:row==2?wiz_choice.palette:wiz_choice.layout);
    return o?o->name:"";
}

static int wizard_item_count(int row)
{
    return row==1?3:(int)wiz_choices[row==0?0:row==2?1:2].count;
}

static const char *wizard_item(int row,int index)
{
    return row==1?language_names[index]:wiz_choices[row==0?0:row==2?1:2].items[index].name;
}

static int wizard_lang_enabled(int lang)
{
    return lang==0?ide_config.language_pascal:lang==1?ide_config.language_c:ide_config.language_lua;
}

static int wizard_drop_top(void)
{
    return WIZ_TOP+wizard_dropdown*WIZ_STEP-wizard_item_count(wizard_dropdown)*18;
}

static void draw_wizard(void)
{
    rect(187,118,611,412,PANEL);
    RadForm *f=&wiz_preview;
#ifdef ARD_LINUX_IDE
    if(wiz_data){
        ArdDbProfile *p=&wiz_db_profile;
        rect(205,132,560,246,p->background);rect(205,132,560,26,p->accent);
        T(215,139,WHITE,p->title);T(555,139,WHITE,"SQLite data form");
        for(int i=0;i<p->count;i++){
            int x=219+(i%2)*270,y=166+(i/2)*39;
            rad_text(x,y,240,p->text,p->fields[i].label,0);
            rect(x,y+13,245,21,p->accent);rect(x+1,y+14,243,19,p->background);
            T(x+5,y+16,p->text,p->fields[i].type?"Integer":"Text");
        }
        int x=219;const char *names[]={"Add","Update","Delete"};for(int i=0;i<3;i++)if(p->operations&(1<<i)){
            rect(x,251,86,23,p->button);T(x+7,256,p->text,names[i]);x+=92;
        }
        rect(x,251,116,23,p->button);T(x+8,256,p->text,"Search / list");
        rect(219,282,532,24,p->accent);T(226,288,WHITE,"ID");
        int col=480/p->count;for(int i=0;i<p->count;i++)rad_text(270+i*col,288,col-5,WHITE,p->fields[i].label,0);
        rect(219,308,532,46,p->button);T(226,317,p->text,"Database rows (generated application)");
        goto wizard_controls;
    }
#endif
    int w=f->width,h=f->height;
    if(w*240>h*560){h=h*560/w;w=560;}
    else {w=w*240/h;h=240;}
    int ox=205+(560-w)/2,oy=144;
    rect(ox-1,oy-21,w+2,h+22,BORDER);
    rect(ox,oy-20,w,19,f->accent);
    rad_text(ox+5,oy-17,w-10,WHITE,f->title,0);
    rect(ox,oy,w,h,f->background);
    for(size_t i=0;i<f->count;++i){
        RadComponent *c=&f->components[i];
        int x=ox+c->x*w/f->width,y=oy+c->y*h/f->height;
        int cw=(c->x+c->width)*w/f->width-(x-ox);
        int ch=(c->y+c->height)*h/f->height-(y-oy);
        if(c->kind!=RAD_LABEL){
            rect(x,y,cw,ch,f->accent);
            rect(x+1,y+1,cw-2,ch-2,c->kind==RAD_BUTTON||c->kind==RAD_PANEL?f->button:f->background);
        }
        if(ch>=12)rad_text(x+3,y+1,cw-6,f->text,c->caption,0);
    }
#ifdef ARD_LINUX_IDE
wizard_controls:
#endif
    rect(187,389,611,141,MENU);
    static const char *labels[]={"Application","Language","Colors","Layout"};
    for(int i=0;i<4;++i){
        int y=WIZ_TOP+i*WIZ_STEP;
        rad_text(198,y+3,135,TEXT,labels[i],0);
        rect(WIZ_VALUE_X,y,WIZ_VALUE_W,22,BORDER);
        rect(WIZ_VALUE_X+1,y+1,WIZ_VALUE_W-2,20,WHITE);
        rad_text(WIZ_VALUE_X+6,y+3,WIZ_VALUE_W-22,TEXT,wizard_value(i),0);
        T(WIZ_VALUE_X+WIZ_VALUE_W-14,y+3,TEXT,"v");
    }
    rect(630,WIZ_TOP,159,22,0xDCE8F5);T(637,WIZ_TOP+3,TEXT,"Suggest...");
    #ifdef ARD_LINUX_IDE
    rect(630,WIZ_TOP+25,159,22,wiz_data?0xB8D6F5:WHITE);T(637,WIZ_TOP+28,TEXT,wiz_data?"Data on: C / SQL":"Data off");
    if(wiz_data){
        rect(630,WIZ_TOP+50,76,22,WHITE);T(635,WIZ_TOP+53,TEXT,wiz_ops==7?"CRUD":wiz_ops==1?"Add/List":"Browse");
        rect(710,WIZ_TOP+50,79,22,WHITE);T(715,WIZ_TOP+53,TEXT,wiz_fields?"2 fields":"All fields");
    }
#endif
    rect(630,WIZ_TOP+75,78,22,0xDCE8F5);
#ifdef ARD_LINUX_IDE
    T(636,WIZ_TOP+78,TEXT,wiz_data?"Generate":"Apply");
#else
    T(640,WIZ_TOP+78,TEXT,"Apply");
#endif
    rect(711,WIZ_TOP+75,78,22,WHITE);T(716,WIZ_TOP+78,TEXT,"Cancel");
    rad_text(198,505,589,MUTED,wiz_catalog.native?"SQLite catalog":"Offline catalog (SQL probe required)",0);
    if(wizard_dropdown>=0){
        int top=wizard_drop_top(),count=wizard_item_count(wizard_dropdown);
        rect(WIZ_VALUE_X,top,WIZ_VALUE_W,count*18,BORDER);
        for(int i=0;i<count;++i){
            rect(WIZ_VALUE_X+1,top+i*18+1,WIZ_VALUE_W-2,17,WHITE);
            rad_text(WIZ_VALUE_X+6,top+i*18+1,WIZ_VALUE_W-12,
                     wizard_dropdown==1&&!wizard_lang_enabled(i)?MUTED:TEXT,wizard_item(wizard_dropdown,i),0);
        }
    }
}

static int wizard_mouse(int x,int y,int pressed)
{
    if(!wizard_visible)return 0;
    if(!pressed)return 1;
    if(wizard_dropdown>=0){
        int row=wizard_dropdown,top=wizard_drop_top();
        int i=(y-top)/18;
        wizard_dropdown=-1;
        if(x>=WIZ_VALUE_X&&x<WIZ_VALUE_X+WIZ_VALUE_W&&y>=top&&i>=0&&i<wizard_item_count(row)){
            WizardChoice next=wiz_choice;
            if(row==1){if(!wizard_lang_enabled(i)){set_status("Language disabled");return 1;}next.language=i;}
            else {
                const WizardOption *o=&wiz_choices[row==0?0:row==2?1:2].items[i];
                if(row==0){next.category=o->id;next.palette=o->extra[0];next.layout=o->extra[1];set_status(o->hint);}
                else if(row==2)next.palette=o->id;
                else next.layout=o->id;
            }
            wizard_rebuild(next);
        }
        return 1;
    }
    if(x>=WIZ_VALUE_X&&x<WIZ_VALUE_X+WIZ_VALUE_W&&y>=WIZ_TOP&&y<WIZ_TOP+4*WIZ_STEP){
        int row=(y-WIZ_TOP)/WIZ_STEP;
        if((y-WIZ_TOP)%WIZ_STEP<22)wizard_dropdown=row;
    }else if(x>=630&&x<789&&y>=WIZ_TOP&&y<WIZ_TOP+22){
        rad_begin_input(RAD_INPUT_WIZARD_QUERY,"");
    #ifdef ARD_LINUX_IDE
    }else if(x>=630&&x<789&&y>=WIZ_TOP+25&&y<WIZ_TOP+47){
        if(wiz_data){wiz_data=0;set_status("Ordinary form mode");}
        else if(!wizard_lang_enabled(1)||!wiz_catalog.native){set_status("Data Wizard requires C and SQLite");}
        else {WizardChoice next=wiz_choice;next.language=1;if(next.layout==4)next.layout=1;
            wiz_data=1;wiz_ops=7;wiz_fields=0;wizard_rebuild(next);
            if(wiz_data)set_status("Combine category, colors, layout, fields and operations");}
    }else if(wiz_data&&x>=630&&x<789&&y>=WIZ_TOP+50&&y<WIZ_TOP+72){
        if(x<710)wiz_ops=wiz_ops==7?1:wiz_ops==1?0:7;else wiz_fields=!wiz_fields;
        wizard_rebuild(wiz_choice);
#endif
    }else if(x>=630&&x<708&&y>=WIZ_TOP+75&&y<WIZ_TOP+97){
#ifdef ARD_LINUX_IDE
        if(wiz_data){
            if(source_dirty()){set_status("Save current source before generating");return 1;}
            char name[64];snprintf(name,sizeof name,"%s_app.c",wiz_db_profile.table);
            rad_begin_input(RAD_INPUT_DB_GENERATE,name);
        }else
#endif
        rad_request_action(ACT_WIZARD_APPLY);
    }else if(x>=711&&x<789&&y>=WIZ_TOP+75&&y<WIZ_TOP+97){
        wizard_close();set_status("Wizard cancelled");
    }
    return 1;
}

static void draw_palette(void)
{
    rect(1,89,185,441,PANEL);rect(1,89,185,25,MENU);
    T(10,96,TEXT,"Component Palette");
    for(int i=0;i<RAD_KIND_COUNT;++i){
        int y=121+i*28;
        rect(8,y,168,24,WHITE);rect(13,y+5,14,14,0x87A9CE);
        txt(34,y+5,TEXT,rad_kind_name((RadKind)i),(unsigned)strlen(rad_kind_name((RadKind)i)));
    }
#ifdef ARD_LINUX_IDE
    rect(8,377,168,22,design_grid?0xDCE8F5:MENU);rad_text(12,381,160,TEXT,design_grid?"Snap grid: on":"Snap grid: off",0);
    rect(8,403,168,20,MENU);T(12,406,TEXT,"Objects");
    for(size_t j=0;j<4&&design_list_first+j<rad_form.count;j++){size_t i=design_list_first+j;int y=426+(int)j*19;rect(8,y,168,18,rad_selected==(int)i?0xDCE8F5:WHITE);rad_text(12,y+2,157,TEXT,rad_form.components[i].name,0);}
    rect(8,505,80,20,MENU);T(18,508,TEXT,"Previous");rect(94,505,82,20,MENU);T(111,508,TEXT,"Next");
#else
    rad_text(8,390,170,MUTED,"Click to add",0);
#endif
}

static int palette_mouse(int x,int y,int pressed)
{
    if(!rad_visible||!rad_ready||wizard_visible||x<1||x>=186||y<89||y>=530)return 0;
    if(pressed&&x>=8&&x<176&&y>=121&&y<121+RAD_KIND_COUNT*28){
        int kind=(y-121)/28;
#ifdef ARD_LINUX_IDE
        if(design_add(kind)){
#else
        if(rad_form_add(&rad_form,(RadKind)kind)){
#endif
            rad_dirty=1;rad_selected=(int)rad_form.count-1;
            set_status(rad_form.components[rad_selected].name);
        }else set_status("Cannot add component");
    }
#ifdef ARD_LINUX_IDE
    if(pressed&&y>=377&&y<399){design_grid=!design_grid;}
    else if(pressed&&y>=426&&y<502){size_t i=design_list_first+(size_t)(y-426)/19;if(i<rad_form.count){rad_cancel_input();rad_selected=(int)i;}}
    else if(pressed&&y>=505&&y<525){if(x<90)design_list_first=design_list_first>4?design_list_first-4:0;else if(design_list_first+4<rad_form.count)design_list_first+=4;}
#endif
    return 1;
}

static void editor_replace_all(const char *find,const char *value)
{
    if(!find||!*find){set_status("Enter a search string");return;}
    size_t a=strlen(find),b=strlen(value),count=0,n=editor.length;
    const char *p=editor.data,*hit;
    while((hit=strstr(p,find))){++count;p=hit+a;}
    if(!count){set_status("No matches");return;}
    if(b>a&&(b-a)>(EDITOR_CAPACITY-1-n)/count){set_status("Replacement exceeds source limit");return;}
    size_t size=b>=a?n+count*(b-a):n-count*(a-b);
    char *out=malloc(size+1);if(!out){set_status("Out of memory");return;}
    char *dst=out;p=editor.data;
    while((hit=strstr(p,find))){size_t span=(size_t)(hit-p);memcpy(dst,p,span);dst+=span;memcpy(dst,value,b);dst+=b;p=hit+a;}
    strcpy(dst,p);
    editor_history_begin(&editor);editor_selection_begin(&editor);editor.selection_anchor=0;editor.cursor=editor.length;
    if(editor_insert_text(&editor,out)){char msg[96];snprintf(msg,sizeof msg,"%zu replacements",count);set_status(msg);}
    else set_status("Replace failed");
    free(out);
}
static void editor_indent_current(int remove)
{
    size_t line=editor_current_line(&editor),start=editor_line_start(&editor,line);
    size_t n=0;char space[9];size_t width=(size_t)ide_config.tab_size;
    if(width>8)width=8;
    if(remove){while(n<width&&start+n<editor.length&&editor.data[start+n]==' ')++n;if(!n){set_status("Line is not indented");return;}}
    editor_history_begin(&editor);editor_selection_clear(&editor);editor.cursor=start;
    if(remove){editor_selection_begin(&editor);editor.cursor=start+n;editor_selection_delete(&editor);}
    else {memset(space,' ',width);space[width]=0;if(!editor_insert_text(&editor,space)){set_status("Indent failed");return;}}
    set_status(remove?"Line unindented":"Line indented");
}
static int rad_handle_key(unsigned long key)
{
#ifdef ARD_LINUX_IDE
    unsigned debug_scan=(unsigned)((key>>16)&255);
    if(rad_input_mode==RAD_INPUT_NONE&&!rad_confirm_action&&!menu_state.depth&&!compiler_view){
        if(ard_ide_debugging()&&debug_scan>=63&&debug_scan<=68){
            int command=debug_scan==63?ARD_DEBUG_CONTINUE:debug_scan==64?ARD_DEBUG_FINISH:debug_scan==65?ARD_DEBUG_STEP:debug_scan==66?ARD_DEBUG_NEXT:debug_scan==67?ARD_DEBUG_LOCALS:ARD_DEBUG_STACK;
            debug_dispatch(command);return 1;
        }
        if(debug_panel&&debug_scan==1){debug_panel=0;return 1;}
    }
    if(compiler_view){unsigned scan=(unsigned)((key>>16)&255);if(scan==1){if(compiler_view==2)ar_git_free(&team_result);compiler_view=0;}
        else if(ard_ide_debugging()&&(scan==63||scan==65||scan==66||scan==67||scan==68)){
            int cmd=scan==63?ARD_DEBUG_CONTINUE:scan==65?ARD_DEBUG_STEP:scan==66?ARD_DEBUG_NEXT:scan==67?ARD_DEBUG_LOCALS:ARD_DEBUG_STACK;
            ard_ide_debug_command(cmd);set_status(ard_ide_build_message());
        }
        else if(scan==72&&compiler_scroll>0){--compiler_scroll;compiler_follow=0;}
        else if(scan==80&&compiler_scroll+20<compiler_total){++compiler_scroll;compiler_follow=0;}
        else if(scan==73){compiler_scroll=compiler_scroll>12?compiler_scroll-12:0;compiler_follow=0;}
        else if(scan==81){size_t last=compiler_total>20?compiler_total-20:0;compiler_scroll=compiler_scroll+12<last?compiler_scroll+12:last;compiler_follow=0;}
        else if(scan==71){compiler_scroll=0;compiler_follow=0;}
        else if(scan==79){compiler_scroll=compiler_total>20?compiler_total-20:0;compiler_follow=1;}
        return 1;}
#endif
    #ifdef ARD_LINUX_IDE
    if(sql_visible&&rad_input_mode==RAD_INPUT_NONE){
        unsigned scan=(unsigned)((key>>16)&255);if(scan==1)sql_visible=0;
        return 1;
    }
#endif
    if (!rad_visible && !wizard_visible &&
        rad_input_mode == RAD_INPUT_NONE &&
        !rad_confirm_action)
        return 0;

    if ((key & 0xFF) != 0)
        return 1;

    unsigned ch = (unsigned)((key >> 8) & 0xFF);
    unsigned scan = (unsigned)((key >> 16) & 0xFF);

    if (rad_confirm_action) {

        int action = rad_confirm_action;

        if (scan == 1) {

            rad_confirm_action = 0;
            set_status("Cancelled");
        }

        else if (ch == 'd' || ch == 'D') {

            rad_confirm_action = 0;
            rad_perform_action(action);
        }

        else if (ch == 's' || ch == 'S') {

            rad_confirm_action = 0;

            if (project_active) {
                if (project_db_path) {
                    if (project_save_form(project_db_path))rad_perform_action(action);
                } else {
                    rad_after_save=action;
                    if(!rad_begin_input(RAD_INPUT_PROJECT_SAVE,"project.db"))rad_after_save=0;
                }
            }
            else if (rad_filename) {

                if (rad_save_document(rad_filename))
                    rad_perform_action(action);
            }
            else {

                rad_after_save = action;

                if (!rad_begin_input(
                        RAD_INPUT_SAVE,
                        "form1.frm"
                    ))
                    rad_after_save = 0;
            }
        }

        return 1;
    }

    if (rad_input_mode != RAD_INPUT_NONE) {

        if (scan == 1) {

            rad_cancel_input();
            rad_after_save = 0;

            set_status("Cancelled");
        }

        else if (ch == 13 || scan == 28) {

            int mode = rad_input_mode;
#ifdef ARD_LINUX_IDE
            if(ide_browse&&ide_path_mode(mode)){
                char resolved[AR_FILE_PATH];
                if(!ar_file_resolve(&ide_browser,rad_input,ide_path_save(mode),resolved,sizeof resolved)){set_status("Choose a valid file path");return 1;}
                char *copy=rad_copy(resolved);if(!copy){set_status("Cannot allocate selected path");return 1;}free(rad_input);rad_input=copy;
            }
#endif
            char *value = rad_input;

            rad_input = NULL;

            rad_cancel_input();

            if (mode == RAD_INPUT_PROPERTY) {

#ifdef ARD_LINUX_IDE
                int ready=design_start();
                int updated=ready&&rad_property_set(&rad_form,rad_edit_target,rad_edit_property,value);
                if(ready)updated=design_finish(updated)&&updated;
                if(updated) {
#else
                if (rad_property_set(
                        &rad_form,
                        rad_edit_target,
                        rad_edit_property,
                        value
                    )) {
#endif

                    rad_dirty = 1;
                    set_status("Property updated");
                }

                else
                    set_status("Invalid property value");
            }

            else if (mode == RAD_INPUT_EVENT) {
#ifdef ARD_LINUX_IDE
                int ready=design_start();int updated=ready&&rad_form_event_set(&rad_form,rad_edit_event_id,rad_edit_event,value);if(ready)updated=design_finish(updated)&&updated;
                if(updated){
#else
                if (rad_form_event_set(&rad_form, rad_edit_event_id, rad_edit_event, value)) {
#endif
                    rad_dirty = 1;
                    set_status(*value ? "Event assigned" : "Event removed");
                } else set_status("Invalid event handler");
            }
            else if (mode == RAD_INPUT_GENERATE)
                generate_rad_file(value);
            else if (mode == RAD_INPUT_SOURCE_OPEN)
                source_open(value);
            else if (mode == RAD_INPUT_SOURCE_SAVE)
                source_save(value);
            else if (mode == RAD_INPUT_WIZARD_QUERY)
                wizard_suggest(value);
            else if (mode == RAD_INPUT_PROJECT_OPEN)
                project_open_form(value);
            else if (mode == RAD_INPUT_PROJECT_SAVE) {
                int after=rad_after_save;rad_after_save=0;
                if(project_save_form(value)&&after)rad_perform_action(after);
            }
            else if(mode==RAD_INPUT_GOTO_LINE){
                char *end;unsigned long line=strtoul(value,&end,10);
                if(!*value||*end||!line||line>editor_line_count(&editor))set_status("Line number out of range");
                else {editor_selection_clear(&editor);editor.cursor=editor_line_start(&editor,line-1);set_status("Moved to line");}
            } else if(mode==RAD_INPUT_REPLACE_FIND){
                free(replace_find);replace_find=*value?rad_copy(value):NULL;
                if(replace_find)rad_begin_input(RAD_INPUT_REPLACE_WITH,"");
                else set_status("Enter a search string");
            } else if(mode==RAD_INPUT_REPLACE_WITH){
                editor_replace_all(replace_find,value);free(replace_find);replace_find=NULL;
            }
            #ifdef ARD_LINUX_IDE
            else if(mode==RAD_INPUT_DEBUG_WATCH){
                if(ard_ide_watch_add(value)){if(project_active)project_dirty=1;debug_tab_open(DBG_WATCHES);set_status(ard_ide_build_message());}else set_status("Watch expression required");
            }else if(mode==RAD_INPUT_DEBUG_MEMORY){
                if(ard_ide_debug_memory(value))debug_tab_open(DBG_MEMORY);set_status(ard_ide_build_message());
            }else if(mode==RAD_INPUT_VERIFY_SUITE){
                verify_begin(ARD_VERIFY_TEST,value);
            }else if(mode==RAD_INPUT_VERIFY_TEMPLATE){
                const char *data="# Arderius regression suite: TAB-separated fields\n# name<TAB>exit<TAB>stdin_file<TAB>expected_file<TAB>timeout_seconds\n# Paths relative to suite; - means empty input/output.\n# Add fixtures and change expected outputs before execution.\n# smoke\t0\t-\t-\t10\n";
                set_status(sourcefile_write(value,data,strlen(data),0)==1?"Suite template created; add cases and fixtures":"Cannot create suite (existing file protected)");
            }else if(mode==RAD_INPUT_DEBUG_REPORT){
                ard_ide_debug_report(value);set_status(ard_ide_build_message());
            }else if(mode==RAD_INPUT_DEBUG_CONDITION){
                if(ard_ide_breakpoint_condition(source_path,editor_current_line(&editor)+1,value)){if(project_active)project_dirty=1;debug_tab_open(DBG_BREAKS);set_status(ard_ide_build_message());}else set_status("Cannot set breakpoint condition");
            }
            else if(mode==RAD_INPUT_SQL_NEW||mode==RAD_INPUT_SQL_OPEN)
                sql_open_user(value,mode==RAD_INPUT_SQL_NEW);
            else if(mode==RAD_INPUT_SQL_EDIT){
                set_status(ard_workspace_statement(&user_sql,value)?user_sql.status:"SQL statement empty or too long");
            }else if(mode==RAD_INPUT_DB_GENERATE)
                wizard_data_generate(value);
#endif
            else if (mode == RAD_INPUT_PROJECT_ADD)
                project_add_file(value);
            else if (mode == RAD_INPUT_OPEN)
                rad_open_document(value);

            else if (mode == RAD_INPUT_SAVE) {

                int after = rad_after_save;
                rad_after_save = 0;

                if (rad_save_document(value) && after)
                    rad_perform_action(after);
            }

            free(value);
        }

        else if (ch == 8 || scan == 14) {

            if (rad_input_all) {

                rad_input_length = 0;
                rad_input[0] = '\0';
                rad_input_all = 0;
            }
            else if (rad_input_length)
                rad_input[--rad_input_length] = '\0';
        }

        else if (ch >= 32 && ch <= 126) {

            if (!rad_append_character((char)ch))
                set_status("Input allocation failed");
        }

        return 1;
    }

    if (wizard_visible) {
        if (scan == 1) {
            if(wizard_dropdown>=0)wizard_dropdown=-1;
            else wizard_close();
        }
        return 1;
    }

#ifdef ARD_LINUX_IDE
    unsigned controls=get_control_key_state();int ctrl=!!(controls&12),shift=!!(controls&3);
    if(ctrl&&(scan==44||scan==21)){design_undo(scan==21);return 1;}
    if(ctrl&&scan==32){design_action(ACT_RAD_DUPLICATE);return 1;}
    if(scan==83){design_action(ACT_COMPONENT_DELETE);return 1;}
    if(scan==15&&rad_form.count){rad_selected=shift?(rad_selected<=0?(int)rad_form.count-1:rad_selected-1):(rad_selected+1)%(int)rad_form.count;return 1;}
    if(rad_selected>=0&&(scan==72||scan==80||scan==75||scan==77)&&design_start()){
        RadComponent *c=&rad_form.components[rad_selected];int dx=scan==75?-1:scan==77?1:0,dy=scan==72?-1:scan==80?1:0;int step=ctrl?8:1;
        design_end(rad_design_geometry(&rad_form,(size_t)rad_selected,c->x+(shift?0:dx*step),c->y+(shift?0:dy*step),c->width+(shift?dx*step:0),c->height+(shift?dy*step:0),1));return 1;
    }
#endif
    if (scan == 62 && rad_events_tab) {
        rad_goto_handler();
        return 1;
    }

    if (scan == 1) {

        rad_visible = 0;
        rad_dragging = 0;
    }

    return 1;
}

#ifdef ARD_LINUX_IDE
static int ide_browse_open(void){
 char cwd[AR_FILE_PATH];if(!getcwd(cwd,sizeof cwd)||!ar_file_scan(&ide_browser,cwd,NULL)){set_status("Cannot list working directory");return 0;}
 ide_browse=1;return 1;
}
static void ide_dialog_button(int x,int y,int w,const char *label){
 rect(x,y,w,24,TOOL);rect(x,y,w,1,BORDER);rect(x,y,1,24,BORDER);rad_text(x+8,y+5,w-12,TEXT,label,0);
}
static void ide_browse_draw(void){
 rect(219,145,542,362,BORDER);rect(220,146,540,360,WHITE);rect(220,146,540,25,MENU);
 rad_text(231,152,520,TEXT,ide_path_save(rad_input_mode)?"Choose Save Location":"Choose File",0);
 rad_text(230,179,516,TEXT,ide_browser.folder,1);
 ide_dialog_button(230,199,84,"Up");ide_dialog_button(323,199,84,"Prev");ide_dialog_button(415,199,84,"Next");
 for(size_t row=0;row<10&&ide_browser.first+row<ide_browser.count;row++){
  size_t i=ide_browser.first+row;ArFileEntry *e=ide_browser.items+i;int y=229+(int)row*19;
  if(ide_browser.selected==(int)i)rect(230,y,518,19,0xDCE8F5);
  rad_text(237,y+3,40,e->dir?BLUE:MUTED,e->dir?"DIR":"FILE",0);rad_text(284,y+3,453,TEXT,e->name,0);
 }
 rect(230,426,518,24,BORDER);rect(231,427,516,22,0xDCE8F5);rad_text(237,432,505,TEXT,rad_input,1);
 ide_dialog_button(521,462,109,ide_path_save(rad_input_mode)?"Save":"Open");ide_dialog_button(639,462,109,"Cancel");
}
static int ide_dialog_click(int x,int y,int pressed){
 if(!pressed)return 0;
 if(rad_confirm_action){
  if(y>=284&&y<308){if(x>=235&&x<335)rad_handle_key((unsigned long)'s'<<8);else if(x>=345&&x<445)rad_handle_key((unsigned long)'d'<<8);else if(x>=455&&x<555)rad_handle_key(1UL<<16);else return 1;draw_interface();return 1;}return 1;
 }
 if(rad_input_mode==RAD_INPUT_NONE||rad_input_mode==RAD_INPUT_PROPERTY||rad_input_mode==RAD_INPUT_EVENT)return 0;
 if(ide_browse){
  if(y>=199&&y<223&&x>=230&&x<499){if(x<314){if(!ar_file_up(&ide_browser))set_status("Cannot read parent folder");}else if(x<407)ide_browser.first=ide_browser.first>=10?ide_browser.first-10:0;else if(ide_browser.first+10<ide_browser.count)ide_browser.first+=10;}
  else if(x>=230&&x<748&&y>=229&&y<419){
   size_t i=ide_browser.first+(size_t)(y-229)/19;
   if(i<ide_browser.count){if(ide_browser.items[i].dir){
       if(ar_file_enter(&ide_browser,i)){const char *base=strrchr(rad_input,'/');if(base){char *cp=rad_copy(base+1);if(cp){free(rad_input);rad_input=cp;rad_input_length=strlen(cp);rad_input_capacity=rad_input_length+1;}}}
       else set_status("Cannot read directory");
     }else{char selected[AR_FILE_PATH];if(ar_file_choose(&ide_browser,ide_browser.items[i].name,selected,sizeof selected)){char *cp=rad_copy(selected);if(cp){free(rad_input);rad_input=cp;rad_input_length=strlen(cp);rad_input_capacity=rad_input_length+1;rad_input_all=1;ide_browser.selected=(int)i;}}}
   }
  }else if(y>=462&&y<486&&x>=521&&x<748)rad_handle_key(x<630?28UL<<16:1UL<<16);
 }else if(y>=282&&y<306){
  if(x>=235&&x<345&&ide_path_mode(rad_input_mode))ide_browse_open();
  else if(x>=521&&x<630)rad_handle_key(28UL<<16);
  else if(x>=639&&x<748)rad_handle_key(1UL<<16);
 }
 draw_interface();return 1;
}
#endif
static void draw_rad_dialog(void)
{
    if (!rad_confirm_action &&
        rad_input_mode != RAD_INPUT_OPEN &&
        rad_input_mode != RAD_INPUT_SAVE &&
        rad_input_mode != RAD_INPUT_GENERATE &&
        rad_input_mode != RAD_INPUT_SOURCE_OPEN &&
        rad_input_mode != RAD_INPUT_SOURCE_SAVE &&
        rad_input_mode != RAD_INPUT_WIZARD_QUERY &&
        rad_input_mode != RAD_INPUT_PROJECT_OPEN &&
        rad_input_mode != RAD_INPUT_PROJECT_SAVE &&
        rad_input_mode != RAD_INPUT_PROJECT_ADD &&
        rad_input_mode != RAD_INPUT_GOTO_LINE && rad_input_mode != RAD_INPUT_REPLACE_FIND &&
        rad_input_mode != RAD_INPUT_REPLACE_WITH &&
        rad_input_mode != RAD_INPUT_SQL_NEW && rad_input_mode != RAD_INPUT_SQL_OPEN &&
        rad_input_mode != RAD_INPUT_SQL_EDIT && rad_input_mode != RAD_INPUT_DB_GENERATE && rad_input_mode != RAD_INPUT_DEBUG_WATCH && rad_input_mode != RAD_INPUT_DEBUG_CONDITION && rad_input_mode != RAD_INPUT_DEBUG_MEMORY && rad_input_mode != RAD_INPUT_VERIFY_SUITE && rad_input_mode != RAD_INPUT_VERIFY_TEMPLATE && rad_input_mode != RAD_INPUT_DEBUG_REPORT)
        return;

#ifdef ARD_LINUX_IDE
    if(ide_browse){ide_browse_draw();return;}
#endif
    rect(219, 179, 542, 142, BORDER);

    rect(220, 180, 540, 140, WHITE);

    rect(220, 180, 540, 25, MENU);

    if (rad_confirm_action) {

        rad_text(
            230, 185, 520,
            TEXT, project_active?"Unsaved Project":"Unsaved Form", 0
        );

        rad_text(
            236, 220, 508,
            TEXT,
            project_active?"Save project and form changes?":"Save changes to the current form?", 0
        );

        rad_text(
            236, 258, 508,
            TEXT,
            "S = Save    D = Discard    Esc = Cancel",
            0
        );

#ifdef ARD_LINUX_IDE
        ide_dialog_button(235,284,100,"Save");ide_dialog_button(345,284,100,"Discard");ide_dialog_button(455,284,100,"Cancel");
#endif
        return;
    }

    rad_text(
        230, 185, 520, TEXT,
        rad_input_mode == RAD_INPUT_OPEN ? "Open Form" :
        rad_input_mode == RAD_INPUT_GENERATE ? "Generate Source (new file)" :
        rad_input_mode == RAD_INPUT_SOURCE_OPEN ? "Open Source" :
        rad_input_mode == RAD_INPUT_SOURCE_SAVE ? "Save Source As" :
        rad_input_mode == RAD_INPUT_WIZARD_QUERY ? "Describe: red blue accounting" :
        rad_input_mode == RAD_INPUT_PROJECT_OPEN ? "Open SQL Project" :
        rad_input_mode == RAD_INPUT_PROJECT_SAVE ? "Save SQL Project As" :
        rad_input_mode == RAD_INPUT_PROJECT_ADD ? "Add Existing Source (path)" :
        rad_input_mode == RAD_INPUT_GOTO_LINE ? "Go to Line" :
        rad_input_mode == RAD_INPUT_REPLACE_FIND ? "Replace All: Find" :
        rad_input_mode == RAD_INPUT_REPLACE_WITH ? "Replace All: Replacement" :
        rad_input_mode == RAD_INPUT_SQL_NEW ? "New User Database (no overwrite)" :
        rad_input_mode == RAD_INPUT_SQL_OPEN ? "Open Existing User Database" :
        rad_input_mode == RAD_INPUT_SQL_EDIT ? "Edit SQL (Enter stores; Execute runs)" :
        rad_input_mode == RAD_INPUT_DB_GENERATE ? "Generate SQLite C application (new source)" :
        rad_input_mode == RAD_INPUT_DEBUG_WATCH ? "Watch Expression (Lua: name or table.field)" :
        rad_input_mode == RAD_INPUT_DEBUG_CONDITION ? "Native Breakpoint Condition (empty clears)" :
        rad_input_mode == RAD_INPUT_DEBUG_MEMORY ? "Read 64 bytes: native address expression" :
        rad_input_mode == RAD_INPUT_VERIFY_SUITE ? "Run Regression Suite (TSV path)" :
        rad_input_mode == RAD_INPUT_VERIFY_TEMPLATE ? "Create Test Suite Template (new TSV)" :
        rad_input_mode == RAD_INPUT_DEBUG_REPORT ? "Save Diagnostic Report (review before sharing)" :
        "Save Form As",
        0
    );

    rect(235, 222, 510, 25, BORDER);
    rect(236, 223, 508, 23, 0xDCE8F5);

    rad_text(
        241, 227, 498,
        TEXT, rad_input, 1
    );

    rad_text(
        236, 265, 508, MUTED,
        "Enter: confirm    Esc: cancel",
        0
    );
#ifdef ARD_LINUX_IDE
    if(ide_path_mode(rad_input_mode))ide_dialog_button(235,282,110,"Browse...");
    ide_dialog_button(521,282,109,ide_path_mode(rad_input_mode)?(ide_path_save(rad_input_mode)?"Save":"Open"):"OK");
    ide_dialog_button(639,282,109,"Cancel");
#endif
}

#ifdef ARD_LINUX_IDE
static void wizard_data_generate(const char *path){
    if(!wiz_data||!wizard_visible||source_dirty()||!path||strlen(path)<3||strcmp(path+strlen(path)-2,".c")){
        set_status("Save source and choose a new .c filename");return;
    }
    if(!ard_db_export_c(&wiz_db_profile,path)){set_status("Cannot generate: source exists or invalid recipe");return;}
    wizard_close();
    if(!source_open(path)){set_status("Generated; open the C file manually");return;}
    if(project_active)project_register(path);
    set_status("SQLite application generated; Build > Run");
}
#endif
static void generate_rad_file(const char *path)
{
    if (!rad_ready || !path || !*path) return;
    if (active_language == RAD_PASCAL) {
        for (size_t i = 0; i < rad_form.events.count; ++i)
            if (strlen(rad_form.events.items[i].handler) > 118) {
                set_status("Pascal handler name exceeds compiler identifier limit"); return;
            }
        for (size_t i = 0; i < rad_form.count; ++i)
            if (strlen(rad_form.components[i].name) > 255 ||
                strlen(rad_form.components[i].caption) > 255) {
                set_status("Pascal template string exceeds 255 bytes"); return;
            }
    }
    char *remember = rad_copy(path);
    if (!remember) { set_status("Out of memory"); return; }
#ifdef ARD_LINUX_IDE
    int result = rad_export_native(&rad_form, (RadLanguage)active_language, resource_path("library"), path);
#else
    int result = rad_export_new(&rad_form, (RadLanguage)active_language, resource_path("library"), path);
#endif
    if (result == RAD_OK) {
        free(rad_generated_paths[active_language]);
        rad_generated_paths[active_language] = remember;
        if(project_active&&!project_register(path))
            set_status("Generated; could not register source");
        else set_status(project_active?"Generated; source registered in project":"Generated; File > Open to edit");
    } else {
        free(remember);
        set_status(result == RAD_EXISTS ? "Source exists: choose new filename" : "Code generation failed");
    }
}

static void generate_rad_source(void)
{
    static const char *const files[] = {"form1.pas", "form1.c", "form1.lua"};
    if (!rad_ready) { set_status("Create a form first"); return; }
    rad_begin_input(RAD_INPUT_GENERATE, files[active_language]);
}

static int equal_ascii_n(const char *a, const char *b, size_t n)
{
    while (n--) {
        if (!*a || tolower((unsigned char)*a++) != tolower((unsigned char)*b++)) return 0;
    }
    return 1;
}

static void rad_goto_handler(void)
{
    if (!rad_ready || rad_edit_event_id != inspector_id()) {
        set_status("Select an event first"); return;
    }
    const char *handler = rad_events_get(&rad_form.events, inspector_id(), rad_edit_event);
    if (!handler) { set_status("Assign an event first"); return; }
    char *path = rad_generated_paths[active_language];
    if (path && (!source_path || strcmp(path, source_path))) {
        if (!source_open(path)) return;
    }
    if (!source_path) { set_status("Generate and open source first"); return; }
    size_t n = strlen(handler);
    for (size_t i = 0; i + 9 + n < editor.length; ++i) {
        if (!memcmp(editor.data + i, "rad_user_", 9) &&
            equal_ascii_n(editor.data + i + 9, handler, n) &&
            editor.data[i + 9 + n] == '(') {
            editor.cursor = i;
            editor_selection_clear(&editor);
            rad_visible = 0;
            rad_dragging = 0;
            set_status("Event handler source");
            return;
        }
    }
    set_status("Handler not in source; generate a new file");
}

#ifdef ARD_LINUX_IDE
static void design_action(int action){
 if(!rad_ready||rad_selected<0){set_status("Select a component first");return;}
 design_end_drag();if(!design_start())return;int changed=0;
 if(action>=ACT_RAD_ALIGN_LEFT&&action<=ACT_RAD_ALIGN_VCENTER)changed=rad_design_align(&rad_form,(size_t)rad_selected,action-ACT_RAD_ALIGN_LEFT);
 else if(action==ACT_RAD_FRONT||action==ACT_RAD_BACK)changed=rad_design_order(&rad_form,&rad_selected,action==ACT_RAD_FRONT);
 else if(action==ACT_RAD_DUPLICATE)changed=rad_design_duplicate(&rad_form,&rad_selected);
 else if(action==ACT_COMPONENT_DELETE){changed=rad_component_delete(&rad_form,(size_t)rad_selected);if(changed)rad_selected=-1;}
 if(design_finish(changed))set_status("Form geometry / components updated");
 else if(!changed)set_status("No change");
 else set_status("Form edit failed; document kept");
 if(design_list_first>=rad_form.count)design_list_first=0;
}
#endif
static int menu_action_enabled(int action)
{
    switch (action) {

    case ACT_LANG_PASCAL:
        return ide_config.language_pascal;

    case ACT_LANG_C:
        return ide_config.language_c;

    case ACT_LANG_LUA:
        return ide_config.language_lua;

    #ifdef ARD_LINUX_IDE
    case ACT_SQL_CLOSE:case ACT_SQL_RUN:case ACT_SQL_TABLES:case ACT_SQL_FIELDS:return user_sql.db!=NULL;
#endif
    case ACT_COMPILE:
#ifdef ARD_LINUX_IDE
        return !ard_ide_running();
#else
        return active_language != 2;
#endif
    case ACT_RUN:
#ifdef ARD_LINUX_IDE
        return !ard_ide_running();
    case ACT_STOP_BUILD:return ard_ide_running();
    case ACT_PROFILE_RELEASE:case ACT_PROFILE_DEBUG:return !ard_ide_running();
    case ACT_DEBUG_START:case ACT_DEBUG_START_BREAKS:case ACT_DEBUG_CATCH:return ard_ide_debug_available_for(active_language)&&!ard_ide_running()&&!rad_visible&&!sql_visible&&(action!=ACT_DEBUG_START_BREAKS||ard_ide_debug_model()->breakpoints.count>0);
    case ACT_DEBUG_CONTINUE:case ACT_DEBUG_STEP:case ACT_DEBUG_NEXT:case ACT_DEBUG_FINISH:case ACT_DEBUG_LOCALS:case ACT_DEBUG_STACK:return ard_ide_debugging()&&ard_ide_debug_model()->state==ARD_DBG_PAUSED;
    case ACT_DEBUG_INTERRUPT:return ard_ide_debugging()&&ard_ide_debug_model()->state==ARD_DBG_RUNNING;
    case ACT_DEBUG_END:return ard_ide_debugging();
    case ACT_DEBUG_TOGGLE:return !ard_ide_running()&&!rad_visible&&!sql_visible&&source_path&&!source_dirty();
    case ACT_DEBUG_CONDITION:return active_language!=2&&!ard_ide_running()&&!rad_visible&&!sql_visible&&source_path&&!source_dirty();
    case ACT_DEBUG_WATCH_ADD:case ACT_DEBUG_WATCH_CLEAR:case ACT_DEBUG_PANEL:return !rad_visible&&!sql_visible;
    case ACT_DEBUG_TRACE:return !rad_visible&&!sql_visible;
    case ACT_DEBUG_MEMORY:case ACT_DEBUG_REGISTERS:case ACT_DEBUG_THREADS:return ard_ide_debugging()&&ard_ide_debug_model()->state==ARD_DBG_PAUSED&&ard_ide_debug_is_native();
    case ACT_VERIFY_MEASURE:case ACT_VERIFY_MEMORY:case ACT_VERIFY_VALGRIND:case ACT_VERIFY_COVERAGE:case ACT_VERIFY_PROFILE:case ACT_VERIFY_TEST:return !rad_visible&&!sql_visible&&source_path&&!source_dirty()&&!ard_ide_running()&&ard_ide_verify_available(active_language,action-ACT_VERIFY_MEASURE+ARD_VERIFY_MEASURE);
    case ACT_VERIFY_TRACE:return active_language==2&&!rad_visible&&!sql_visible&&source_path&&!source_dirty()&&!ard_ide_running()&&ard_ide_verify_available(2,ARD_VERIFY_TRACE);
    case ACT_VERIFY_TEMPLATE:case ACT_DEBUG_REPORT:return !rad_visible&&!sql_visible;
#else
        return active_language == 2;
#endif
#ifdef ARD_LINUX_IDE
    case ACT_CODE_COMPLETE:case ACT_DOCUMENT_SYMBOLS:
        return !rad_visible&&!wizard_visible&&!sql_visible;
#endif
    case ACT_DELETE_TEXT:case ACT_REPLACE_TEXT:case ACT_GOTO_LINE:
    case ACT_INDENT_LINE:case ACT_UNINDENT_LINE:
        return !rad_visible&&!wizard_visible;

    case ACT_PROJECT_CLOSE:
    case ACT_PROJECT_ADD:
        return project_active;
    case ACT_PROJECT_REMOVE:
    case ACT_PROJECT_OPEN_SELECTED:
        return project_active&&project_selected<project_files.count;
    case ACT_PROJECT_MAIN:
        return project_active&&project_selected<project_files.count&&
               art_file_is_executable(project_files.items[project_selected].path);
    case ACT_BUILD_MAIN:
        return project_active&&art_files_main(&project_files)!=NULL;
    case ACT_FORM_PREVIEW:
    case ACT_FORM_GENERATE:
    case ACT_FORM_SAVE:
    case ACT_FORM_SAVE_AS:
    case ACT_FORM_CLOSE:
    case ACT_FORM_PROPERTIES:
    case ACT_FORM_EVENTS:
    case ACT_VIEW_INSPECTOR:
        return rad_ready;

#ifdef ARD_LINUX_IDE
    case ACT_RAD_ALIGN_LEFT:case ACT_RAD_ALIGN_RIGHT:case ACT_RAD_ALIGN_TOP:case ACT_RAD_ALIGN_BOTTOM:
    case ACT_RAD_ALIGN_HCENTER:case ACT_RAD_ALIGN_VCENTER:case ACT_RAD_FRONT:case ACT_RAD_BACK:case ACT_RAD_DUPLICATE:
#endif
    case ACT_COMPONENT_PROPERTIES:
    case ACT_COMPONENT_EVENTS:
    case ACT_COMPONENT_DELETE:
        return rad_ready && rad_selected >= 0;

    default:
        return 1;
    }
}

static void draw_menu_bar(void)
{
    rect(1, 24, 797, 25, MENU);
    rect(1, 48, 797, 1, BORDER);

    for (size_t i = 0; i < menu_group_count(); ++i) {

        const MenuGroup *group = menu_group(i);
        MenuRect r = menu_header_rect(i);

        if (menu_state.top == (int)i)
            rect(r.x, r.y + 1, r.w, r.h - 2,
                 0xDCE8F5);

        txt(
            r.x + 8,
            r.y + 7,
            TEXT,
            group->label,
            (unsigned)strlen(group->label)
        );
    }
}

static void draw_dropdown(void)
{
    for (int depth = 0;
         depth < menu_state.depth;
         ++depth) {

        const MenuLevel *level =
            &menu_state.levels[depth];

        MenuRect box = level->bounds;

        rect(box.x, box.y, box.w, box.h, BORDER);

        rect(
            box.x + 1,
            box.y + 1,
            box.w - 2,
            box.h - 2,
            WHITE
        );

        for (size_t i = 0; i < level->count; ++i) {

            const MenuItem *item = &level->items[i];

            MenuRect r = menu_row_rect(level, i);

            if (!item->label) {
                rect(
                    r.x + 6,
                    r.y + 3,
                    r.w - 12,
                    1,
                    BORDER
                );

                continue;
            }

            int enabled = menu_item_enabled(
                item,
                menu_action_enabled
            );

            if (enabled &&
                (level->hover == (int)i ||
                 level->child_row == (int)i)) {

                rect(
                    r.x + 1,
                    r.y,
                    r.w - 2,
                    r.h,
                    0xDCE8F5
                );
            }

            txt(
                r.x + 9,
                r.y + 3,
                enabled ? TEXT : MUTED,
                item->label,
                (unsigned)strlen(item->label)
            );

            if (item->children && item->child_count)
                txt(
                    r.x + r.w - 15,
                    r.y + 3,
                    TEXT,
                    ">",
                    1
                );
        }
    }
}


static int select_language(int language)
{
    static const char *const filenames[] = {
        "main.pas", "main.c", "main.lua"
    };

    if (language < 0 || language > 2)
        return 0;

    if ((language == 0 && !ide_config.language_pascal) ||
        (language == 1 && !ide_config.language_c) ||
        (language == 2 && !ide_config.language_lua))
        return 0;

    active_language = language;
    if (!source_path)
        strcpy(filename, filenames[language]);

    if (language == 0 && !pascal_lib_ready)
        pascal_lib_ready =
            pascal_library_load(&pascal_lib, resource_path("pascal"));

    return 1;
}

static void execute_menu_action(int action)
{
#ifdef ARD_LINUX_IDE
    assist_close();
#endif
    if (action >= ACT_COMPONENT_BASE &&
        action < ACT_COMPONENT_BASE + COMPONENT_COUNT) {

        int kind = component_to_rad(
            action - ACT_COMPONENT_BASE
        );

        if (kind < 0 || !ensure_rad_form()) {
            set_status("Component unavailable");
            return;
        }

#ifdef ARD_LINUX_IDE
        if (design_add(kind)) {
#else
        if (rad_form_add(&rad_form, (RadKind)kind)) {
#endif

            rad_visible = 1;
            rad_dirty = 1;
            rad_selected = (int)rad_form.count - 1;

            set_status(
                rad_form.components[rad_selected].name
            );
        }
        else
            set_status("Cannot allocate component");

        return;
    }

    switch (action) {
    case ACT_LANG_PASCAL:
    case ACT_LANG_C:
    case ACT_LANG_LUA: {
        int lang=action==ACT_LANG_PASCAL?0:action==ACT_LANG_C?1:2;
        if(lang!=active_language&&source_dirty()){
            set_status("Save current source before changing language");break;
        }
        int changed=lang!=active_language;
        if(!select_language(lang)){set_status("Language disabled in configuration");break;}
        if(changed)source_reset();
        set_status(language_names[lang]);break;
    }
    case ACT_NEW:
    case ACT_CLOSE:
        if (source_dirty()) {
            set_status("Save current source or File > Discard Changes");
            break;
        }
        source_reset();
        set_status(action == ACT_NEW ? "New source buffer" : "Source closed");
        break;
    case ACT_SOURCE_DISCARD:
        if(editor_init(&editor,source_clean?source_clean:""))
            set_status("Unsaved source changes discarded");
        else set_status("Cannot restore source; changes kept");
        break;
    case ACT_EXIT:
        rad_request_action(ACT_EXIT);
        break;
    case ACT_CUT:
        editor_history_begin(&editor);
        clipboard_cut_selection();
        break;
    case ACT_COPY:
        set_status(clipboard_copy_selection()?"Copied":"No selection or clipboard unavailable");
        break;
    case ACT_PASTE:
        editor_history_begin(&editor);
        clipboard_paste();
        break;
    case ACT_SELECT_ALL:
        editor_selection_clear(&editor);
        editor.cursor = 0;
        editor_selection_begin(&editor);
        editor.cursor = editor.length;
        set_status("All text selected");
        break;
    case ACT_OPEN:
        if (source_dirty()) set_status("Save current source first");
        else rad_begin_input(RAD_INPUT_SOURCE_OPEN, filename);
        break;
    case ACT_SAVE:
        if (source_path) source_save(source_path);
        else rad_begin_input(RAD_INPUT_SOURCE_SAVE, filename);
        break;
    case ACT_SAVE_AS:
        rad_begin_input(RAD_INPUT_SOURCE_SAVE, source_path ? source_path : filename);
        break;
    case ACT_UNDO:
#ifdef ARD_LINUX_IDE
        if(rad_visible){design_undo(0);break;}
#endif
        set_status(editor_undo(&editor) ? "Undo" : "Nothing to undo"); break;
    case ACT_REDO:
#ifdef ARD_LINUX_IDE
        if(rad_visible){design_undo(1);break;}
#endif
        set_status(editor_redo(&editor) ? "Redo" : "Nothing to redo"); break;
    case ACT_DELETE_TEXT:editor_history_begin(&editor);editor_delete(&editor);set_status("Deleted");break;
#ifdef ARD_LINUX_IDE
    case ACT_CODE_COMPLETE:assist_open(0);break;
    case ACT_DOCUMENT_SYMBOLS:assist_open(1);break;
#endif
    case ACT_GOTO_LINE:rad_begin_input(RAD_INPUT_GOTO_LINE,"1");break;
    case ACT_REPLACE_TEXT:rad_begin_input(RAD_INPUT_REPLACE_FIND,"");break;
    case ACT_INDENT_LINE:editor_indent_current(0);break;
    case ACT_UNINDENT_LINE:editor_indent_current(1);break;
    case ACT_TOGGLE_NUMBERS:ide_config.line_numbers=!ide_config.line_numbers;set_status(ide_config.line_numbers?"Line numbers on":"Line numbers off");break;
    case ACT_TOGGLE_SYNTAX:ide_config.syntax_highlight=!ide_config.syntax_highlight;set_status(ide_config.syntax_highlight?"Syntax colors on":"Syntax colors off");break;
#ifdef ARD_LINUX_IDE
    case ACT_GIT_STATUS:case ACT_GIT_BRANCHES:case ACT_GIT_DIFF:case ACT_GIT_STAGED:case ACT_GIT_HISTORY:
        team_view(action);set_status(team_title);break;
    case ACT_BUILD_MESSAGES:compiler_view=1;compiler_scroll=0;compiler_follow=0;compiler_total=0;set_status(ard_ide_build_message());break;
    case ACT_STOP_BUILD:set_status(ard_ide_stop()?"Stop requested":"No running program");break;
    case ACT_PROFILE_RELEASE:case ACT_PROFILE_DEBUG:
        ard_ide_profile(action==ACT_PROFILE_DEBUG);set_status(ard_ide_debug_profile()?"Debug build profile":"Release build profile");break;
    case ACT_DEBUG_START:case ACT_DEBUG_START_BREAKS:case ACT_DEBUG_CATCH:
        if(!source_path||source_dirty())set_status("Save source before debugging");
        else if(ard_ide_debug_file(active_language,source_path,action==ACT_DEBUG_START?editor_current_line(&editor)+1:0)){debug_tab_open(DBG_LOCALS);set_status(ard_ide_build_message());}
        else set_status(ard_ide_build_message());break;
    case ACT_DEBUG_CONTINUE:case ACT_DEBUG_STEP:case ACT_DEBUG_NEXT:case ACT_DEBUG_LOCALS:case ACT_DEBUG_STACK:case ACT_DEBUG_INTERRUPT:case ACT_DEBUG_END:
        debug_dispatch(action-ACT_DEBUG_CONTINUE);break;
    case ACT_DEBUG_FINISH:debug_dispatch(ARD_DEBUG_FINISH);break;
    case ACT_DEBUG_TOGGLE:debug_toggle_at(editor_current_line(&editor)+1);break;
    case ACT_DEBUG_CONDITION:{const ArDebugList *b=&ard_ide_debug_model()->breakpoints;const char *v="";for(size_t i=0;i<b->count;i++)if(b->rows[i].line==editor_current_line(&editor)+1&&same_file(source_path,b->rows[i].path)){v=b->rows[i].value;break;}compiler_view=0;rad_begin_input(RAD_INPUT_DEBUG_CONDITION,v);break;}
    case ACT_DEBUG_WATCH_ADD:compiler_view=0;rad_begin_input(RAD_INPUT_DEBUG_WATCH,"");break;
    case ACT_DEBUG_WATCH_CLEAR:ard_ide_watch_clear();if(project_active)project_dirty=1;debug_tab_open(DBG_WATCHES);set_status(ard_ide_build_message());break;
    case ACT_DEBUG_PANEL:debug_panel=!debug_panel;compiler_view=0;break;
    case ACT_DEBUG_TRACE:debug_tab_open(DBG_TRACE);break;
    case ACT_DEBUG_MEMORY:compiler_view=0;rad_begin_input(RAD_INPUT_DEBUG_MEMORY,"");break;
    case ACT_DEBUG_REGISTERS:debug_tab_open(DBG_REGS);ard_ide_debug_inspect(ARD_INSPECT_REGISTERS);set_status(ard_ide_build_message());break;
    case ACT_DEBUG_THREADS:debug_tab_open(DBG_THREADS);ard_ide_debug_inspect(ARD_INSPECT_THREADS);set_status(ard_ide_build_message());break;
    case ACT_VERIFY_MEASURE:case ACT_VERIFY_MEMORY:case ACT_VERIFY_VALGRIND:case ACT_VERIFY_COVERAGE:case ACT_VERIFY_PROFILE:verify_begin(action-ACT_VERIFY_MEASURE+ARD_VERIFY_MEASURE,NULL);break;
    case ACT_VERIFY_TRACE:verify_begin(ARD_VERIFY_TRACE,NULL);break;
    case ACT_VERIFY_TEST:compiler_view=0;rad_begin_input(RAD_INPUT_VERIFY_SUITE,"tests.tsv");break;
    case ACT_VERIFY_TEMPLATE:compiler_view=0;rad_begin_input(RAD_INPUT_VERIFY_TEMPLATE,"tests.tsv");break;
    case ACT_DEBUG_REPORT:compiler_view=0;rad_begin_input(RAD_INPUT_DEBUG_REPORT,"debug-report.txt");break;
#endif
    case ACT_FIND:
        find_mode = 1;
        find_query[0] = '\0';
        find_update_status();
        break;
    case ACT_PROJECT: rad_visible=0;rad_dragging=0;set_status("Project Explorer");break;
    case ACT_EDITOR:
#ifdef ARD_LINUX_IDE
        sql_visible=0;
#endif
        rad_visible = 0;
        rad_dragging = 0;
        set_status("Source Editor");
        break;
    case ACT_STATUS_BAR: set_status("Status Bar"); break;
    case ACT_COMPILE: {
        int result;

        if (active_language == 2) {
#ifdef ARD_LINUX_IDE
            ard_ide_check_lua(editor.data,editor.length);set_status(ard_ide_build_message());
#else
            set_status("Lua uses Run, not Compile");
#endif
            break;
        }

        if (!source_path || source_dirty()) {
            set_status("Save source before compiling");
            break;
        }
        result = compiler_compile_file(active_language, source_path);
#ifdef ARD_LINUX_IDE
        set_status(result==COMPILER_OK?ard_ide_build_message():
                   result==COMPILER_NOT_FOUND?"Compiler missing: install gcc/fpc":
                   result==COMPILER_SOURCE_ERROR?"Source unavailable":ard_ide_build_message());
#else
        if (result == COMPILER_OK)
            set_status(active_language == 0 ?
                       "Free Pascal compiler started" :
                       "Tiny C Compiler started");
        else if (result == COMPILER_NOT_FOUND)
            set_status("Compiler not found - check compiler.ini");
        else if (result == COMPILER_LAUNCH_ERROR)
            set_status("KolibriOS could not launch compiler");
        else if (result == COMPILER_ARGUMENT_ERROR)
            set_status("Compiler command line invalid or too long");
        else
            set_status("Cannot read source file");
#endif
        break;
    }
    case ACT_RUN:
        if (active_language == 2) {
#ifdef ARD_LINUX_IDE
            if(source_path&&!source_dirty())ard_ide_run_file(2,source_path);
            else ard_ide_run_lua(editor.data,editor.length);
            set_status(ard_ide_build_message());
#else
            int result = lua_runtime_run(
                editor.data, editor.length,
                lua_output, sizeof(lua_output)
            );

            if (result == 0) {
                set_status(lua_output[0] ? lua_output :
                           "Lua executed successfully");
            } else {
                set_status(lua_output[0] ? lua_output :
                           "Lua execution failed");
            }
#endif
        } else {
            #ifdef ARD_LINUX_IDE
            if(!source_path||source_dirty())set_status("Save source before Run");
            else {ard_ide_run_file(active_language,source_path);set_status(ard_ide_build_message());}
#else
            set_status("Run: select Lua to execute scripts");
#endif
        }
        break;
    case ACT_BUILD_MAIN: project_build_main();break;
    case ACT_BUILD_ALL: set_status("Build All is not implemented yet"); break;
    case ACT_TOOLCHAIN_RESCAN: {
        char summary[96];ard_tools_report(summary,sizeof(summary),1);set_status(summary);break;
    }
    case ACT_OPTIONS:  set_status("Options are not implemented yet"); break;
    case ACT_SETTINGS: set_status("Settings are not implemented yet"); break;
    #ifdef ARD_LINUX_IDE
    case ACT_SQL_WORKSPACE:case ACT_SQL_NEW:case ACT_SQL_OPEN:case ACT_SQL_CLOSE:
    case ACT_SQL_EDIT:case ACT_SQL_RUN:case ACT_SQL_TABLES:case ACT_SQL_FIELDS:
        sql_action(action);break;
#endif
    case ACT_WIZARD:
        wizard_open();
        break;
    case ACT_PROJECT_NEW:
    case ACT_PROJECT_CLOSE:
        rad_request_action(action);break;
    case ACT_PROJECT_ADD:
        rad_begin_input(RAD_INPUT_PROJECT_ADD,source_path?source_path:filename);break;
    case ACT_PROJECT_REMOVE:
        if(art_files_remove(&project_files,project_selected)){
            project_dirty=1;
            project_selected=project_files.count?(project_selected<project_files.count?project_selected:project_files.count-1):SIZE_MAX;
            if(project_selected==SIZE_MAX)project_scroll=0;else project_reveal(project_selected);
            set_status("Removed from project; file kept on disk");
        }
        break;
    case ACT_PROJECT_MAIN:
        if(art_files_set_main(&project_files,project_selected)){
            project_dirty=1;set_status("Main source selected");
        }
        break;
    case ACT_PROJECT_OPEN_SELECTED:
        project_open_selected();break;
    case ACT_PROJECT_OPEN:
        if(!art_sql_verified())set_status("SQLite backend unavailable");
        else rad_request_action(action);
        break;
    case ACT_PROJECT_SAVE:
        if(!art_sql_verified())set_status("SQLite backend unavailable");
        else if(!project_active&&!rad_ready&&!source_path)set_status("Create a project first");
        else if(project_db_path)project_save_form(project_db_path);
        else rad_begin_input(RAD_INPUT_PROJECT_SAVE,"project.db");
        break;
    case ACT_PROJECT_SAVE_AS:
        if(!art_sql_verified())set_status("SQLite backend unavailable");
        else if(project_active||rad_ready||source_path)rad_begin_input(RAD_INPUT_PROJECT_SAVE,project_db_path?project_db_path:"project.db");
        else set_status("Create a project first");
        break;
    case ACT_FORM_NEW:
    case ACT_FORM_OPEN:
    case ACT_FORM_CLOSE:
        rad_request_action(action);
        break;

    case ACT_FORM_SAVE:

        if (project_active) {
            if(project_db_path)project_save_form(project_db_path);
            else rad_begin_input(RAD_INPUT_PROJECT_SAVE,"project.db");
        }
        else if (rad_filename)
            rad_save_document(rad_filename);
        else
            rad_begin_input(
                RAD_INPUT_SAVE, "form1.frm"
            );

        break;

    case ACT_FORM_SAVE_AS:
        rad_begin_input(
            RAD_INPUT_SAVE,
            rad_filename ?
            rad_filename : "form1.frm"
        );
        break;

    case ACT_VIEW_INSPECTOR:
        rad_visible = 1;
        rad_inspector_visible =
            !rad_inspector_visible;
        break;

    case ACT_COMPONENT_PROPERTIES:
    case ACT_COMPONENT_EVENTS:
        rad_cancel_input();
        rad_visible = 1;
        rad_inspector_visible = 1;
        rad_events_tab = action == ACT_COMPONENT_EVENTS;
        break;
    case ACT_FORM_EVENTS:
        rad_cancel_input();
        rad_visible = 1;
        rad_inspector_visible = 1;
        rad_selected = -1;
        rad_events_tab = 1;
        break;

#ifdef ARD_LINUX_IDE
    case ACT_RAD_ALIGN_LEFT:case ACT_RAD_ALIGN_RIGHT:case ACT_RAD_ALIGN_TOP:case ACT_RAD_ALIGN_BOTTOM:
    case ACT_RAD_ALIGN_HCENTER:case ACT_RAD_ALIGN_VCENTER:case ACT_RAD_FRONT:case ACT_RAD_BACK:case ACT_RAD_DUPLICATE:
    case ACT_COMPONENT_DELETE:design_action(action);break;
#else
    case ACT_COMPONENT_DELETE:

        if (rad_selected >= 0 &&
            rad_component_delete(
                &rad_form,
                (size_t)rad_selected
            )) {

            rad_selected = -1;
            rad_dirty = 1;
            set_status("Component removed");
        }

        break;
#endif
    case ACT_FORM_PROPERTIES:
        rad_cancel_input();
        rad_events_tab = 0;
        rad_visible = 1;
        rad_inspector_visible = 1;
        rad_selected = -1;
        break;
    case ACT_FORM_PREVIEW:
#ifdef ARD_LINUX_IDE
        sql_visible=0;
#endif
        if (rad_ready) {
            rad_visible = 1;
            set_status("Form Designer");
        }
        break;

    case ACT_FORM_GENERATE:
        generate_rad_source();
        break;
    case ACT_ABOUT:
        set_status("Arderius IDE 0.01 Preview - Pascal / C / Lua");
        break;
    default: break;
    }
}


static const char *short_path(const char *path)
{
    const char *p=strrchr(path,'/');return p?p+1:path;
}
static void draw_project_explorer(void)
{
    rect(1,89,185,441,PANEL);rect(1,89,185,25,MENU);rect(185,89,1,441,BORDER);
    T(12,97,TEXT,project);
    rect(8,119,169,23,0xDCE8F5);rect(8,119,3,23,BLUE);
    rad_text(15,126,152,TEXT,project_active?(project_db_path?short_path(project_db_path):"Untitled project"):"No project",0);
    if(!project_active){
        rad_text(15,157,160,MUTED,"Project > New",0);
        if(source_path){rad_text(15,184,160,TEXT,short_path(source_path),0);}
        return;
    }
    if(project_dirty||rad_dirty)T(14,148,MUTED,"* Unsaved project");
    else T(14,148,MUTED,"Source files");
    for(size_t row=0;row<PROJECT_ROWS&&project_scroll+row<project_files.count;++row){
        size_t i=project_scroll+row;const ArtProjectFile *f=&project_files.items[i];
        int y=169+(int)row*20;
        if(i==project_selected)rect(6,y,173,19,0xDCE8F5);
        int active=source_path&&!strcmp(source_path,f->path);
        rect(10,y+5,4,9,active?BLUE:f->language==0?0x356EAD:f->language==1?0x25858A:0xB66A20);
        if(f->main)T(18,y+3,TEXT,"*");
        rad_text(30,y+3,142,TEXT,short_path(f->path),0);
    }
    rect(7,480,38,20,MENU);T(18,484,project_scroll?TEXT:MUTED,"<");
    rect(48,480,38,20,MENU);T(60,484,project_scroll+PROJECT_ROWS<project_files.count?TEXT:MUTED,">");
    rect(90,480,87,20,MENU);T(101,484,project_selected<project_files.count?TEXT:MUTED,"Open");
    rect(7,504,82,20,MENU);T(15,508,TEXT,"+ File");
    rect(92,504,85,20,MENU);T(99,508,rad_ready?TEXT:MUTED,"Form");
}
static int project_explorer_mouse(int x,int y,int pressed)
{
    if(x<1||x>=186||y<89||y>=530||rad_visible||!project_active)return 0;
    if(!pressed)return 1;
    if(y>=169&&y<169+20*PROJECT_ROWS){
        size_t i=project_scroll+(size_t)((y-169)/20);
        if(i<project_files.count){project_selected=i;set_status(project_files.items[i].path);}
    } else if(y>=480&&y<500){
        if(x<46&&project_scroll)project_scroll=project_scroll>PROJECT_ROWS?project_scroll-PROJECT_ROWS:0;
        else if(x<89&&x>=48&&project_scroll+PROJECT_ROWS<project_files.count)project_scroll+=PROJECT_ROWS;
        else if(x>=90)project_open_selected();
    } else if(y>=504&&y<524){
        if(x<90)rad_begin_input(RAD_INPUT_PROJECT_ADD,source_path?source_path:filename);
        else if(rad_ready)rad_visible=1;
    }
    return 1;
}

#ifdef ARD_LINUX_IDE
static void sql_action(int action){
    sql_visible=1;rad_visible=0;
    switch(action){
    case ACT_SQL_WORKSPACE: set_status("User database workspace");break;
    case ACT_SQL_NEW:rad_begin_input(RAD_INPUT_SQL_NEW,"data.db");break;
    case ACT_SQL_OPEN:rad_begin_input(RAD_INPUT_SQL_OPEN,"data.db");break;
    case ACT_SQL_CLOSE:ard_workspace_close(&user_sql);set_status("Database closed");break;
    case ACT_SQL_EDIT:rad_begin_input(RAD_INPUT_SQL_EDIT,user_sql.query[0]?user_sql.query:"SELECT 1;");break;
    case ACT_SQL_RUN:sql_execute();break;
    case ACT_SQL_TABLES:ard_workspace_statement(&user_sql,ard_workspace_template(0));sql_execute();break;
    case ACT_SQL_FIELDS:rad_begin_input(RAD_INPUT_SQL_EDIT,ard_workspace_template(1));break;
    }
}
static const char *sql_labels[]={"New Database","Open Database","Close Database","Tables / Views","Table Fields","Edit SQL","Execute SQL","Create Table","Insert Record","Select Records","Update Record","Delete Record","Next Columns","Back to Source"};
static void draw_sql_workspace(void){
    rect(187,118,611,412,WHITE);
    int right=620,w=right-187;
    rect(right,118,178,412,PANEL);rect(right,118,178,24,MENU);T(right+9,125,TEXT,"SQL / Database");
    for(int i=0;i<14;i++){
        int y=147+i*25;int enabled=user_sql.db||i<2||i==5||i==13;
        rect(right+6,y,166,22,enabled?0xDCE8F5:0xEEEEEE);rad_text(right+11,y+4,156,enabled?TEXT:MUTED,sql_labels[i],0);
    }
    rect(187,118,w,24,MENU);T(197,125,TEXT,"Database result workspace");
    rad_text(197,149,w-20,TEXT,user_sql.path[0]?user_sql.path:"No user database open",1);
    rect(197,173,w-20,53,0xE8F0FA);
    size_t n=strlen(user_sql.query);for(int line=0;line<3;++line){size_t offset=(size_t)line*48;if(offset>=n)break;
       size_t k=n-offset;if(k>48)k=48;txt(202,178+line*14,TEXT,user_sql.query+offset,(unsigned)k);}
    ArtSqlGrid *g=&user_sql.grid;int shown=g->columns-user_sql.col_offset;if(shown>3)shown=3;
    if(shown>0){int cw=(w-20)/shown;
        for(int i=0;i<shown;++i){int x=197+i*cw;rect(x,235,cw-1,21,BLUE);rad_text(x+3,239,cw-5,WHITE,g->headers[user_sql.col_offset+i],0);}
        for(int r=0;r<g->rows;++r)for(int i=0;i<shown;i++){
           int x=197+i*cw,y=257+r*17;rect(x,y,cw-1,16,r%2?PANEL:WHITE);
           rad_text(x+3,y+1,cw-5,TEXT,g->cells[r][user_sql.col_offset+i],0);
        }
    }
    rad_text(197,507,w-20,MUTED,user_sql.status,0);
}
static int sql_mouse(int x,int y,int pressed){
    if(!sql_visible||!pressed)return sql_visible;
    if(x>=620&&x<798&&y>=147&&y<497){
        int i=(y-147)/25;
        if(i<7){static const int a[]={ACT_SQL_NEW,ACT_SQL_OPEN,ACT_SQL_CLOSE,ACT_SQL_TABLES,ACT_SQL_FIELDS,ACT_SQL_EDIT,ACT_SQL_RUN};
            if((i>1&&i!=5)&&!user_sql.db)set_status("Open a database first");else sql_action(a[i]);}
        else if(i>=7&&i<=11){if(!user_sql.db)set_status("Open a database first");else rad_begin_input(RAD_INPUT_SQL_EDIT,ard_workspace_template(i-5));}
        else if(i==12&&user_sql.grid.columns>3)user_sql.col_offset=(user_sql.col_offset+3>=user_sql.grid.columns)?0:user_sql.col_offset+3;
        else if(i==13)sql_visible=0;
    }else if(x>=197&&x<620&&y>=173&&y<226)sql_action(ACT_SQL_EDIT);
    return 1;
}
#endif
static void handle_mouse(void)
{
    unsigned long pos =
        _ksys1(SF_MOUSE_GET, SSF_WINDOW_POSITION);

    unsigned long event =
        _ksys1(SF_MOUSE_GET, SSF_BUTTON_EXT);

    int x = (int)(int16_t)(pos >> 16);
    int y = (int)(int16_t)(pos & 0xFFFF);
#ifdef ARD_LINUX_IDE
    if(compiler_view&&rad_input_mode==RAD_INPUT_NONE&&menu_state.depth==0&&menu_top_at(x,y)<0){
        if(compiler_view==1&&(event&(1UL<<8))&&x>=187&&x<798&&y>=156&&y<516){
            char path[4096];size_t line=0;if(ard_ide_log_source(compiler_scroll+(size_t)(y-156)/18,path,sizeof path,&line)){compiler_view=0;debug_goto(path,line);draw_interface();}
        }return;
    }
#endif

    /*
     * Function 37/1: correction for negative
     * window-relative Y coordinates.
     */
    if (y < 0)
        ++x;

    /*
     * Function 37/3, bit 8:
     * left mouse button press event.
     */
    int pressed = (event & (1UL << 8)) != 0;

    int action = 0;
#ifdef ARD_LINUX_IDE
    if(ide_dialog_click(x,y,pressed))return;
    if(assist_mouse(x,y,pressed)){draw_interface();return;}
    if(rad_dragging&&rad_visible&&rad_ready){rad_preview_mouse(x,y,event);return;}
#endif
    if (rad_confirm_action ||
        rad_input_mode == RAD_INPUT_OPEN ||
        rad_input_mode == RAD_INPUT_SAVE ||
        rad_input_mode == RAD_INPUT_GENERATE ||
        rad_input_mode == RAD_INPUT_SOURCE_OPEN ||
        rad_input_mode == RAD_INPUT_SOURCE_SAVE ||
        rad_input_mode == RAD_INPUT_WIZARD_QUERY ||
        rad_input_mode == RAD_INPUT_PROJECT_OPEN ||
        rad_input_mode == RAD_INPUT_PROJECT_SAVE ||
        rad_input_mode == RAD_INPUT_PROJECT_ADD ||
        rad_input_mode == RAD_INPUT_GOTO_LINE || rad_input_mode == RAD_INPUT_REPLACE_FIND ||
        rad_input_mode == RAD_INPUT_REPLACE_WITH ||
        rad_input_mode == RAD_INPUT_SQL_NEW || rad_input_mode == RAD_INPUT_SQL_OPEN ||
        rad_input_mode == RAD_INPUT_SQL_EDIT || rad_input_mode == RAD_INPUT_DB_GENERATE || rad_input_mode == RAD_INPUT_DEBUG_WATCH || rad_input_mode == RAD_INPUT_DEBUG_CONDITION || rad_input_mode == RAD_INPUT_DEBUG_MEMORY || rad_input_mode == RAD_INPUT_VERIFY_SUITE || rad_input_mode == RAD_INPUT_VERIFY_TEMPLATE || rad_input_mode == RAD_INPUT_DEBUG_REPORT)
        return;

    if(wizard_visible){if(wizard_mouse(x,y,pressed)&&pressed)draw_interface();return;}
#ifdef ARD_LINUX_IDE
    if(menu_state.depth==0){int choice=ar_display_click(&ide_display,460,53,28,x,y,pressed);if(choice){if(choice==2){ide_display_apply();set_status("Editor display typography updated.");}draw_interface();return;}}
    if(menu_state.depth==0&&pressed&&x>=350&&x<440&&y>=53&&y<81){sql_visible=!sql_visible;set_status(sql_visible?"Database workspace":"Source Editor");draw_interface();return;}
#endif

    if (menu_state.depth > 0 ||
        menu_top_at(x, y) >= 0) {

        int redraw = menu_handle_mouse(
            &menu_state,
            x,
            y,
            pressed,
            menu_action_enabled,
            &action
        );

        if (action)
            execute_menu_action(action);

        if (redraw && !exit_requested)
            draw_interface();

        return;
    }

    #ifdef ARD_LINUX_IDE
    if(sql_visible){if(sql_mouse(x,y,pressed)&&pressed)draw_interface();return;}
#endif
    if(palette_mouse(x,y,pressed)||project_explorer_mouse(x,y,pressed)){
        if(pressed)draw_interface();
        return;
    }
    if(pressed&&y>=90&&y<118&&x>=188&&x<430){
        if(x<330)rad_visible=0;
        else if(rad_ready)rad_visible=1;
        rad_dragging=0;draw_interface();return;
    }
    if (rad_visible && rad_ready &&
        (rad_dragging ||
         (x >= 187 && x < 798 &&
          y >= 118 && y < 530))) {

        rad_preview_mouse(x, y, event);
        return;
    }

#ifdef ARD_LINUX_IDE
    if(!rad_visible&&debug_mouse(x,y,pressed)){draw_interface();return;}
    if(!rad_visible&&pressed&&x>=188&&x<199&&y>=132&&y<132+(int)editor_visible_rows()*18){
        size_t line=editor_top_line+(size_t)(y-132)/18+1;
        if(line<=editor_line_count(&editor)){debug_toggle_at(line);draw_interface();}return;
    }
#endif
    if(!rad_visible&&pressed&&x>=244&&x<788&&y>=132&&y<132+(int)editor_visible_rows()*18){
        size_t line=editor_top_line+(size_t)(y-132)/18,total=editor_line_count(&editor);
        if(line>=total)line=total-1;
        size_t a=editor_line_start(&editor,line),b=editor_line_end(&editor,line),col=(size_t)(x-244)/8;
        editor_selection_clear(&editor);editor.cursor=a+(col<b-a?col:b-a);editor.preferred_column_valid=0;
        draw_interface();return;
    }

    /* Preserve existing toolbar actions. */

    if(!pressed&&((y>=53&&y<81)||ar_tool_hover.tip)){draw_interface();return;}
    if (pressed && y >= 53 && y < 81) {

        if (x >= 8 && x < 37)
            action = ACT_NEW;
        else if (x >= 42 && x < 71)
            action = ACT_OPEN;
        else if (x >= 76 && x < 105)
            action = ACT_SAVE;
        else if (x >= 121 && x < 150)
            action = ACT_UNDO;
        else if (x >= 155 && x < 184)
            action = ACT_COMPILE;
        else if (x >= 189 && x < 218)
            action = ACT_RUN;
        else if (x >= 223 && x < 252)
            action = ACT_FIND;
#ifdef ARD_LINUX_IDE
        else if (x>=592&&x<621) action=ACT_REDO;
        else if (x>=626&&x<655) action=ACT_DEBUG_TOGGLE;
        else if (x>=660&&x<689) action=ACT_DEBUG_START;
        else if (x>=694&&x<723) action=ACT_DEBUG_NEXT;
        else if (x>=728&&x<757) action=ACT_DEBUG_END;
#endif

        if (action && menu_action_enabled(action)) {

            execute_menu_action(action);

            if (!exit_requested)
                draw_interface();
        }
    }
}


static void draw_interface(void)
{
    editor_ensure_cursor_visible();
    unsigned long mp=_ksys1(SF_MOUSE_GET,SSF_WINDOW_POSITION);ar_tool_begin((int16_t)(mp>>16),(int16_t)mp,81,!menu_state.depth&&!rad_confirm_action&&!rad_input_mode&&!(_ksys1(SF_MOUSE_GET,2)&1));
    _ksys1(SF_REDRAW, SSF_BEGIN_DRAW);

    _ksys5(SF_CREATE_WINDOW,
           (30UL << 16) | 799UL,
           (30UL << 16) | 559UL,
           0x13000000UL | BG,
           (unsigned long)title, 0);

    draw_menu_bar();

    /* Toolbar */
    rect(1,50,797,38,BG);
    toolbar_button(8,0);
    toolbar_button(42,1);
    toolbar_button(76,2);
    rect(111,56,1,22,BORDER);
    toolbar_button(121,3);
    toolbar_button(155,4);
    toolbar_button(189,5);
    toolbar_button(223,6);
    rect(257,56,1,22,BORDER);
    txt(270, 62, MUTED,
        language_names[active_language],
        (unsigned)strlen(language_names[active_language]));

    #ifdef ARD_LINUX_IDE
    ar_tool_button(rect,ide_tool_text,350,53,90,28,"Database",AR_TI_DB,sql_visible);
    ar_display_fields(rect,ide_tool_text,&ide_display,460,53,28);
    const struct {int x,action;const char *name;ArToolIcon icon;} extra[]={
       {592,ACT_REDO,"Redo",AR_TI_REDO},{626,ACT_DEBUG_TOGGLE,"Breakpoint",AR_TI_FLAG},{660,ACT_DEBUG_START,"Run to cursor",AR_TI_PLAY},{694,ACT_DEBUG_NEXT,"Step over",AR_TI_NEXT},{728,ACT_DEBUG_END,"End debug",AR_TI_STOP}};
    for(size_t i=0;i<sizeof extra/sizeof *extra;i++)ar_tool_button(rect,ide_tool_text,extra[i].x,53,29,28,extra[i].name,extra[i].icon,menu_action_enabled(extra[i].action)?0:-1);
#endif
    /* Project Explorer / form toolbox */
    if(rad_visible&&rad_ready&&!wizard_visible)draw_palette();
    else draw_project_explorer();

    /* Source and form tabs */
    rect(187,89,611,29,MENU);
    rect(188,90,142,27,rad_visible?MENU:WHITE);
    if(!rad_visible)rect(188,90,142,2,BLUE);
    rad_text(198,99,124,TEXT,filename,0);
    if(rad_ready){
        rect(331,90,99,27,rad_visible?WHITE:MENU);
        if(rad_visible)rect(331,90,99,2,BLUE);
        T(342,99,TEXT,"Form");
    }

    /* Editor surface */
    if (wizard_visible) {
        draw_wizard();
    }
#ifdef ARD_LINUX_IDE
    else if(sql_visible){draw_sql_workspace();}
#endif
    else if (rad_visible && rad_ready) {
        draw_rad_preview();
    }
    else {
        rect(187,118,611,412,WHITE);
        rect(188,119,42,410,GUTTER);
        rect(230,118,1,412,BORDER);

        draw_selection_background();
        draw_source();
        draw_editor_cursor();
#ifdef ARD_LINUX_IDE
        if(debug_panel)debug_draw();
        assist_draw();
#endif
    }

    /* Status bar */
    rect(1,532,797,26,MENU);
    rect(1,532,797,1,BORDER);
    rad_text(12, 540, 610, TEXT, status_message, 0);
    rect(635,538,1,14,BORDER);
    txt(650, 540, MUTED, language_names[active_language],
        (unsigned)strlen(language_names[active_language]));
    T(710,540,MUTED,"UTF-8 | INS");

    draw_rad_dialog();
#ifdef ARD_LINUX_IDE
    if(compiler_view){
        rect(185,118,613,413,BORDER);rect(186,119,611,411,WHITE);
        rect(187,120,609,28,MENU);if(compiler_view==2)rad_text(198,128,590,TEXT,team_title,0);else if(ard_ide_debugging())T(198,128,TEXT,"Debug: F5 Continue | F6 Out | F7 Into | F8 Over | F9 Locals");else T(198,128,TEXT,"Compiler / Program Messages");
        compiler_total=output_page(compiler_scroll,20,compiler_log,sizeof compiler_log);
        if(compiler_scroll>=compiler_total&&compiler_scroll){compiler_scroll=compiler_total>20?compiler_total-20:0;output_page(compiler_scroll,20,compiler_log,sizeof compiler_log);}
        const char *p=compiler_log;int row=0;
        while(*p&&row<20){const char *end=strchr(p,'\n');size_t n=end?(size_t)(end-p):strlen(p);
            if(n>72)n=72;if(n)txt(198,156+18*row,TEXT,p,(unsigned)n);++row;
            if(!end)break;p=end+1;
        }
        if(!compiler_log[0]){if(compiler_view==2)T(198,156,MUTED,"No output.");else T(198,156,MUTED,"No process output yet.");}
        {char footer[100];snprintf(footer,sizeof footer,"%zu / %zu lines | PgUp/PgDn | End: follow | Esc: close",compiler_total?compiler_scroll+1:0,compiler_total);rad_text(198,513,588,MUTED,footer,0);}
    }
#endif

#ifdef ARD_LINUX_IDE
    if(!menu_state.depth){if(ide_display.open)ar_display_popup(rect,ide_tool_text,&ide_display,460,53,28);else ar_tool_tip(rect,ide_tool_text,800);}
#endif
    draw_dropdown();
    _ksys1(SF_REDRAW, SSF_END_DRAW);
}

#ifdef ARD_LINUX_IDE
int main(int argc,char **argv)
{
    (void)argc;
    if(!ard_ide_host_init(argv[0]))return 1;
#else
int main(void)
{
#endif
    int config_ok = config_load_runtime(&ide_config);

    select_language(
        config_language_id(ide_config.default_language)
    );

    const char *startup=active_language==1?"int main(void)\n{\n    return 0;\n}\n":
                        active_language==2?"print('Hello, KolibriOS!')\n":initial_source;
    if(!editor_init(&editor,startup))return 1;

    source_clean = rad_copy(editor.data);

    char tools_status[96];ard_tools_report(tools_status,sizeof(tools_status),0);
    set_status(config_ok?tools_status:"Invalid INI: using defaults");

    set_ascii_keyboard_mode();
    _ksys1(SF_SET_EVENTS_MASK, 0xC0000027UL);
    draw_interface();

    while (!exit_requested) {
        #ifdef ARD_LINUX_IDE
        unsigned long event = _ksys1(23,10);
        if(ard_ide_poll()){set_status(ard_ide_build_message());debug_sync();
            if(compiler_view==1&&compiler_follow){compiler_total=ard_ide_log_page(0,0,NULL,0);compiler_scroll=compiler_total>20?compiler_total-20:0;}
            draw_interface();}
#else
        unsigned long event = _ksys0(SF_WAIT_EVENT);
#endif

        if (event == 1) {
            draw_interface();
        }
        else if (event == 2) {
            unsigned long key = _ksys0(SF_GET_KEY);

#ifdef ARD_LINUX_IDE
            if(ide_display.open){ide_display.open=0;}
            else
#endif
            if (!rad_handle_key(key))
                handle_key(key);
            if (!exit_requested)
                draw_interface();
        }
        else if (event == 3) {
            unsigned long button = _ksys0(SF_GET_BUTTON) >> 8;
            if (button == 1) {
                rad_request_action(ACT_EXIT);

                if (!exit_requested)
                    draw_interface();
            }
        }
        else if (event == 6) {
            handle_mouse();
        }
    }

    wizard_close();
    rad_close_document();
    project_clear();
    free(source_path);
    free(source_clean);
    editor_free(&editor);
    free(replace_find);
#ifdef ARD_LINUX_IDE
    assist_close();ar_git_free(&team_result);free(linux_clipboard);ard_workspace_close(&user_sql);ard_ide_shutdown();
#endif
    return 0;
}
