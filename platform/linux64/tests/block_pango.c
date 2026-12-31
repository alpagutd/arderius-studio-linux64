/* Fault injection for the native backend, never compiled into the application. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <string.h>
void *dlopen(const char *name,int flags){
 if(name&&!strcmp(name,"libpangocairo-1.0.so.0"))return NULL;
 void *(*real_open)(const char *,int)=NULL;
 void *sym=dlsym(RTLD_NEXT,"dlopen");
 if(!sym)return NULL;
 memcpy(&real_open,&sym,sizeof real_open);
 return real_open(name,flags);
}
