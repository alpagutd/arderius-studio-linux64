#define _GNU_SOURCE
#include "job.h"
#include "engine.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>
static volatile sig_atomic_t stop;
static void stopping(int sig){(void)sig;stop=1;}
static const char schema[]=
 "CREATE TABLE IF NOT EXISTS job("
 "id INTEGER PRIMARY KEY AUTOINCREMENT,uid INTEGER NOT NULL,root TEXT NOT NULL,"
 "workspace TEXT NOT NULL,input TEXT NOT NULL,kind INTEGER NOT NULL,state INTEGER NOT NULL DEFAULT 1,"
 "cancel INTEGER NOT NULL DEFAULT 0,code INTEGER NOT NULL DEFAULT 0,wall_ms INTEGER NOT NULL DEFAULT 0,"
 "cpu_ms INTEGER NOT NULL DEFAULT 0,rss_kib INTEGER NOT NULL DEFAULT 0,truncated INTEGER NOT NULL DEFAULT 0,"
 "token TEXT NOT NULL DEFAULT '',result TEXT NOT NULL DEFAULT '',detail TEXT NOT NULL DEFAULT '',"
 "submitted TEXT NOT NULL DEFAULT (datetime('now')),started TEXT NOT NULL DEFAULT '',finished TEXT NOT NULL DEFAULT '',"
 "lease INTEGER NOT NULL DEFAULT 0,start_line INTEGER NOT NULL DEFAULT 0);"
 "CREATE INDEX IF NOT EXISTS job_owner ON job(uid,id DESC);"
 "CREATE INDEX IF NOT EXISTS job_pending ON job(state,uid,root,id);"
 "PRAGMA user_version=2;";
