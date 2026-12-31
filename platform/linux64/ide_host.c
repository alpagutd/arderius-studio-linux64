#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700
#include "ide_host.h"
#include "../../studio-preview/0.01/ide/src/compiler.h"
#include "../../studio-preview/0.01/ide/src/platform/toolchains.h"
#include "../../studio-preview/0.01/ide/src/sql/engine.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
#include <limits.h>
#include <lua.h>
static char assets[PATH_MAX], root[PATH_MAX], tmp[PATH_MAX], binary[PATH_MAX];
static char logpath[PATH_MAX], message[256], lua_exe[PATH_MAX], lua_temp[PATH_MAX];
static pid_t child=-1;
static int child_compiling;
static char child_source[PATH_MAX];
static int run_after_compile;
static int debug_profile,debug_fd=-1;
static size_t debug_line;
static off_t visible_log_size;
void ard_ide_profile(int debug){debug_profile=!!debug;}
int ard_ide_debug_profile(void){return debug_profile;}
int ard_ide_debugging(void){return child>0&&debug_fd>=0;} 

static int tool_path(const char *name,char *out,size_t n){
 const char *p=getenv("PATH");if(!p)p="/usr/bin:/bin";
 do{const char *end=strchr(p,':');size_t len=end?(size_t)(end-p):strlen(p);
  int z=snprintf(out,n,"%.*s%s%s",(int)len,p,len?"/":"./",name);
  if(z>0&&(size_t)z<n&&access(out,X_OK)==0)return 1;
  if(!end)break;p=end+1;
 }while(1);return 0;
}
static int join(char *out,size_t n,const char *a,const char *b){
 int k=snprintf(out,n,"%s/%s",a,b);return k>=0&&(size_t)k<n;
}
static void setmsg(const char *s){snprintf(message,sizeof message,"%s",s);}
const char *ard_ide_assets(void){return assets;}
const char *ard_ide_build_message(void){return message;}
int ard_ide_tool_available(int lang){char x[PATH_MAX];return lang==0?tool_path("fpc",x,sizeof x):lang==1?tool_path("gcc",x,sizeof x):lang==2&&access(lua_exe,X_OK)==0;}
int ard_ide_debug_available(void){char p[PATH_MAX];return tool_path("gdb",p,sizeof p);}
int ard_ide_host_init(const char *argv0){
 (void)argv0;char exe[PATH_MAX];ssize_t n=readlink("/proc/self/exe",exe,sizeof exe-1);
 if(n<1||n>=(ssize_t)sizeof exe-1)return 0;exe[n]=0;
 char *slash=strrchr(exe,'/');if(!slash)return 0;*slash=0;
 if(!join(lua_exe,sizeof lua_exe,exe,"arderius-lua")||!join(assets,sizeof assets,exe,"ide-assets"))return 0;
 const char *env=getenv("ARDERIUS_IDE_ASSETS");if(env&&*env&&!realpath(env,assets))return 0;
 if(!join(root,sizeof root,exe,"../.."))return 0;
 const char *base=getenv("TMPDIR");if(!base||!*base)base="/tmp";
 if(!join(tmp,sizeof tmp,base,"arderius-ide.XXXXXX")||!mkdtemp(tmp))return 0;
 if(!join(binary,sizeof binary,tmp,"program")||!join(logpath,sizeof logpath,tmp,"process.log"))return 0;
 return 1;
}
static int start_with_input(char *const argv[],int compile,int interactive){
 if(child>0){setmsg("A build or program is already running");return 0;}
 int fd=open(logpath,O_WRONLY|O_CREAT|O_TRUNC,0600);
 if(fd<0){setmsg("Cannot create process log");return 0;}
 int pair[2]={-1,-1};
 if(interactive&&socketpair(AF_UNIX,SOCK_STREAM,0,pair)){close(fd);setmsg("Cannot open debugger channel");return 0;}
 pid_t p=fork();
 if(p==0){setpgid(0,0);struct rlimit maxfile={32UL*1024*1024,32UL*1024*1024};setrlimit(RLIMIT_FSIZE,&maxfile);dup2(fd,STDOUT_FILENO);dup2(fd,STDERR_FILENO);close(fd);
  if(interactive){close(pair[0]);dup2(pair[1],STDIN_FILENO);close(pair[1]);}
  else{int in=open("/dev/null",O_RDONLY);if(in>=0){dup2(in,STDIN_FILENO);close(in);}}
  execvp(argv[0],argv);_exit(127);}
 close(fd);if(interactive)close(pair[1]);if(p<0){if(interactive)close(pair[0]);setmsg("Process launch failed");return 0;}
 setpgid(p,p);child=p;child_compiling=compile;debug_fd=pair[0];visible_log_size=0;return 1;
}
static int start(char *const argv[],int compile){return start_with_input(argv,compile,0);}
static int debug_send(const char *line){
 if(debug_fd<0)return 0;size_t n=strlen(line);ssize_t sent=send(debug_fd,line,n,MSG_NOSIGNAL|MSG_DONTWAIT);
 if(sent!=(ssize_t)n){setmsg("Debugger command failed");return 0;}return 1;
}
int ard_ide_debug_command(int command){
 static const char *const commands[]={"-exec-continue\n","-exec-step\n","-exec-next\n","-stack-list-variables --all-values\n","-stack-list-frames\n","-exec-interrupt\n","-gdb-exit\n"};
 if(command<0||command>ARD_DEBUG_EXIT||!ard_ide_debugging())return 0;
 if(!debug_send(commands[command]))return 0;setmsg("GDB command sent; see messages");return 1;
}
static int launch_debugger(void){
 char *argv[]={"gdb","--nx","--quiet","--interpreter=mi2",binary,NULL};
 if(!start_with_input(argv,0,1))return 0;
 char cmd[PATH_MAX*2+96];size_t j=0;const char *head="-gdb-set mi-async on\n-break-insert \"";
 /* MI quoted string: escape path delimiters; never send arbitrary commands. */
 size_t n=strlen(head);memcpy(cmd,head,n);j=n;
 for(const unsigned char *p=(const unsigned char *)child_source;*p;p++){
  if(*p<32||*p==127){ard_ide_stop();setmsg("Unsupported debugger source path");return 0;}
  if(*p=='"'||*p=='\\')cmd[j++]='\\';cmd[j++]=(char)*p;
 }
 int k=snprintf(cmd+j,sizeof cmd-j,":%zu\"\n-exec-run\n",debug_line);
 if(k<0||(size_t)k>=sizeof cmd-j||!debug_send(cmd)){ard_ide_stop();return 0;}
 setmsg("GDB started; waiting for source breakpoint");return 1;
}
static int launch_binary(void){
 char *argv[]={binary,NULL};
 if(!start(argv,0))return 0;
 setmsg("Program running (Build > Stop to stop)");return 1;
}
static int source_contains(const char *path,const char *needle){
 FILE *f=fopen(path,"r");if(!f)return 0;
 char buf[512];int gui=0;while(fgets(buf,sizeof buf,f)){
  if(strstr(buf,needle)){gui=1;break;}
 }fclose(f);return gui;
}
int compiler_compile_file(int language,const char *source_path){
 if(child>0){setmsg("Build or program already running");return COMPILER_LAUNCH_ERROR;}
 if(language<0||language>1||!source_path||!realpath(source_path,child_source))return COMPILER_SOURCE_ERROR;
 if(!ard_ide_tool_available(language)){setmsg("Compiler missing (install gcc/fpc)");return COMPILER_NOT_FOUND;}
 struct stat st;if(stat(child_source,&st)||!S_ISREG(st.st_mode))return COMPILER_SOURCE_ERROR;
 char out[PATH_MAX+4];if(snprintf(out,sizeof out,"-o%s",binary)>=(int)sizeof out)return COMPILER_ARGUMENT_ERROR;
 char units[PATH_MAX+4];if(snprintf(units,sizeof units,"-FU%s",tmp)>=(int)sizeof units)return COMPILER_ARGUMENT_ERROR;
 char radlib[PATH_MAX+4],rpath[PATH_MAX+16],fpcpath[PATH_MAX+4],fpc_rpath[PATH_MAX+4];
 if(snprintf(radlib,sizeof radlib,"-L%s",assets)>=(int)sizeof radlib||snprintf(rpath,sizeof rpath,"-Wl,-rpath,%s",assets)>=(int)sizeof rpath||snprintf(fpcpath,sizeof fpcpath,"-Fl%s",assets)>=(int)sizeof fpcpath||snprintf(fpc_rpath,sizeof fpc_rpath,"-k%s",assets)>=(int)sizeof fpc_rpath)return COMPILER_ARGUMENT_ERROR;
 char inc[PATH_MAX],x11[PATH_MAX],input[PATH_MAX],sql[PATH_MAX],idi[PATH_MAX],plat[PATH_MAX],dbapp[PATH_MAX],dbmodel[PATH_MAX];
 if(!join(inc,sizeof inc,root,"platform/linux64/include")||
    !join(x11,sizeof x11,root,"platform/linux64/x11.c")||
    !join(input,sizeof input,root,"platform/linux64/input.c")||
    !join(sql,sizeof sql,root,"studio-preview/0.01/ide/src/sql/engine.c")||
    !join(idi,sizeof idi,root,"studio-preview/0.01/ide/src")||
    !join(plat,sizeof plat,root,"platform/linux64")||!join(dbapp,sizeof dbapp,plat,"db_app.c")||!join(dbmodel,sizeof dbmodel,plat,"db_model.c"))return COMPILER_ARGUMENT_ERROR;
 char *opt=debug_profile?"-O0":"-O2",*dbg=debug_profile?"-g":"-g0",*popt=debug_profile?"-O-":"-O2",*pdbg=debug_profile?"-gw":"-Xs";
 char *c[]={"gcc","-std=c11","-Wall","-Wextra",opt,dbg,child_source,"-o",binary,"-lm",NULL};
 char *gui[]={"gcc","-std=c11",opt,dbg,"-Wall","-DARTSQL_HOST","-DARTSQL_DYNAMIC","-DAR_LINUX_FIXED_SIZE",
              "-I",inc,"-I",idi,"-I","/usr/include/cairo",child_source,x11,input,sql,"-o",binary,"-lX11","-lcairo","-ldl","-lm",NULL};
 char *dbgui[]={"gcc","-std=c11",opt,dbg,"-Wall","-DARTSQL_HOST","-DARTSQL_DYNAMIC","-DAR_LINUX_FIXED_SIZE",
              "-I",inc,"-I",idi,"-I",plat,child_source,x11,input,sql,dbapp,dbmodel,"-o",binary,"-lX11","-lcairo","-ldl","-lm",NULL};
 char *pas[]={"fpc",popt,pdbg,out,units,child_source,NULL};
 char *pasrad[]={"fpc",popt,pdbg,out,units,fpcpath,"-k-rpath",fpc_rpath,child_source,NULL};
 char *crad[]={"gcc","-std=c11","-Wall","-Wextra",opt,dbg,"-I",plat,child_source,"-o",binary,radlib,rpath,"-lardrad",NULL};
 int native_rad=source_contains(child_source,language==0?"external 'ardrad'":"rad_runtime.h");
 if(native_rad){char library[PATH_MAX];if(!join(library,sizeof library,assets,"libardrad.so")||access(library,R_OK)){setmsg("Native RAD runtime missing; rebuild Arderius Studio");return COMPILER_LAUNCH_ERROR;}}
 unlink(binary);
 if(!start(language==0?(native_rad?pasrad:pas):native_rad?crad:source_contains(child_source,"db_app.h")?dbgui:source_contains(child_source,"<kolibrios/syscall.h>")?gui:c,1))return COMPILER_LAUNCH_ERROR;
 setmsg("Compiling (Build > Compiler Messages)");return COMPILER_OK;
}
static int launch_lua(const char *path,int check){
 if(!ard_ide_tool_available(2)){setmsg("Lua runner missing; rebuild Studio");return 0;}
 char *argv[]={lua_exe,(char *)path,NULL};char *check_argv[]={lua_exe,"--check",(char *)path,NULL};run_after_compile=0;
 if(!start(check?check_argv:argv,0))return 0;setmsg(check?"Checking Lua syntax":"Lua " LUA_RELEASE " running (Build > Stop)");return 1;
}
static int stage_lua(const char *source,size_t length,int check){
 if(child>0){setmsg("A build or program is already running");return 0;}
 if(!join(lua_temp,sizeof lua_temp,tmp,"editor.lua"))return 0;
 FILE *f=fopen(lua_temp,"wb");if(!f){setmsg("Cannot stage Lua source");return 0;}
 int ok=fwrite(source,1,length,f)==length;if(fclose(f))ok=0;
 if(!ok){setmsg("Cannot stage Lua source");return 0;}return launch_lua(lua_temp,check);
}
int ard_ide_run_lua(const char *source,size_t length){return stage_lua(source,length,0);}
int ard_ide_check_lua(const char *source,size_t length){return stage_lua(source,length,1);}
int ard_ide_run_file(int lang,const char *path){
 if(child>0){setmsg("A build or program is already running");return 0;}
 run_after_compile=0;
 if(lang==2){char real[PATH_MAX];if(!path||!realpath(path,real)){setmsg("Lua source not found");return 0;}return launch_lua(real,0);}
 int code=compiler_compile_file(lang,path);
 if(code!=COMPILER_OK){if(code==COMPILER_SOURCE_ERROR)setmsg("Save a valid source file first");return 0;}
 run_after_compile=1;return 1;
}
int ard_ide_debug_file(int lang,const char *path,size_t line){
 if(child>0||!line||lang<0||lang>1)return 0;
 if(!ard_ide_debug_available()){setmsg("GDB unavailable; install gdb");return 0;}
 run_after_compile=0;int keep=debug_profile;debug_profile=1;
 int result=compiler_compile_file(lang,path);debug_profile=keep;
 if(result!=COMPILER_OK)return 0;debug_line=line;run_after_compile=2;return 1;
}
int ard_ide_running(void){return child>0;}
int ard_ide_stop(void){
 if(child<1)return 0;
 run_after_compile=0;
 /* User requested stop; kill only this IDE's private process group. */
 if(kill(-child,SIGKILL)&&errno!=ESRCH)return 0;
 setmsg("Stop requested");return 1;
}
static void last_log(char *out,size_t n){
 FILE *f=fopen(logpath,"rb");out[0]=0;if(!f)return;
 char b[256];while(fgets(b,sizeof b,f)){
  size_t k=strcspn(b,"\r\n");b[k]=0;if(k&&n){if(k>=n)k=n-1;memcpy(out,b,k);out[k]=0;}
 }fclose(f);
}
size_t ard_ide_read_log(char *out,size_t cap){
 if(!out||!cap)return 0;out[0]=0;FILE *f=fopen(logpath,"rb");if(!f)return 0;
 if(fseek(f,0,SEEK_END)){fclose(f);return 0;}long len=ftell(f);
 if(len<0){fclose(f);return 0;}long start=len>(long)(cap-1)?len-(long)(cap-1):0;
 if(fseek(f,start,SEEK_SET)){fclose(f);return 0;}
 size_t n=fread(out,1,cap-1,f);out[n]=0;fclose(f);return n;
}
int ard_ide_poll(void){
 if(child<1)return 0;int status=0;pid_t p=waitpid(child,&status,WNOHANG);if(p==0){
  struct stat st;if(stat(logpath,&st)==0&&st.st_size!=visible_log_size){visible_log_size=st.st_size;return 1;}return 0;
 }
 if(p<0&&errno==EINTR)return 0;
 int ok=p>0&&WIFEXITED(status)&&WEXITSTATUS(status)==0;
 int compile=child_compiling;child=-1;if(debug_fd>=0){close(debug_fd);debug_fd=-1;}
 char tail[160];last_log(tail,sizeof tail);
 if(compile){
  int again=run_after_compile;run_after_compile=0;
  if(ok&&access(binary,X_OK)==0){
   
   if(again==2){launch_debugger();return 1;}if(again==1&&launch_binary())return 1;
   setmsg("Build succeeded (Linux64 executable)");
  }else{snprintf(message,sizeof message,"Build failed: %.200s",tail[0]?tail:"compiler returned an error");}
 }else{
  snprintf(message,sizeof message,"%s%s%.180s",ok?"Program finished":"Program failed",tail[0]?": ":"",tail);
 }
 return 1;
}
void ard_ide_shutdown(void){
 if(child>0){kill(-child,SIGKILL);while(waitpid(child,NULL,0)<0&&errno==EINTR){}child=-1;}
 if(debug_fd>=0){close(debug_fd);debug_fd=-1;}
 if(tmp[0]){unlink(binary);unlink(logpath);if(lua_temp[0])unlink(lua_temp);/* FPC object/unit files are inside the private temp directory. */
  /* Keep only if compiler produced additional artifacts; never recursively delete user paths. */
  rmdir(tmp);}
}
/* Linux-native compiler discovery uses PATH, not Kolibri KEX headers. */
void ard_tools_report(char *s,size_t n,int refresh){
 (void)refresh;snprintf(s,n,"FPC:%s GCC:%s SQL:%s Lua:%s GDB:%s",ard_ide_tool_available(0)?"OK":"-",ard_ide_tool_available(1)?"OK":"-",art_sql_ready()?"OK":"-",ard_ide_tool_available(2)?LUA_RELEASE:"-",ard_ide_debug_available()?"OK":"-");
}
