#ifndef ARD_SYNTH_H
#define ARD_SYNTH_H
#include "midi.h"
typedef struct ArVoice ArVoice;
typedef struct ArSynthControl ArSynthControl;
typedef struct {ArSynthControl *points;size_t count;} ArSynthChannel;
typedef struct {ArVoice *voices;size_t count;uint64_t frames;uint32_t rate;ArSynthChannel channels[16];} ArSynth;
void ar_synth_init(ArSynth *s);
void ar_synth_free(ArSynth *s);
int ar_synth_prepare(ArSynth *s,const AmMidi *m,uint32_t rate);
/* Add user-note synthesis to an existing interleaved floating PCM16 mix.
   Random access uses absolute sample phase; no disk or allocation per block. */
int ar_synth_mix_channel(const ArSynth *s,unsigned channel,uint64_t at,unsigned n,double *stereo);
int ar_synth_mix(const ArSynth *s,uint64_t at,unsigned n,double *stereo);
int am_midi_render_wav(const AmMidi *m,const char *path,uint32_t rate);
#endif
