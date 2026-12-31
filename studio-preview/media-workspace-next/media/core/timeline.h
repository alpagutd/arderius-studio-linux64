#ifndef ARD_TIMELINE_H
#define ARD_TIMELINE_H
#include <stdint.h>
#include <stddef.h>
#include "history.h"
#include "../../core/fileio.h"
#define AR_RATE 48000u
#define AR_VSTEP 4800u
#define AR_TRACKS 8
#define AR_PATH 256
/* All times use 48 kHz integer ticks. Assets are disk references, not copies. */
typedef enum {AR_AUDIO=1,AR_VIDEO=2} ArKind;
typedef struct {uint32_t id,kind,track; uint64_t start,in,len; int gain,pan; uint64_t fadein,fadeout; char path[AR_PATH];} ArClip;
typedef struct {ArClip *clips; size_t count,cap; uint32_t next; unsigned mute,solo;} ArTimeline;
void ar_timeline_init(ArTimeline *t);
void ar_timeline_free(ArTimeline *t);
int ar_timeline_clone(ArTimeline *out,const ArTimeline *t);
ArClip *ar_clip(ArTimeline *t,uint32_t id);
int ar_timeline_valid(const ArTimeline *t);
uint32_t ar_add(ArTimeline *t,unsigned kind,unsigned track,uint64_t start,uint64_t len,const char *path);
int ar_remove(ArTimeline *t,uint32_t id);
uint32_t ar_split(ArTimeline *t,uint32_t id,uint64_t at);
int ar_move(ArTimeline *t,uint32_t id,unsigned track,uint64_t start);
int ar_trim(ArTimeline *t,uint32_t id,uint64_t from,uint64_t to);
uint64_t ar_duration(const ArTimeline *t);
int ar_audible(const ArTimeline *t,unsigned track);
int ar_timeline_write(const ArTimeline *t,ArFile *f);
int ar_timeline_read(ArTimeline *out,ArFile *f);
int ar_save(const ArTimeline *t,const char *path);
int ar_load(ArTimeline *t,const char *path);
int ar_record(ArHistory *h,ArTimeline *t,ArTimeline *before);
#endif
