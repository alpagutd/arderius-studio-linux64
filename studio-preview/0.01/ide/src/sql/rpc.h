#ifndef ARD_SQL_RPC_H
#define ARD_SQL_RPC_H
/* Fixed-width protocol, independent of the two C runtimes. All string
   offsets are relative to data[]; no process-local pointer crosses IPC. */
typedef unsigned int U32;
typedef int I32;
typedef unsigned char U8;
_Static_assert(sizeof(U32)==4,"32-bit RPC field");
#define RPC_MAGIC 0x41535132u
#define RPC_PATH 1024
#define RPC_BYTES (1024u*1024u)
enum {RPC_START=1,RPC_READY,RPC_REQUEST,RPC_RESPONSE,RPC_STOP,RPC_FAILED,RPC_CLOSED,RPC_BUSY};
enum {RPC_VERSION=1,RPC_OPEN,RPC_CLOSE,RPC_EXEC,RPC_PREPARE,RPC_BIND_INT,RPC_BIND_TEXT,RPC_STEP,RPC_FINALIZE,RPC_ERROR};
enum {RPC_OK=0,RPC_ERR=1,RPC_ROW=100,RPC_DONE=101};
typedef struct {I32 integer;U32 offset,length,is_null;} RpcCell;
typedef struct {
 U32 magic,parent_pid;
 volatile U32 state;
 U32 op,handle,index,flags,length,result,value,count;
 char libc_path[RPC_PATH],sql_path[RPC_PATH];
 char error[256];
 U8 data[RPC_BYTES];
} SqlRpc;
static inline void rpc_barrier(void){__asm__ __volatile__("":::"memory");}
#endif
