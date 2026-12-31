#ifndef ARD_MEDIA_LUA_H
#define ARD_MEDIA_LUA_H
#include "../../studio-preview/media-workspace-next/media/core/timeline.h"
#include "../../studio-preview/media-workspace-next/media/core/framefx.h"
int ar_media_macro(ArTimeline *timeline,ArHistory *history,ArFrameFx *fx,uint32_t selected,uint64_t playhead,const char *path,char *out,size_t cap,int *changed);
#endif
