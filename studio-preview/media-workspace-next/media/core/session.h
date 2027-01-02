#ifndef ARD_MEDIA_SESSION_H
#define ARD_MEDIA_SESSION_H
#include "media.h"
#include "song.h"
#include "synth.h"
/* A single versioned project stores both note/part data and audio/video clips.
   Source paths remain external; no rendered intermediate asset is required. */
int ar_session_save(const ArTimeline *t,const ArSong *s,const char *path,int replace);
/* One ordered journal for both clip/track and MIDI edits. Pass the same target
   to ar_history_undo/redo. Recording consumes before; failure restores it. */
typedef struct {ArTimeline *timeline;ArSong *song;} ArSessionTarget;
int ar_session_record_timeline(ArHistory *h,ArSessionTarget *target,ArTimeline *before);
int ar_session_record_song(ArHistory *h,ArSessionTarget *target,ArSong *before);
int ar_session_load(ArTimeline *t,ArSong *s,const char *path);
uint64_t ar_session_duration(const ArTimeline *t,const ArSong *s);
int ar_session_sample(const ArSong *s,uint32_t tick,uint64_t *sample);
uint32_t ar_session_tick(const ArSong *s,uint64_t sample);
/* UI-only loop preference. Part/clip IDs follow the selected instance after
   movement; a custom range is in absolute PCM samples, not tempo-relative. */
typedef enum {AR_LOOP_NONE=0,AR_LOOP_SESSION,AR_LOOP_MIDI,AR_LOOP_PART,AR_LOOP_CLIP,AR_LOOP_CUSTOM} ArLoopKind;
typedef struct {ArLoopKind kind;uint32_t id;uint64_t begin,end;} ArLoopSpec;
typedef struct {uint64_t start,begin,end;int loop;} ArPlayRange;
/* Resolve half-open sample bounds and clamp an outside playhead to begin.
   Stale IDs, empty or invalid ranges are rejected, not silently widened. */
int ar_session_play_range(const ArTimeline *t,const ArSong *s,uint64_t cursor,const ArLoopSpec *spec,ArPlayRange *out);

/* The media renderer borrows timeline and synth until close. Export and
   preview use the same combined PCM stream. */
int ar_session_prepare_synth(ArSynth *synth,const ArSong *s);
void ar_session_attach_synth(ArMedia *m,ArSynth *synth,const ArTimeline *t,const ArSong *s);
int ar_session_media_audio(ArMedia *m,ArSynth *synth,const ArTimeline *t,const ArSong *s);
int ar_session_media(ArMedia *m,ArSynth *synth,const ArTimeline *t,const ArSong *s);
#endif
