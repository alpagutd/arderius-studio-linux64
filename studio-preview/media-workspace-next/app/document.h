#ifndef OFFICE_DOCUMENT_H
#define OFFICE_DOCUMENT_H
#include "../core/sheet.h"
typedef struct {Sheet sheet;uint32_t chart_row,chart_col;} OfficeDoc;
void office_init(OfficeDoc *d);
void office_free(OfficeDoc *d);
int office_demo(OfficeDoc *d);
int office_save(const OfficeDoc *d,const char *path);
int office_load(OfficeDoc *d,const char *path);
int office_chart_read(void *doc,size_t index,double *value,char *label,size_t n);
#endif
