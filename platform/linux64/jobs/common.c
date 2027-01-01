#define _GNU_SOURCE
#include "job.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>
int job_text(const char *s,size_t cap){
    size_t n=strnlen(s,cap);if(!n||n==cap)return 0;
    for(size_t i=0;i<n;i++)if((unsigned char)s[i]<32||(unsigned char)s[i]==127)return 0;
    return 1;
}
int job_name(const char *s){
    if(!job_text(s,81)||s[0]=='.'||s[0]=='-')return 0;
    for(;*s;s++){unsigned char c=*s;if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||strchr("_.-",c)))return 0;}
    return 1;
}
int job_path(const char *s){
    if(!job_text(s,JPATH)||*s=='/')return 0;
    while(*s){size_t n=strcspn(s,"/");if(!n||(n==1&&*s=='.')||(n==2&&!strncmp(s,"..",2)))return 0;if(!s[n])return 1;s+=n+1;}return 0;
}
int job_number(const char *s,int min,int max,int *out){char *end;errno=0;long n=strtol(s,&end,10);if(errno||!*s||*end||n<min||n>max)return 0;*out=(int)n;return 1;}
static const char *kinds[]={"","c-build","c-test","pascal-build","pascal-test","lua-check","lua-test","office-pdf","c-debug","pascal-debug","lua-debug"};
int job_kind(const char *s){for(int i=1;i<(int)(sizeof kinds/sizeof *kinds);i++)if(!strcmp(kinds[i],s))return i;return 0;}
const char *job_kind_name(int n){return n>=1&&n<(int)(sizeof kinds/sizeof *kinds)?kinds[n]:"invalid";}
const char *job_state_name(int n){static const char *names[]={"invalid","queued","running","done","failed","cancelled","lost"};return n>=1&&n<=J_LOST?names[n]:names[0];}
int job_root(char *out,const char *arg){
    struct passwd *p=getpwuid(getuid());if(!arg&&(!p||!p->pw_dir))return 0;
    int n=arg?snprintf(out,JPATH,"%s",arg):snprintf(out,JPATH,"%s/.arderius",p->pw_dir);
    if(n<2||n>=JPATH||out[0]!='/')return 0;
    while(n>1&&out[n-1]=='/')out[--n]=0;
    return n>1&&job_text(out,JPATH);
}
int job_private_dir(int fd){struct stat s;return fd>=0&&!fstat(fd,&s)&&S_ISDIR(s.st_mode)&&s.st_uid==getuid()&&!(s.st_mode&077);}
static int owned(int fd){if(!job_private_dir(fd)){if(fd>=0)close(fd);errno=EACCES;return -1;}return fd;}
int job_open_root(const char *root){return owned(open(root,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));}
int job_open_workspace(int root,const char *name){
    if(!job_name(name))return -1;
    int f=owned(openat(root,"workspaces",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));if(f<0)return -1;
    int w=owned(openat(f,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));close(f);return w;
}
int job_open_input(int workspace,const char *path){
    if(!job_path(path))return -1;
    char tmp[JPATH];strcpy(tmp,path);int fd=dup(workspace);if(fd<0)return -1;
    char *part=tmp;
    for(;;){char *end=strchr(part,'/');if(end)*end=0;
        int next=openat(fd,part,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|(end?O_DIRECTORY:O_NONBLOCK));close(fd);
        if(next<0)return -1;fd=next;
        if(!end){struct stat st;if(!fstat(fd,&st)&&S_ISREG(st.st_mode))return fd;close(fd);return -1;}part=end+1;}
}
int job_fd_path(int fd,char *out,size_t cap){char name[64];snprintf(name,sizeof name,"/proc/self/fd/%d",fd);ssize_t n=readlink(name,out,cap-1);if(n<0||(size_t)n>=cap-1)return 0;out[n]=0;return 1;}
int job_call(const char *path,const JobRequest *req,JobReply *reply){
    struct sockaddr_un sa={.sun_family=AF_UNIX};memset(reply,0,sizeof *reply);
    if(strlen(path)>=sizeof sa.sun_path)return 0;
    strcpy(sa.sun_path,path);
    int fd=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0);if(fd<0)return 0;
    struct timeval tv={5,0};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv);
    int ok=!connect(fd,(struct sockaddr*)&sa,sizeof sa)&&send(fd,req,sizeof *req,MSG_NOSIGNAL)==(ssize_t)sizeof *req&&
        recv(fd,reply,sizeof *reply,MSG_TRUNC)==(ssize_t)sizeof *reply&&reply->version==JVERSION&&reply->count>=0&&reply->count<=JROWS;
    close(fd);return ok;
}
/* JSON uses UTF-8, escaping malformed bytes and control characters. */
void job_json_file(FILE *out,const char *s){
    const unsigned char *p=(const unsigned char*)s;fputc('"',out);
    while(*p){unsigned c=*p;size_t n=c>=0xc2&&c<=0xdf?2:c>=0xe0&&c<=0xef?3:c>=0xf0&&c<=0xf4?4:0;
        if(c=='"'||c=='\\')fprintf(out,"\\%c",c);
        else if(c<32||c==127)fprintf(out,"\\u%04x",c);
        else if(c>=128){
            int valid=n!=0;for(size_t i=1;valid&&i<n;i++)if(!p[i]||(p[i]&0xc0)!=0x80)valid=0;
            if(valid&&((c==0xe0&&p[1]<0xa0)||(c==0xed&&p[1]>=0xa0)||(c==0xf0&&p[1]<0x90)||(c==0xf4&&p[1]>=0x90)))valid=0;
            if(valid){fwrite(p,1,n,out);p+=n;continue;}fprintf(out,"\\u%04x",c);
        }else fputc(c,out);p++;
    }fputc('"',out);
}

void job_json(const char *s){job_json_file(stdout,s);}
