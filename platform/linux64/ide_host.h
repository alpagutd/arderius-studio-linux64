#ifndef ARD_LINUX_IDE_HOST_H
#define ARD_LINUX_IDE_HOST_H
#include <stddef.h>
const char *ard_ide_assets(void);
int ard_ide_host_init(const char *argv0);
int ard_ide_tool_available(int lang);
const char *ard_ide_build_message(void);
size_t ard_ide_read_log(char *out,size_t cap);
int ard_ide_check_lua(const char *source,size_t length);
int ard_ide_run_lua(const char *source,size_t length);
int ard_ide_run_file(int lang,const char *path);
int ard_ide_poll(void); /* 1: new completion message */
int ard_ide_stop(void);
int ard_ide_running(void);
void ard_ide_profile(int debug);
int ard_ide_debug_profile(void);
int ard_ide_debug_available(void);
int ard_ide_debug_file(int lang,const char *path,size_t line);
int ard_ide_debugging(void);
enum {ARD_DEBUG_CONTINUE,ARD_DEBUG_STEP,ARD_DEBUG_NEXT,ARD_DEBUG_LOCALS,ARD_DEBUG_STACK,ARD_DEBUG_INTERRUPT,ARD_DEBUG_EXIT};
int ard_ide_debug_command(int command);
void ard_ide_shutdown(void);
#endif
