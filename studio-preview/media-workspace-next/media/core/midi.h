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
/* Standard MIDI signature bytes, kept verbatim on import/export. A point
 * begins a new bar; an imported mid-bar change shortens the preceding bar. */
typedef struct {uint32_t tick;uint8_t numerator,denominator_power,clocks,thirtyseconds;} AmMeterPoint;
typedef struct {AmMeterPoint *points;size_t count,capacity;} AmMeterMap;
typedef struct {uint64_t bar,start,end;uint32_t beat_ticks,beat;uint8_t numerator,denominator_power;} AmMeterPos;
/* Channel events use original MIDI status/data bytes. Same-tick order is
 * stable: bank selects/program changes must not be sorted by controller. */
#define AM_CONTROL_LIMIT 262144u
typedef struct {uint32_t tick;uint8_t status,data1,data2;} AmControl;
typedef struct {AmControl *items;size_t count,capacity;} AmControlList;
typedef struct {AmNote *notes;size_t count,capacity;uint16_t ppqn;uint32_t tempo;AmTempoMap timing;AmMeterMap meter;AmControlList controls;} AmMidi;
void am_control_free(AmControlList *list);
int am_control_valid(const AmControlList *list);
int am_control_clone(AmControlList *out,const AmControlList *list);
int am_control_add(AmControlList *list,AmControl event);
int am_control_set(AmControlList *list,AmControl event);
int am_control_remove(AmControlList *list,uint32_t tick,uint8_t status,uint8_t controller);
void am_meter_free(AmMeterMap *m);
int am_meter_valid(const AmMeterMap *m,uint16_t ppqn);
int am_meter_clone(AmMeterMap *out,const AmMeterMap *m,uint16_t ppqn);
int am_meter_set(AmMeterMap *m,uint16_t ppqn,AmMeterPoint point);
int am_meter_has(const AmMeterMap *m,uint32_t tick);
int am_meter_remove(AmMeterMap *m,uint16_t ppqn,uint32_t tick);
int am_meter_position(const AmMeterMap *m,uint16_t ppqn,uint32_t tick,AmMeterPos *out);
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
/* SMF0 compatibility entry point; SMF1 uses a conductor plus one track per channel. */
int am_midi_save(const AmMidi *m,const char *path);
int am_midi_save_format(const AmMidi *m,const char *path,unsigned format);
int am_midi_load(AmMidi *m,const char *path);
int am_tick_sample(const AmMidi *m,uint32_t tick,uint32_t rate,uint64_t *sample);
#endif
