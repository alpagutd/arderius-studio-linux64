#ifndef ARD_MEDIA_ANALYSIS_H
#define ARD_MEDIA_ANALYSIS_H
#include "media.h"
typedef struct {uint64_t frames;unsigned peak[2];uint64_t clipped[2];double sumsq[2];} ArAudioStats;
void ar_audio_stats_init(ArAudioStats *s);
int ar_audio_stats_push(ArAudioStats *s,const int16_t *stereo,unsigned n);
double ar_audio_rms(const ArAudioStats *s,unsigned channel);
int ar_audio_scan(ArSource *s,uint64_t from,uint64_t count,ArAudioStats *result);
/* Bounded preview: each bin reads up to sample_limit frames. Not exact peak
   scan; never load entire file for drawing. Output is stereo max magnitude. */
int ar_audio_wave(ArSource *s,uint64_t from,uint64_t count,unsigned bins,unsigned sample_limit,int *peaks);
#endif
