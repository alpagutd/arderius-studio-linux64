#ifndef IDE_PASCAL_H
#define IDE_PASCAL_H

#include <stddef.h>

#define PAS_MAX_WORDS 256
#define PAS_WORD_SIZE 48
#define PAS_MAX_TOKENS 512

typedef enum {
    PAS_TEXT,
    PAS_CONTROL,
    PAS_DECLARATION,
    PAS_TYPE,
    PAS_OBJECT,
    PAS_EXCEPTION,
    PAS_BUILTIN,
    PAS_STRING,
    PAS_NUMBER,
    PAS_COMMENT,
    PAS_SYMBOL
} PasTokenType;

typedef struct {
    char words[PAS_MAX_WORDS][PAS_WORD_SIZE];
    size_t count;
} PasWordList;

typedef struct {
    PasWordList control;
    PasWordList declaration;
    PasWordList types;
    PasWordList objects;
    PasWordList exceptions;
    PasWordList builtins;
} PascalLibrary;

typedef struct {
    size_t start;
    size_t length;
    PasTokenType type;
} PasToken;

typedef struct {
    int brace_comment;
    int paren_comment;
} PascalLexerState;

int pascal_library_load(PascalLibrary *lib, const char *directory);

size_t pascal_lex_line(
    const PascalLibrary *lib,
    const char *source,
    size_t length,
    PascalLexerState *state,
    PasToken *tokens,
    size_t capacity
);

const char *pascal_token_name(PasTokenType type);

#endif
