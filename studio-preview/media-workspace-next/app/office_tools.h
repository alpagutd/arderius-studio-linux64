#ifndef AR_OFFICE_TOOLS_H
#define AR_OFFICE_TOOLS_H
#include "changes.h"
typedef struct {size_t words,characters,paragraphs,lines;} ArWordStats;
ArWordStats ar_word_stats(const char *text);
int ar_word_find(const char *text,const char *query,size_t start,int match_case,int whole_word,size_t *at);
char *ar_word_replace_all(const char *text,const char *query,const char *replacement,int match_case,int whole_word,size_t *count);
typedef struct {uint32_t r0,c0,r1,c1;} ArCellRange;
typedef struct {uint32_t rows,cols,row,col; Sheet contents;} ArSheetClip;
void ar_sheet_clip_free(ArSheetClip *clip);
int ar_sheet_copy(ArSheetClip *clip,const Sheet *s,ArCellRange range);
int ar_sheet_paste(PageDoc *d,ArHistory *h,const ArSheetClip *clip,uint32_t row,uint32_t col);
int ar_sheet_clear(PageDoc *d,ArHistory *h,ArCellRange range);
int ar_sheet_fill(PageDoc *d,ArHistory *h,ArCellRange range,int right);
int ar_cell_address(const char *text,uint32_t *r,uint32_t *c);
char *ar_formula_shift(const char *text,int64_t dr,int64_t dc);
typedef struct {size_t numbers,filled,errors;double total,min,max;} ArRangeStats;
ArRangeStats ar_sheet_stats(Sheet *s,ArCellRange range);
int ar_csv_load(Sheet *s,const char *path);
int ar_csv_export(Sheet *s,const char *path);
char *ar_text_load(const char *path);
int ar_text_export(const char *text,const char *path);
#endif
