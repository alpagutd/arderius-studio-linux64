#include "job.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static int usage(void){
    fputs("Usage: arderius-job [--root ROOT] [--socket FILE] COMMAND\n"
          "  serve ABSOLUTE_STATE [--slots N] [--per-user N] [--wall SEC]\n"
          "    [--cpu SEC] [--mem-mib MiB] [--log-mib MiB]\n"
          "  submit WORKSPACE c-build|c-test|pascal-build|pascal-test|lua-check|lua-test|office-pdf|c-debug|pascal-debug|lua-debug INPUT [INITIAL_LINE for debug]\n"
          "  work [--once] | list [BEFORE_ID] | status ID | cancel ID | ping\n",stderr);return 2;
}
static void field(const char *name,const char *value){printf(",\"%s\":",name);job_json(value);}
static int print(const JobReply *r){
    printf("{\"schema\":1,\"ok\":%s,\"message\":",r->ok?"true":"false");job_json(r->message);
    printf(",\"policy\":{\"slots\":%d,\"per_user\":%d,\"wall_sec\":%d,\"cpu_sec\":%d,\"mem_mib\":%d,\"log_mib\":%d},\"jobs\":[",r->policy.slots,r->policy.per_user,r->policy.wall_sec,r->policy.cpu_sec,r->policy.mem_mib,r->policy.log_mib);
    for(int i=0;i<r->count;i++){
        const Job *j=&r->jobs[i];printf("%s{\"id\":%d,\"uid\":%d",i?",":"",j->id,j->uid);field("kind",job_kind_name(j->kind));field("state",job_state_name(j->state));
        field("root",j->root);field("workspace",j->workspace);field("input",j->input);field("result_dir",j->result);printf(",\"start_line\":%d",j->start_line);
        printf(",\"cancel_requested\":%s,\"code\":%d,\"wall_ms\":%d,\"cpu_ms\":%d,\"rss_kib\":%d,\"log_truncated\":%s",j->cancel?"true":"false",j->code,j->wall_ms,j->cpu_ms,j->rss_kib,j->truncated?"true":"false");
        field("detail",j->detail);field("submitted",j->submitted);field("started",j->started);field("finished",j->finished);putchar('}');
    }
    printf("],\"next_before\":%d}\n",r->count==JROWS?r->jobs[r->count-1].id:0);return r->ok?0:1;
}
int main(int argc,char **argv){
    if(!getuid()||getuid()!=geteuid()||getgid()!=getegid()){fputs("Run as an ordinary, non-setuid Linux account\n",stderr);return 2;}
    umask(077);
    char root[JPATH],socket_buf[JPATH];const char *root_arg=NULL,*socket=getenv("ARDERIUS_JOB_SOCKET");
    int i=1;
    while(i+1<argc&&(!strcmp(argv[i],"--root")||!strcmp(argv[i],"--socket"))){
        if(!strcmp(argv[i],"--root"))root_arg=argv[i+1];else socket=argv[i+1];i+=2;
    }
    if(i>=argc||!job_root(root,root_arg))return usage();
    if(!socket||!*socket){int n=snprintf(socket_buf,sizeof socket_buf,"%s/state/job.sock",root);if(n<0||(size_t)n>=sizeof socket_buf)return usage();socket=socket_buf;}
    if(socket[0]!='/'||strlen(socket)>=108)return usage();
    const char *cmd=argv[i++];int n=argc-i;JobRequest q={.version=JVERSION};
    if(!strcmp(cmd,"serve")){
        if(n<1||argv[i][0]!='/'||(n-1)%2)return usage();
        const char *state=argv[i++];long cores=sysconf(_SC_NPROCESSORS_ONLN);int slots=cores>=8?4:cores>=2?(int)(cores/2):1;
        JobPolicy p={slots,1,900,0,0,16};
        while(i<argc){const char *key=argv[i++],*value=argv[i++];int *dst=NULL,min=1,max=86400;
            if(!strcmp(key,"--slots")){dst=&p.slots;max=128;}
            else if(!strcmp(key,"--per-user")){dst=&p.per_user;max=128;}
            else if(!strcmp(key,"--wall"))dst=&p.wall_sec;
            else if(!strcmp(key,"--cpu")){dst=&p.cpu_sec;min=0;}
            else if(!strcmp(key,"--mem-mib")){dst=&p.mem_mib;min=0;max=1048576;}
            else if(!strcmp(key,"--log-mib")){dst=&p.log_mib;max=1024;}
            if(!dst||!job_number(value,min,max,dst))return usage();
        }
        if(p.per_user>p.slots)return usage();return job_serve(socket,state,p);
    }
    if(!strcmp(cmd,"submit")||!strcmp(cmd,"work")){
        int fd=job_open_root(root);
        if(fd<0||!job_fd_path(fd,q.root,sizeof q.root)){if(fd>=0)close(fd);fputs("Initialize your private Arderius workspace first\n",stderr);return 2;}
        if(!strcmp(cmd,"work")){
            close(fd);if(n>1||(n==1&&strcmp(argv[i],"--once")))return usage();return job_work(socket,q.root,n==1);
        }
        if((n!=3&&n!=4)||strlen(argv[i])>=sizeof q.workspace||strlen(argv[i+2])>=sizeof q.input){close(fd);return usage();}
        q.op=J_SUBMIT;strcpy(q.workspace,argv[i]);q.kind=job_kind(argv[i+1]);strcpy(q.input,argv[i+2]);
        if(!q.kind||!job_name(q.workspace)||!job_path(q.input)){close(fd);return usage();}
        if(q.kind>=J_C_DEBUG){q.start_line=1;if(n==4&&!job_number(argv[i+3],1,INT_MAX,&q.start_line)){close(fd);return usage();}}
        else if(n!=3){close(fd);return usage();}
        int w=job_open_workspace(fd,q.workspace);close(fd);
        int f=w>=0?job_open_input(w,q.input):-1;if(w>=0)close(w);
        if(f<0){fputs("Source must be a regular file inside your workspace, without symlinks\n",stderr);return 2;}close(f);
    }else if(!strcmp(cmd,"list")){
        q.op=J_LIST;if(n>1||(n==1&&!job_number(argv[i],1,INT_MAX,&q.id)))return usage();
    }else if(!strcmp(cmd,"status")||!strcmp(cmd,"cancel")){
        q.op=!strcmp(cmd,"status")?J_STATUS:J_CANCEL;if(n!=1||!job_number(argv[i],1,INT_MAX,&q.id))return usage();
    }else if(!strcmp(cmd,"ping")){q.op=J_PING;if(n)return usage();}
    else return usage();
    JobReply r;if(!job_call(socket,&q,&r)){fputs("Job Server unavailable or incompatible\n",stderr);return 1;}return print(&r);
}
