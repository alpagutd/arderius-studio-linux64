#ifndef ARD_MEDIA_H
#define ARD_MEDIA_H
#include "timeline.h"
#include "framefx.h"
#include "raster.h"
#include "../../core/fileio.h"
#define AR_VW 160
#define AR_VH 90
#define AR_VBYTES (AR_VW*AR_VH*3)
#define AR_BLOCK 1024
typedef struct {ArFile *file; unsigned kind,channels; uint64_t ticks; long offset;} ArSource;
typedef int (*ArExtraMix)(void *ctx,uint64_t at,unsigned n,double *stereo);
typedef int (*ArMidiChannelMix)(void *ctx,unsigned track,uint64_t at,unsigned n,double *stereo);
typedef int (*ArInsertProcess)(void *ctx,unsigned id,uint64_t at,unsigned n,double *stereo);
typedef struct {double peak[AR_MIX_STRIPS][2];} ArMixMeters;
typedef struct ArPcmCache ArPcmCache;
typedef struct ArStockRuntime ArStockRuntime;
typedef struct {size_t bytes;uint64_t hits,misses,source_frames;} ArPcmCacheStats;
#define AR_PCM_CACHE_BUDGET (256u*1024u)
typedef struct {ArSource *sources;size_t count;const ArTimeline *timeline;void *extra;ArExtraMix extra_mix;uint64_t extra_duration;void *midi_ctx;ArMidiChannelMix midi_mix;unsigned midi_mute,midi_solo;
 void *insert_ctx;ArInsertProcess insert;ArPcmCache *pcm_cache;ArStockRuntime *stock;} ArMedia;
void ar_media_extra(ArMedia *m,void *ctx,ArExtraMix mix,uint64_t duration);
void ar_media_midi(ArMedia *m,void *ctx,ArMidiChannelMix mix,unsigned mute,unsigned solo,uint64_t duration);
/* Optional in-process native insert adapter. Called pre-fader on each bus.
   It is not a VST3 host or a realtime-safety guarantee. */
void ar_media_insert(ArMedia *m,void *ctx,ArInsertProcess process);
int ar_mix_levels(ArMedia *m,uint64_t at,unsigned n,int16_t *out,ArMixMeters *meters);
uint64_t ar_media_duration(const ArMedia *m);
int ar_source_open(ArSource *s,unsigned kind,const char *path);
void ar_source_close(ArSource *s);
int ar_source_audio(ArSource *s,uint64_t at,unsigned n,int16_t *out);
int ar_source_video(ArSource *s,uint64_t at,unsigned char *bgr);
int ar_media_open(ArMedia *m,const ArTimeline *t);
/* Audio-only rendering deliberately does not open video placeholders. */
int ar_media_open_audio(ArMedia *m,const ArTimeline *t);
/* Optional render-thread-only, bounded decoded PCM page cache. Failed
   allocation leaves the existing uncached reader usable. */
int ar_media_cache_enable(ArMedia *m,size_t budget);
void ar_media_cache_stats(const ArMedia *m,ArPcmCacheStats *out);
void ar_media_close(ArMedia *m);
int ar_mix(ArMedia *m,uint64_t at,unsigned n,int16_t *out);
int ar_frame(ArMedia *m,uint64_t at,unsigned char *bgr);
int ar_export_wav(ArMedia *m,const char *path);
int ar_export_avi(ArMedia *m,const char *path);
int ar_frame_filtered(ArMedia *m,uint64_t at,unsigned char *bgr,const ArFrameFx *fx);
int ar_export_avi_filtered(ArMedia *m,const char *path,const ArFrameFx *fx);
#endif
