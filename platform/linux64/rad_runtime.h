#ifndef ARD_LINUX_RAD_RUNTIME_H
#define ARD_LINUX_RAD_RUNTIME_H
#include <stdint.h>
typedef void (*ArRadCallback)(uint32_t sender,int event,int value);
enum {ARD_RAD_CREATE,ARD_RAD_CLOSE,ARD_RAD_CLICK,ARD_RAD_CHANGE,ARD_RAD_KEYDOWN,ARD_RAD_KEYUP,ARD_RAD_FOCUS,ARD_RAD_BLUR,ARD_RAD_RESIZE};
int ard_rad_open(const char *,int,int,uint32_t,uint32_t,uint32_t,uint32_t);
int ard_rad_add(int,uint32_t,int,int,int,int,const char *);
const char *ard_rad_text(uint32_t);
int ard_rad_set_text(uint32_t,const char *);
int ard_rad_checked(uint32_t);
int ard_rad_choice(uint32_t);
int ard_rad_set_choice(uint32_t,int);
int ard_rad_set_checked(uint32_t,int);
int ard_rad_loop(ArRadCallback);
void ard_rad_close(void);
#endif
