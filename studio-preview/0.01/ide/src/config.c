#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <stddef.h>

#define INI_LINE_SIZE 1024
#define INI_SECTION_SIZE 128

typedef int (*IniVisitor)(
    void *,
    const char *,
    const char *,
    const char *
);

static char *trim(char *s)
{
    size_t n;

    while (isspace((unsigned char)*s))
        ++s;

    n = strlen(s);

    while (n && isspace((unsigned char)s[n - 1]))
        s[--n] = '\0';

    return s;
}

static int equal_text(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a) !=
            tolower((unsigned char)*b))
            return 0;

        ++a;
        ++b;
    }

    return *a == *b;
}

static int copy_value(char *dest, size_t size,
                      const char *value)
{
    size_t n = strlen(value);

    if (n >= size)
        return 0;

    memcpy(dest, value, n + 1);
    return 1;
}

static int parse_bool(const char *value, bool *result)
{
    if (equal_text(value, "true") ||
        equal_text(value, "yes") ||
        equal_text(value, "on") ||
        equal_text(value, "1")) {
        *result = true;
        return 1;
    }

    if (equal_text(value, "false") ||
        equal_text(value, "no") ||
        equal_text(value, "off") ||
        equal_text(value, "0")) {
        *result = false;
        return 1;
    }

    return 0;
}

static int parse_int(const char *value, int *result)
{
    int number = 0;

    if (!*value)
        return 0;

    while (*value) {
        int digit;

        if (*value < '0' || *value > '9')
            return 0;

        digit = *value++ - '0';

        if (number > (INT_MAX - digit) / 10)
            return 0;

        number = number * 10 + digit;
    }

    *result = number;
    return 1;
}

/*
 * INI scanner results:
 *  1 = success
 *  0 = file cannot be opened
 * -1 = invalid file or read error
 */
static int ini_scan(
    const char *filename,
    IniVisitor visitor,
    void *context
)
{
    FILE *file;
    char line[INI_LINE_SIZE];
    char section[INI_SECTION_SIZE] = "";
    int result = 1;

    file = fopen(filename, "rb");
    if (!file)
        return 0;

    while (fgets(line, sizeof(line), file)) {
        char *p;
        char *end;
        char *key;
        char *value;

        if (!strchr(line, '\n') && !feof(file)) {
            result = -1;
            break;
        }

        p = trim(line);

        if (!*p || *p == ';' || *p == '#')
            continue;

        if (*p == '[') {
            end = strchr(p + 1, ']');

            if (!end) {
                result = -1;
                break;
            }

            *end = '\0';

            if (!copy_value(section, sizeof(section),
                            trim(p + 1)) ||
                !section[0]) {
                result = -1;
                break;
            }

            continue;
        }

        end = strchr(p, '=');

        if (!end || !section[0]) {
            result = -1;
            break;
        }

        *end = '\0';

        key = trim(p);
        value = trim(end + 1);

        if (!*key) {
            result = -1;
            break;
        }

        if (visitor &&
            !visitor(context, section, key, value)) {
            result = -1;
            break;
        }
    }

    if (ferror(file))
        result = -1;

    fclose(file);
    return result;
}

typedef struct {
    const char *section;
    const char *key;
    char *value;
    size_t capacity;
    int found;
} IniLookup;

static int lookup_value(
    void *context,
    const char *section,
    const char *key,
    const char *value
)
{
    IniLookup *lookup = context;

    if (equal_text(section, lookup->section) &&
        equal_text(key, lookup->key)) {

        if (!copy_value(lookup->value,
                        lookup->capacity, value))
            return 0;

        lookup->found = 1;
    }

    return 1;
}

bool config_ini_get(
    const char *filename,
    const char *section,
    const char *key,
    char *value,
    size_t capacity
)
{
    IniLookup lookup;

    if (!filename || !section || !key ||
        !value || !capacity)
        return false;

    value[0] = '\0';

    lookup.section = section;
    lookup.key = key;
    lookup.value = value;
    lookup.capacity = capacity;
    lookup.found = 0;

    return ini_scan(filename, lookup_value,
                    &lookup) == 1 && lookup.found;
}

/*
 * Update one key while preserving unrelated
 * sections, keys and comments.
 *
 * The original is not replaced until the new
 * file has been completely written.
 */
