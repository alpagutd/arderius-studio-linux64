#ifndef ARD_OFFICE_LUA_H
#define ARD_OFFICE_LUA_H
#include "../../studio-preview/media-workspace-next/app/page.h"
#include "../../studio-preview/media-workspace-next/core/history.h"
int ar_office_macro(PageDoc *doc,ArHistory *history,uint32_t selected,const char *path,char *out,size_t cap,int *changed);
#endif
