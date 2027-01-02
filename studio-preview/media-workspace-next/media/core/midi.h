#ifndef ARD_MIDI_H
#define ARD_MIDI_H
#include <stddef.h>
#include <stdint.h>
typedef struct {uint32_t start,length;uint8_t key,velocity,channel;} AmNote;
/* Tempo points are absolute song ticks; initial tempo is stored separately.
 * Sparse dynamic storage avoids allocating a fixed table in every MIDI part. */
#define AM_TEMPO_LIMIT 4096u
typedef struct {uint32_t tick,tempo;} AmTempoPoint;
typedef struct {AmTempoPoint *points;size_t count,capacity;} AmTempoMap;
typedef struct {AmNote *notes;size_t count,capacity;uint16_t ppqn;uint32_t tempo;AmTempoMap timing;} AmMidi;
void am_tempo_free(AmTempoMap *m);
int am_tempo_valid(const AmTempoMap *m);
int am_tempo_clone(AmTempoMap *out,const AmTempoMap *m);
int am_tempo_set(AmTempoMap *m,uint32_t tick,uint32_t tempo);
int am_tempo_remove(AmTempoMap *m,uint32_t tick);
int am_tempo_has(const AmTempoMap *m,uint32_t tick);
uint32_t am_tempo_at(const AmTempoMap *m,uint32_t initial,uint32_t tick);
int am_tempo_sample(const AmTempoMap *m,uint32_t initial,uint16_t ppqn,uint32_t tick,uint32_t rate,uint64_t *sample);
void am_midi_init(AmMidi *m);
void am_midi_free(AmMidi *m);
int am_midi_add(AmMidi *m,AmNote n);
int am_midi_remove(AmMidi *m,size_t i);
int am_midi_quantize(AmMidi *m,uint32_t grid);
int am_midi_save(const AmMidi *m,const char *path);
int am_midi_load(AmMidi *m,const char *path);
int am_tick_sample(const AmMidi *m,uint32_t tick,uint32_t rate,uint64_t *sample);
#endif
