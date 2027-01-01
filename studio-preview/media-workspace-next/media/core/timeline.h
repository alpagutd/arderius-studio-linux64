#ifndef ARD_TIMELINE_H
#define ARD_TIMELINE_H
#include <stdint.h>
#include <stddef.h>
#include "history.h"
#include "../../core/fileio.h"
#define AR_RATE 48000u
#define AR_VSTEP 4800u
#define AR_TRACKS 8
#define AR_MIDI_TRACKS 16
#define AR_LANES (AR_TRACKS + AR_MIDI_TRACKS)
#define AR_TRACK_NAME 64
#define AR_MIX_RETURN (AR_LANES+1)
#define AR_MIX_MASTER (AR_LANES+2)
#define AR_MIX_STRIPS AR_MIX_MASTER
typedef struct {uint8_t gain;int8_t pan;uint8_t send;} ArMixStrip;
typedef struct {ArMixStrip strip[AR_MIX_STRIPS];} ArMixer;
void ar_mixer_init(ArMixer *m);
int ar_mixer_valid(const ArMixer *m);
int ar_mixer_set(ArMixer *m,unsigned id,int gain,int pan,int send);
/* Persistent IDs do not change with display order. Slots retain their old routing. */
typedef enum {AR_LANE_AUDIO=1, AR_LANE_MIDI=2} ArLaneKind;
typedef struct {
    uint8_t order[AR_LANES];
    char names[AR_LANES][AR_TRACK_NAME];
} ArTrackLayout;
#define AR_PATH 256
/* All times use 48 kHz integer ticks. Assets are disk references, not copies. */
typedef enum {AR_AUDIO=1,AR_VIDEO=2} ArKind;
typedef struct {uint32_t id,kind,track; uint64_t start,in,len; int gain,pan; uint64_t fadein,fadeout; char path[AR_PATH];} ArClip;
typedef struct {ArClip *clips; size_t count,cap; uint32_t next; unsigned mute,solo; ArTrackLayout layout;ArMixer mixer;} ArTimeline;
void ar_tracks_init(ArTrackLayout *layout);
int ar_tracks_valid(const ArTrackLayout *layout);
unsigned ar_track_id(ArLaneKind kind,unsigned slot);
int ar_track_route(unsigned id,ArLaneKind *kind,unsigned *slot);
int ar_track_position(const ArTrackLayout *layout,unsigned id);
int ar_track_reorder(ArTrackLayout *layout,unsigned id,unsigned position);
int ar_track_rename(ArTrackLayout *layout,unsigned id,const char *name);
void ar_timeline_init(ArTimeline *t);
void ar_timeline_free(ArTimeline *t);
int ar_timeline_clone(ArTimeline *out,const ArTimeline *t);
ArClip *ar_clip(ArTimeline *t,uint32_t id);
int ar_timeline_valid(const ArTimeline *t);
uint32_t ar_add(ArTimeline *t,unsigned kind,unsigned track,uint64_t start,uint64_t len,const char *path);
int ar_remove(ArTimeline *t,uint32_t id);
uint32_t ar_split(ArTimeline *t,uint32_t id,uint64_t at);
int ar_move(ArTimeline *t,uint32_t id,unsigned track,uint64_t start);
/* Non-destructive clip controls. Values are validated before mutation. */
int ar_clip_audio(ArTimeline *t,uint32_t id,int gain,int pan,uint64_t fadein,uint64_t fadeout);
int ar_trim(ArTimeline *t,uint32_t id,uint64_t from,uint64_t to);
uint64_t ar_duration(const ArTimeline *t);
int ar_audible(const ArTimeline *t,unsigned track);
int ar_timeline_write(const ArTimeline *t,ArFile *f);
int ar_timeline_read(ArTimeline *out,ArFile *f);
int ar_save(const ArTimeline *t,const char *path);
int ar_load(ArTimeline *t,const char *path);
int ar_record(ArHistory *h,ArTimeline *t,ArTimeline *before);
#endif
