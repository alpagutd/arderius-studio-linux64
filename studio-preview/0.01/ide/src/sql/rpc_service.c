#include "rpc.h"
/* The native build calls PE import thunks; host tests link the actual
   host SQLite ABI instead. This file has no CRT dependency. */
typedef struct sqlite3 Db;
typedef struct sqlite3_stmt St;
extern int sqlite3_open_v2(const char *,Db **,int,const char *);
extern int sqlite3_close(Db *);
extern int sqlite3_exec(Db *,const char *,void *,void *,char **);
extern int sqlite3_prepare_v2(Db *,const char *,int,St **,const char **);
extern int sqlite3_bind_int(St *,int,int);
extern int sqlite3_bind_text(St *,int,const char *,int,void(*)(void*));
extern int sqlite3_step(St *);
extern int sqlite3_column_int(St *,int);
extern const unsigned char *sqlite3_column_text(St *,int);
extern int sqlite3_column_bytes(St *,int);
extern int sqlite3_column_count(St *);
extern int sqlite3_finalize(St *);
extern const char *sqlite3_errmsg(Db *);
extern const char *sqlite3_libversion(void);
/* Resource handles, not file sizes or document limits. */
#define DB_SLOTS 32u
#define ST_SLOTS 256u
static Db *dbs[DB_SLOTS];
static St *sts[ST_SLOTS];
static U32 owner[ST_SLOTS];
static void bytes(void *dst,const void *src,U32 n)
{U8 *d=dst;const U8 *s=src;while(n--)*d++=*s++;}
static void message(SqlRpc *r,const char *s)
{U32 n=0;if(s)while(s[n]&&n<sizeof(r->error)-1){r->error[n]=s[n];++n;}r->error[n]=0;}
static int string_ok(SqlRpc *r)
{return r->length<RPC_BYTES&&r->data[r->length]==0;}
static U32 find_db(void){for(U32 i=0;i<DB_SLOTS;++i)if(!dbs[i])return i+1;return 0;}
static U32 find_st(void){for(U32 i=0;i<ST_SLOTS;++i)if(!sts[i])return i+1;return 0;}
void ard_rpc_cleanup(void)
{
 for(U32 i=0;i<ST_SLOTS;++i)if(sts[i]){sqlite3_finalize(sts[i]);sts[i]=0;owner[i]=0;}
 for(U32 i=0;i<DB_SLOTS;++i)if(dbs[i]){sqlite3_close(dbs[i]);dbs[i]=0;}
}
static int row(SqlRpc *r,St *s)
{
 int n=sqlite3_column_count(s);
 if(n<0||(U32)n>RPC_BYTES/sizeof(RpcCell))return RPC_ERR;
 U32 pos=(U32)n*sizeof(RpcCell);
 for(int i=0;i<n;++i){
  RpcCell c={sqlite3_column_int(s,i),0,0,0};
  const U8 *txt=sqlite3_column_text(s,i);
  if(!txt)c.is_null=1;
  else {
   int size=sqlite3_column_bytes(s,i);
   if(size<0||(U32)size>=RPC_BYTES-pos)return RPC_ERR;
   c.offset=pos;c.length=(U32)size;bytes(r->data+pos,txt,c.length);
   pos+=c.length;r->data[pos++]=0;
  }
  bytes(r->data+(U32)i*sizeof(c),&c,sizeof(c));
 }
 r->count=(U32)n;r->length=pos;return RPC_ROW;
}
void ard_rpc_dispatch(SqlRpc *r)
{
 U32 h=r->handle,slot;Db *d=h&&h<=DB_SLOTS?dbs[h-1]:0;
 St *s=h&&h<=ST_SLOTS?sts[h-1]:0;int rc=RPC_ERR;
 r->value=0;r->count=0;r->error[0]=0;
 switch(r->op){
 case RPC_VERSION: {
  const char *v=sqlite3_libversion();U32 n=0;while(v[n]&&n<255)++n;
  bytes(r->data,v,n);r->data[n]=0;r->length=n;rc=0;break;}
 case RPC_OPEN:
  if(string_ok(r)&&(slot=find_db())){
   Db *next=0;rc=sqlite3_open_v2((char*)r->data,&next,r->flags?6:1,0);
   if(!rc){dbs[slot-1]=next;r->value=slot;}
   else if(next){message(r,sqlite3_errmsg(next));sqlite3_close(next);}
  }break;
 case RPC_CLOSE:
  if(d){rc=sqlite3_close(d);if(!rc)dbs[h-1]=0;}break;
 case RPC_EXEC:if(d&&string_ok(r))rc=sqlite3_exec(d,(char*)r->data,0,0,0);break;
 case RPC_PREPARE:
  if(d&&string_ok(r)&&(slot=find_st())){
   St *next=0;rc=sqlite3_prepare_v2(d,(char*)r->data,-1,&next,0);
   if(!rc&&next){sts[slot-1]=next;owner[slot-1]=h;r->value=slot;}
   else {if(next)sqlite3_finalize(next);rc=RPC_ERR;}
  }break;
 case RPC_BIND_INT:if(s)rc=sqlite3_bind_int(s,(int)r->index,(int)r->flags);break;
 case RPC_BIND_TEXT:if(s&&string_ok(r))rc=sqlite3_bind_text(s,(int)r->index,(char*)r->data,(int)r->length,(void(*)(void*))-1);break;
 case RPC_STEP:
  if(s){rc=sqlite3_step(s);if(rc==RPC_ROW){rc=row(r,s);if(rc!=RPC_ROW)message(r,"SQL row exceeds RPC message capacity");}}
  break;
 case RPC_FINALIZE:
  if(s){rc=sqlite3_finalize(s);sts[h-1]=0;owner[h-1]=0;}break;
 case RPC_ERROR:if(d){message(r,sqlite3_errmsg(d));rc=0;}break;
 default:break;
 }
 if(rc&&rc!=RPC_ROW&&rc!=RPC_DONE&&!r->error[0]){
  Db *err=0;
  if(r->op==RPC_EXEC||r->op==RPC_PREPARE||r->op==RPC_CLOSE)err=d;
  else if(h&&h<=ST_SLOTS&&owner[h-1])err=dbs[owner[h-1]-1];
  message(r,err?sqlite3_errmsg(err):"SQLite request failed");
 }
 r->result=(U32)rc;
}
