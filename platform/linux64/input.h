#ifndef AR_LINUX_INPUT_H
#define AR_LINUX_INPUT_H
#include <stdint.h>
typedef struct {
    unsigned buttons, event;
    int x, y;
    unsigned armed;
    uint32_t last_time;
    int last_x, last_y;
} ArLinuxPointer;
enum { AR_LINUX_MOVE, AR_LINUX_DOWN, AR_LINUX_UP, AR_LINUX_CANCEL };
/* X11 buttons 1,2,3 -> left,middle,right Kolibri bits. */
void ar_linux_pointer(ArLinuxPointer *, int kind, unsigned button,
                      int x, int y, uint32_t timestamp);
unsigned long ar_linux_pack_xy(int x, int y);
unsigned ar_linux_scan(unsigned long keysym);
unsigned long ar_linux_key(unsigned long keysym, unsigned ascii);
#endif
