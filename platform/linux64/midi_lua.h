#ifndef ARD_MIDI_LUA_H
#define ARD_MIDI_LUA_H
#include "../../studio-preview/media-workspace-next/media/core/song.h"
int ar_midi_macro(ArSong *song,ArHistory *history,uint32_t selected,const char *path,char *out,size_t cap,int *changed);
#endif
