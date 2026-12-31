#ifndef KOLIBRIOS_SYSCALL_H
#define KOLIBRIOS_SYSCALL_H
enum {SF_CREATE_WINDOW=0,SF_GET_KEY=2,SF_DRAW_TEXT=4,SF_WAIT_EVENT=10,SF_REDRAW=12,SF_DRAW_RECT=13,SF_GET_BUTTON=17,SF_MOUSE_GET=37,SF_SET_EVENTS_MASK=40};
enum {SSF_BEGIN_DRAW=1,SSF_END_DRAW=2,SSF_WINDOW_POSITION=1,SSF_BUTTON_EXT=3};
static inline unsigned long _ksys0(unsigned long a){(void)a;return 0;}
static inline unsigned long _ksys1(unsigned long a,unsigned long b){(void)a;(void)b;return 0;}
static inline unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
static inline unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
#endif
