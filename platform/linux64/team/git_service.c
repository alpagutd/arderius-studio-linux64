// Use the installed Git executable, not a second VCS implementation.
// No shell interpolation, no force/reset/clean, no privileged remote service.
#define _GNU_SOURCE
#include "git_service.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define OUTPUT_LIMIT (2u*1024u*1024u)
extern char **environ;
void ar_git_free(ArGitResult *r){free(r->text);memset(r,0,sizeof *r);}
static int error_result(ArGitResult *r,const char *message){
    ar_git_free(r);r->text=strdup(message);r->length=r->text?strlen(r->text):0;r->code=1;return 0;
}
static int append(ArGitResult *r,const char *s,size_t n,size_t *capacity){
    size_t available=OUTPUT_LIMIT-r->length;
    if(n>available){r->truncated=1;n=available;}
    if(!n)return 1;
    if(r->length+n+1>*capacity){
        size_t c=*capacity?*capacity:4096;
        while(c<r->length+n+1)c*=2;
        if(c>OUTPUT_LIMIT+1)c=OUTPUT_LIMIT+1;
        char *p=realloc(r->text,c);if(!p)return 0;
        r->text=p;*capacity=c;
    }
    memcpy(r->text+r->length,s,n);r->length+=n;r->text[r->length]=0;
    return 1;
}
static int sanitize(void){
    /* Do not let inherited Git environment redirect the repository, inject
       config/commands, or change the index. User Git config, SSH agent and
       normal identity are still used. */
    for(size_t i=0;environ[i];){
        if(strncmp(environ[i],"GIT_",4)){i++;continue;}
        char *eq=strchr(environ[i],'=');
        if(!eq){i++;continue;}
        char *key=strndup(environ[i],(size_t)(eq-environ[i]));
        if(!key)return 0;
        int failed=unsetenv(key);free(key);if(failed)return 0;
    }
    return !setenv("GIT_TERMINAL_PROMPT","0",1)&&
           !setenv("GIT_SSH_COMMAND","ssh -o BatchMode=yes",1)&&
           !setenv("GIT_PAGER","cat",1)&&!setenv("LC_ALL","C",1);
}
static int execute(int dir,int repo,const char *const args[],ArGitResult *r){
    int pipefd[2],status=0;size_t capacity=0;int ok=1;
    if(pipe2(pipefd,O_CLOEXEC))return error_result(r,"Cannot create Git output pipe");
    pid_t pid=fork();
    if(pid<0){close(pipefd[0]);close(pipefd[1]);return error_result(r,"Cannot start Git process");}
    if(!pid){
        close(pipefd[0]);
        if(dup2(pipefd[1],STDOUT_FILENO)<0||dup2(pipefd[1],STDERR_FILENO)<0)_exit(126);
        close(pipefd[1]);int input=open("/dev/null",O_RDONLY);
        if(input<0||dup2(input,STDIN_FILENO)<0)_exit(126);
        if(input!=STDIN_FILENO)close(input);
        if(fchdir(dir)||!sanitize())_exit(126);
        const char *argv[40]={"git","--no-pager","--literal-pathspecs",
            "-c","color.ui=false","-c","core.quotepath=true",
            "-c","protocol.allow=never","-c","protocol.ext.allow=never",
            "-c","protocol.file.allow=always","-c","protocol.ssh.allow=always",
            "-c","protocol.https.allow=always"};
        size_t n=0;while(argv[n])n++;
        if(repo){argv[n++]="--git-dir=.git";argv[n++]="--work-tree=.";}
        while(*args&&n+1<sizeof argv/sizeof *argv)argv[n++]=*args++;
        if(*args)_exit(126);
        argv[n]=NULL;execvp("git",(char *const*)argv);
        dprintf(STDERR_FILENO,"Cannot execute Git: %s\n",strerror(errno));_exit(127);
    }
    close(pipefd[1]);
    char buf[8192];ssize_t got;
    for(;;){
        got=read(pipefd[0],buf,sizeof buf);
        if(got<0&&errno==EINTR)continue;
        if(got<=0){if(got<0)ok=0;break;}
        if(ok&&!append(r,buf,(size_t)got,&capacity))ok=0;
    }
    close(pipefd[0]);
    pid_t waited;do{waited=waitpid(pid,&status,0);}while(waited<0&&errno==EINTR);
    if(!ok||waited<0)return error_result(r,"Unable to capture Git result");
    r->code=WIFEXITED(status)?WEXITSTATUS(status):WIFSIGNALED(status)?128+WTERMSIG(status):1;
    return r->code==0;
}
static int repo_ok(int dir){
    struct stat st;
    return !fstatat(dir,".git",&st,AT_SYMLINK_NOFOLLOW)&&S_ISDIR(st.st_mode)&&
           st.st_uid==getuid()&&!(st.st_mode&077);
}
static int text_ok(const char *s,size_t limit){
    if(!s||!*s||strlen(s)>limit)return 0;
    for(const unsigned char *p=(const unsigned char*)s;*p;p++)if(*p<32||*p==127)return 0;
    return 1;
}
static int branch_ok(const char *s){
    if(!text_ok(s,240)||s[0]=='-'||s[0]=='/'||s[0]=='.'||strstr(s,".."))return 0;
    for(const unsigned char *p=(const unsigned char*)s;*p;p++)
        if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||strchr("/._-",*p)))return 0;
    return 1;
}
static int path_ok(const char *s){
    if(!text_ok(s,4095)||*s=='/')return 0;
    if(!strcmp(s,"."))return 1; /* Explicit stage-all is permitted. */
    while(*s){
        size_t n=strcspn(s,"/");
        if(!n||(n==1&&s[0]=='.')||(n==2&&!strncmp(s,"..",2))||(n==4&&!strncmp(s,".git",4)))return 0;
        if(!s[n])return 1;
        s+=n+1;
    }
    return 0;
}
static int clean_worktree(int dir,ArGitResult *r){
    ArGitResult s={0};
    int ok=execute(dir,1,(const char*[]){"status","--porcelain=v1","--untracked-files=normal",NULL},&s);
    if(!ok){*r=s;return 0;}
    int dirty=s.length!=0;ar_git_free(&s);
    if(dirty)return error_result(r,"Save/commit or otherwise resolve working tree changes before switching, pulling or merging.");
    return 1;
}
int ar_git_readonly(const char *op){
    return !strcmp(op,"status")||!strcmp(op,"branches")||!strcmp(op,"diff")||
           !strcmp(op,"staged-diff")||!strcmp(op,"history");
}
int ar_git_clone(int dir,const char *remote,ArGitResult *r){
    memset(r,0,sizeof *r);
    if(!text_ok(remote,4095)||!(remote[0]=='/'||!strncmp(remote,"ssh://",6)||!strncmp(remote,"https://",8)))
        return error_result(r,"Use an absolute local repository path, ssh:// or https:// URL.");
    /* No inline HTTPS credentials. Use SSH keys or the account's credential helper. */
    if(!strncmp(remote,"https://",8)&&memchr(remote+8,'@',strcspn(remote+8,"/")))
        return error_result(r,"Do not embed HTTPS credentials in the repository URL.");
    if(!execute(dir,0,(const char*[]){"clone","--no-local","--origin","origin","--",remote,".",NULL},r))return 0;
    /* Some Git versions/templates choose their own metadata directory mode.
       Only normalize the newly created, owned directory before publication;
       never repair an existing workspace or follow a symbolic link. */
    int fd=openat(dir,".git",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    struct stat st;
    int ok=fd>=0&&!fstat(fd,&st)&&S_ISDIR(st.st_mode)&&st.st_uid==getuid()&&!fchmod(fd,0700);
    if(fd>=0)close(fd);
    if(!ok)return error_result(r,"Cloned Git metadata could not be made private; clone not published.");
    return 1;
}
int ar_git_run(int dir,const char *op,const char *arg,ArGitResult *r){
    memset(r,0,sizeof *r);
    if(!repo_ok(dir))return error_result(r,"Workspace must be a private Git clone (a real .git directory).");
    if(ar_git_readonly(op)){
        if(arg)return error_result(r,"This operation takes no argument.");
        if(!strcmp(op,"status"))return execute(dir,1,(const char*[]){"status","--porcelain=v2","--branch",NULL},r);
        if(!strcmp(op,"branches"))return execute(dir,1,(const char*[]){"branch","--all","--no-color",NULL},r);
        if(!strcmp(op,"history"))return execute(dir,1,(const char*[]){"log","-30","--date=iso-strict","--format=%h %ad %an %s",NULL},r);
        return execute(dir,1,(const char*[]){"diff","--no-ext-diff","--no-textconv",!strcmp(op,"staged-diff")?"--cached":"--",NULL},r);
    }
    if(!strcmp(op,"stage")||!strcmp(op,"unstage")){
        if(!path_ok(arg))return error_result(r,"Specify a workspace-relative path (literal, no traversal).");
        if(!strcmp(op,"stage"))return execute(dir,1,(const char*[]){"add","--",arg,NULL},r);
        return execute(dir,1,(const char*[]){"restore","--staged","--",arg,NULL},r);
    }
    if(!strcmp(op,"commit")){
        if(!text_ok(arg,4096))return error_result(r,"Provide an explicit single-line commit message.");
        return execute(dir,1,(const char*[]){"commit","-m",arg,NULL},r);
    }
    if(!strcmp(op,"branch")||!strcmp(op,"switch")||!strcmp(op,"merge")){
        if(!branch_ok(arg))return error_result(r,"Invalid branch name.");
        if(!strcmp(op,"branch"))return execute(dir,1,(const char*[]){"branch","--",arg,NULL},r);
        if(!clean_worktree(dir,r))return 0;
        if(!strcmp(op,"switch"))return execute(dir,1,(const char*[]){"switch","--no-guess","--",arg,NULL},r);
        return execute(dir,1,(const char*[]){"merge","--no-edit","--",arg,NULL},r);
    }
    if(arg)return error_result(r,"This operation takes no argument.");
    if(!strcmp(op,"fetch"))return execute(dir,1,(const char*[]){"fetch","--prune","origin",NULL},r);
    if(!strcmp(op,"pull")){
        if(!clean_worktree(dir,r))return 0;
        return execute(dir,1,(const char*[]){"pull","--ff-only",NULL},r);
    }
    if(!strcmp(op,"push")){
        ArGitResult s={0};int ok=execute(dir,1,(const char*[]){"symbolic-ref","--quiet","HEAD",NULL},&s);
        ar_git_free(&s);if(!ok)return error_result(r,"Cannot push from detached HEAD.");
        return execute(dir,1,(const char*[]){"push","--set-upstream","origin","HEAD",NULL},r);
    }
    if(!strcmp(op,"abort-merge"))return execute(dir,1,(const char*[]){"merge","--abort",NULL},r);
    return error_result(r,"Unknown Git operation.");
}

int ar_git_view(const char *operation,ArGitResult *r){
    memset(r,0,sizeof *r);
    if(!ar_git_readonly(operation))return error_result(r,"Only read-only Git views are available here.");
    int fd=open(".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(fd<0)return error_result(r,"Cannot open current workspace directory.");
    int ok;
    if(!strcmp(operation,"status")){
        /* Human-readable status: porcelain v2 hashes hide file names at
           terminal widths. The machine CLI still returns porcelain v2. */
        ok=repo_ok(fd)?execute(fd,1,(const char*[]){"status","--short","--branch",NULL},r):
           error_result(r,"Workspace must be a private Git clone (a real .git directory).");
    }else ok=ar_git_run(fd,operation,NULL,r);
    close(fd);return ok;
}
/* Shared line pagination for X11/Tvision. Full output remains in the result
   (and the CLI); views clip long lines and display the truncation flag. */
size_t ar_git_page(const ArGitResult *r,size_t first,size_t rows,size_t columns,char *out,size_t cap){
    size_t lines=0,used=0,at=0;
    if(out&&cap)out[0]=0;
    while(at<r->length){
        const char *p=r->text+at,*end=memchr(p,'\n',r->length-at);
        size_t n=end?(size_t)(end-p):r->length-at;
        if(out&&cap&&lines>=first&&lines-first<rows&&used+1<cap){
            size_t m=n<columns?n:columns;
            if(m>cap-used-2)m=cap-used-2;
            for(size_t i=0;i<m;i++){unsigned char c=p[i];out[used++]=c<32||c==127?' ':p[i];}
            out[used++]='\n';out[used]=0;
        }
        lines++;at+=n+(end!=NULL);
    }
    return lines;
}
