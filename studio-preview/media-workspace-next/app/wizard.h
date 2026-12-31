#ifndef ARD_OFFICE_WIZARD_H
#define ARD_OFFICE_WIZARD_H
#include "page.h"
/* Append generated pages, respecting existing document and data. Roll back on allocation failure. */
int page_wizard(PageDoc *d,const char *intent,uint32_t value_col,uint32_t *first_page,uint32_t *count);
#endif
