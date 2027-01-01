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
#include <stdint.h>
#include <poll.h>
#include <lua.h>
static char assets[PATH_MAX], root[PATH_MAX], tmp[PATH_MAX], binary[PATH_MAX];
static char logpath[PATH_MAX], message[256], lua_exe[PATH_MAX], lua_temp[PATH_MAX];
static pid_t child=-1;
static int child_compiling;
static char child_source[PATH_MAX];
static int run_after_compile;
static int debug_profile,debug_fd=-1;
static size_t debug_line;
static int debug_lua;
static ArDebugModel debugger;
static off_t debug_offset;
static char *debug_input;
static size_t debug_length,debug_capacity,watch_token=1000;
const ArDebugModel *ard_ide_debug_model(void){return &debugger;}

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
int ard_ide_debug_available_for(int lang){return lang==2?ard_ide_tool_available(2):ard_ide_debug_available();}
static size_t bp_index(const char *path,size_t line){char abs[PATH_MAX];if(!path||!realpath(path,abs))return SIZE_MAX;for(size_t i=0;i<debugger.breakpoints.count;i++){ArDebugRow *b=debugger.breakpoints.rows+i;if(b->line==line&&!strcmp(b->path,abs))return i;}return SIZE_MAX;}
int ard_ide_has_breakpoint(const char *path,size_t line){return bp_index(path,line)!=SIZE_MAX;}
int ard_ide_breakpoint_toggle(const char *path,size_t line){
 if(child>0||!path||!line){setmsg("Save source and stop debugging before changing breakpoints");return 0;}
 char abs[PATH_MAX];if(!realpath(path,abs)){setmsg("Save source before adding breakpoints");return 0;}
 size_t i=bp_index(abs,line);if(i!=SIZE_MAX){ar_debug_row_remove(&debugger.breakpoints,i);setmsg("Breakpoint removed");return 1;}
 if(!ar_debug_row_add(&debugger.breakpoints,"Breakpoint","",abs,line)){setmsg("Cannot allocate breakpoint");return 0;}setmsg("Breakpoint added");return 1;
}
int ard_ide_breakpoint_condition(const char *path,size_t line,const char *condition){
 if(child>0||!path||!line||!condition)return 0;
 size_t i=bp_index(path,line);if(i==SIZE_MAX){if(!ard_ide_breakpoint_toggle(path,line))return 0;i=bp_index(path,line);}
 if(i==SIZE_MAX||!ar_debug_row_value(debugger.breakpoints.rows+i,condition))return 0;setmsg(*condition?"Conditional breakpoint set":"Breakpoint condition cleared");return 1;
}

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
 if(debug_fd<0)return 0;size_t n=strlen(line);
 while(n){ssize_t k=send(debug_fd,line,n,MSG_NOSIGNAL|MSG_DONTWAIT);if(k<0&&errno==EINTR)continue;
  if(k<0&&(errno==EAGAIN||errno==EWOULDBLOCK)){struct pollfd p={debug_fd,POLLOUT,0};if(poll(&p,1,100)>0)continue;}
  if(k<=0){setmsg("Debugger communication failed");return 0;}line+=k;n-=(size_t)k;
 }return 1;
}
static int send_watch(size_t i){
 char *q=ar_debug_quote(debugger.watches.rows[i].name);if(!q)return 0;
 size_t n=strlen(q)+80;char *cmd=malloc(n);if(!cmd){free(q);return 0;}
 snprintf(cmd,n,"%zu-data-evaluate-expression %s\n",debugger.watches.rows[i].line,q);int ok=debug_send(cmd);free(cmd);free(q);return ok;
}
static void debug_refresh(void){debug_send("-stack-list-variables --all-values\n-stack-list-frames\n");for(size_t i=0;i<debugger.watches.count;i++)send_watch(i);}
int ard_ide_debug_select_frame(size_t index){
 if(!ard_ide_debugging()||debugger.state!=ARD_DBG_PAUSED||index>=debugger.stack.count)return 0;
 char cmd[96];size_t lv=strtoul(debugger.stack.rows[index].value,NULL,10);
 snprintf(cmd,sizeof cmd,"-stack-select-frame %zu\n",lv);
 if(!debug_send(cmd))return 0;debugger.selected_frame=index;debug_refresh();return 1;
}

