#include "rad_runtime.h"
typedef struct {int kind;unsigned id;int x,y,w,h;const char *name,*caption;} RadWidget;
static const RadWidget widgets[] = {
