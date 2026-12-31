#include "pascal.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>

static int equal_word(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a) !=
            tolower((unsigned char)*b))
            return 0;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static void add_word(PasWordList *list, const char *word)
{
    size_t i;

    if (!word[0] || list->count >= PAS_MAX_WORDS)
        return;

    for (i = 0; i < list->count; ++i)
        if (equal_word(list->words[i], word))
            return;

    snprintf(list->words[list->count],
             PAS_WORD_SIZE, "%s", word);
    ++list->count;
}

static int contains(const PasWordList *list, const char *word)
{
    size_t i;

    for (i = 0; i < list->count; ++i)
        if (equal_word(list->words[i], word))
            return 1;

    return 0;
}

static void trim(char *s)
{
    size_t n = strlen(s);
    size_t start = 0;

    while (isspace((unsigned char)s[start]))
        ++start;

    if (start)
        memmove(s, s + start, n - start + 1);

    n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1]))
        s[--n] = '\0';
}

static int load_ini(PascalLibrary *lib, const char *path,
                    int builtin_file)
{
    FILE *f;
    char line[1024];
    char section[64] = "";

    f = fopen(path, "r");
    if (!f)
        return 0;

    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        char *eq;

        trim(p);

        if (!*p || *p == ';' || *p == '#')
            continue;

        if (*p == '[') {
            char *end = strchr(p, ']');
            if (end) {
                *end = '\0';
                size_t n = strlen(p + 1);
                if (n >= sizeof(section)) section[0] = '\0';
                else memcpy(section, p + 1, n + 1);
            }
            continue;
        }

        eq = strchr(p, '=');
        if (!eq)
            continue;

        *eq = '\0';
        trim(p);
        trim(eq + 1);

        if (strcmp(p, "words") != 0)
            continue;

        {
            char *word = strtok(eq + 1, ",");
            while (word) {
                trim(word);

                if (builtin_file) {
                    add_word(&lib->builtins, word);
                } else if (strcmp(section, "CONTROL") == 0) {
                    add_word(&lib->control, word);
                } else if (strcmp(section, "DECLARATION") == 0) {
                    add_word(&lib->declaration, word);
                } else if (strcmp(section, "TYPES") == 0) {
                    add_word(&lib->types, word);
                } else if (strcmp(section, "OBJECT_PASCAL") == 0) {
                    add_word(&lib->objects, word);
                } else if (strcmp(section, "EXCEPTION") == 0) {
                    add_word(&lib->exceptions, word);
                } else if (strcmp(section, "PROCEDURES") == 0 ||
                           strcmp(section, "FUNCTIONS") == 0 ||
                           strcmp(section, "CONVERSION") == 0) {
                    add_word(&lib->builtins, word);
                }

                word = strtok(NULL, ",");
            }
        }
    }

    fclose(f);
    return 1;
}

int pascal_library_load(PascalLibrary *lib, const char *directory)
{
    char path[512];
    int ok = 1;

    if (!lib || !directory)
        return 0;

    memset(lib, 0, sizeof(*lib));

    snprintf(path, sizeof(path), "%s/keywords.ini", directory);
    if (!load_ini(lib, path, 0))
        ok = 0;

    snprintf(path, sizeof(path), "%s/standard.ini", directory);
    if (!load_ini(lib, path, 1))
        ok = 0;

    snprintf(path, sizeof(path), "%s/builtins.ini", directory);
    if (!load_ini(lib, path, 1))
        ok = 0;

    return ok;
}

static int identifier_start(char c)
{
    return isalpha((unsigned char)c) || c == '_';
}

static int identifier_char(char c)
{
    return isalnum((unsigned char)c) || c == '_';
}

static PasTokenType classify(const PascalLibrary *lib,
                             const char *word)
{
    if (!lib)
        return PAS_TEXT;

    if (contains(&lib->control, word))
        return PAS_CONTROL;
    if (contains(&lib->declaration, word))
        return PAS_DECLARATION;
    if (contains(&lib->types, word))
        return PAS_TYPE;
    if (contains(&lib->objects, word))
        return PAS_OBJECT;
    if (contains(&lib->exceptions, word))
        return PAS_EXCEPTION;
    if (contains(&lib->builtins, word))
        return PAS_BUILTIN;

    return PAS_TEXT;
}

