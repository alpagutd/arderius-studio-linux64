#ifndef ARD_JOB_H
#define ARD_JOB_H
#include <stddef.h>
#include <stdio.h>
#include <sys/types.h>
#define JVERSION 2
#define JPATH 4096
#define JROWS 8
#define JLEASE 30
enum { J_SUBMIT=1,J_LIST,J_STATUS,J_CANCEL,J_CLAIM,J_HEART,J_FINISH,J_PING };
enum { J_C_BUILD=1,J_C_TEST,J_PAS_BUILD,J_PAS_TEST,J_LUA_CHECK,J_LUA_TEST,J_OFFICE_PDF,J_C_DEBUG,J_PAS_DEBUG,J_LUA_DEBUG };
enum { J_QUEUED=1,J_RUNNING,J_DONE,J_FAILED,J_CANCELLED,J_LOST };
typedef struct {
    int version,op,id,kind,start_line,code,wall_ms,cpu_ms,rss_kib,truncated;
    char root[JPATH],workspace[81],input[JPATH],token[33],detail[240];
} JobRequest;
typedef struct {
    int id,uid,kind,state,cancel,start_line,code,wall_ms,cpu_ms,rss_kib,truncated;
    char root[JPATH],workspace[81],input[JPATH],token[33],result[64],detail[240];
    char submitted[32],started[32],finished[32];
} Job;
typedef struct {int slots,per_user,wall_sec,cpu_sec,mem_mib,log_mib;} JobPolicy;
typedef struct {int version,ok,count;JobPolicy policy;char message[240];Job jobs[JROWS];} JobReply;
int job_text(const char *s,size_t cap);
int job_name(const char *s);
int job_path(const char *s);
int job_number(const char *s,int min,int max,int *out);
int job_kind(const char *s);
const char *job_kind_name(int n);
const char *job_state_name(int n);
int job_root(char *out,const char *arg);
int job_open_root(const char *root);
int job_open_workspace(int root,const char *name);
int job_open_input(int workspace,const char *path);
int job_fd_path(int fd,char *out,size_t cap);
int job_private_dir(int fd);
int job_call(const char *socket,const JobRequest *request,JobReply *reply);
void job_json_file(FILE *out,const char *s);
void job_json(const char *s);
int job_serve(const char *socket,const char *state,JobPolicy policy);
int job_work(const char *socket,const char *root,int once);
#endif
