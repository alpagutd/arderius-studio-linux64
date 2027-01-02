#ifndef STUDIO_SHEET_H
#define STUDIO_SHEET_H
#include <stddef.h>
#include <stdint.h>
#define SHEET_ROWS 1048576u
#define SHEET_COLS 16384u
/* Coordinates are zero-based. Only populated cells allocate memory. */
typedef enum { SV_BLANK, SV_NUMBER, SV_TEXT, SV_ERROR, SV_BOOL } SvType;
typedef enum { SE_NONE, SE_PARSE, SE_REF, SE_DIV0, SE_VALUE, SE_NUM, SE_CYCLE, SE_DEPTH, SE_NAME, SE_NA } SvError;
typedef struct { SvType type; SvError error; double number; const char *text; } Sv;
struct SheetFormula;
typedef struct { uint32_t row, col; char *input; Sv cache; char *text_cache; struct SheetFormula *formula; unsigned char state; } SheetCell;
typedef struct { SheetCell *cells; size_t count, capacity; int cached; } Sheet;
/* Bytes owned by cached formula syntax and computed strings. */
size_t sheet_cell_aux_bytes(const SheetCell *);
void sheet_init(Sheet *s);
void sheet_free(Sheet *s);
int sheet_set(Sheet *s,uint32_t row,uint32_t col,const char *input);
const char *sheet_input(const Sheet *s,uint32_t row,uint32_t col);
/* Text values are borrowed until the next sheet mutation or free.
   Return an empty string for non-text cells; formula results are included. */
const char *sheet_text_value(Sheet *s,uint32_t row,uint32_t col);
/* Preserve leading-zero integer identifiers and integers beyond 15 digits
   on text-only imports. A literal leading apostrophe also needs escaping. */
int sheet_import_text_marker(const char *input);
Sv sheet_value(Sheet *s,uint32_t row,uint32_t col);
const char *sheet_error(SvError e);
void sheet_format(Sheet *s,uint32_t row,uint32_t col,char *out,size_t size);
void sheet_column(uint32_t col,char *out,size_t size);
#endif
