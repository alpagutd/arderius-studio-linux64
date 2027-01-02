#ifndef ARD_SONG_H
#define ARD_SONG_H
#include "midi.h"
#include "../../core/history.h"
#include "../../core/fileio.h"
#include "timeline.h"
/* Each instance owns one reference; cloned songs never share mutable patterns. */
typedef struct {uint32_t id;size_t refs;AmMidi notes;} ArPattern;
typedef struct {uint32_t id,track,start,length;ArPattern *pattern;} ArPart;
typedef struct {ArPart *parts;size_t count,capacity;uint32_t next,tempo,mute,solo;uint16_t ppqn;AmTempoMap timing;AmMeterMap meter;AmControlList controls;} ArSong;
/* Enter CC n v, PC n, BEND n, DEL CC n, DEL PC or DEL BEND at channel/tick. */
int ar_song_control_text(ArSong *s,unsigned channel,uint32_t tick,const char *text);
int ar_song_meter_at(const ArSong *s,uint32_t tick,AmMeterPos *out);
int ar_song_meter_set(ArSong *s,uint32_t tick,unsigned numerator,unsigned denominator);
int ar_song_meter_remove(ArSong *s,uint32_t tick);
int ar_song_meter_cycle(ArSong *s,uint32_t tick);
uint32_t ar_song_bar_snap(const ArSong *s,uint32_t tick,int nearest);
uint32_t ar_song_tempo_at(const ArSong *s,uint32_t tick);
int ar_song_tempo_set(ArSong *s,uint32_t tick,uint32_t tempo);
int ar_song_tempo_adjust(ArSong *s,uint32_t tick,int delta_bpm);
int ar_song_tempo_remove(ArSong *s,uint32_t tick);
void ar_song_init(ArSong *s);
void ar_song_free(ArSong *s);
int ar_song_clone(ArSong *out,const ArSong *s);
int ar_song_valid(const ArSong *s);
ArPart *ar_part(ArSong *s,uint32_t id);
uint32_t ar_song_add(ArSong *s,unsigned track,uint32_t start,uint32_t length);
int ar_song_remove(ArSong *s,uint32_t id);
int ar_song_move(ArSong *s,uint32_t id,unsigned track,uint32_t start);
uint32_t ar_song_duplicate(ArSong *s,uint32_t id,unsigned track,uint32_t start);
uint32_t ar_song_link_duplicate(ArSong *s,uint32_t id,unsigned track,uint32_t start);
int ar_song_unlink(ArSong *s,uint32_t id);
size_t ar_song_memory(const ArSong *s);
int ar_song_resize(ArSong *s,uint32_t id,uint32_t length);
int ar_song_note(ArSong *s,uint32_t id,AmNote n);
/* Note indices are local to a part and can change after deletion. */
size_t ar_song_note_at(const ArSong *s,uint32_t id,uint32_t tick,unsigned key);
int ar_song_note_update(ArSong *s,uint32_t id,size_t index,AmNote note);
int ar_song_note_remove(ArSong *s,uint32_t id,size_t index);
/* A step divides the selected part into equal proportional tick cells.
 * A nonmatching note is protected, not shortened or deleted by a step click. */
enum {AR_STEP_INVALID=-1,AR_STEP_EMPTY=0,AR_STEP_ON=1,AR_STEP_OCCUPIED=2};
int ar_song_step_state(const ArSong *s,uint32_t id,unsigned key,unsigned division,unsigned step);
int ar_song_step_toggle(ArSong *s,uint32_t id,unsigned key,unsigned division,unsigned step,unsigned velocity);
/* Atomically transform the selected note indices; NULL means every note.
 * Reject overlap, invalid bounds and duplicate/out-of-range indices.
 * Velocity changes saturate at 1..127. Selection indices stay stable. */
int ar_song_transform_notes(ArSong *s,uint32_t id,const size_t *indices,size_t count,
                            int64_t tick_delta,int pitch_delta,int64_t length_delta,int velocity_delta);
/* Sparse, sorted note-index marks. Clear on any insertion, removal, part
 * switch or history restore; transforms preserve note indices. */
typedef struct {size_t *items,count,capacity;} ArNoteSelection;
int ar_note_selection_has(const ArNoteSelection *s,size_t index);
int ar_note_selection_toggle(ArNoteSelection *s,size_t index,size_t note_count);
void ar_note_selection_clear(ArNoteSelection *s);
void ar_note_selection_free(ArNoteSelection *s);
/* Round to nearest straight grid, optionally delay odd subdivisions by
 * swing percent of one subdivision (0..49). Atomic; no trimming on collision. */
int ar_song_quantize_selected(ArSong *s,uint32_t id,const size_t *indices,size_t count,uint32_t grid,unsigned swing);
int ar_song_quantize(ArSong *s,uint32_t id,uint32_t grid);
int ar_song_flatten(AmMidi *out,const ArSong *s);
int ar_song_import_midi(ArSong *out,const char *path);
int ar_song_write(ArFile *f,const ArSong *s);
int ar_song_read(ArSong *out,ArFile *f);
int ar_song_save(const ArSong *s,const char *path,int replace);
int ar_song_load(ArSong *s,const char *path);
int ar_song_record(ArHistory *h,ArSong *s,ArSong *before);
uint32_t ar_song_duration(const ArSong *s);
#endif
