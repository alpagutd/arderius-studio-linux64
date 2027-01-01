#ifndef ARD_SONG_H
#define ARD_SONG_H
#include "midi.h"
#include "../../core/history.h"
#include "../../core/fileio.h"
#include "timeline.h"
typedef struct {uint32_t id,track,start,length;AmMidi notes;} ArPart;
typedef struct {ArPart *parts;size_t count,capacity;uint32_t next,tempo,mute,solo;uint16_t ppqn;} ArSong;
void ar_song_init(ArSong *s);
void ar_song_free(ArSong *s);
int ar_song_clone(ArSong *out,const ArSong *s);
int ar_song_valid(const ArSong *s);
ArPart *ar_part(ArSong *s,uint32_t id);
uint32_t ar_song_add(ArSong *s,unsigned track,uint32_t start,uint32_t length);
int ar_song_remove(ArSong *s,uint32_t id);
int ar_song_move(ArSong *s,uint32_t id,unsigned track,uint32_t start);
uint32_t ar_song_duplicate(ArSong *s,uint32_t id,unsigned track,uint32_t start);
int ar_song_resize(ArSong *s,uint32_t id,uint32_t length);
int ar_song_note(ArSong *s,uint32_t id,AmNote n);
/* Note indices are local to a part and can change after deletion. */
size_t ar_song_note_at(const ArSong *s,uint32_t id,uint32_t tick,unsigned key);
int ar_song_note_update(ArSong *s,uint32_t id,size_t index,AmNote note);
int ar_song_note_remove(ArSong *s,uint32_t id,size_t index);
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
