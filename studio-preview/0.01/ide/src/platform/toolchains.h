#ifndef ARD_TOOLCHAINS_H
#define ARD_TOOLCHAINS_H
#include <stddef.h>
#define ARD_PATH 1024
enum {ARD_FPC,ARD_TCC,ARD_XDP,ARD_SQLITE,ARD_LIBC,ARD_SQLCLI,ARD_TOOL_COUNT};
typedef struct {char path[ARD_TOOL_COUNT][ARD_PATH];int scanned;} ArdTools;
/* Testable platform interface; no directory recursion beyond mounted volumes. */
typedef int (*ArdVisit)(const char *,void *);
typedef int (*ArdList)(const char *,ArdVisit,void *,void *);
typedef int (*ArdCheck)(const char *,int,void *);
void ard_tools_discover(ArdTools *,ArdList,ArdCheck,void *);
const ArdTools *ard_tools(int refresh);
void ard_tools_report(char *,size_t,int);
int ard_native_check(const char *,int,void *);
#endif
