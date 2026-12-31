#ifndef ARD_TIMEVIEW_H
#define ARD_TIMEVIEW_H
#include <stdint.h>
/* Units are supplied by each caller: MIDI ticks, audio samples or video ticks.
   This module never converts between clock domains. */
typedef struct {uint64_t origin;uint32_t units_per_pixel;int x,width;} ArTimeView;
int ar_timeview_init(ArTimeView *v,int x,int width,uint32_t scale,uint64_t origin);
uint64_t ar_timeview_span(ArTimeView v);
int ar_timeview_pixel(ArTimeView v,uint64_t time);
uint64_t ar_timeview_time(ArTimeView v,int pixel);
uint64_t ar_timeview_reveal(ArTimeView v,uint64_t cursor);
uint64_t ar_timeview_snap(uint64_t time,uint32_t grid,int nearest);
#endif
