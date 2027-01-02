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
/* Stock pre-fader tone filters and linked stereo compressor.
   Threshold is positive dB below full scale; zero disables compressor.
   A zero cutoff disables that filter. Bypass retains the configuration. */
typedef struct {uint16_t hp,lp;uint8_t threshold,ratio,attack,release,bypass;} ArStockFx;
typedef struct {ArStockFx strip[AR_MIX_STRIPS];} ArStockRack;
int ar_stock_valid(const ArStockRack *r);
int ar_stock_active(ArStockFx c);
int ar_stock_count(const ArStockRack *r);
int ar_stock_edit(ArStockRack *r,unsigned id,const char *text);
int ar_stock_write(const ArStockRack *r,ArFile *f);
int ar_stock_read(ArStockRack *r,ArFile *f);
void ar_mixer_init(ArMixer *m);
int ar_mixer_valid(const ArMixer *m);
int ar_mixer_set(ArMixer *m,unsigned id,int gain,int pan,int send);
typedef enum {AR_AUTO_GAIN=0,AR_AUTO_PAN=1,AR_AUTO_SEND=2} ArAutoParam;
typedef enum {AR_AUTO_STEP=0,AR_AUTO_LINEAR=1} ArAutoMode;
#define AR_AUTO_LIMIT 16384u
typedef struct {uint64_t at;int16_t value;uint8_t strip,param,mode;} ArAutoPoint;
typedef struct {ArAutoPoint *points;size_t count,cap;} ArAutomation;
/* Sparse lanes sorted by (stable strip ID, parameter, absolute PCM sample).
   Outgoing interpolation is defined by each point. Before first key: manual
   value. After last key: hold. Empty lane falls back to manual. */
typedef struct {const ArAutoPoint *points;size_t count,next;double manual;} ArAutoCursor;
int ar_auto_valid(const ArAutomation *a);
int ar_auto_set(ArAutomation *a,unsigned strip,ArAutoParam param,uint64_t at,int value,ArAutoMode mode);
int ar_auto_remove(ArAutomation *a,unsigned strip,ArAutoParam param,uint64_t at);
int ar_auto_clear(ArAutomation *a,unsigned strip,ArAutoParam param);
size_t ar_auto_count(const ArAutomation *a,unsigned strip,ArAutoParam param);
void ar_auto_cursor(ArAutoCursor *c,const ArAutomation *a,unsigned strip,ArAutoParam param,uint64_t at,double manual);
double ar_auto_next(ArAutoCursor *c,uint64_t at);
double ar_auto_value(const ArAutomation *a,unsigned strip,ArAutoParam param,uint64_t at,double manual);
int ar_auto_edit_text(ArAutomation *a,unsigned strip,uint64_t at,const char *text);
int ar_auto_parse_sample(const char *text,uint64_t *out);
int ar_auto_write(const ArAutomation *a,ArFile *f);
int ar_auto_read(ArAutomation *a,ArFile *f);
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
typedef struct {ArClip *clips; size_t count,cap; uint32_t next; unsigned mute,solo; ArTrackLayout layout;ArMixer mixer;ArAutomation automation;ArStockRack stock;} ArTimeline;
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
size_t ar_timeline_memory(const ArTimeline *t);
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
