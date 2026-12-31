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
typedef struct {ArSource *sources;size_t count;const ArTimeline *timeline;void *extra;ArExtraMix extra_mix;uint64_t extra_duration;} ArMedia;
void ar_media_extra(ArMedia *m,void *ctx,ArExtraMix mix,uint64_t duration);
uint64_t ar_media_duration(const ArMedia *m);
int ar_source_open(ArSource *s,unsigned kind,const char *path);
void ar_source_close(ArSource *s);
int ar_source_audio(ArSource *s,uint64_t at,unsigned n,int16_t *out);
int ar_source_video(ArSource *s,uint64_t at,unsigned char *bgr);
int ar_media_open(ArMedia *m,const ArTimeline *t);
void ar_media_close(ArMedia *m);
int ar_mix(ArMedia *m,uint64_t at,unsigned n,int16_t *out);
int ar_frame(ArMedia *m,uint64_t at,unsigned char *bgr);
int ar_export_wav(ArMedia *m,const char *path);
int ar_export_avi(ArMedia *m,const char *path);
int ar_frame_filtered(ArMedia *m,uint64_t at,unsigned char *bgr,const ArFrameFx *fx);
int ar_export_avi_filtered(ArMedia *m,const char *path,const ArFrameFx *fx);
#endif
