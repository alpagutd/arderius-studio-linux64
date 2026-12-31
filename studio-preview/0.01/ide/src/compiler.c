#include "compiler.h"
#include "config.h"
#include "platform/toolchains.h"

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <kolibrios/syscall.h>

/* Native 70/7 request, verified against ISO Docs/SysFuncs.txt. */
typedef struct __attribute__((packed)) {
    uint32_t function, flags, arguments, reserved1, reserved2;
    uint8_t path_kind;
    uint32_t path;
} StartApplication;
_Static_assert(offsetof(StartApplication, path) == 21, "KolibriOS ABI");

int compiler_compile_file(int language, const char *source_path)
{
    char path[ARD_PATH], args[ARD_PATH*4];
    if ((language != 0 && language != 1) || !source_path || !*source_path)
        return COMPILER_SOURCE_ERROR;
    if (strpbrk(source_path, "\"\r\n"))
        return COMPILER_ARGUMENT_ERROR;

    FILE *f = fopen(source_path, "rb");
    if (!f) return COMPILER_SOURCE_ERROR;
    fclose(f);

    const ArdTools *tools=ard_tools(0);
    int id=language==0?ARD_FPC:ARD_TCC;
    if(!ard_native_check(tools->path[id],id,NULL))tools=ard_tools(1);
    if(!*tools->path[id])return COMPILER_NOT_FOUND;
    snprintf(path,sizeof(path),"%s",tools->path[id]);
    if(strpbrk(path,"\"\r\n"))return COMPILER_ARGUMENT_ERROR;
    char directory[ARD_PATH];strcpy(directory,path);
    char *slash=strrchr(directory,'/');
    if(slash)*slash=0;else strcpy(directory,".");

    int n;
    if (language == 0)
        n = snprintf(args, sizeof(args), "-Fu\"%s\" \"%s\"", directory, source_path);
    else {
        const char *base = strrchr(source_path, '/');
        const char *dot = strrchr(source_path, '.');
        if (!dot || (base && dot < base)) dot = source_path + strlen(source_path);
        if ((size_t)(dot - source_path) >= sizeof(args)) return COMPILER_ARGUMENT_ERROR;
        n = snprintf(args, sizeof(args), "-I\"%s/include\" -L\"%s/lib\" -o \"%.*s.kex\" \"%s\"",
                     directory,directory,(int)(dot - source_path), source_path, source_path);
    }
    if (n < 0 || n >= 256 || (size_t)n >= sizeof(args)) return COMPILER_ARGUMENT_ERROR;

    StartApplication request = {7, 0, (uint32_t)(uintptr_t)args, 0, 0, 0,
                                (uint32_t)(uintptr_t)path};
    long pid = (int32_t)_ksys1(SF_FILE, (unsigned long)&request);
    return pid > 0 ? COMPILER_OK : COMPILER_LAUNCH_ERROR;
}
