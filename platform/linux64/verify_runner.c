/* Regression suites: explicit fixtures, no shell, no edits to user sources. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <signal.h>
#include <errno.h>
#include <time.h>
#include <limits.h>
#include <stdint.h>

typedef struct {char *name,*input,*output;int expected;unsigned timeout;} Case;
static void clear(Case *c){free(c->name);free(c->input);free(c->output);}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static char *relative(const char *manifest,const char *name){
 if(!strcmp(name,"-"))return strdup("/dev/null");
 if(name[0]=='/')return strdup(name);
 const char *slash=strrchr(manifest,'/');size_t n=slash?(size_t)(slash-manifest+1):0;
 char *p=malloc(n+strlen(name)+1);if(p){memcpy(p,manifest,n);strcpy(p+n,name);}return p;
}
static int fixture(const char *p){struct stat s;return p&&stat(p,&s)==0&&(S_ISREG(s.st_mode)||!strcmp(p,"/dev/null"))&&access(p,R_OK)==0;}
static int number(const char *s,unsigned long max,unsigned long *out){char *end;errno=0;if(!*s||*s<'0'||*s>'9')return 0;unsigned long n=strtoul(s,&end,10);if(errno||*end||n>max)return 0;*out=n;return 1;}
static int compare(FILE *actual,const char *path){
 FILE *expect=fopen(path,"rb");if(!expect){printf("  Cannot read expected output: %s\n",path);return 0;}
 rewind(actual);unsigned char a[4096],b[4096];size_t offset=0;int ok=1;
 for(;;){size_t na=fread(a,1,sizeof a,actual),nb=fread(b,1,sizeof b,expect);
  size_t n=na<nb?na:nb,i=0;while(i<n&&a[i]==b[i])i++;
  if(i<n||na!=nb){printf("  First output difference at byte %zu: expected ",offset+i);if(i<nb)printf("0x%02x",b[i]);else printf("EOF");printf(", actual ");if(i<na)printf("0x%02x",a[i]);else printf("EOF");puts("");ok=0;break;}
  offset+=n;if(!n){ok=!ferror(actual)&&!ferror(expect);break;}
 }
 fclose(expect);return ok;
}
static int run(const Case *c,char **argv){
 FILE *out=tmpfile();int input=open(c->input,O_RDONLY);if(!out||input<0){if(out)fclose(out);if(input>=0)close(input);puts("Cannot open case files");return 0;}
 double start=now();pid_t pid=fork();
 if(pid==0){/* Inherit IDE process group so Build > Stop kills everything. */
  if(dup2(input,STDIN_FILENO)<0||dup2(fileno(out),STDOUT_FILENO)<0||dup2(fileno(out),STDERR_FILENO)<0)_exit(126);
  close(input);fclose(out);execvp(argv[0],argv);_exit(127);
 }
 close(input);if(pid<0){fclose(out);return 0;}
 int status=0,timed=0;pid_t p;struct timespec pause={0,10000000};
 do{p=waitpid(pid,&status,WNOHANG);if(p<0&&errno==EINTR)continue;if(p!=0)break;
  if(now()-start>=c->timeout){timed=1;kill(pid,SIGKILL);do{p=waitpid(pid,&status,0);}while(p<0&&errno==EINTR);break;}nanosleep(&pause,NULL);
 }while(1);
 int got=p==pid&&WIFEXITED(status)?WEXITSTATUS(status):p==pid&&WIFSIGNALED(status)?128+WTERMSIG(status):-1;
 int matched=compare(out,c->output);
 int ok=!timed&&got==c->expected&&matched;
 printf("%s: %s | expected exit %d, actual %d | %.3f s%s\n",ok?"PASS":"FAIL",c->name,c->expected,got,now()-start,timed?" | timeout":"");
 if(!ok){
  rewind(out);puts("  Actual output (first 4096 bytes):");char b[4096];size_t n=fread(b,1,sizeof b,out);if(n)fwrite(b,1,n,stdout);puts("");
 }
 fclose(out);fflush(stdout);return ok;
}
int main(int argc,char **argv){
 if(argc<3){fprintf(stderr,"Usage: arderius-verify suite.tsv executable [args...]\n");return 2;}
 FILE *f=fopen(argv[1],"r");if(!f){perror("Open test suite");return 2;}
 Case *cases=NULL;size_t count=0,capacity=0,line_no=0,cap=0;char *line=NULL;ssize_t n;int valid=1;
 /* Validate entire suite and fixtures before executing anything. */
 while((n=getline(&line,&cap,f))>=0){line_no++;while(n&&strchr("\r\n",line[n-1]))line[--n]=0;if(!n||line[0]=='#')continue;
  char *fields[5],*p=line;for(int i=0;i<5;i++){fields[i]=p;char *t=strchr(p,'\t');if(i<4){if(!t){valid=0;break;}*t=0;p=t+1;}else if(t)valid=0;}
  unsigned long code=0,timeout=0;if(!valid||!*fields[0]||!*fields[2]||!*fields[3]||!number(fields[1],255,&code)||!number(fields[4],86400,&timeout)||!timeout){valid=0;break;}
  Case c={strdup(fields[0]),relative(argv[1],fields[2]),relative(argv[1],fields[3]),(int)code,(unsigned)timeout};
  if(!c.name||!fixture(c.input)||!fixture(c.output)){clear(&c);valid=0;break;}
  if(count==capacity){size_t next=capacity?capacity*2:8;if(next<capacity||next>SIZE_MAX/sizeof c){clear(&c);valid=0;break;}Case *a=realloc(cases,next*sizeof c);if(!a){clear(&c);valid=0;break;}cases=a;capacity=next;}
  cases[count++]=c;
 }
 if(ferror(f))valid=0;free(line);fclose(f);
 if(!valid||!count){fprintf(stderr,"Invalid or empty suite at line %zu: name<TAB>exit<TAB>stdin<TAB>expected<TAB>timeout_s\n",line_no);for(size_t i=0;i<count;i++)clear(cases+i);free(cases);return 2;}
 size_t passed=0;for(size_t i=0;i<count;i++){passed+=run(cases+i,argv+2);clear(cases+i);}free(cases);
 printf("Regression: %zu/%zu passed, %zu failed\n",passed,count,count-passed);return passed==count?0:1;
}
