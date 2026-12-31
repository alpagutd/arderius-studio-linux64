#include "engine.h"
#include "rpc.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#ifndef ARTSQL_RPC_TEST
#include "../platform/toolchains.h"
#include <kolibrios/syscall.h>
#endif

struct sqlite3 { U32 handle,generation;char error[256]; };
struct sqlite3_stmt { U32 handle,generation,columns,length;U8 *row; };
static SqlRpc *rpc;
static unsigned generation,db_count;
static char version[80]="unavailable",last_error[256]="SQLite helper not started";
static void str_copy(char *d,size_t cap,const char *s)
{if(cap){size_t i=0;if(s)while(i+1<cap&&s[i]){d[i]=s[i];++i;}d[i]=0;}}
#ifdef ARTSQL_RPC_TEST
extern void ard_rpc_dispatch(SqlRpc *);
extern void ard_rpc_cleanup(void);
static void stop_server(void){if(rpc){ard_rpc_cleanup();free(rpc);rpc=NULL;}db_count=0;}
static int start_server(void)
{
 if(rpc)return 1;
 rpc=calloc(1,sizeof(*rpc));if(!rpc)return 0;
 rpc->magic=RPC_MAGIC;rpc->state=RPC_READY;++generation;return 1;
}
static int transfer(void){ard_rpc_dispatch(rpc);return 1;}
#else
static char shm_name[32];
static U32 helper_pid;
static U32 tick(void){return (U32)_ksys1(26,9);}
static U32 sys3(U32 a,U32 b,U32 c){__asm__ volatile("int $0x40":"+a"(a):"b"(b),"c"(c):"memory","cc");return a;}
static void sleep_tick(void){_ksys1(5,1);}
static int alive(void){return helper_pid&&sys3(18,21,helper_pid)!=0;}
static int absolute_path(char *out,size_t n,const char *p)
{
 if(!p||!*p)return 0;
 if(*p=='/'){size_t k=strlen(p);if(k>=n)return 0;memcpy(out,p,k+1);return 1;}
 char cwd[RPC_PATH];U32 a=30,d=sizeof(cwd);
 __asm__ volatile("int $0x40":"+a"(a),"+d"(d):"b"(2),"c"(cwd):"memory","cc");
 if(a<2||a>sizeof(cwd)||cwd[a-1])return 0;
 int k=snprintf(out,n,"%s%s%s",cwd,cwd[a-2]=='/'?"":"/",p);
 return k>=0&&(size_t)k<n;
}
static void stop_server(void)
{
 if(rpc){
  rpc_barrier();rpc->state=RPC_STOP;
  U32 t=tick();
  while(alive()&&rpc->state!=RPC_CLOSED&&(U32)(tick()-t)<100u)sleep_tick();
  sys3(68,23,(U32)(uintptr_t)shm_name);
  rpc=NULL;
 }
 helper_pid=0;db_count=0;
}
typedef struct __attribute__((packed)){
 U32 op,flags,args,reserved1,reserved2;U8 zero;U32 path;
} Launch;
_Static_assert(offsetof(Launch,path)==21,"Kolibri start ABI");
static int start_server(void)
{
 if(rpc&&alive()&&(rpc->state==RPC_READY||rpc->state==RPC_RESPONSE))return 1;
 if(rpc)stop_server();
 const ArdTools *tools=ard_tools(0);
 if(!ard_native_check(tools->path[ARD_SQLITE],ARD_SQLITE,NULL)||
    !ard_native_check(tools->path[ARD_LIBC],ARD_LIBC,NULL))tools=ard_tools(1);
 if(!*tools->path[ARD_LIBC]||!*tools->path[ARD_SQLITE]){
  str_copy(last_error,sizeof(last_error),"SQLite or legacy libc not found");return 0;
 }
 char sql[RPC_PATH],libc[RPC_PATH],helper[RPC_PATH];
 if(!absolute_path(sql,sizeof(sql),tools->path[ARD_SQLITE])||
    !absolute_path(libc,sizeof(libc),tools->path[ARD_LIBC])||
    !absolute_path(helper,sizeof(helper),"sql-helper.kex")||
    !ard_native_check(helper,ARD_FPC,NULL)){
  str_copy(last_error,sizeof(last_error),"SQL helper or library path invalid");return 0;
 }
 unsigned char proc[1024];memset(proc,0,sizeof(proc));
 sys3(9,(U32)(uintptr_t)proc,(U32)-1);
 U32 pid;memcpy(&pid,proc+30,4);
 if(!pid)return 0;
 U32 a=68,d=sizeof(SqlRpc);
 snprintf(shm_name,sizeof(shm_name),"ARDsql%08x%08x",pid,tick());
 __asm__ volatile("int $0x40":"+a"(a),"+d"(d):"b"(22),"c"(shm_name),"S"(9):"memory","cc");
 if(!a||d){str_copy(last_error,sizeof(last_error),"Cannot allocate SQL IPC");return 0;}
 rpc=(SqlRpc*)(uintptr_t)a;memset(rpc,0,sizeof(*rpc));
 rpc->magic=RPC_MAGIC;rpc->parent_pid=pid;
 str_copy(rpc->libc_path,sizeof(rpc->libc_path),libc);
 str_copy(rpc->sql_path,sizeof(rpc->sql_path),sql);
 rpc_barrier();rpc->state=RPC_START;
 Launch req={7,0,(U32)(uintptr_t)shm_name,0,0,0,(U32)(uintptr_t)helper};
 I32 result=(I32)_ksys1(70,(unsigned long)&req);
 if(result<=0){str_copy(last_error,sizeof(last_error),"Cannot launch SQL helper");stop_server();return 0;}
 helper_pid=(U32)result;
 U32 start=tick();
 while(alive()&&rpc->state==RPC_START&&(U32)(tick()-start)<1500u)sleep_tick();
 rpc_barrier();
 if(rpc->state!=RPC_READY){
  str_copy(last_error,sizeof(last_error),rpc->error[0]?rpc->error:"Legacy runtime did not initialize (check libraries)");
  stop_server();return 0;
 }
 ++generation;return 1;
}
static int transfer(void)
{
 rpc_barrier();rpc->state=RPC_REQUEST;
 U32 start=tick();
 while(alive()&&rpc->state!=RPC_RESPONSE&&rpc->state!=RPC_FAILED&&
       rpc->state!=RPC_CLOSED&&(U32)(tick()-start)<1500u)sleep_tick();
 rpc_barrier();
 if(rpc->state==RPC_RESPONSE)return 1;
 str_copy(last_error,sizeof(last_error),"SQL helper stopped or timed out");
 stop_server();return 0;
}
#endif
static int request(U32 op,U32 h,U32 index,U32 flags,const char *payload)
{
 if(!rpc)return 0;
 size_t n=payload?strlen(payload):0;
 if(n>=RPC_BYTES){str_copy(last_error,sizeof(last_error),"SQL IPC request too large");return 0;}
 rpc->op=op;rpc->handle=h;rpc->index=index;rpc->flags=flags;rpc->length=(U32)n;
 rpc->count=0;rpc->value=0;rpc->error[0]=0;
 if(payload)memcpy(rpc->data,payload,n+1);else rpc->data[0]=0;
 if(!transfer())return 0;
 if(rpc->error[0]){
  rpc->error[sizeof(rpc->error)-1]=0;str_copy(last_error,sizeof(last_error),rpc->error);
 }
 return 1;
}
static int gooddb(ArtDb *d){return d&&rpc&&d->generation==generation;}
static int goodstmt(ArtStmt *s){return s&&rpc&&s->generation==generation;}
const char *art_sql_backend(void){return "pe-helper";}
int art_sql_ready(void)
{
 if(!start_server())return 0;
 if(!request(RPC_VERSION,0,0,0,NULL)||rpc->result||rpc->length>=sizeof(version)||rpc->data[rpc->length]){
  stop_server();return 0;
 }
 str_copy(version,sizeof(version),(char*)rpc->data);return 1;
}
const char *art_sql_version(void)
{return strcmp(version,"unavailable")?version:last_error;}
int art_sql_verified(void)
{
#ifdef ARTSQL_HOST
 return 1;
#else
 char line[48];FILE *f=fopen("sql.ready","rb");if(!f)return 0;
 int ok=fgets(line,sizeof(line),f)&&!strcmp(line,"ARTSQL2 pe-helper\n");fclose(f);return ok;
#endif
}
int art_sql_mark_verified(void)
{
 FILE *f=fopen("sql.ready","wb");if(!f)return 0;
 int ok=fputs("ARTSQL2 pe-helper\n",f)>=0;if(fclose(f))ok=0;return ok;
}
int art_sql_open(const char *path,int writable,ArtDb **out)
{
 if(!out)return 0;
 *out=NULL;
 if(!path||!art_sql_ready())return 0;
#ifdef ARTSQL_RPC_TEST
 const char *dbpath=path;
#else
 char absolute[RPC_PATH];if(!absolute_path(absolute,sizeof(absolute),path)){if(!db_count)stop_server();return 0;}
 const char *dbpath=absolute;
#endif
 ArtDb *d=calloc(1,sizeof(*d));
 if(!d||!request(RPC_OPEN,0,0,writable,dbpath)||rpc->result||!rpc->value){
  free(d);if(!db_count)stop_server();return 0;
 }
 d->handle=rpc->value;d->generation=generation;++db_count;
 if(!art_sql_exec(d,"PRAGMA foreign_keys=ON")){art_sql_close(d);return 0;}
 *out=d;return 1;
}
void art_sql_close(ArtDb *d)
{
 if(!d)return;
 if(gooddb(d)){
  request(RPC_CLOSE,d->handle,0,0,NULL);
  if(db_count)--db_count;
  if(!db_count)stop_server();
 }
 free(d);
}
int art_sql_exec(ArtDb *d,const char *q)
{return gooddb(d)&&q&&request(RPC_EXEC,d->handle,0,0,q)&&rpc->result==0;}
int art_sql_prepare(ArtDb *d,const char *q,ArtStmt **out)
{
 if(!out)return 0;
 *out=NULL;
 if(!gooddb(d)||!q)return 0;
 ArtStmt *s=calloc(1,sizeof(*s));if(!s)return 0;
 if(!request(RPC_PREPARE,d->handle,0,0,q)||rpc->result||!rpc->value){free(s);return 0;}
 s->generation=generation;s->handle=rpc->value;*out=s;return 1;
}
int art_sql_int(ArtStmt *s,int i,int value)
{return goodstmt(s)&&i>0&&request(RPC_BIND_INT,s->handle,(U32)i,(U32)value,NULL)&&rpc->result==0;}
int art_sql_text(ArtStmt *s,int i,const char *value)
{return goodstmt(s)&&i>0&&value&&request(RPC_BIND_TEXT,s->handle,(U32)i,0,value)&&rpc->result==0;}
int art_sql_step(ArtStmt *s)
{
 if(!goodstmt(s))return -1;
 free(s->row);s->row=NULL;s->columns=0;s->length=0;
 if(!request(RPC_STEP,s->handle,0,0,NULL))return -1;
 if(rpc->result!=RPC_ROW)return (int)rpc->result;
 if(rpc->length>RPC_BYTES||rpc->count>rpc->length/sizeof(RpcCell))return -1;
 s->row=malloc(rpc->length?rpc->length:1);if(!s->row)return -1;
 s->length=rpc->length;s->columns=rpc->count;
 memcpy(s->row,rpc->data,s->length);return RPC_ROW;
}
static int cell(ArtStmt *s,int i,RpcCell *c)
{
 if(!s||!s->row||i<0||(U32)i>=s->columns)return 0;
 memcpy(c,s->row+(U32)i*sizeof(*c),sizeof(*c));return 1;
}
int art_sql_col_int(ArtStmt *s,int i){RpcCell c;return cell(s,i,&c)?c.integer:0;}
const char *art_sql_col_text(ArtStmt *s,int i)
{
 RpcCell c;if(!cell(s,i,&c)||c.is_null||c.offset>=s->length||
   c.length>=s->length-c.offset||s->row[c.offset+c.length])return NULL;
 return (char*)s->row+c.offset;
}
void art_sql_finish(ArtStmt *s)
{
 if(s){if(goodstmt(s))request(RPC_FINALIZE,s->handle,0,0,NULL);free(s->row);free(s);}
}
const char *art_sql_error(ArtDb *d)
{
 if(gooddb(d)&&request(RPC_ERROR,d->handle,0,0,NULL)&&!rpc->result){
  str_copy(d->error,sizeof(d->error),rpc->error);return d->error;
 }
 return last_error;
}