static void emit(PasToken *tokens, size_t capacity, size_t *count,
                 size_t start, size_t length, PasTokenType type)
{
    if (*count >= capacity)
        return;

    tokens[*count].start = start;
    tokens[*count].length = length;
    tokens[*count].type = type;
    ++*count;
}

size_t pascal_lex_line(const PascalLibrary *lib,
                       const char *s, size_t n,
                       PascalLexerState *state,
                       PasToken *tokens, size_t capacity)
{
    size_t i = 0;
    size_t count = 0;

    if (!s || !tokens || !state)
        return 0;

    while (i < n && count < capacity) {
        size_t start = i;

        if (state->brace_comment) {
            while (i < n && s[i] != '}')
                ++i;

            if (i < n) {
                ++i;
                state->brace_comment = 0;
            }

            emit(tokens, capacity, &count, start, i - start, PAS_COMMENT);
            continue;
        }

        if (state->paren_comment) {
            while (i + 1 < n && !(s[i] == '*' && s[i + 1] == ')'))
                ++i;

            if (i + 1 < n) {
                i += 2;
                state->paren_comment = 0;
            } else {
                i = n;
            }

            emit(tokens, capacity, &count, start, i - start, PAS_COMMENT);
            continue;
        }

        /* Boşluklar token olarak üretilmez. */
        if (isspace((unsigned char)s[i])) {
            ++i;
            continue;
        }

        if (s[i] == '{') {
            state->brace_comment = 1;
            continue;
        }

        if (i + 1 < n && s[i] == '(' && s[i + 1] == '*') {
            state->paren_comment = 1;
            continue;
        }

        if (i + 1 < n && s[i] == '/' && s[i + 1] == '/') {
            emit(tokens, capacity, &count, i, n - i, PAS_COMMENT);
            break;
        }

        if (s[i] == '\'') {
            ++i;
            while (i < n) {
                if (s[i] == '\'') {
                    ++i;
                    if (i < n && s[i] == '\'') {
                        ++i;
                        continue;
                    }
                    break;
                }
                ++i;
            }
            emit(tokens, capacity, &count, start, i - start, PAS_STRING);
            continue;
        }

        if (isdigit((unsigned char)s[i]) ||
            (s[i] == '$' && i + 1 < n &&
             isxdigit((unsigned char)s[i + 1]))) {
            ++i;
            while (i < n &&
                   (isalnum((unsigned char)s[i]) ||
                    s[i] == '.' || s[i] == '_'))
                ++i;
            emit(tokens, capacity, &count, start, i - start, PAS_NUMBER);
            continue;
        }

        if (identifier_start(s[i])) {
            char word[PAS_WORD_SIZE];
            size_t len;

            ++i;
            while (i < n && identifier_char(s[i]))
                ++i;

            len = i - start;
            if (len >= sizeof(word))
                len = sizeof(word) - 1;

            memcpy(word, s + start, len);
            word[len] = '\0';

            emit(tokens, capacity, &count, start, i - start,
                 classify(lib, word));
            continue;
        }

        /* Pascal birleşik operatörleri */
        if (i + 1 < n &&
            ((s[i] == ':' && s[i + 1] == '=') ||
             (s[i] == '<' && (s[i + 1] == '=' || s[i + 1] == '>')) ||
             (s[i] == '>' && s[i + 1] == '=') ||
             (s[i] == '.' && s[i + 1] == '.'))) {
            i += 2;
            emit(tokens, capacity, &count, start, 2, PAS_SYMBOL);
            continue;
        }

        ++i;
        emit(tokens, capacity, &count, start, 1, PAS_SYMBOL);
    }

    return count;
}

const char *pascal_token_name(PasTokenType type)
{
    switch (type) {
    case PAS_CONTROL: return "control";
    case PAS_DECLARATION: return "declaration";
    case PAS_TYPE: return "type";
    case PAS_OBJECT: return "object";
    case PAS_EXCEPTION: return "exception";
    case PAS_BUILTIN: return "builtin";
    case PAS_STRING: return "string";
    case PAS_NUMBER: return "number";
    case PAS_COMMENT: return "comment";
    case PAS_SYMBOL: return "symbol";
    default: return "text";
    }
}
