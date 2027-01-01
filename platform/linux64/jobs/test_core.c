/* Direct dispatch test: actual SQLite state machine and real workers; only the
 * socket transport is replaced. The separate integration test uses real sockets. */
#define _GNU_SOURCE
#include <assert.h>
#define stop broker_stop
#define stopping broker_stopping
#include "broker.c"
#undef stop
#undef stopping
static ArtDb *testdb;
static int test_uid;
static JobPolicy policy={2,1,4,1,1024,1};
static int direct_call(const char *socket,const JobRequest *req,JobReply *reply){
    (void)socket;memset(reply,0,sizeof *reply);reply->version=JVERSION;reply->policy=policy;
    reply->ok=handle(testdb,test_uid,req,reply);return 1;
}
#define job_call direct_call
#include "worker.c"
#undef job_call
static JobRequest submit(const char *root,const char *input,int kind){
    JobRequest q={.version=JVERSION,.op=J_SUBMIT,.kind=kind,.start_line=kind>=J_C_DEBUG?1:0};JobReply r;
    strcpy(q.root,root);strcpy(q.workspace,"test");strcpy(q.input,input);
    assert(direct_call(NULL,&q,&r)&&r.ok&&r.count==1);q.id=r.jobs[0].id;q.op=J_STATUS;return q;
}
static Job inspect(JobRequest q){JobReply r;assert(direct_call(NULL,&q,&r)&&r.ok&&r.count==1);return r.jobs[0];}
int main(int argc,char **argv){
    assert(argc==3);test_uid=getuid();assert(art_sql_open(argv[1],1,&testdb));assert(init_schema(testdb));
    JobRequest c=submit(argv[2],"ok.c",J_C_TEST),bad=submit(argv[2],"bad.c",J_C_BUILD),lua=submit(argv[2],"a.lua",J_LUA_TEST),pdf=submit(argv[2],"word.arp",J_OFFICE_PDF);
    JobRequest q=c;JobReply r;test_uid++;
    assert(direct_call(NULL,&q,&r)&&!r.ok);q.op=J_CANCEL;assert(direct_call(NULL,&q,&r)&&!r.ok);test_uid--;
    JobRequest cancelled=submit(argv[2],"ok.c",J_C_TEST);q=cancelled;q.op=J_CANCEL;assert(direct_call(NULL,&q,&r)&&r.ok&&r.jobs[0].state==J_CANCELLED);
    for(int i=0;i<4;i++)assert(job_work("direct",argv[2],1)==0);
    assert(inspect(c).state==J_DONE&&inspect(bad).state==J_FAILED&&inspect(lua).state==J_DONE&&inspect(pdf).state==J_DONE);
    JobRequest pending=submit(argv[2],"ok.c",J_C_TEST);
    q=pending;q.op=J_CLAIM;assert(direct_call(NULL,&q,&r)&&r.ok&&r.count==1);Job active=r.jobs[0];
    assert(direct_call(NULL,&q,&r)&&r.ok&&r.count==0);
    q.op=J_FINISH;strcpy(q.token,"00000000000000000000000000000000");assert(direct_call(NULL,&q,&r)&&!r.ok);
    strcpy(q.token,active.token);assert(direct_call(NULL,&q,&r)&&r.ok);
    q=submit(argv[2],"ok.c",J_C_TEST);art_sql_close(testdb);
    assert(art_sql_open(argv[1],1,&testdb));assert(inspect(q).state==J_QUEUED);
    assert(job_work("direct",argv[2],1)==0&&inspect(q).state==J_DONE);
    JobRequest sheet=submit(argv[2],"sheet.arp",J_OFFICE_PDF),dtp=submit(argv[2],"dtp.arp",J_OFFICE_PDF);
    assert(job_work("direct",argv[2],1)==0&&inspect(sheet).state==J_DONE);
    assert(job_work("direct",argv[2],1)==0&&inspect(dtp).state==J_DONE);
    q=submit(argv[2],"slow.c",J_C_TEST);assert(job_work("direct",argv[2],1)==0&&inspect(q).code==124);
    q=submit(argv[2],"cpu.c",J_C_TEST);assert(job_work("direct",argv[2],1)==0);Job j=inspect(q);assert(j.state==J_FAILED&&(j.code==137||j.code==152)&&j.cpu_ms>500);
    q=submit(argv[2],"memory.c",J_C_TEST);assert(job_work("direct",argv[2],1)==0&&inspect(q).state==J_DONE);
    q=submit(argv[2],"log.c",J_C_TEST);assert(job_work("direct",argv[2],1)==0&&inspect(q).state==J_DONE&&inspect(q).truncated);
    puts("PASS: real wall / CPU / address-space limits and bounded logs");
    q=submit(argv[2],"a.lua",J_LUA_DEBUG);
    assert(inspect(q).start_line==1);
    assert(job_work("direct",argv[2],1)==0&&inspect(q).state==J_DONE);
    puts("PASS: debugger worker scheduled through persistent SQLite dispatch");
    art_sql_close(testdb);puts("PASS: SQLite dispatch, UID enforcement, lease ownership, real C and Lua execution, Office export and persisted queue");
    return 0;
}
