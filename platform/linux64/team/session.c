// Arderius Linux multi-user bootstrap. OS accounts and filesystem ACLs are
// the authority. This is an ordinary unprivileged launcher, never setuid.
#define _POSIX_C_SOURCE 200809L
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <pwd.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdint.h>
#include <stdbool.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
static uid_t uid;
static int fail(const char *s){fprintf(stderr,"arderius-session: %s\n",s);return 1;}
static int sysfail(const char *s){fprintf(stderr,"arderius-session: %s: %s\n",s,strerror(errno));return 1;}
static void json(const char *s){
    putchar('"');for(const unsigned char *p=(const unsigned char*)s;*p;p++){
        if(*p=='"'||*p=='\\')printf("\\%c",*p);
        else if(*p<32||*p==127)printf("\\u%04x",*p);
        else putchar(*p);
    }putchar('"');
}
static int name_ok(const char *s){
    size_t n=strlen(s);if(!n||n>80||s[0]=='.'||s[0]=='-')return 0;
    for(size_t i=0;i<n;i++){unsigned char c=s[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))return 0;}
    return 1;
}
static int private_fd(int fd){
    struct stat st;
    if(fstat(fd,&st))return 0;
    if(!S_ISDIR(st.st_mode)||st.st_uid!=uid||(st.st_mode&077)){errno=EACCES;return 0;}
    return 1;
}
static int dir_at(int parent,const char *name,int create){
    if(create&&mkdirat(parent,name,0700)&&errno!=EEXIST)return -1;
    int fd=openat(parent,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd>=0&&!private_fd(fd)){int e=errno;close(fd);errno=e;return -1;}return fd;
}
static int root_open(const char *root,int create){
    if(create&&mkdir(root,0700)&&errno!=EEXIST)return -1;
    int fd=open(root,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd>=0&&!private_fd(fd)){int e=errno;close(fd);errno=e;return -1;}return fd;
}
static bool link_path(int fd,char *out,size_t len){
    char proc[64];snprintf(proc,sizeof proc,"/proc/self/fd/%d",fd);
    ssize_t n=readlink(proc,out,len-1);if(n<0||(size_t)n>=len-1)return false;out[n]=0;return true;
}
static int work_info(int root,const char *name){
    int fd=dir_at(root,name,0);if(fd<0)return sysfail("Workspace is missing, not private or a symlink");
    char path[PATH_MAX];if(!link_path(fd,path,sizeof path)){close(fd);return sysfail("Workspace path");}
    printf("{\"schema\":1,\"name\":");json(name);printf(",\"path\":");json(path);printf(",\"uid\":%lu}\n",(unsigned long)uid);close(fd);return 0;
}
static int compare(const void *a,const void *b){return strcmp(*(char *const*)a,*(char *const*)b);}
static int list(int projects){
    int copy=dup(projects);if(copy<0)return sysfail("Workspace list");
    DIR *dir=fdopendir(copy);if(!dir){close(copy);return sysfail("Workspace list");}
    char **names=NULL;size_t n=0,cap=0;int ok=1;struct dirent *entry;
    for(;;){
        errno=0;entry=readdir(dir);if(!entry){if(errno)ok=0;break;}
        if(!name_ok(entry->d_name))continue;
        int f=dir_at(projects,entry->d_name,0);if(f<0)continue;close(f);
        if(n==cap){if(cap>SIZE_MAX/2/sizeof(*names)){ok=0;break;}size_t next=cap?cap*2:16;void *a=realloc(names,next*sizeof(*names));if(!a){ok=0;break;}names=a;cap=next;}
        names[n]=strdup(entry->d_name);if(!names[n]){ok=0;break;}n++;
    }
    closedir(dir);
    if(ok){if(n>1)qsort(names,n,sizeof(*names),compare);printf("{\"schema\":1,\"workspaces\":[");for(size_t i=0;i<n;i++){if(i)putchar(',');json(names[i]);}puts("]}");}
    for(size_t i=0;i<n;i++)free(names[i]);free(names);
    return ok?0:fail("Unable to enumerate workspaces");
}
// Validate optional initial file relative to workspace, rejecting symlink
// components. This is only entry-path validation, not an IDE sandbox.
static int initial_file(int root,const char *path){
    if(!*path||*path=='/'||strlen(path)>=PATH_MAX)return 0;
    char tmp[PATH_MAX];strcpy(tmp,path);int fd=dup(root);if(fd<0)return 0;
    char *part=tmp;
    for(;;){
        char *slash=strchr(part,'/');if(slash)*slash=0;
        if(!*part||!strcmp(part,".")||!strcmp(part,"..")){close(fd);return 0;}
        for(const unsigned char *p=(const unsigned char*)part;*p;p++)if(*p<32||*p==127){close(fd);return 0;}
        int next=openat(fd,part,(slash?O_DIRECTORY:O_NONBLOCK)|O_RDONLY|O_CLOEXEC|O_NOFOLLOW);close(fd);
        if(next<0)return 0;fd=next;
        if(!slash){struct stat st;int ok=!fstat(fd,&st)&&S_ISREG(st.st_mode);close(fd);return ok;}
        part=slash+1;
    }
}
static int enter(int base,int projects,const char *name,const char *file){
    if(!isatty(STDIN_FILENO)||!isatty(STDOUT_FILENO))return fail("A terminal is required; use ssh -t");
    int fd=dir_at(projects,name,0);if(fd<0)return sysfail("Workspace is missing, not private or a symlink");
    if(file&&!initial_file(fd,file)){close(fd);return fail("Initial file must be an existing regular file inside this workspace");}
    char state[PATH_MAX];int temp=dir_at(base,"state",0);
    if(temp<0){close(fd);return sysfail("Private session state");}
    bool got_state=link_path(temp,state,sizeof state);close(temp);
    if(!got_state){close(fd);return fail("Cannot resolve private session state");}
    char exe[PATH_MAX],workspace[PATH_MAX];ssize_t n=readlink("/proc/self/exe",exe,sizeof exe-1);
    if(n<=0||(size_t)n>=sizeof exe-1||!link_path(fd,workspace,sizeof workspace)){close(fd);return fail("Cannot resolve installation/workspace path");}
    exe[n]=0;char *slash=strrchr(exe,'/');const char binary[]="arderius-ide-tui";
    if(!slash||(size_t)(slash-exe)+sizeof binary>=sizeof exe){close(fd);return fail("Installation path exceeds limit");}
    strcpy(slash+1,binary);
    if(fchdir(fd)){close(fd);return sysfail("Enter workspace");}close(fd);
    if(setenv("ARDERIUS_WORKSPACE",workspace,1)||setenv("PWD",workspace,1)||setenv("TMPDIR",state,1))return sysfail("Session environment");
    char *args[]={exe,(char*)file,NULL};execv(exe,args);return sysfail("Launch adjacent arderius-ide-tui");
}
static void usage(void){
    puts("Usage: arderius-session [--root ABSOLUTE_PATH] init|status|list\n"
         "       arderius-session [--root ABSOLUTE_PATH] create|inspect NAME\n"
         "       arderius-session [--root ABSOLUTE_PATH] enter NAME [relative-file]\n"
         "Default root: account home/.arderius (private, mode 0700).\n"
         "Use an ordinary Linux OS account; SSH owns authentication.");
}
int main(int argc,char **argv){
    if(argc==2&&(!strcmp(argv[1],"--help")||!strcmp(argv[1],"-h"))){usage();return 0;}
    uid=getuid();if(uid==0||uid!=geteuid()||getgid()!=getegid())return fail("Use an ordinary, non-setuid Linux account");
    umask(077);
    struct passwd *pw=getpwuid(uid);if(!pw||!pw->pw_dir||pw->pw_dir[0]!='/')return fail("Cannot resolve account home from system user database");
    char root[PATH_MAX];
    int pos=1,n;
    if(argc>2&&!strcmp(argv[1],"--root")){n=snprintf(root,sizeof root,"%s",argv[2]);pos=3;}
    else n=snprintf(root,sizeof root,"%s/.arderius",pw->pw_dir);
    if(n<0||(size_t)n>=sizeof root||root[0]!='/'||root[1]==0)return fail("Workspace root must be an absolute non-root path");
    while(n>1&&root[n-1]=='/')root[--n]=0;
    if(root[1]==0)return fail("Workspace root cannot be /");
    if(argc<=pos){usage();return 2;}
    const char *cmd=argv[pos++];int init=!strcmp(cmd,"init"),hasname=!strcmp(cmd,"create")||!strcmp(cmd,"inspect")||!strcmp(cmd,"enter");
    if(!init&&!hasname&&strcmp(cmd,"status")&&strcmp(cmd,"list")){usage();return 2;}
    if((hasname&&(argc<=pos||!name_ok(argv[pos])))||(!hasname&&argc!=pos)||(!strcmp(cmd,"enter")?argc>pos+2:hasname&&argc!=pos+1))return fail("Invalid command arguments or workspace name");
    int base=root_open(root,init);if(base<0)return sysfail("Private root (run init first; no symlinks/shared permissions)");
    int projects=dir_at(base,"workspaces",init);
    if(projects<0){close(base);return sysfail("Private workspaces directory");}
    int result=0;
    {
        const char *dirs[]={"state","jobs","logs"};
        for(size_t i=0;i<sizeof dirs/sizeof dirs[0];i++){int f=dir_at(base,dirs[i],init);if(f<0){result=sysfail("Private session directory");break;}close(f);}
    }
    if(!result&&(init||!strcmp(cmd,"status"))){
        char p[PATH_MAX];if(!link_path(base,p,sizeof p))result=fail("Cannot resolve root");
        else{printf("{\"schema\":1,\"uid\":%lu,\"gid\":%lu,\"user\":",(unsigned long)uid,(unsigned long)getgid());json(pw->pw_name);printf(",\"root\":");json(p);printf(",\"ssh_env\":%s,\"tty\":%s,\"private\":true}\n",getenv("SSH_CONNECTION")?"true":"false",isatty(STDIN_FILENO)&&isatty(STDOUT_FILENO)?"true":"false");}
    }else if(!result&&!strcmp(cmd,"list"))result=list(projects);
    else if(!result&&!strcmp(cmd,"create")){if(mkdirat(projects,argv[pos],0700))result=sysfail("Create workspace");else result=work_info(projects,argv[pos]);}
    else if(!result&&!strcmp(cmd,"inspect"))result=work_info(projects,argv[pos]);
    else if(!result&&!strcmp(cmd,"enter"))result=enter(base,projects,argv[pos],argc>pos+1?argv[pos+1]:NULL);
    close(projects);close(base);return result;
}
