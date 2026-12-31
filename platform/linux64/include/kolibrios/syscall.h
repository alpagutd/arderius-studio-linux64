#ifndef AR_LINUX_KOLIBRI_BRIDGE_H
#define AR_LINUX_KOLIBRI_BRIDGE_H
/* Compatibility entry points for the current Studio UI only.
 * This header is never in the KolibriOS include path. */
#define SF_CREATE_WINDOW 0
#define SF_GET_KEY 2
#define SF_DRAW_TEXT 4
#define SF_PUT_IMAGE 7
#define SF_WAIT_EVENT 10
#define SF_REDRAW 12
#define SSF_BEGIN_DRAW 1
#define SSF_END_DRAW 2
#define SF_DRAW_RECT 13
#define SF_GET_BUTTON 17
#define SF_MOUSE_GET 37
#define SSF_WINDOW_POSITION 1
#define SSF_BUTTON_EXT 3
#define SF_SET_EVENTS_MASK 40
unsigned long _ksys0(unsigned long);
unsigned long _ksys1(unsigned long,unsigned long);
unsigned long _ksys2(unsigned long,unsigned long,unsigned long);
unsigned long _ksys3(unsigned long,unsigned long,unsigned long,unsigned long);
unsigned long _ksys4(unsigned long,unsigned long,unsigned long,unsigned long,unsigned long);
unsigned long _ksys5(unsigned long,unsigned long,unsigned long,unsigned long,unsigned long,unsigned long);
/* Legacy generated C RAD form uses _ksys(66,1,0). */
#define AR_KSYS_PICK(_0,_1,_2,_3,_4,_5,NAME,...) NAME
#define _ksys(...) AR_KSYS_PICK(__VA_ARGS__,_ksys5,_ksys4,_ksys3,_ksys2,_ksys1,_ksys0)(__VA_ARGS__)
#endif