int ard_ide_watch_add(const char *expression){
 if(!expression||!*expression)return 0;
 for(size_t i=0;i<debugger.watches.count;i++)if(!strcmp(debugger.watches.rows[i].name,expression)){setmsg("Watch already present");return 1;}
 if(!ar_debug_row_add(&debugger.watches,expression,"Not evaluated","",watch_token++))return 0;
 if(debugger.state==ARD_DBG_PAUSED&&ard_ide_debugging())send_watch(debugger.watches.count-1);
 setmsg("Watch added");return 1;
}
void ard_ide_watch_clear(void){ar_debug_list_clear(&debugger.watches);setmsg("Watches cleared");}
int ard_ide_debug_command(int command){
 static const char *const commands[]={"-exec-continue\n","-exec-step\n","-exec-next\n","-stack-list-variables --all-values\n","-stack-list-frames\n","-exec-interrupt\n","-gdb-exit\n","-exec-finish\n"};
 if(command<0||command>ARD_DEBUG_FINISH||!ard_ide_debugging())return 0;
 if(command!=ARD_DEBUG_EXIT&&command!=ARD_DEBUG_INTERRUPT&&debugger.state!=ARD_DBG_PAUSED){setmsg("Debugger must be paused");return 0;}
 if(command==ARD_DEBUG_INTERRUPT&&debugger.state!=ARD_DBG_RUNNING)return 0;
 if(!debug_send(commands[command]))return 0;setmsg("Debugger command sent");return 1;
}
static int send_breakpoint(const char *path,size_t line,int temp,const char *condition){
 size_t n=strlen(path)+32;char *loc=malloc(n);if(!loc)return 0;
 snprintf(loc,n,"%s:%zu",path,line);char *q=ar_debug_quote(loc);free(loc);if(!q)return 0;
 char *c=condition&&*condition&&!debug_lua?ar_debug_quote(condition):NULL;
 if(condition&&*condition&&!debug_lua&&!c){free(q);return 0;}
 n=strlen(q)+(c?strlen(c):0)+64;char *cmd=malloc(n);if(!cmd){free(q);free(c);return 0;}
 snprintf(cmd,n,"-break-insert %s%s%s%s%s\n",temp?"-t ":"",c?"-c ":"",c?c:"",c?" ":"",q);
 int ok=debug_send(cmd);free(cmd);free(q);free(c);return ok;
}
static int launch_debugger(void){
 char *gdb[]={"gdb","--nx","--quiet","--interpreter=mi2",binary,NULL};
 char *lua[]={lua_exe,"--debug",child_source,NULL};
 ar_debug_model_reset(&debugger);debug_offset=0;debug_length=0;
 if(!start_with_input(debug_lua?lua:gdb,0,1))return 0;
 debugger.state=ARD_DBG_RUNNING;
 int ok=debug_lua||debug_send("-gdb-set mi-async on\n-gdb-set may-call-functions off\n");
 for(size_t i=0;ok&&i<debugger.breakpoints.count;i++){ArDebugRow *b=debugger.breakpoints.rows+i;
  /* Lua conditional breakpoints are not silently treated as unconditional. */
  if(debug_lua&&*b->value)continue;ok=send_breakpoint(b->path,b->line,0,b->value);
 }
 if(ok&&debug_line){size_t i=bp_index(child_source,debug_line);
  if(i==SIZE_MAX||*debugger.breakpoints.rows[i].value)ok=send_breakpoint(child_source,debug_line,1,NULL);}
 if(ok)ok=debug_send("-exec-run\n");
 if(!ok){ard_ide_stop();return 0;}
 setmsg(debug_lua?"Lua debugger started":"GDB debugger started");return 1;
}
static int parse_debug_line(const char *line){
 ArDebugState before=debugger.state;int changed=ar_debug_model_record(&debugger,line);
 if(!changed&&!strncmp(line,"^error",6)){snprintf(message,sizeof message,"Debugger: %.220s",line);return 1;}
 if(changed&&!strncmp(line,"*stopped",8)){
  if(debugger.state==ARD_DBG_PAUSED){
   snprintf(message,sizeof message,"Paused: %.60s%s%zu",debugger.reason?debugger.reason:"",debugger.line?" | line ":" ",debugger.line);
   debug_refresh();
  }else setmsg("Debuggee finished");
 }else if(changed&&before!=debugger.state&&debugger.state==ARD_DBG_RUNNING)setmsg("Debuggee running");
 return changed;
}
static int debug_pump(void){
 int changed=0;if(debug_fd<0)return 0;
 if(debug_lua){
  char b[4096];ssize_t n;while((n=recv(debug_fd,b,sizeof b,MSG_DONTWAIT))>0){
   if((size_t)n>debug_capacity-debug_length){size_t cap=debug_length+(size_t)n+4096;char *p=realloc(debug_input,cap);if(!p){setmsg("Debugger output allocation failed");ard_ide_stop();return 1;}debug_input=p;debug_capacity=cap;}
   memcpy(debug_input+debug_length,b,(size_t)n);debug_length+=(size_t)n;
   char *p;while((p=memchr(debug_input,'\n',debug_length))){*p=0;changed|=parse_debug_line(debug_input);size_t used=(size_t)(p-debug_input)+1;memmove(debug_input,debug_input+used,debug_length-used);debug_length-=used;}
  }
 }else{
  FILE *f=fopen(logpath,"rb");if(!f)return 0;if(fseeko(f,debug_offset,SEEK_SET)){fclose(f);return 0;}char *line=NULL;size_t cap=0;ssize_t n;
  while((n=getline(&line,&cap,f))>0&&line[n-1]=='\n'){line[n-1]=0;debug_offset+=(off_t)n;changed|=parse_debug_line(line);}
  free(line);fclose(f);
 }return changed;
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
 if(child>0||lang<0||lang>2||!path){setmsg("Debugger cannot start");return 0;}
 if(!ard_ide_debug_available_for(lang)){setmsg(lang==2?"Lua runner missing; rebuild Studio":"GDB unavailable; install gdb");return 0;}
 debug_lua=lang==2;debug_line=line;
 if(debug_lua){if(!realpath(path,child_source)){setmsg("Lua source not found");return 0;}return launch_debugger();}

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
 if(child<1)return 0;int changed=debug_pump();int status=0;pid_t p=waitpid(child,&status,WNOHANG);if(p==0){
  struct stat st;if(stat(logpath,&st)==0&&st.st_size!=visible_log_size){visible_log_size=st.st_size;return 1;}return changed;
 }
 if(p<0&&errno==EINTR)return 0;
 int ok=p>0&&WIFEXITED(status)&&WEXITSTATUS(status)==0;
 int compile=child_compiling;child=-1;if(debug_fd>=0){debug_pump();close(debug_fd);debug_fd=-1;debugger.state=ARD_DBG_EXITED;debugger.revision++;}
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
 ar_debug_model_clear(&debugger);free(debug_input);debug_input=NULL;debug_length=debug_capacity=0;
 if(tmp[0]){unlink(binary);unlink(logpath);if(lua_temp[0])unlink(lua_temp);/* FPC object/unit files are inside the private temp directory. */
  /* Keep only if compiler produced additional artifacts; never recursively delete user paths. */
  rmdir(tmp);}
}
/* Linux-native compiler discovery uses PATH, not Kolibri KEX headers. */
void ard_tools_report(char *s,size_t n,int refresh){
 (void)refresh;snprintf(s,n,"FPC:%s GCC:%s SQL:%s Lua:%s GDB:%s",ard_ide_tool_available(0)?"OK":"-",ard_ide_tool_available(1)?"OK":"-",art_sql_ready()?"OK":"-",ard_ide_tool_available(2)?LUA_RELEASE:"-",ard_ide_debug_available()?"OK":"-");
}
