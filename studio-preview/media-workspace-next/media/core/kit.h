#ifndef ARD_MEDIA_KIT_H
#define ARD_MEDIA_KIT_H
#include "analysis.h"
#include "midi.h"
#define AR_KIT_MIDI 3u
typedef struct {unsigned kind,channels,width,height,rate,fps,ppqn,tempo,channel_mask;uint64_t ticks,units,notes;} ArKitInfo;
/* Inspect supported media by content, not suffix. No output changes on failure. */
int ar_kit_info(const char *path,ArKitInfo *out);
/* from/to are 48 kHz ticks and end-exclusive; ARV range must be frame aligned.
   WAV uses normal shared stereo mix and can include gain/fades through timeline.
   ARV uses the same native C filter pipeline for preview and export. */
int ar_kit_export(const char *input,const char *output,unsigned kind,uint64_t from,uint64_t to,const ArFrameFx *fx);
int ar_kit_midi_wav(const char *input,const char *output);
#endif
