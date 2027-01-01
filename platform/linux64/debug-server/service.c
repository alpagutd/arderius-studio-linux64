#define _GNU_SOURCE
#include "../jobs/job.h"
#include "../ide_host.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* One session per claimed debug job. The private FIFO carries only typed,
 * atomic requests, never a shell command, PID, or arbitrary MI command. */
enum { D_VERSION=1, D_CONTINUE=1,D_STEP,D_NEXT,D_FINISH,D_PAUSE,D_LOCALS,D_STACK,
       D_WATCH,D_FRAME,D_BREAK,D_REGISTERS,D_THREADS,D_MEMORY,D_REPORT,D_END };
typedef struct {uint64_t nonce;int version,op,number;char arg[2048];} Request;
typedef struct {uint64_t nonce;int version,accepted;char message[256],file[80];} Reply;
_Static_assert(sizeof(Request)<=4096,"Requests must fit Linux PIPE_BUF");
static volatile sig_atomic_t ending;
static void end_signal(int n){(void)n;ending=1;}
static int64_t clock_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static const char *nonnull(const char *s){return s?s:"";}
static int safe_fd(int fd,int fifo){
    struct stat st;return fd>=0&&!fstat(fd,&st)&&st.st_uid==getuid()&&!(st.st_mode&077)&&
        (fifo?S_ISFIFO(st.st_mode):S_ISREG(st.st_mode)&&st.st_nlink==1);
}
static int open_owned(int dir,const char *name,int flags,int fifo){
    int fd=openat(dir,name,flags|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(!safe_fd(fd,fifo)){if(fd>=0)close(fd);return -1;}return fd;
}
static int write_all(int fd,const void *buf,size_t n){
    const char *p=buf;while(n){ssize_t k=write(fd,p,n);if(k<0&&errno==EINTR)continue;if(k<=0)return 0;p+=k;n-=(size_t)k;}return 1;
}
static int read_all(int fd,void *buf,size_t n){
    char *p=buf;while(n){ssize_t k=read(fd,p,n);if(k<0&&errno==EINTR)continue;if(k<=0)return 0;p+=k;n-=(size_t)k;}return 1;
}
static int create_private(int dir,const char *name){
    return openat(dir,name,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
}
static int replace(int dir,const char *tmp,const char *name,const void *buf,size_t n){
    int fd=create_private(dir,tmp);if(fd<0)return 0;
    int ok=write_all(fd,buf,n);if(close(fd))ok=0;
    if(ok&&!renameat(dir,tmp,dir,name))return 1;
    unlinkat(dir,tmp,0);return 0;
}
static void field(FILE *f,const char *key,const char *s){fprintf(f,",\"%s\":",key);job_json_file(f,nonnull(s));}
static void preview_field(FILE *f,const char *key,const char *s,int *truncated){
    char buf[1025];s=nonnull(s);size_t n=strlen(s);if(n>sizeof buf-1){n=sizeof buf-1;*truncated=1;}memcpy(buf,s,n);buf[n]=0;field(f,key,buf);
}
static void rows(FILE *f,const char *key,const ArDebugList *l,int tail,int *truncated){
    const size_t limit=128;size_t end=l->count,first=0;
    if(end>limit){*truncated=1;if(tail)first=end-limit;else end=limit;}
    fprintf(f,",\"%s_count\":%zu,\"%s\":[",key,l->count,key);
    for(size_t i=first;i<end;i++){const ArDebugRow *r=&l->rows[i];
        fprintf(f,"%s{\"index\":%zu,\"line\":%zu",i==first?"":",",i,r->line);
        preview_field(f,"name",r->name,truncated);preview_field(f,"value",r->value,truncated);preview_field(f,"path",r->path,truncated);fputc('}',f);
    }fputc(']',f);
}
static int snapshot(int dir,const char *source,const char *lang,const char *phase,int active,int resuming,const char *message){
    int fd=create_private(dir,".status.tmp");if(fd<0)return 0;
    FILE *f=fdopen(fd,"w");if(!f){close(fd);unlinkat(dir,".status.tmp",0);return 0;}
    const ArDebugModel *m=ard_ide_debug_model();int truncated=0;
    const char *state=phase?phase:resuming?"resuming":m->state==ARD_DBG_PAUSED?"paused":m->state==ARD_DBG_RUNNING?"running":m->state==ARD_DBG_EXITED?"exited":"compiling";
    fprintf(f,"{\"schema\":1,\"active\":%s",active?"true":"false");
    field(f,"state",state);field(f,"language",lang);field(f,"source",source);field(f,"message",message?message:ard_ide_build_message());
    field(f,"path",m->path);field(f,"function",m->function);field(f,"reason",m->reason);
    fprintf(f,",\"line\":%zu,\"revision\":%zu,\"stop_revision\":%zu,\"selected_frame\":%zu,\"exit_code\":",m->line,m->revision,m->stop_revision,m->selected_frame);
    if(m->exit_known)fprintf(f,"%d",m->exit_code);else fputs("null",f);
    rows(f,"locals",&m->locals,0,&truncated);rows(f,"watches",&m->watches,0,&truncated);rows(f,"stack",&m->stack,0,&truncated);
    rows(f,"breakpoints",&m->breakpoints,0,&truncated);rows(f,"trace",&m->trace,1,&truncated);
    rows(f,"memory",&m->memory,0,&truncated);rows(f,"registers",&m->registers,0,&truncated);rows(f,"threads",&m->threads,0,&truncated);
    fprintf(f,",\"preview_truncated\":%s}\n",truncated?"true":"false");
    int ok=!ferror(f);if(fclose(f))ok=0;if(ok&&!renameat(dir,".status.tmp",dir,"status.json"))return 1;
    unlinkat(dir,".status.tmp",0);return 0;
}
static int report(const char *directory,const char *name){
    char path[JPATH];int n=snprintf(path,sizeof path,"%s/%s",directory,name);
    return n>0&&n<(int)sizeof path&&ard_ide_debug_report(path);
}
static void reply_message(Reply *r,const char *s){snprintf(r->message,sizeof r->message,"%s",s);}
static int resume_op(int op){return op>=D_CONTINUE&&op<=D_FINISH;}
static void dispatch(const Request *q,Reply *r,const char *source,const char *directory,int resuming,int *stop_requested){
    r->version=D_VERSION;r->nonce=q->nonce;
    if(q->version!=D_VERSION||!q->nonce||!memchr(q->arg,0,sizeof q->arg)||q->number<0||
       (*q->arg&&!job_text(q->arg,sizeof q->arg))){reply_message(r,"Invalid request");return;}
    if(*stop_requested){reply_message(r,"Session is ending");return;}
    if(q->op==D_END){*stop_requested=1;r->accepted=1;reply_message(r,"End requested");return;}
    if(q->op==D_REPORT){
        snprintf(r->file,sizeof r->file,"report-%016llx.txt",(unsigned long long)q->nonce);
        r->accepted=report(directory,r->file);if(!r->accepted)r->file[0]=0;
        reply_message(r,r->accepted?"Report saved; review before sharing":"Report export failed");return;
    }
    if(resuming){reply_message(r,"Wait for the previous execution request");return;}
    switch(q->op){
    case D_CONTINUE:r->accepted=ard_ide_debug_command(ARD_DEBUG_CONTINUE);break;
    case D_STEP:r->accepted=ard_ide_debug_command(ARD_DEBUG_STEP);break;
    case D_NEXT:r->accepted=ard_ide_debug_command(ARD_DEBUG_NEXT);break;
    case D_FINISH:r->accepted=ard_ide_debug_command(ARD_DEBUG_FINISH);break;
    case D_PAUSE:r->accepted=ard_ide_debug_command(ARD_DEBUG_INTERRUPT);break;
    case D_LOCALS:r->accepted=ard_ide_debug_command(ARD_DEBUG_LOCALS);break;
    case D_STACK:r->accepted=ard_ide_debug_command(ARD_DEBUG_STACK);break;
    case D_WATCH:if(*q->arg)r->accepted=ard_ide_watch_add(q->arg);break;
    case D_FRAME:r->accepted=ard_ide_debug_select_frame((size_t)q->number);break;
    case D_BREAK:if(q->number>0)r->accepted=ard_ide_debug_breakpoint_live(source,(size_t)q->number,q->arg);break;
    case D_REGISTERS:r->accepted=ard_ide_debug_inspect(ARD_INSPECT_REGISTERS);break;
    case D_THREADS:r->accepted=ard_ide_debug_inspect(ARD_INSPECT_THREADS);break;
    case D_MEMORY:r->accepted=ard_ide_debug_memory(q->arg);break;
    default:reply_message(r,"Unsupported debugger operation");return;
    }
    reply_message(r,r->accepted?"Accepted by debugger; poll status for observed results":"Operation unavailable in the current debugger state");
}
static int language(const char *s){return !strcmp(s,"pascal")?0:!strcmp(s,"c")?1:!strcmp(s,"lua")?2:-1;}
static int serve(const char *lang,const char *input,const char *directory,int initial_line){
    int l=language(lang);char source[JPATH],actual[JPATH];
    if(l<0||!realpath(input,source)){fputs("Invalid debug source or language\n",stderr);return 2;}
    struct stat st;if(stat(source,&st)||!S_ISREG(st.st_mode)){fputs("Debug input must be a saved regular source\n",stderr);return 2;}
    int dir=job_open_root(directory);
    if(dir<0||!job_fd_path(dir,actual,sizeof actual)){if(dir>=0)close(dir);return 2;}
    int lock=create_private(dir,"session.lock");
    if(lock<0){close(dir);fputs("Debug session already exists\n",stderr);return 2;}
    close(lock);
    int control=create_private(dir,"control.lock");
    if(control<0||mkfifoat(dir,"debug.in",0600)){if(control>=0)close(control);close(dir);return 2;}close(control);
    int fifo=open_owned(dir,"debug.in",O_RDWR,1);
    if(fifo<0){unlinkat(dir,"debug.in",0);close(dir);return 2;}
    struct sigaction sa={.sa_handler=end_signal};sigemptyset(&sa.sa_mask);sigaction(SIGTERM,&sa,NULL);sigaction(SIGINT,&sa,NULL);signal(SIGPIPE,SIG_IGN);
    setenv("TMPDIR",actual,1);ard_ide_debug_supervised();
    int init=ard_ide_host_init(NULL),started=init&&ard_ide_debug_file(l,source,(size_t)initial_line),rc=125,request_end=0,resuming=0;
    int64_t deadline=0;size_t resume_stop=0;char failure[256]="";
    const char *phase=started?NULL:"failed";
    if(!snapshot(dir,source,lang,phase,started,0,NULL)){request_end=1;phase="failed";}
    while(started&&ard_ide_running()){
        if(ending)request_end=1;
        int changed=ard_ide_poll();const ArDebugModel *m=ard_ide_debug_model();
        if(resuming&&(m->state!=ARD_DBG_PAUSED||m->stop_revision!=resume_stop||
           (changed&&!strncmp(ard_ide_build_message(),"Debugger: ^error",16)))){resuming=0;changed=1;}
        if(!ard_ide_running())break;
        if(!request_end&&!deadline&&l!=2&&!m->trace.count&&changed&&!strncmp(ard_ide_build_message(),"Debugger: ^error",16)){
            snprintf(failure,sizeof failure,"%s",ard_ide_build_message());
            ard_ide_debug_command(ARD_DEBUG_EXIT);deadline=clock_ms()+1000;
        }
        if(!request_end&&!deadline&&m->state==ARD_DBG_EXITED){
            /* GDB stays alive after its inferior exits. Lua normally exits itself. */
            if(l!=2)ard_ide_debug_command(ARD_DEBUG_EXIT);
            deadline=clock_ms()+1000;
        }
        if(request_end&&!deadline){if(ard_ide_debugging())ard_ide_debug_command(ARD_DEBUG_EXIT);else ard_ide_stop();deadline=clock_ms()+1000;}
        if(deadline&&clock_ms()>=deadline){ard_ide_stop();break;}
        if(changed&&!snapshot(dir,source,lang,request_end?"ending":NULL,1,resuming,NULL)){request_end=1;}
        struct pollfd p={.fd=fifo,.events=POLLIN};
        if(poll(&p,1,50)>0&&(p.revents&POLLIN)){
            Request q;ssize_t n=read(fifo,&q,sizeof q);
            if(n==(ssize_t)sizeof q){
                Reply r={0};if(deadline){r.version=D_VERSION;r.nonce=q.nonce;reply_message(&r,"Session is ending");}
                else dispatch(&q,&r,source,actual,resuming,&request_end);
                if(r.accepted&&resume_op(q.op)){resuming=1;resume_stop=m->stop_revision;}
                if(!snapshot(dir,source,lang,request_end?"ending":NULL,1,resuming,NULL)){r.accepted=0;reply_message(&r,"Snapshot failed; action outcome may be unknown");request_end=1;}
                if(!replace(dir,".reply.tmp","reply.bin",&r,sizeof r)){request_end=1;}
            }
        }
    }
    /* Reap a just-terminated process before exporting; never infer program
     * success from the debugger process exit status. */
    if(ard_ide_running()){ard_ide_stop();int64_t until=clock_ms()+400;while(ard_ide_running()&&clock_ms()<until){ard_ide_poll();usleep(10000);}}
    const ArDebugModel *m=ard_ide_debug_model();
    if(request_end||ending){phase="stopped";rc=130;}
    else if(started&&m->exit_known){phase="exited";rc=m->exit_code;}
    else{phase="failed";rc=125;}
    char final_message[256];snprintf(final_message,sizeof final_message,"%s",*failure?failure:ard_ide_build_message());
    if(init){
        if(!report(actual,"report.txt")){fputs("Final report export failed\n",stderr);if(!rc)rc=126;}
        /* Save actual final model, not the cleared shutdown model. */
        if(!snapshot(dir,source,lang,phase,0,0,final_message)&&!rc)rc=126;
        ard_ide_shutdown();
    }else snapshot(dir,source,lang,"failed",0,0,NULL);
    close(fifo);unlinkat(dir,"debug.in",0);close(dir);
    printf("Debug session %s (exit %d)\n",phase,rc);return rc;
}
static int show_status(int dir){
    int fd=open_owned(dir,"status.json",O_RDONLY,0);if(fd<0){fputs("Debug status not available yet\n",stderr);return 1;}
    struct stat st;if(fstat(fd,&st)||st.st_size<1||st.st_size>32*1024*1024){close(fd);return 1;}
    char buf[8192];ssize_t n;int ok=1;while((n=read(fd,buf,sizeof buf))>0)if(!write_all(STDOUT_FILENO,buf,(size_t)n)){ok=0;break;}if(n<0)ok=0;close(fd);return ok?0:1;
}
static int nonce(uint64_t *out){
    for(;;){ssize_t n=getrandom(out,sizeof *out,0);if(n==(ssize_t)sizeof *out&&*out)return 1;if(n<0&&errno==EINTR)continue;return 0;}
}
static int send_request(int dir,Request *q){
    int lock=open_owned(dir,"control.lock",O_RDWR,0);
    if(lock<0||flock(lock,LOCK_EX|LOCK_NB)){if(lock>=0)close(lock);fputs("Another debugger client is active, or session is not ready\n",stderr);return 1;}
    q->version=D_VERSION;if(!nonce(&q->nonce)){close(lock);return 1;}
    signal(SIGPIPE,SIG_IGN);int fd=open_owned(dir,"debug.in",O_WRONLY,1);
    if(fd<0){close(lock);fputs("Debug session is not active\n",stderr);return 1;}
    ssize_t n;do{n=write(fd,q,sizeof *q);}while(n<0&&errno==EINTR);close(fd);
    if(n!=(ssize_t)sizeof *q){close(lock);fputs("Request not delivered\n",stderr);return 1;}
    int64_t until=clock_ms()+4000;Reply r={0};
    while(clock_ms()<until){
        fd=open_owned(dir,"reply.bin",O_RDONLY,0);
        if(fd>=0){int ok=read_all(fd,&r,sizeof r);close(fd);
            if(ok&&r.version==D_VERSION&&r.nonce==q->nonce&&memchr(r.message,0,sizeof r.message)&&memchr(r.file,0,sizeof r.file)){
                printf("{\"schema\":1,\"accepted\":%s,\"message\":",r.accepted?"true":"false");job_json(r.message);fputs(",\"file\":",stdout);job_json(r.file);puts("}");close(lock);return r.accepted?0:1;
            }
        }usleep(25000);
    }
    close(lock);fputs("No reply; request outcome unknown. Inspect status before retrying.\n",stderr);return 1;
}
static int usage(void){
    fputs("Usage: arderius-debug [--root ROOT] RESULT_DIR status|continue|step|next|finish|pause|locals|stack|watch EXPR|frame N|break LINE [CONDITION]|registers|threads|memory EXPR|report|end\n"
          "Internal worker: arderius-debug serve c|pascal|lua INPUT PRIVATE_RESULT_DIR [INITIAL_LINE]\n",stderr);return 2;
}
int main(int argc,char **argv){
    if(!getuid()||getuid()!=geteuid()||getgid()!=getegid())return 2;umask(077);
    if((argc==5||argc==6)&&!strcmp(argv[1],"serve")){int line=1;if(argc==6&&!job_number(argv[5],1,INT_MAX,&line))return usage();return serve(argv[2],argv[3],argv[4],line);}
    const char *base=NULL;int i=1;
    if(argc>3&&!strcmp(argv[i],"--root")){base=argv[i+1];i+=2;}
    if(argc-i<2)return usage();
    char root[JPATH];const char *session=argv[i++],*cmd=argv[i++];
    if(!job_root(root,base)||!job_name(session)||strncmp(session,"job-",4))return usage();
    int fd=job_open_root(root);if(fd<0)return 1;
    int jobs=openat(fd,"jobs",O_DIRECTORY|O_RDONLY|O_CLOEXEC|O_NOFOLLOW);close(fd);
    if(!job_private_dir(jobs)){if(jobs>=0)close(jobs);return 1;}
    int dir=openat(jobs,session,O_DIRECTORY|O_RDONLY|O_CLOEXEC|O_NOFOLLOW);close(jobs);
    if(!job_private_dir(dir)){if(dir>=0)close(dir);fputs("Private job result not found\n",stderr);return 1;}
    int n=argc-i;if(!strcmp(cmd,"status")&&n==0){int rc=show_status(dir);close(dir);return rc;}
    static const char *names[]={"","continue","step","next","finish","pause","locals","stack","watch","frame","break","registers","threads","memory","report","end"};
    Request q={0};for(int j=1;j<=D_END;j++)if(!strcmp(cmd,names[j]))q.op=j;
    int ok=q.op!=0;
    if(q.op==D_FRAME||q.op==D_BREAK){ok=n>=1&&n<=(q.op==D_BREAK?2:1)&&job_number(argv[i],q.op==D_BREAK?1:0,INT_MAX,&q.number);if(ok){i++;n--;}}
    if(ok&&(q.op==D_WATCH||q.op==D_MEMORY||(q.op==D_BREAK&&n==1))){ok=n==1&&job_text(argv[i],strlen(argv[i])+1)&&strlen(argv[i])<sizeof q.arg;if(ok){strcpy(q.arg,argv[i]);n--;}}
    if(!ok||n){close(dir);return usage();}
    int rc=send_request(dir,&q);close(dir);return rc;
}
