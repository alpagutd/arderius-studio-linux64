#ifndef ARD_LINUX_AUDIO_PLAYBACK_H
#define ARD_LINUX_AUDIO_PLAYBACK_H
#ifdef __cplusplus
extern "C" {
#endif
#include "../../studio-preview/media-workspace-next/media/core/session.h"
typedef struct ArPlayback ArPlayback;
enum { AR_PLAY_STARTING=1, AR_PLAY_RUNNING, AR_PLAY_DRAINING, AR_PLAY_STOPPED, AR_PLAY_FINISHED, AR_PLAY_ERROR };
typedef struct {
    int state, delay_known;
    uint64_t position, end, submitted, sequence;
    unsigned delay_frames, buffer_frames, period_frames, xruns;
    ArMixMeters meters;
    char error[160];
} ArPlaybackStatus;
/* Optional runtime ALSA. Worker owns all file and PCM handles, never UI models.
   Arrangement edits take effect on restart; live channel controls update per block. */
ArPlayback *ar_play_start(const ArTimeline *,const ArSong *,uint64_t start,
                          const char *device,unsigned latency_ms);
/* Optional insert context belongs to caller until ar_play_free joins.
   prepare and process run on the playback thread before output / per block. */
ArPlayback *ar_play_start_insert(const ArTimeline *,const ArSong *,uint64_t start,
                                 const char *device,unsigned latency_ms,void *ctx,
                                 void (*prepare)(void *),ArInsertProcess process);
/* Half-open sample range [begin,end). Start can be inside the range;
   loops restart at begin. Non-loop playback ignores begin after validation. */
ArPlayback *ar_play_start_range(const ArTimeline *,const ArSong *,uint64_t start,
                                uint64_t begin,uint64_t end,int loop,
                                const char *device,unsigned latency_ms);
void ar_play_update(ArPlayback *,const ArTimeline *,const ArSong *);
void ar_play_status(ArPlayback *,ArPlaybackStatus *);
void ar_play_stop(ArPlayback *);
void ar_play_free(ArPlayback *);
#ifdef __cplusplus
}
#endif
#endif
