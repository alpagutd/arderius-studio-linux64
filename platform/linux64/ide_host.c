#define _DEFAULT_SOURCE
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
#include <sys/prctl.h>
#include <time.h>
#include <unistd.h>
#include <limits.h>
#include <stdint.h>
#include <poll.h>
#include <lua.h>
#include <glob.h>
#include <ctype.h>
static char assets[PATH_MAX], root[PATH_MAX], tmp[PATH_MAX], binary[PATH_MAX];
static char logpath[PATH_MAX], message[256], lua_exe[PATH_MAX], lua_temp[PATH_MAX];
static pid_t child=-1;
static int child_compiling,supervised;
static int inferior_fd=-1;
static char inferior_log[PATH_MAX];
static size_t inferior_bytes;
void ard_ide_debug_supervised(void){supervised=1;}
static ArDebugModel debugger;
static int verify_active,verify_phase,verify_lang,append_log,verify_cancelled;
static char verify_exe[PATH_MAX],verify_suite[PATH_MAX],gmon_prefix[PATH_MAX],gmon_file[PATH_MAX];
static char last_source[PATH_MAX],last_mode[48]="No run",last_result[128]="No run";
static double run_started,last_wall,last_cpu;
static long last_rss;
static double monotonic(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static const char *verify_name(int mode){
 switch(mode){case ARD_VERIFY_MEASURE:return "Execution benchmark";case ARD_VERIFY_MEMORY:return "Runtime memory checks";case ARD_VERIFY_VALGRIND:return "Valgrind Memcheck";case ARD_VERIFY_COVERAGE:return "Coverage";case ARD_VERIFY_PROFILE:return "Function profile";case ARD_VERIFY_TEST:return "Regression suite";case ARD_VERIFY_TRACE:return "Lua line trace";default:return "Build / Run";}
}
static void remember_run(const char *source,const char *mode){
 ar_debug_model_reset(&debugger);snprintf(last_source,sizeof last_source,"%s",source?source:"");snprintf(last_mode,sizeof last_mode,"%s",mode);
 snprintf(last_result,sizeof last_result,"Running");last_wall=last_cpu=0;last_rss=0;
}
static int append_summary(const char *text){FILE *f=fopen(logpath,"ab");if(!f)return 0;int ok=fputs(text,f)>=0;if(fclose(f))ok=0;return ok;}
static char child_source[PATH_MAX];
static int run_after_compile;
static int debug_profile,debug_fd=-1;
static size_t debug_line;
static int debug_lua;
static off_t debug_offset;
static char *debug_input;
static size_t debug_length,debug_capacity,watch_token=1000;
const ArDebugModel *ard_ide_debug_model(void){return &debugger;}

static off_t visible_log_size;
void ard_ide_profile(int debug){debug_profile=!!debug;}
int ard_ide_debug_profile(void){return debug_profile;}
int ard_ide_debug_is_native(void){return !debug_lua;}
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
int ard_ide_verify_available(int lang,int mode){
 char p[PATH_MAX];if(lang<0||lang>2||!ard_ide_tool_available(lang))return 0;
 switch(mode){case ARD_VERIFY_MEASURE:return 1;case ARD_VERIFY_MEMORY:return lang!=2;
 case ARD_VERIFY_VALGRIND:return tool_path("valgrind",p,sizeof p);
 case ARD_VERIFY_COVERAGE:return lang==2||(lang==1&&tool_path("gcov",p,sizeof p));
 case ARD_VERIFY_PROFILE:return lang==2||(lang==1&&tool_path("gprof",p,sizeof p));
 case ARD_VERIFY_TEST:return access(verify_exe,X_OK)==0;case ARD_VERIFY_TRACE:return lang==2;default:return 0;}
}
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
 if(!join(lua_exe,sizeof lua_exe,exe,"arderius-lua")||!join(verify_exe,sizeof verify_exe,exe,"arderius-verify")||!join(assets,sizeof assets,exe,"ide-assets"))return 0;
 const char *env=getenv("ARDERIUS_IDE_ASSETS");if(env&&*env&&!realpath(env,assets))return 0;
 if(!join(root,sizeof root,exe,"../.."))return 0;
 const char *base=getenv("TMPDIR");if(!base||!*base)base="/tmp";
 if(!join(tmp,sizeof tmp,base,"arderius-ide.XXXXXX")||!mkdtemp(tmp))return 0;
 if(!join(binary,sizeof binary,tmp,"program")||!join(logpath,sizeof logpath,tmp,"process.log")||!join(gmon_prefix,sizeof gmon_prefix,tmp,"gmon"))return 0;
 return 1;
}
static int start_with_input(char *const argv[],int compile,int interactive){
 if(child>0){setmsg("A build or program is already running");return 0;}
 int fd=open(logpath,O_WRONLY|O_CREAT|(append_log?O_APPEND:O_TRUNC),0600);
 if(fd<0){setmsg("Cannot create process log");return 0;}
 int pair[2]={-1,-1};
 if(interactive&&socketpair(AF_UNIX,SOCK_STREAM,0,pair)){close(fd);setmsg("Cannot open debugger channel");return 0;}
 pid_t parent=getpid(),p=fork();
 if(p==0){if((!supervised&&setpgid(0,0))||prctl(PR_SET_PDEATHSIG,SIGKILL)||getppid()!=parent)_exit(126);struct rlimit maxfile={32UL*1024*1024,32UL*1024*1024};setrlimit(RLIMIT_FSIZE,&maxfile);struct rlimit nocore={0,0};setrlimit(RLIMIT_CORE,&nocore);dup2(fd,STDOUT_FILENO);dup2(fd,STDERR_FILENO);close(fd);
  if(interactive){close(pair[0]);dup2(pair[1],STDIN_FILENO);close(pair[1]);}
  else{int in=open("/dev/null",O_RDONLY);if(in>=0){dup2(in,STDIN_FILENO);close(in);}}
  if(verify_active==ARD_VERIFY_PROFILE&&verify_phase==2&&verify_lang==1)setenv("GMON_OUT_PREFIX",gmon_prefix,1);
  execvp(argv[0],argv);_exit(127);}
 close(fd);if(interactive)close(pair[1]);if(p<0){if(interactive)close(pair[0]);setmsg("Process launch failed");return 0;}
 if(!supervised)setpgid(p,p);child=p;child_compiling=compile;debug_fd=pair[0];visible_log_size=0;run_started=monotonic();return 1;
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
int ard_ide_debug_inspect(int kind){
 if(!ard_ide_debugging()||debug_lua||debugger.state!=ARD_DBG_PAUSED){setmsg("Pause a native C/Pascal debuggee first");return 0;}
 int ok=kind==ARD_INSPECT_REGISTERS?debug_send("-data-list-register-names\n-data-list-register-values x\n"):kind==ARD_INSPECT_THREADS?debug_send("-thread-info\n"):0;
 if(ok)setmsg("Inspection requested");return ok;
}
int ard_ide_debug_memory(const char *expression){
 if(!ard_ide_debugging()||debug_lua||debugger.state!=ARD_DBG_PAUSED||!expression||!*expression){setmsg("Pause a native debuggee and enter an address");return 0;}
 char *q=ar_debug_quote(expression);if(!q)return 0;size_t n=strlen(q)+64;char *cmd=malloc(n);if(!cmd){free(q);return 0;}
 snprintf(cmd,n,"10-data-read-memory-bytes %s 64\n",q);int ok=debug_send(cmd);free(q);free(cmd);if(ok)setmsg("Memory read requested (64 bytes)");return ok;
}
static int send_breakpoint(const char *path,size_t line,int temp,const char *condition){
 size_t n=strlen(path)+32;char *loc=malloc(n);if(!loc)return 0;
 snprintf(loc,n,"%s:%zu",path,line);char *q=ar_debug_quote(loc);free(loc);if(!q)return 0;
 char *c=condition&&*condition&&!debug_lua?ar_debug_quote(condition):NULL;
 if(condition&&*condition&&!debug_lua&&!c){free(q);return 0;}
 n=strlen(q)+(c?strlen(c):0)+64;char *cmd=malloc(n);if(!cmd){free(q);free(c);return 0;}
 snprintf(cmd,n,"-break-insert %s%s%s%s%s%s\n",debug_lua?"":"-f ",temp?"-t ":"",c?"-c ":"",c?c:"",c?" ":"",q);
 int ok=debug_send(cmd);free(cmd);free(q);free(c);return ok;
}
int ard_ide_debug_breakpoint_live(const char *path,size_t line,const char *condition){
 if(!ard_ide_debugging()||debugger.state!=ARD_DBG_PAUSED||!path||!line||
    (debug_lua&&condition&&*condition)||bp_index(path,line)!=SIZE_MAX)return 0;
 char abs[PATH_MAX];if(!realpath(path,abs))return 0;
 if(!ar_debug_row_add(&debugger.breakpoints,"Breakpoint",condition?condition:"",abs,line))return 0;
 if(!send_breakpoint(abs,line,0,condition)){ar_debug_row_remove(&debugger.breakpoints,debugger.breakpoints.count-1);return 0;}
 debugger.revision++;return 1;
}
static int setup_inferior(void){
 inferior_fd=posix_openpt(O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC);
 if(inferior_fd<0)return 0;
 if(grantpt(inferior_fd)||unlockpt(inferior_fd)||!join(inferior_log,sizeof inferior_log,tmp,"inferior.log")){close(inferior_fd);inferior_fd=-1;return 0;}
 int fd=open(inferior_log,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);if(fd<0){close(inferior_fd);inferior_fd=-1;return 0;}close(fd);
 inferior_bytes=0;return 1;
}
static void pump_inferior(void){
 if(inferior_fd<0)return;
 char buf[4096];for(int i=0;i<64;i++){ssize_t n=read(inferior_fd,buf,sizeof buf);if(n<=0)break;
  size_t remaining=32UL*1024*1024-inferior_bytes,take=(size_t)n<remaining?(size_t)n:remaining;
  if(take){int fd=open(inferior_log,O_WRONLY|O_APPEND|O_CLOEXEC);if(fd>=0){ssize_t k=write(fd,buf,take);if(k>0)inferior_bytes+=(size_t)k;close(fd);}}
 }
}
static int launch_debugger(void){
 char *gdb[]={"gdb","--nx","--quiet","--interpreter=mi2",binary,NULL};
 char *lua[]={lua_exe,"--debug",child_source,NULL};
 ar_debug_model_reset(&debugger);debug_offset=0;debug_length=0;
 if(supervised&&!debug_lua){
  if(!setup_inferior()){setmsg("Cannot isolate native inferior output");return 0;}
  append_summary("\n===== Native debugger =====\n");struct stat st;if(!stat(logpath,&st))debug_offset=st.st_size;append_log=1;
 }
 int started=start_with_input(debug_lua?lua:gdb,0,1);append_log=0;if(!started)return 0;
 debugger.state=ARD_DBG_RUNNING;
 int ok=debug_lua||debug_send("-gdb-set mi-async on\n-gdb-set may-call-functions off\n-gdb-set confirm off\n");
 if(ok&&supervised&&!debug_lua){
  char *tty=ptsname(inferior_fd),*q=tty?ar_debug_quote(tty):NULL;char cmd[128];
  int n=q?snprintf(cmd,sizeof cmd,"-inferior-tty-set %s\n",q):-1;
  ok=n>0&&n<(int)sizeof cmd&&debug_send(cmd);free(q);
 }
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
 char **base=language==0?(native_rad?pasrad:pas):native_rad?crad:source_contains(child_source,"db_app.h")?dbgui:source_contains(child_source,"<kolibrios/syscall.h>")?gui:c;
 char *args[64];size_t ac=0;args[ac++]=base[0];
 if(verify_active==ARD_VERIFY_MEMORY){if(language==1){args[ac++]="-fsanitize=address,undefined";args[ac++]="-fno-omit-frame-pointer";args[ac++]="-fno-pie";args[ac++]="-no-pie";args[ac++]="-fno-sanitize-recover=all";}else{args[ac++]="-gh";args[ac++]="-gl";args[ac++]="-Cr";args[ac++]="-Co";args[ac++]="-Ci";}}
 if(verify_active==ARD_VERIFY_COVERAGE&&language==1)args[ac++]="--coverage";
 if(verify_active==ARD_VERIFY_PROFILE&&language==1)args[ac++]="-pg";
 for(size_t i=1;base[i];i++)args[ac++]=base[i];args[ac]=NULL;
 if(!verify_active)remember_run(child_source,run_after_compile==2?"Debugger":"Build / Run");
 if(!start(args,1))return COMPILER_LAUNCH_ERROR;
 setmsg("Compiling (Build > Compiler Messages)");return COMPILER_OK;
}
static int launch_lua(const char *path,int check){
 if(!ard_ide_tool_available(2)){setmsg("Lua runner missing; rebuild Studio");return 0;}
 char *argv[]={lua_exe,(char *)path,NULL};char *check_argv[]={lua_exe,"--check",(char *)path,NULL};run_after_compile=0;remember_run(path,check?"Syntax check":"Lua run");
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
 if(debug_lua){if(!realpath(path,child_source)){setmsg("Lua source not found");return 0;}remember_run(child_source,"Lua debugger");return launch_debugger();}

 run_after_compile=0;int keep=debug_profile;debug_profile=1;
 int result=compiler_compile_file(lang,path);debug_profile=keep;
 if(result!=COMPILER_OK)return 0;remember_run(child_source,"Native debugger");debug_line=line;run_after_compile=2;return 1;
}
static void coverage_clean(void){
 char pattern[PATH_MAX];glob_t g={0};const char *suffix[]={"program-*.gcno","program-*.gcda","gmon.*"};
 for(size_t i=0;i<3;i++){if(join(pattern,sizeof pattern,tmp,suffix[i])&&!glob(pattern,0,NULL,&g)){for(size_t j=0;j<g.gl_pathc;j++)unlink(g.gl_pathv[j]);}globfree(&g);memset(&g,0,sizeof g);}
}
static int verify_launch(void){
 verify_phase=2;append_log=verify_lang!=2;
 if(append_log)append_summary("\n===== Program execution =====\n");
 char *program=verify_lang==2?lua_exe:binary;
 char *normal[]={program,verify_lang==2?child_source:NULL,NULL};
 char *analysis[]={lua_exe,verify_active==ARD_VERIFY_TRACE?"--trace":"--analyze",child_source,NULL};
 char *valgrind[]={"valgrind","--leak-check=full","--show-leak-kinds=all","--track-origins=yes","--error-exitcode=99",program,verify_lang==2?child_source:NULL,NULL};
 char *suite[]={verify_exe,verify_suite,program,verify_lang==2?child_source:NULL,NULL};
 char **args=verify_active==ARD_VERIFY_TEST?suite:verify_active==ARD_VERIFY_VALGRIND?valgrind:verify_lang==2&&(verify_active==ARD_VERIFY_COVERAGE||verify_active==ARD_VERIFY_PROFILE||verify_active==ARD_VERIFY_TRACE)?analysis:normal;
 int ok=start(args,0);append_log=0;
 if(ok){if(verify_active==ARD_VERIFY_PROFILE&&verify_lang==1){
   char suffix[32];snprintf(suffix,sizeof suffix,".%ld",(long)child);size_t a=strlen(gmon_prefix),b=strlen(suffix);
   if(a+b<sizeof gmon_file){memcpy(gmon_file,gmon_prefix,a);memcpy(gmon_file+a,suffix,b+1);}else gmon_file[0]=0;
  }setmsg("Verification running (Build > Stop cancels)");}
 return ok;
}
static int verify_post(void){
 if(verify_lang!=1)return 0;verify_phase=3;append_log=1;int ok=0;
 if(verify_active==ARD_VERIFY_PROFILE){
  char *args[]={"gprof","-b",binary,gmon_file,NULL};append_summary("\n===== Function profile =====\n");ok=start(args,0);
 }else if(verify_active==ARD_VERIFY_COVERAGE){
  char pattern[PATH_MAX];glob_t g={0};if(join(pattern,sizeof pattern,tmp,"program-*.gcno")&&!glob(pattern,0,NULL,&g)){
   char **args=calloc(g.gl_pathc+4,sizeof *args);if(args){args[0]="gcov";args[1]="-b";args[2]="-t";for(size_t i=0;i<g.gl_pathc;i++)args[3+i]=g.gl_pathv[i];append_summary("\n===== Source line / branch coverage =====\n");ok=start(args,0);free(args);}
  }globfree(&g);
 }
 append_log=0;return ok;
}
int ard_ide_verify_file(int lang,const char *source,int mode,const char *suite){
 if(child>0||!source||!ard_ide_verify_available(lang,mode)){setmsg("Verification tool unavailable or process active");return 0;}
 char abs[PATH_MAX];if(!realpath(source,abs)){setmsg("Save a valid source file first");return 0;}
 if(mode==ARD_VERIFY_TEST&&(!suite||!realpath(suite,verify_suite))){setmsg("Test suite not found");return 0;}
 verify_active=mode;verify_lang=lang;verify_phase=1;verify_cancelled=0;run_after_compile=0;coverage_clean();
 ar_debug_model_reset(&debugger);remember_run(abs,verify_name(mode));
 int ok;if(lang==2){strcpy(child_source,abs);ok=verify_launch();}
 else {int keep=debug_profile;debug_profile=mode!=ARD_VERIFY_MEASURE;ok=compiler_compile_file(lang,abs)==COMPILER_OK;debug_profile=keep;if(ok)run_after_compile=3;}
 if(!ok){verify_active=0;verify_phase=0;snprintf(last_result,sizeof last_result,"Could not start");}
 return ok;
}
int ard_ide_running(void){return child>0;}
int ard_ide_stop(void){
 if(child<1)return 0;
 run_after_compile=0;verify_cancelled=1;
 /* User requested stop; kill only this IDE's private process group. */
 if(kill(supervised?child:-child,SIGKILL)&&errno!=ESRCH)return 0;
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
/* Display pages from the complete log on disk, not just its last 8 KiB. */
size_t ard_ide_log_page(size_t first,size_t rows,char *out,size_t cap){
 if(out&&cap)*out=0;FILE *f=fopen(logpath,"rb");if(!f)return 0;
 char *line=NULL;size_t allocated=0,index=0,used=0;ssize_t n;
 while((n=getline(&line,&allocated,f))>=0){
  if(out&&cap&&index>=first&&index-first<rows&&used+1<cap){
   size_t len=strcspn(line,"\r\n");if(len>76)len=76;if(len>cap-used-2)len=cap-used-2;
   for(size_t j=0;j<len;j++)out[used++]=line[j]=='\t'?' ':line[j];out[used++]='\n';out[used]=0;
  }index++;
 }free(line);fclose(f);return index;
}
static int source_location(const char *s,char *path,size_t cap,size_t *line){
 /* GCC diagnostics start with a path; sanitizer frames contain an absolute path. */
 const char *starts[2]={s,strchr(s,'/')};
 for(int i=0;i<2;i++){const char *a=starts[i];if(!a)continue;while(*a==' '||*a=='\t')a++;
  for(const char *p=a;*p;p++)if(*p==':'&&isdigit((unsigned char)p[1])){
   char *end;unsigned long l=strtoul(p+1,&end,10);if(!l||(*end!=':'&&*end!=' '&&*end!='\n'&&*end))continue;
   size_t n=(size_t)(p-a);if(!n||n>=PATH_MAX)continue;char candidate[PATH_MAX],resolved[PATH_MAX];memcpy(candidate,a,n);candidate[n]=0;
   struct stat st;if(realpath(candidate,resolved)&&!stat(resolved,&st)&&S_ISREG(st.st_mode)&&strlen(resolved)<cap){strcpy(path,resolved);*line=l;return 1;}
  }
 }return 0;
}
int ard_ide_log_source(size_t index,char *path,size_t cap,size_t *line){
 if(!path||!cap||!line)return 0;FILE *f=fopen(logpath,"rb");if(!f)return 0;
 char *buf=NULL;size_t allocated=0,i=0;char coverage[PATH_MAX]="";int ok=0;ssize_t n;
 while((n=getline(&buf,&allocated,f))>=0){
  char *header=strstr(buf,":Source:");if(header){header+=8;header[strcspn(header,"\r\n")]=0;if(!realpath(header,coverage))coverage[0]=0;}
  if(i++!=index)continue;
  ok=source_location(buf,path,cap,line);
  if(!ok&&*coverage){char *a=strchr(buf,':');if(a){char *end;unsigned long l=strtoul(a+1,&end,10);if(l&&*end==':'&&strlen(coverage)<cap){strcpy(path,coverage);*line=l;ok=1;}}}
  break;
 }free(buf);fclose(f);return ok;
}
int ard_ide_poll(void){
 if(child<1)return 0;pump_inferior();int changed=debug_pump();int status=0;struct rusage usage={0};pid_t p=wait4(child,&status,WNOHANG,&usage);if(p==0){
  struct stat st;if(stat(logpath,&st)==0&&st.st_size!=visible_log_size){visible_log_size=st.st_size;return 1;}return changed;
 }
 if(p<0&&errno==EINTR)return 0;
 int ok=p>0&&WIFEXITED(status)&&WEXITSTATUS(status)==0;
 int compile=child_compiling;child=-1;
 if(!compile&&(!verify_active||verify_phase==2)){
  last_wall=monotonic()-run_started;last_cpu=usage.ru_utime.tv_sec+usage.ru_utime.tv_usec/1e6+usage.ru_stime.tv_sec+usage.ru_stime.tv_usec/1e6;last_rss=usage.ru_maxrss;
 }
 if(p>0&&WIFSIGNALED(status))snprintf(last_result,sizeof last_result,"Signal %d (%s)",WTERMSIG(status),strsignal(WTERMSIG(status)));
 else if(p>0&&WIFEXITED(status))snprintf(last_result,sizeof last_result,"Exit %d",WEXITSTATUS(status));
 else snprintf(last_result,sizeof last_result,"Process status unavailable");if(debug_fd>=0){debug_pump();pump_inferior();close(debug_fd);debug_fd=-1;debugger.state=ARD_DBG_EXITED;debugger.revision++;}
 char tail[160];last_log(tail,sizeof tail);
 if(compile){
  int again=run_after_compile;run_after_compile=0;
  if(ok&&access(binary,X_OK)==0){
   
   if(again==3){if(verify_launch())return 1;verify_active=0;verify_phase=0;setmsg("Verification launch failed");return 1;}
   if(again==2){launch_debugger();return 1;}if(again==1&&launch_binary())return 1;
   setmsg("Build succeeded (Linux64 executable)");
  }else{snprintf(message,sizeof message,"Build failed: %.200s",tail[0]?tail:"compiler returned an error");}
  if(verify_active){verify_active=verify_phase=0;}
 }else if(verify_active){
  if(verify_phase==2&&!verify_cancelled&&ok&&verify_lang==1&&(verify_active==ARD_VERIFY_COVERAGE||verify_active==ARD_VERIFY_PROFILE)){
   if(verify_post())return 1;ok=0;snprintf(last_result,sizeof last_result,"Analysis tool could not start");
  }
  char summary[512];snprintf(summary,sizeof summary,"\n===== Verification summary =====\n%s: %s%s | %s\nWall %.3f s | CPU %.3f s | Peak RSS %ld KiB\n",verify_name(verify_active),verify_cancelled?"CANCELLED":ok?"COMPLETE":"FAILED",verify_active==ARD_VERIFY_TEST&&ok?" (all cases passed)":"",last_result,last_wall,last_cpu,last_rss);
  append_summary(summary);snprintf(message,sizeof message,"%s: %s | %.3f s | RSS %ld KiB",verify_name(verify_active),verify_cancelled?"Cancelled":ok?"Complete":"Failed",last_wall,last_rss);
  verify_active=verify_phase=0;
 }else{
  if(p>0&&WIFSIGNALED(status))snprintf(message,sizeof message,"Program failed: %.100s",last_result);else snprintf(message,sizeof message,"%s%s%.180s",ok?"Program finished":"Program failed",tail[0]?": ":"",tail);
 }
 return 1;
}
void ard_ide_debug_project_clear(void){
 ar_debug_list_clear(&debugger.breakpoints);ar_debug_list_clear(&debugger.watches);
}
int ard_ide_debug_project_save(ArtDb *db,void *context){
 (void)context;
 if(!art_sql_exec(db,"CREATE TABLE IF NOT EXISTS ide_breakpoint(path TEXT NOT NULL,line INTEGER NOT NULL CHECK(line>0),condition TEXT NOT NULL,PRIMARY KEY(path,line));CREATE TABLE IF NOT EXISTS ide_watch(expression TEXT PRIMARY KEY NOT NULL,ordinal INTEGER NOT NULL);DELETE FROM ide_breakpoint;DELETE FROM ide_watch"))return 0;
 ArtStmt *st=NULL;
 for(size_t i=0;i<debugger.breakpoints.count;i++){ArDebugRow *r=debugger.breakpoints.rows+i;
  if(r->line>INT_MAX||!art_sql_prepare(db,"INSERT INTO ide_breakpoint VALUES(?,?,?)",&st))return 0;
  int ok=art_sql_text(st,1,r->path)&&art_sql_int(st,2,(int)r->line)&&art_sql_text(st,3,r->value)&&art_sql_step(st)==ARTSQL_DONE;art_sql_finish(st);st=NULL;if(!ok)return 0;
 }
 for(size_t i=0;i<debugger.watches.count;i++){if(i>INT_MAX||!art_sql_prepare(db,"INSERT INTO ide_watch VALUES(?,?)",&st))return 0;
  int ok=art_sql_text(st,1,debugger.watches.rows[i].name)&&art_sql_int(st,2,(int)i)&&art_sql_step(st)==ARTSQL_DONE;art_sql_finish(st);st=NULL;if(!ok)return 0;
 }
 return 1;
}
int ard_ide_debug_project_load(const char *path){
 if(ard_ide_running())return 0;ArtDb *db=NULL;ArtStmt *st=NULL;ArDebugList b={0},w={0};int ok=0,rc;
 if(!art_sql_open(path,0,&db))goto end;
 if(!art_sql_prepare(db,"SELECT count(*) FROM sqlite_master WHERE type='table' AND name IN ('ide_breakpoint','ide_watch')",&st)||art_sql_step(st)!=ARTSQL_ROW)goto end;
 int count=art_sql_col_int(st,0);art_sql_finish(st);st=NULL;if(!count){ok=1;goto end;}if(count!=2)goto end;
 if(!art_sql_prepare(db,"SELECT path,line,condition FROM ide_breakpoint ORDER BY path,line",&st))goto end;
 while((rc=art_sql_step(st))==ARTSQL_ROW){const char *file=art_sql_col_text(st,0),*cond=art_sql_col_text(st,2);int line=art_sql_col_int(st,1);
  if(!file||!*file||line<=0||!cond||!ar_debug_row_add(&b,"Breakpoint",cond,file,(size_t)line))goto end;}
 if(rc!=ARTSQL_DONE)goto end;art_sql_finish(st);st=NULL;
 if(!art_sql_prepare(db,"SELECT expression FROM ide_watch ORDER BY ordinal",&st))goto end;
 while((rc=art_sql_step(st))==ARTSQL_ROW){const char *expr=art_sql_col_text(st,0);if(!expr||!*expr||!ar_debug_row_add(&w,expr,"Not evaluated","",watch_token++))goto end;}
 ok=rc==ARTSQL_DONE;
end:
 art_sql_finish(st);art_sql_close(db);
 if(ok){ard_ide_debug_project_clear();debugger.breakpoints=b;debugger.watches=w;}else{ar_debug_list_clear(&b);ar_debug_list_clear(&w);}return ok;
}
static void report_rows(FILE *f,const char *title,const ArDebugList *rows){
 fprintf(f,"\n[%s]\n",title);for(size_t i=0;i<rows->count;i++){const ArDebugRow *r=rows->rows+i;fprintf(f,"%s: %s",r->name,r->value);if(*r->path)fprintf(f," | %s:%zu",r->path,r->line);fputc('\n',f);}
}
int ard_ide_debug_report(const char *path){
 if(!path||!*path){setmsg("Choose a new report file");return 0;}
 int fd=open(path,O_CREAT|O_EXCL|O_WRONLY,0600);if(fd<0){setmsg("Cannot create report (existing files protected)");return 0;}
 FILE *f=fdopen(fd,"w");if(!f){close(fd);unlink(path);return 0;}
 fprintf(f,"Arderius IDE diagnostic evidence (review before sharing)\nMode: %s\nSource: %s\nResult: %s\nElapsed %.3f s | CPU %.3f s | Peak RSS %ld KiB\nDebugger state: %d\nStop reason: %s\nLocation: %s:%zu\n",last_mode,last_source,last_result,last_wall,last_cpu,last_rss,debugger.state,debugger.reason?debugger.reason:"",debugger.path?debugger.path:"",debugger.line);
 if(debugger.exit_known)fprintf(f,"Debuggee exit: %d\n",debugger.exit_code);
 report_rows(f,"Locals",&debugger.locals);report_rows(f,"Watches",&debugger.watches);report_rows(f,"Stack",&debugger.stack);report_rows(f,"Breakpoints",&debugger.breakpoints);report_rows(f,"Stop trace",&debugger.trace);report_rows(f,"Memory",&debugger.memory);report_rows(f,"Registers",&debugger.registers);report_rows(f,"Threads",&debugger.threads);
 fputs("\n[Process output: compiler, runtime and analysis evidence]\n",f);
 FILE *in=fopen(logpath,"rb");int ok=1;if(in){char b[8192];size_t n;while((n=fread(b,1,sizeof b,in))>0)if(fwrite(b,1,n,f)!=n){ok=0;break;}if(ferror(in))ok=0;fclose(in);}
 if(inferior_log[0]){fputs("\n[Native inferior output (not MI records)]\n",f);FILE *in2=fopen(inferior_log,"rb");if(in2){char b[8192];size_t n;while((n=fread(b,1,sizeof b,in2))>0)if(fwrite(b,1,n,f)!=n){ok=0;break;}if(ferror(in2))ok=0;fclose(in2);}if(inferior_bytes>=32UL*1024*1024)fputs("\n[Inferior log limit reached]\n",f);}
 fputs("\n[Review]\nExplain the observed failure using this evidence; suggest a minimal fix and a regression test. Verify rather than assume. Source contents are not automatically included.\n",f);
 if(ferror(f))ok=0;if(fclose(f))ok=0;if(!ok)unlink(path);setmsg(ok?"Diagnostic report saved; review before sharing":"Cannot write report");return ok;
}
void ard_ide_shutdown(void){
 if(child>0){kill(supervised?child:-child,SIGKILL);while(waitpid(child,NULL,0)<0&&errno==EINTR){}child=-1;}
 if(debug_fd>=0){close(debug_fd);debug_fd=-1;}
 if(inferior_fd>=0){close(inferior_fd);inferior_fd=-1;}
 ar_debug_model_clear(&debugger);free(debug_input);debug_input=NULL;debug_length=debug_capacity=0;
 if(tmp[0]){coverage_clean();unlink(binary);unlink(logpath);if(inferior_log[0])unlink(inferior_log);if(lua_temp[0])unlink(lua_temp);/* FPC object/unit files are inside the private temp directory. */
  /* Keep only if compiler produced additional artifacts; never recursively delete user paths. */
  rmdir(tmp);}
}
/* Linux-native compiler discovery uses PATH, not Kolibri KEX headers. */
void ard_tools_report(char *s,size_t n,int refresh){
 (void)refresh;snprintf(s,n,"FPC:%s GCC:%s SQL:%s Lua:%s GDB:%s",ard_ide_tool_available(0)?"OK":"-",ard_ide_tool_available(1)?"OK":"-",art_sql_ready()?"OK":"-",ard_ide_tool_available(2)?LUA_RELEASE:"-",ard_ide_debug_available()?"OK":"-");
}