bool config_ini_set(
    const char *filename,
    const char *section,
    const char *key,
    const char *value
)
{
    FILE *source;
    FILE *output;
    FILE *existing;
    char line[INI_LINE_SIZE];
    char work[INI_LINE_SIZE];
    char *temporary;
    int active = 0;
    int written = 0;
    int success = 1;

    if (!filename || !section || !key || !value ||
        !*section || !*key)
        return false;

    if (strpbrk(section, "[]=\r\n") ||
        strpbrk(key, "[]=\r\n") ||
        strpbrk(value, "\r\n"))
        return false;

    if (strlen(section) >= INI_SECTION_SIZE ||
        strlen(key) + strlen(value) + 3 >= INI_LINE_SIZE)
        return false;

    if (ini_scan(filename, NULL, NULL) != 1)
        return false;

    temporary = malloc(strlen(filename) + 16);

    if (!temporary)
        return false;

    sprintf(temporary, "%s.artcraft-new", filename);

    existing = fopen(temporary, "rb");

    if (existing) {
        fclose(existing);
        free(temporary);
        return false;
    }

    source = fopen(filename, "rb");

    if (!source) {
        free(temporary);
        return false;
    }

    output = fopen(temporary, "wb");

    if (!output) {
        fclose(source);
        free(temporary);
        return false;
    }

    while (fgets(line, sizeof(line), source)) {
        char *p;
        char *end;

        strcpy(work, line);
        p = trim(work);

        if (*p == '[' && (end = strchr(p + 1, ']'))) {

            if (active && !written) {
                if (fprintf(output, "%s=%s\n",
                            key, value) < 0)
                    success = 0;

                written = 1;
            }

            *end = '\0';
            active = equal_text(trim(p + 1), section);
        }
        else if (active && *p != ';' && *p != '#' &&
                 (end = strchr(p, '='))) {

            *end = '\0';

            if (equal_text(trim(p), key)) {

                if (!written) {
                    if (fprintf(output, "%s=%s\n",
                                key, value) < 0)
                        success = 0;

                    written = 1;
                }

                continue;
            }
        }

        if (fputs(line, output) == EOF)
            success = 0;
    }

    if (!written) {
        if (active) {
            if (fprintf(output, "\n%s=%s\n",
                        key, value) < 0)
                success = 0;
        }
        else {
            if (fprintf(output, "\n[%s]\n%s=%s\n",
                        section, key, value) < 0)
                success = 0;
        }
    }

    if (ferror(source) || ferror(output))
        success = 0;

    fclose(source);

    if (fclose(output) != 0)
        success = 0;

    if (success &&
        ini_scan(temporary, NULL, NULL) != 1)
        success = 0;

    if (success && rename(temporary, filename) != 0)
        success = 0;

    if (!success)
        remove(temporary);

    free(temporary);

    return success != 0;
}

/* =========================================================
 * TYPED IDE CONFIGURATION
 * ========================================================= */

enum FieldType {
    FIELD_BOOL,
    FIELD_INT,
    FIELD_STRING
};

typedef struct {
    const char *section;
    const char *key;
    size_t offset;
    size_t size;
    enum FieldType type;
} ConfigField;

#define B(s,k,m) \
    {s,k,offsetof(IDEConfig,m), \
     sizeof(((IDEConfig *)0)->m),FIELD_BOOL}

#define I(s,k,m) \
    {s,k,offsetof(IDEConfig,m), \
     sizeof(((IDEConfig *)0)->m),FIELD_INT}

#define S(s,k,m) \
    {s,k,offsetof(IDEConfig,m), \
     sizeof(((IDEConfig *)0)->m),FIELD_STRING}

static const ConfigField fields[] = {

    /* New schema */

    I("meta", "schema_version", version),

    S("environment", "locale", locale),
    S("environment", "default_language", default_language),
    S("environment", "keyboard_layout", keyboard_layout),
    S("environment", "theme", theme),
    S("environment", "workspace", workspace),

    B("interface", "toolbar", toolbar),
    B("interface", "status_bar", status_bar),
    B("interface", "project_explorer", project_explorer),
    B("interface", "object_inspector", object_inspector),
    B("interface", "component_palette", component_palette),
    B("interface", "compiler_messages", compiler_messages),

    I("editor", "tab_width", tab_size),
    B("editor", "line_numbers", line_numbers),
    B("editor", "auto_indent", auto_indent),
    B("editor", "smart_indent", smart_indent),
    B("editor", "syntax_highlighting", syntax_highlight),
    B("editor", "tabs_to_spaces", tabs_to_spaces),

    B("modules", "pascal", language_pascal),
    B("modules", "c", language_c),
    B("modules", "lua", language_lua),
    B("modules", "lazy_loading", lazy_loading),
    B("modules", "release_unused_resources",
      release_unused_resources),

    S("resources", "memory_policy", memory_management),
    B("resources", "dynamic_buffers", dynamic_buffers),
    B("resources", "shared_resources", shared_resources),
    B("resources", "memory_monitoring", memory_monitoring),

    B("safety", "validate_config", validate_config),
    B("safety", "atomic_save", atomic_save),
    B("safety", "backup_on_save", backup_on_save),
    B("safety", "confirm_unsaved_close", confirm_unsaved_close),

    /* Legacy schema */

    I("ide", "version", version),
    S("ide", "locale", locale),
    S("ide", "default_language", default_language),
    S("ide", "workspace", workspace),
    B("ide", "autosave", autosave),

    I("editor", "tab_size", tab_size),
    B("editor", "syntax_highlight", syntax_highlight),

    B("languages", "pascal", language_pascal),
    B("languages", "c", language_c),
    B("languages", "lua", language_lua),

    S("memory", "management", memory_management),
    B("memory", "track_allocations", track_allocations),
    B("memory", "report_leaks", report_leaks),

    B("modules", "enabled", modules_enabled),
    B("modules", "isolation", module_isolation),
    B("modules", "cleanup_on_exit", cleanup_on_exit),

    B("build", "warnings", build_warnings),
    B("build", "strict_mode", strict_mode),
    B("build", "memory_report", memory_report)
};

