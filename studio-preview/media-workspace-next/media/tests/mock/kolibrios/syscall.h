#define SF_DRAW_RECT 13
#define SF_DRAW_TEXT 4
#define SF_REDRAW 12
#define SSF_BEGIN_DRAW 1
#define SSF_END_DRAW 2
#define SF_CREATE_WINDOW 0
#define SF_MOUSE_GET 37
#define SSF_WINDOW_POSITION 1
#define SSF_BUTTON_EXT 3
#define SF_SET_EVENTS_MASK 40
#define SF_WAIT_EVENT 10
#define SF_GET_KEY 2
#define SF_GET_BUTTON 17
unsigned long _ksys0(unsigned long);
unsigned long _ksys1(unsigned long,unsigned long);
unsigned long _ksys2(unsigned long,unsigned long,unsigned long);
unsigned long _ksys4(unsigned long,unsigned long,unsigned long,unsigned long,unsigned long);
unsigned long _ksys5(unsigned long,unsigned long,unsigned long,unsigned long,unsigned long,unsigned long);
#define SF_PUT_IMAGE 7
unsigned long _ksys3(unsigned long,unsigned long,unsigned long,unsigned long);