#define FIELDS "id,uid,kind,state,cancel,code,wall_ms,cpu_ms,rss_kib,truncated,root,workspace,input,token,result,detail,submitted,started,finished,start_line"
static void msg(JobReply *r,const char *s){snprintf(r->message,sizeof r->message,"%s",s);}
static int row(ArtStmt *s,Job *j){
    memset(j,0,sizeof *j);
    int *ints[]={&j->id,&j->uid,&j->kind,&j->state,&j->cancel,&j->code,&j->wall_ms,&j->cpu_ms,&j->rss_kib,&j->truncated};
    for(int i=0;i<10;i++)*ints[i]=art_sql_col_int(s,i);
    char *texts[]={j->root,j->workspace,j->input,j->token,j->result,j->detail,j->submitted,j->started,j->finished};
    size_t sizes[]={sizeof j->root,sizeof j->workspace,sizeof j->input,sizeof j->token,sizeof j->result,sizeof j->detail,sizeof j->submitted,sizeof j->started,sizeof j->finished};
    for(int i=0;i<9;i++){const char *p=art_sql_col_text(s,10+i);if(!p||strlen(p)>=sizes[i])return 0;strcpy(texts[i],p);}j->start_line=art_sql_col_int(s,19);return 1;
}
static int exec_done(ArtStmt *s,int bound){int ok=bound&&art_sql_step(s)==ARTSQL_DONE;art_sql_finish(s);return ok;}
static int scalar(ArtDb *db,const char *sql,int bind,int *n){
    ArtStmt *s=NULL;if(!art_sql_prepare(db,sql,&s))return 0;
    int ok=(!bind||art_sql_int(s,1,bind))&&art_sql_step(s)==ARTSQL_ROW;
    if(ok)*n=art_sql_col_int(s,0);art_sql_finish(s);return ok;
}
static int init_schema(ArtDb *db){
    int ver=0;if(!scalar(db,"PRAGMA user_version",0,&ver)||ver<0||ver>2)return 0;
    if(!art_sql_exec(db,"BEGIN IMMEDIATE"))return 0;
    int ok=ver!=1||art_sql_exec(db,"ALTER TABLE job ADD COLUMN start_line INTEGER NOT NULL DEFAULT 0");
    if(ok)ok=art_sql_exec(db,schema);
    if(ok&&art_sql_exec(db,"COMMIT"))return 1;
    art_sql_exec(db,"ROLLBACK");return 0;
}
static int get(ArtDb *db,int uid,int id,JobReply *r){
    ArtStmt *s=NULL;if(!art_sql_prepare(db,"SELECT " FIELDS " FROM job WHERE uid=? AND id=?",&s))return 0;
    int ok=art_sql_int(s,1,uid)&&art_sql_int(s,2,id)&&art_sql_step(s)==ARTSQL_ROW&&row(s,&r->jobs[0]);
    art_sql_finish(s);if(ok)r->count=1;return ok;
}
static int changed(ArtDb *db){int n=0;return scalar(db,"SELECT changes()",0,&n)&&n==1;}
static int random_token(char *out){
    unsigned char b[16];size_t at=0;while(at<sizeof b){ssize_t n=getrandom(b+at,sizeof b-at,0);if(n<0&&errno==EINTR)continue;if(n<=0)return 0;at+=(size_t)n;}
    for(size_t i=0;i<sizeof b;i++)snprintf(out+i*2,3,"%02x",b[i]);return 1;
}
static int claim(ArtDb *db,int uid,const JobRequest *q,JobReply *r){
    if(!art_sql_exec(db,"BEGIN IMMEDIATE"))return 0;
    int all=0,mine=0,id=0,ok=0;
    ArtStmt *s=NULL;
    if(!scalar(db,"SELECT count(*) FROM job WHERE state=2",0,&all)||
       !scalar(db,"SELECT count(*) FROM job WHERE state=2 AND uid=?",uid,&mine))goto end;
    if(all>=r->policy.slots||mine>=r->policy.per_user){ok=1;goto end;}
    if(!art_sql_prepare(db,"SELECT id FROM job WHERE state=1 AND uid=? AND root=? ORDER BY id LIMIT 1",&s))goto end;
    if(!art_sql_int(s,1,uid)||!art_sql_text(s,2,q->root))goto end;
    int rc=art_sql_step(s);
    if(rc==ARTSQL_DONE){ok=1;goto end;}if(rc!=ARTSQL_ROW)goto end;
    id=art_sql_col_int(s,0);art_sql_finish(s);s=NULL;
    char token[33],result[64];if(!random_token(token))goto end;
    snprintf(result,sizeof result,"job-%d-%.12s",id,token);
    if(!art_sql_prepare(db,"UPDATE job SET state=2,token=?,result=?,started=datetime('now'),lease=strftime('%s','now') WHERE uid=? AND id=? AND state=1",&s))goto end;
    ok=art_sql_text(s,1,token)&&art_sql_text(s,2,result)&&art_sql_int(s,3,uid)&&art_sql_int(s,4,id)&&art_sql_step(s)==ARTSQL_DONE;
    art_sql_finish(s);s=NULL;
    ok=ok&&changed(db)&&get(db,uid,id,r);
end:
    if(s)art_sql_finish(s);
    if(ok&&art_sql_exec(db,"COMMIT"))return 1;
    art_sql_exec(db,"ROLLBACK");r->count=0;return 0;
}
static int handle(ArtDb *db,int uid,const JobRequest *q,JobReply *r){
    if(q->version!=JVERSION||uid<=0){msg(r,"Invalid protocol version or OS identity");return 0;}
    if(!art_sql_exec(db,"UPDATE job SET state=6,finished=datetime('now'),code=125,detail='Worker lease expired; outcome unknown' WHERE state=2 AND lease<CAST(strftime('%s','now') AS INTEGER)-30"))return 0;
    ArtStmt *s=NULL;
    if(q->op==J_PING)return 1;
    if(q->op==J_SUBMIT){
        if(!job_text(q->root,sizeof q->root)||q->root[0]!='/'||!job_name(q->workspace)||!job_path(q->input)||q->kind<J_C_BUILD||q->kind>J_LUA_DEBUG){msg(r,"Invalid job kind, root, workspace or source");return 0;}
        if((q->kind>=J_C_DEBUG&&q->start_line<1)||(q->kind<J_C_DEBUG&&q->start_line!=0)){msg(r,"Invalid initial breakpoint");return 0;}
        if(!art_sql_prepare(db,"INSERT INTO job(uid,root,workspace,input,kind,start_line) VALUES(?,?,?,?,?,?)",&s))return 0;
        int ok=exec_done(s,art_sql_int(s,1,uid)&&art_sql_text(s,2,q->root)&&art_sql_text(s,3,q->workspace)&&art_sql_text(s,4,q->input)&&art_sql_int(s,5,q->kind)&&art_sql_int(s,6,q->start_line));
        int id=0;return ok&&scalar(db,"SELECT last_insert_rowid()",0,&id)&&get(db,uid,id,r);
    }
    if(q->op==J_CLAIM){
        if(!job_text(q->root,sizeof q->root)||q->root[0]!='/'){msg(r,"Invalid worker root");return 0;}
        return claim(db,uid,q,r);
    }
    if(q->op==J_LIST){
        if(q->id<0||!art_sql_prepare(db,"SELECT " FIELDS " FROM job WHERE uid=? AND (?=0 OR id<?) ORDER BY id DESC LIMIT 8",&s))return 0;
        int ok=art_sql_int(s,1,uid)&&art_sql_int(s,2,q->id)&&art_sql_int(s,3,q->id),rc=0;
        while(ok&&(rc=art_sql_step(s))==ARTSQL_ROW){if(r->count==JROWS||!row(s,&r->jobs[r->count])){ok=0;break;}r->count++;}
        art_sql_finish(s);return ok&&rc==ARTSQL_DONE;
    }
    if(q->id<=0){msg(r,"Invalid job ID");return 0;}
    if(q->op==J_STATUS){if(get(db,uid,q->id,r))return 1;msg(r,"Job not found");return 0;}
    if(q->op==J_CANCEL){
        if(!art_sql_prepare(db,"UPDATE job SET cancel=1,state=CASE WHEN state=1 THEN 5 ELSE state END,finished=CASE WHEN state=1 THEN datetime('now') ELSE finished END,code=CASE WHEN state=1 THEN 130 ELSE code END WHERE uid=? AND id=? AND state IN(1,2)",&s))return 0;
        return exec_done(s,art_sql_int(s,1,uid)&&art_sql_int(s,2,q->id))&&get(db,uid,q->id,r);
    }
    if(!job_text(q->token,sizeof q->token)||strlen(q->token)!=32){msg(r,"Invalid worker lease");return 0;}
    if(q->op==J_HEART){
        if(!art_sql_prepare(db,"UPDATE job SET lease=strftime('%s','now') WHERE uid=? AND id=? AND state=2 AND token=?",&s))return 0;
        if(exec_done(s,art_sql_int(s,1,uid)&&art_sql_int(s,2,q->id)&&art_sql_text(s,3,q->token))&&changed(db))return get(db,uid,q->id,r);
        msg(r,"Lease lost");return 0;
    }
    if(q->op==J_FINISH){
        if(q->code<0||q->code>255||q->wall_ms<0||q->cpu_ms<0||q->rss_kib<0||q->truncated<0||q->truncated>1||
           !memchr(q->detail,0,sizeof q->detail)){msg(r,"Invalid job result");return 0;}
        if(!art_sql_prepare(db,"UPDATE job SET state=CASE WHEN cancel=1 THEN 5 WHEN ?=0 THEN 3 ELSE 4 END,code=CASE WHEN cancel=1 THEN 130 ELSE ? END,wall_ms=?,cpu_ms=?,rss_kib=?,truncated=?,detail=?,finished=datetime('now') WHERE uid=? AND id=? AND state=2 AND token=?",&s))return 0;
        int ok=exec_done(s,art_sql_int(s,1,q->code)&&art_sql_int(s,2,q->code)&&art_sql_int(s,3,q->wall_ms)&&art_sql_int(s,4,q->cpu_ms)&&art_sql_int(s,5,q->rss_kib)&&art_sql_int(s,6,q->truncated)&&art_sql_text(s,7,q->detail)&&art_sql_int(s,8,uid)&&art_sql_int(s,9,q->id)&&art_sql_text(s,10,q->token));
        if(ok&&changed(db))return get(db,uid,q->id,r);
        msg(r,"Lease lost");return 0;
    }
    msg(r,"Unknown operation");return 0;
}
static int socket_parent(const char *path){
    char p[JPATH];size_t n=strlen(path);if(n<2||n>=sizeof p||*path!='/')return 0;strcpy(p,path);
    char *slash=strrchr(p,'/');if(slash==p||!slash[1])return 0;*slash=0;
    int fd=open(p,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;
    int ok=fd>=0&&!fstat(fd,&st)&&st.st_uid==getuid()&&!(st.st_mode&022);if(fd>=0)close(fd);return ok;
}
static int listen_socket(const char *path){
    struct sockaddr_un sa={.sun_family=AF_UNIX};struct stat st;
    if(strlen(path)>=sizeof sa.sun_path||!socket_parent(path)){fprintf(stderr,"Socket parent must be owned by broker and not writable by group/others\n");return -1;}
    strcpy(sa.sun_path,path);
    if(!lstat(path,&st)){
        if(!S_ISSOCK(st.st_mode)||st.st_uid!=getuid())return -1;
        int test=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0);if(test<0)return -1;
        int rc=connect(test,(struct sockaddr*)&sa,sizeof sa),e=errno;close(test);
        if(!rc||e!=ECONNREFUSED||unlink(path))return -1;
    }else if(errno!=ENOENT)return -1;
    int fd=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0);if(fd<0)return -1;
    if(bind(fd,(struct sockaddr*)&sa,sizeof sa)){perror("bind queue socket");close(fd);return -1;}
    if(chmod(path,0660)||listen(fd,16)){close(fd);unlink(path);return -1;}return fd;
}
int job_serve(const char *socket,const char *state,JobPolicy policy){
    if(mkdir(state,0700)&&errno!=EEXIST){perror("Queue state");return 1;}
    int dir=job_open_root(state);if(dir<0){fprintf(stderr,"Queue state must be private and owned by broker\n");return 1;}
    int lock=openat(dir,"broker.lock",O_CREAT|O_RDWR|O_NOFOLLOW|O_CLOEXEC,0600);
    if(lock<0||flock(lock,LOCK_EX|LOCK_NB)){fprintf(stderr,"Queue state already locked or unavailable\n");if(lock>=0)close(lock);close(dir);return 1;}
    struct stat st;int rc=fstatat(dir,"queue.db",&st,AT_SYMLINK_NOFOLLOW);
    if((!rc&&(!S_ISREG(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&077)))||(rc&&errno!=ENOENT)){fprintf(stderr,"Unsafe queue database\n");close(lock);close(dir);return 1;}
    char dbpath[JPATH];snprintf(dbpath,sizeof dbpath,"/proc/self/fd/%d/queue.db",dir);
    ArtDb *db=NULL;
    if(!art_sql_open(dbpath,1,&db)||!art_sql_exec(db,"PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL;")||!init_schema(db)){
        fprintf(stderr,"Unable to initialize SQLite queue: %s\n",art_sql_error(db));art_sql_close(db);close(lock);close(dir);return 1;}
    int fd=listen_socket(socket);
    if(fd<0){fprintf(stderr,"Cannot listen on queue socket: %s\n",socket);art_sql_close(db);close(lock);close(dir);return 1;}
    struct sigaction sa={.sa_handler=stopping};sigemptyset(&sa.sa_mask);sigaction(SIGINT,&sa,NULL);sigaction(SIGTERM,&sa,NULL);
    fprintf(stderr,"Arderius Job Server ready: SQLite %s, slots=%d, per-user=%d\n",art_sql_version(),policy.slots,policy.per_user);
    while(!stop){
        int client=accept4(fd,NULL,NULL,SOCK_CLOEXEC);if(client<0){if(errno==EINTR)continue;perror("accept");break;}
        struct ucred cred;socklen_t len=sizeof cred;struct timeval tv={2,0};
        setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);setsockopt(client,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv);
        JobRequest q;JobReply r={.version=JVERSION,.policy=policy};
        ssize_t n=recv(client,&q,sizeof q,MSG_TRUNC);
        if(n==(ssize_t)sizeof q&&!getsockopt(client,SOL_SOCKET,SO_PEERCRED,&cred,&len)&&cred.uid>0&&cred.uid<=INT_MAX){
            r.ok=handle(db,(int)cred.uid,&q,&r);
            if(!r.ok&&!r.message[0])msg(&r,"Queue operation failed");
            if(!r.ok)r.count=0;
        }else msg(&r,"Invalid request or OS credentials");
        (void)send(client,&r,sizeof r,MSG_NOSIGNAL);close(client);
    }
    close(fd);unlink(socket);art_sql_close(db);close(lock);close(dir);return 0;
}
