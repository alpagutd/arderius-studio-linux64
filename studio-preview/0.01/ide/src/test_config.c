#include "config.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    IDEConfig c;
    char error[128];

    if (!config_load(&c, argc > 1 ? argv[1] : "config/defaults/ide.ini")) {
        printf("HATA: ide.ini okunamadi.\n");
        return 1;
    }

    if (!config_validate(&c, error, sizeof(error))) {
        printf("CONFIGURATION ERROR: %s\\n", error);
        return 1;
    }

    printf("Configuration validation: OK\\n");
    printf("===== IDE CONFIGURATION =====\\n");
    printf("Version          : %d\n", c.version);
    printf("Locale           : %s\n", c.locale);
    printf("Default language : %s\n", c.default_language);
    printf("Workspace        : %s\n", c.workspace);
    printf("Autosave         : %d\n", c.autosave);

    printf("\n===== EDITOR =====\n");
    printf("Tab size         : %d\n", c.tab_size);
    printf("Line numbers     : %d\n", c.line_numbers);
    printf("Auto indent      : %d\n", c.auto_indent);
    printf("Syntax highlight : %d\n", c.syntax_highlight);

    printf("\n===== LANGUAGES =====\n");
    printf("Pascal           : %d\n", c.language_pascal);
    printf("C                : %d\n", c.language_c);
    printf("Lua              : %d\n", c.language_lua);

    printf("\n===== MEMORY =====\n");
    printf("Management       : %s\n", c.memory_management);
    printf("Track allocations: %d\n", c.track_allocations);
    printf("Report leaks     : %d\n", c.report_leaks);

    printf("\n===== MODULES =====\n");
    printf("Enabled          : %d\n", c.modules_enabled);
    printf("Isolation        : %d\n", c.module_isolation);
    printf("Cleanup on exit  : %d\n", c.cleanup_on_exit);

    printf("\n===== BUILD =====\n");
    printf("Warnings         : %d\n", c.build_warnings);
    printf("Strict mode      : %d\n", c.strict_mode);
    printf("Memory report    : %d\n", c.memory_report);

    return 0;
}
