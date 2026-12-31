#ifndef IDE_CONFIG_H
#define IDE_CONFIG_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int version;
    char locale[16];
    char default_language[16];
    char workspace[128];
    bool autosave;

    int tab_size;
    bool line_numbers;
    bool auto_indent;
    bool syntax_highlight;

    bool language_pascal;
    bool language_c;
    bool language_lua;

    char memory_management[32];
    bool track_allocations;
    bool report_leaks;

    bool modules_enabled;
    bool module_isolation;
    bool cleanup_on_exit;

    bool build_warnings;
    bool strict_mode;
    bool memory_report;

    char keyboard_layout[16];
    char theme[32];

    bool toolbar;
    bool status_bar;
    bool project_explorer;
    bool object_inspector;
    bool component_palette;
    bool compiler_messages;

    bool lazy_loading;
    bool release_unused_resources;
    bool dynamic_buffers;
    bool shared_resources;
    bool memory_monitoring;

    bool validate_config;
    bool atomic_save;
    bool backup_on_save;
    bool confirm_unsaved_close;

    bool tabs_to_spaces;
    bool smart_indent;
} IDEConfig;

void config_defaults(IDEConfig *config);
bool config_load(IDEConfig *config, const char *filename);
bool config_validate(const IDEConfig *config, char *error, unsigned long error_size);


bool config_load_runtime(IDEConfig *config);
int config_language_id(const char *language);

bool config_ini_get(
    const char *filename,
    const char *section,
    const char *key,
    char *value,
    size_t capacity
);

bool config_ini_set(
    const char *filename,
    const char *section,
    const char *key,
    const char *value
);

#endif
