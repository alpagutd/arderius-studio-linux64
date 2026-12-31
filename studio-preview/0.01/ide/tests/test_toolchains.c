#include "platform/toolchains.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int check(const char *path,int id,void *ctx)
{
 (void)ctx;
 const char *const expected[]={
  "/hd7/3/kolibrios/develop/fpc/ppc386.kex",
  "/hd7/3/kolibrios/develop/tcc/tcc",
  "/cd5/1/kolibrios/develop/XDPascal/xdpk.kex",
  "/sys/lib/sqlite3.dll",
  "/sys/lib/libc.dll",
  "/cd5/1/kolibrios/develop/sqlite3/sqlite3"
 };
 return !strcmp(path,expected[id]);
}
static int list(const char *path,ArdVisit visit,void *arg,void *ctx)
{
 (void)ctx;
 if(!strcmp(path,"/")){visit("hd7",arg);visit("cd5",arg);return 1;}
 if(!strcmp(path,"/hd7")){visit(".",arg);visit("3",arg);return 1;}
 if(!strcmp(path,"/cd5")){visit("1",arg);return 1;}
 return 0;
}
int main(void)
{
 ArdTools t;ard_tools_discover(&t,list,check,NULL);
 for(int i=0;i<ARD_TOOL_COUNT;++i)assert(check(t.path[i],i,NULL));
 puts("PASS: guest volume enumeration, FPC/TCC/XDPascal, SQLite DLL/libc/CLI; no fixed disk numbers");
 return 0;
}
