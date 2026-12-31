#ifndef ARD_MIDI_H
#define ARD_MIDI_H
#include <stddef.h>
#include <stdint.h>
typedef struct {uint32_t start,length;uint8_t key,velocity,channel;} AmNote;
typedef struct {AmNote *notes;size_t count,capacity;uint16_t ppqn;uint32_t tempo;} AmMidi;
void am_midi_init(AmMidi *m);
void am_midi_free(AmMidi *m);
int am_midi_add(AmMidi *m,AmNote n);
int am_midi_remove(AmMidi *m,size_t i);
int am_midi_quantize(AmMidi *m,uint32_t grid);
int am_midi_save(const AmMidi *m,const char *path);
int am_midi_load(AmMidi *m,const char *path);
int am_tick_sample(const AmMidi *m,uint32_t tick,uint32_t rate,uint64_t *sample);
#endif
