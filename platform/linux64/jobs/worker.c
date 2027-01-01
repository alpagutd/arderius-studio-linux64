#define _GNU_SOURCE
#include "job.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static volatile sig_atomic_t stop;
static void stopping(int sig){(void)sig;stop=1;}
static int64_t ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static int cap(int64_t n){return n>INT_MAX?INT_MAX:n<0?0:(int)n;}
static int64_t cpu(struct timeval t){return (int64_t)t.tv_sec*1000+t.tv_usec/1000;}
typedef struct {const char *socket; JobPolicy p; JobRequest r; int ws,log; int64_t start,heartbeat,written; int disk_error,debug_job;} Work;
static void detail(Work *w,const char *s){snprintf(w->r.detail,sizeof w->r.detail,"%s",s);}
static int heart(Work *w){
    JobRequest q={.version=JVERSION,.op=J_HEART,.id=w->r.id};JobReply r;
    strcpy(q.token,w->r.token);
    if(!job_call(w->socket,&q,&r)||!r.ok||r.count!=1){detail(w,"Worker lease unavailable");return 125;}
    w->heartbeat=ms();
    if(r.jobs[0].cancel){detail(w,"Cancelled by user");return 130;}return 0;
}
static void logging(Work *w,const char *s,size_t n){
    int64_t left=(int64_t)w->p.log_mib*1024*1024-w->written;
    size_t take=left>0?(size_t)left:0;if(take>n)take=n;
    if(take<n)w->r.truncated=1;
    size_t at=0;while(at<take&&!w->disk_error){ssize_t k=write(w->log,s+at,take-at);if(k<0&&errno==EINTR)continue;if(k<=0){w->disk_error=1;w->r.truncated=1;break;}at+=(size_t)k;}
    w->written+=at;
}
static int check(Work *w){
    if(stop){detail(w,"Worker stopped");return 130;}
    if(ms()-w->start>=(int64_t)w->p.wall_sec*1000){detail(w,"Wall time limit exceeded");return 124;}
    if(ms()-w->heartbeat>=1000)return heart(w);
    return 0;
}
static int command(Work *w,char *const argv[]){
    int result=check(w);if(result)return result;
    int p[2];if(pipe2(p,O_CLOEXEC))return 126;
    pid_t parent=getpid(),pid=fork();
    if(pid==0){
        if(setpgid(0,0)||prctl(PR_SET_PDEATHSIG,w->debug_job?SIGTERM:SIGKILL)||getppid()!=parent||fchdir(w->ws))_exit(126);
        close(p[0]);if(dup2(p[1],STDOUT_FILENO)<0||dup2(p[1],STDERR_FILENO)<0)_exit(126);close(p[1]);
        int null=open("/dev/null",O_RDONLY);if(null<0||dup2(null,STDIN_FILENO)<0)_exit(126);if(null!=STDIN_FILENO)close(null);
        if(w->p.cpu_sec){struct rlimit l={(rlim_t)w->p.cpu_sec,(rlim_t)w->p.cpu_sec+1};if(setrlimit(RLIMIT_CPU,&l))_exit(126);}
        if(w->p.mem_mib){rlim_t n=(rlim_t)w->p.mem_mib*1024*1024;struct rlimit l={n,n};if(setrlimit(RLIMIT_AS,&l))_exit(126);}
        struct rlimit core={0,0};if(setrlimit(RLIMIT_CORE,&core))_exit(126);
        execvp(argv[0],argv);dprintf(STDERR_FILENO,"Cannot execute %s: %s\n",argv[0],strerror(errno));_exit(127);
    }
    close(p[1]);if(pid<0){close(p[0]);return 126;}
    (void)setpgid(pid,pid);
    int opts=fcntl(p[0],F_GETFL);if(opts<0||fcntl(p[0],F_SETFL,opts|O_NONBLOCK)<0)result=126;
    int status=0,done=0;struct rusage usage={0};char buf[8192];
    while(!done&&!result){
        /* Limit per-iteration drainage so continuous output cannot starve cancellation. */
        for(int i=0;i<32;i++){ssize_t n=read(p[0],buf,sizeof buf);if(n<=0)break;logging(w,buf,(size_t)n);}
        siginfo_t info={0};int r=waitid(P_PID,pid,&info,WEXITED|WNOHANG|WNOWAIT);if(!r&&info.si_pid==pid){done=1;break;}if(r<0&&errno!=EINTR){result=126;break;}
        result=check(w);if(result)break;
        struct pollfd f={.fd=p[0],.events=POLLIN};if(poll(&f,1,100)>0&&(f.revents&POLLHUP)&&!(f.revents&POLLIN))usleep(20000);
    }
    /* Give the debug service time to close GDB and preserve its evidence. */
    if(!done&&result&&w->debug_job){kill(pid,SIGTERM);int64_t until=ms()+2000;
        while(ms()<until){
            for(int i=0;i<32;i++){ssize_t n=read(p[0],buf,sizeof buf);if(n<=0)break;logging(w,buf,(size_t)n);}
            siginfo_t info={0};if(!waitid(P_PID,pid,&info,WEXITED|WNOHANG|WNOWAIT)&&info.si_pid==pid){done=1;break;}
            usleep(20000);
        }
    }
    /* Best effort group cleanup, including descendants holding stdout open. */
    /* The child is not reaped yet, so its process group ID cannot be reused. */
    kill(-pid,SIGKILL);if(!done)kill(pid,SIGKILL);
    pid_t waited;do{waited=wait4(pid,&status,0,&usage);}while(waited<0&&errno==EINTR);
    if(waited!=pid&&!result)result=126;
    for(int i=0;i<256;i++){ssize_t n=read(p[0],buf,sizeof buf);if(n<=0)break;logging(w,buf,(size_t)n);}close(p[0]);
    w->r.cpu_ms=cap((int64_t)w->r.cpu_ms+cpu(usage.ru_utime)+cpu(usage.ru_stime));
    if(usage.ru_maxrss>w->r.rss_kib)w->r.rss_kib=cap(usage.ru_maxrss);
    if(result)return result;
    if(WIFEXITED(status))return WEXITSTATUS(status);
    if(WIFSIGNALED(status))return 128+WTERMSIG(status);
    return 126;
}
static int adjacent(char *path,const char *name){
    ssize_t n=readlink("/proc/self/exe",path,JPATH-1);if(n<=0||n>=JPATH-1)return 0;
    path[n]=0;char *s=strrchr(path,'/');if(!s||strlen(name)>=JPATH-(size_t)(s+1-path))return 0;strcpy(s+1,name);return 1;
}
static int join(char *out,size_t size,const char *a,const char *b){int n=snprintf(out,size,"%s/%s",a,b);return n>0&&(size_t)n<size;}
static int execute(Work *w,const Job *j,int root,int jobs){
    char expected[64],path[JPATH],input[JPATH+2],program[JPATH],pdf[JPATH],helper[JPATH],fe[JPATH+4],fu[JPATH+4],fo[JPATH+4];
    snprintf(expected,sizeof expected,"job-%d-%.12s",j->id,j->token);
    if(strcmp(expected,j->result)||!job_name(j->workspace)||!job_path(j->input)){detail(w,"Invalid claimed job");return 126;}
    w->ws=job_open_workspace(root,j->workspace);if(w->ws<0){detail(w,"Workspace unavailable");return 126;}
    int file=job_open_input(w->ws,j->input);if(file<0){detail(w,"Source unavailable or symbolic link");return 126;}close(file);
    if(mkdirat(jobs,j->result,0700)){detail(w,"Cannot create private job result");return 126;}
    int fd=openat(jobs,j->result,O_DIRECTORY|O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if(!job_private_dir(fd)){if(fd>=0)close(fd);return 126;}
    w->log=openat(fd,"output.log",O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
    int ok=w->log>=0&&job_fd_path(fd,path,sizeof path)&&join(program,sizeof program,path,"program")&&join(pdf,sizeof pdf,path,"document.pdf");close(fd);
    if(!ok){detail(w,"Cannot prepare results");return 126;}
    snprintf(input,sizeof input,"./%s",j->input);
    int rc=126;
    if(j->kind==J_C_BUILD||j->kind==J_C_TEST){
        char *args[]={"cc","-std=c11","-O2","-Wall","-Wextra",input,"-o",program,NULL};rc=command(w,args);
    }else if(j->kind==J_PAS_BUILD||j->kind==J_PAS_TEST){
        if(!strchr(j->input,'.')){detail(w,"Pascal source extension required");return 126;}
        snprintf(fe,sizeof fe,"-FE%s",path);snprintf(fu,sizeof fu,"-FU%s",path);snprintf(fo,sizeof fo,"-o%s",program);
        char *args[]={"fpc","-O2",fe,fu,fo,input,NULL};rc=command(w,args);
    }else if(j->kind==J_LUA_CHECK||j->kind==J_LUA_TEST){
        if(!adjacent(helper,"arderius-lua"))return 126;
        char *args[]={helper,j->kind==J_LUA_CHECK?"--check":input,j->kind==J_LUA_CHECK?input:NULL,NULL};rc=command(w,args);
    }else if(j->kind==J_OFFICE_PDF){
        if(!adjacent(helper,"arderius-office-job"))return 126;
        char *args[]={helper,input,pdf,NULL};rc=command(w,args);
    }
    else if(j->kind>=J_C_DEBUG&&j->kind<=J_LUA_DEBUG){
        if(!adjacent(helper,"arderius-debug"))return 126;
        w->debug_job=1;
        char *lang=j->kind==J_C_DEBUG?"c":j->kind==J_PAS_DEBUG?"pascal":"lua";
        char line[32];snprintf(line,sizeof line,"%d",j->start_line);
        char *args[]={helper,"serve",lang,input,path,line,NULL};rc=command(w,args);
    }
    if(!rc&&(j->kind==J_C_TEST||j->kind==J_PAS_TEST)){char *args[]={program,NULL};rc=command(w,args);}
    if(w->disk_error&&!rc){detail(w,"Job log write failed");rc=126;}
    return rc;
}
int job_work(const char *socket,const char *root,int once){
    int fd=job_open_root(root);if(fd<0)return 1;
    if(mkdirat(fd,"jobs",0700)&&errno!=EEXIST){close(fd);return 1;}
    int jobs=openat(fd,"jobs",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(!job_private_dir(jobs)){if(jobs>=0)close(jobs);close(fd);return 1;}
    JobRequest claim={.version=JVERSION,.op=J_CLAIM};if(!job_fd_path(fd,claim.root,sizeof claim.root)){close(jobs);close(fd);return 1;}
    struct sigaction sa={.sa_handler=stopping};sigemptyset(&sa.sa_mask);sigaction(SIGTERM,&sa,NULL);sigaction(SIGINT,&sa,NULL);
    int result=0;
    while(!stop){
        JobReply reply;if(!job_call(socket,&claim,&reply)||!reply.ok){fprintf(stderr,"Cannot claim job\n");result=1;break;}
        if(!reply.count){if(once)break;sleep(1);continue;}
        Job *j=&reply.jobs[0];Work w={.socket=socket,.p=reply.policy,.ws=-1,.log=-1,.start=ms()};
        w.r.version=JVERSION;w.r.op=J_FINISH;w.r.id=j->id;strcpy(w.r.token,j->token);
        int rc=heart(&w);if(!rc)rc=execute(&w,j,fd,jobs);
        if(w.log>=0){if(close(w.log)&&!rc){detail(&w,"Cannot close job log");rc=126;}}
        if(w.ws>=0)close(w.ws);
        w.r.wall_ms=cap(ms()-w.start);w.r.code=rc;
        if(!w.r.detail[0])detail(&w,rc==0?"Completed":rc==127?"Tool unavailable":"Command failed; inspect output.log");
        if(!job_call(socket,&w.r,&reply)||!reply.ok){fprintf(stderr,"Job %d completion not recorded\n",w.r.id);result=1;break;}
        printf("Job %d: %s (exit %d)\n",w.r.id,job_state_name(reply.jobs[0].state),rc);fflush(stdout);
        if(once)break;
    }
    close(jobs);close(fd);return result;
}
