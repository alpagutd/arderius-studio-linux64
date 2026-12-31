#include "pascal.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    PascalLibrary lib;
    PascalLexerState state = {0, 0};
    PasToken tokens[PAS_MAX_TOKENS];

    const char *source =
        "program HelloWorld;\n"
        "var count: Integer;\n"
        "begin\n"
        "  count := 42;\n"
        "  WriteLn('begin is text, not a keyword');\n"
        "  { This is a comment }\n"
        "end.";

    if (!pascal_library_load(&lib, "pascal")) {
        puts("ERROR: Pascal library could not be loaded");
        return 1;
    }

    printf("Loaded: control=%lu declaration=%lu types=%lu builtins=%lu\n",
           (unsigned long)lib.control.count,
           (unsigned long)lib.declaration.count,
           (unsigned long)lib.types.count,
           (unsigned long)lib.builtins.count);

    {
        const char *p = source;
        while (*p) {
            const char *end = strchr(p, '\n');
            size_t len = end ? (size_t)(end - p) : strlen(p);
            size_t count, i;

            count = pascal_lex_line(&lib, p, len, &state,
                                    tokens, PAS_MAX_TOKENS);

            for (i = 0; i < count; ++i) {
                printf("%-12s ", pascal_token_name(tokens[i].type));
                fwrite(p + tokens[i].start, 1, tokens[i].length, stdout);
                putchar('\n');
            }

            if (!end)
                break;
            p = end + 1;
        }
    }

    return 0;
}