static int apply_field(
    void *context,
    const char *section,
    const char *key,
    const char *value
)
{
    unsigned char *base = context;

    for (size_t i = 0;
         i < sizeof(fields) / sizeof(fields[0]);
         ++i) {

        const ConfigField *field = &fields[i];
        void *target;

        if (!equal_text(section, field->section) ||
            !equal_text(key, field->key))
            continue;

        target = base + field->offset;

        switch (field->type) {
        case FIELD_BOOL:
            return parse_bool(value, target);

        case FIELD_INT:
            return parse_int(value, target);

        case FIELD_STRING:
            return copy_value(target, field->size, value);
        }
    }

    /* Unknown keys are retained by the INI writer. */
    return 1;
}

void config_defaults(IDEConfig *c)
{
    memset(c, 0, sizeof(*c));

    c->version = 1;

    strcpy(c->locale, "en_US");
    strcpy(c->keyboard_layout, "US");
    strcpy(c->default_language, "pascal");
    strcpy(c->workspace, "projects");
    strcpy(c->theme, "system");
    strcpy(c->memory_management, "adaptive");

    c->autosave = true;

    c->tab_size = 4;
    c->line_numbers = true;
    c->auto_indent = true;
    c->smart_indent = true;
    c->syntax_highlight = true;
    c->tabs_to_spaces = true;

    c->language_pascal = true;
    c->language_c = true;
    c->language_lua = true;

    c->toolbar = true;
    c->status_bar = true;
    c->project_explorer = true;

    c->modules_enabled = true;
    c->module_isolation = true;
    c->cleanup_on_exit = true;
    c->lazy_loading = true;
    c->release_unused_resources = true;

    c->dynamic_buffers = true;
    c->shared_resources = true;
    c->memory_monitoring = true;

    c->track_allocations = true;
    c->report_leaks = true;

    c->build_warnings = true;
    c->strict_mode = true;
    c->memory_report = true;

    c->validate_config = true;
    c->atomic_save = true;
    c->backup_on_save = true;
    c->confirm_unsaved_close = true;
}

int config_language_id(const char *language)
{
    if (!language)
        return -1;

    if (equal_text(language, "pascal"))
        return 0;

    if (equal_text(language, "c"))
        return 1;

    if (equal_text(language, "lua"))
        return 2;

    return -1;
}

bool config_validate(
    const IDEConfig *c,
    char *error,
    unsigned long error_size
)
{
    const char *message = NULL;
    int language;

    if (!c)
        message = "Null configuration";
    else if (c->version != 1)
        message = "Unsupported configuration version";
    else if (!c->locale[0])
        message = "Empty locale";
    else if (!c->workspace[0])
        message = "Empty workspace";
    else if (c->tab_size < 1 || c->tab_size > 32)
        message = "Invalid tab width";
    else {
        language = config_language_id(c->default_language);

        if (language < 0)
            message = "Unknown programming language";
        else if ((language == 0 && !c->language_pascal) ||
                 (language == 1 && !c->language_c) ||
                 (language == 2 && !c->language_lua))
            message = "Default language is disabled";

        if (!message &&
            !equal_text(c->memory_management, "adaptive") &&
            !equal_text(c->memory_management, "managed_domains"))
            message = "Unknown memory policy";
    }

    if (error && error_size)
        snprintf(error, error_size, "%s",
                 message ? message : "");

    return message == NULL;
}

bool config_load(IDEConfig *c, const char *filename)
{
    IDEConfig next;

    if (!c || !filename)
        return false;

    config_defaults(&next);

    if (ini_scan(filename, apply_field, &next) != 1 ||
        !config_validate(&next, NULL, 0)) {

        config_defaults(c);
        return false;
    }

    *c = next;
    return true;
}

bool config_load_runtime(IDEConfig *c)
{
    static const char *const files[] = {
        "config/defaults/ide.ini",
        "config/defaults/editor.ini",
        "config/ide.ini",
        "config/editor.ini"
    };

    IDEConfig next;

    if (!c)
        return false;

    config_defaults(&next);

    for (size_t i = 0;
         i < sizeof(files) / sizeof(files[0]);
         ++i) {

        int result = ini_scan(files[i],
                              apply_field, &next);

        if (result < 0) {
            config_defaults(c);
            return false;
        }
    }

    if (!config_validate(&next, NULL, 0)) {
        config_defaults(c);
        return false;
    }

    *c = next;
    return true;
}
