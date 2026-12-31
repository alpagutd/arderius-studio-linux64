/* Standalone legacy-runtime bootstrap. The IDE's newer newlib is never
   replaced or mixed with this helper's legacy libc. Only this process
   maps the trusted system-supplied libc.dll. */
#include "rpc.h"
extern char command_line[],sql_import_name[];
extern void ard_rpc_dispatch(SqlRpc *);
extern void ard_rpc_cleanup(void);
static SqlRpc *channel;
static U32 sys(U32 a,U32 b,U32 c){__asm__ volatile("int $0x40":"+a"(a):"b"(b),"c"(c):"memory","cc");return a;}
static void *kernel_file(const char *p,U32 *n)
{
 U32 a=68,d=0;
 __asm__ volatile("int $0x40":"+a"(a),"+d"(d):"b"(27),"c"(p):"memory","cc");
 *n=d;return (void*)a;
}
static U32 rd16(const U8 *p){return (U32)p[0]|(U32)p[1]<<8;}
static U32 rd32(const U8 *p){return rd16(p)|(rd16(p+2)<<16);}
static void wr16(U8 *p,U32 v){p[0]=(U8)v;p[1]=(U8)(v>>8);}
static void wr32(U8 *p,U32 v){wr16(p,v);wr16(p+2,v>>16);}
static int range(U32 off,U32 size,U32 total){return off<=total&&size<=total-off;}
static void copy(U8 *d,const U8 *s,U32 n){while(n--)*d++=*s++;}
static void zero(U8 *d,U32 n){while(n--)*d++=0;}
static int bounded(const char *s,U32 n){for(U32 i=0;i<n;++i)if(!s[i])return 1;return 0;}
static void fail(const char *why)
{
 if(channel){
  U32 n=0;while(why[n]&&n<sizeof(channel->error)-1){channel->error[n]=why[n];++n;}
  channel->error[n]=0;rpc_barrier();channel->state=RPC_FAILED;
 }
 sys((U32)-1,0,0);for(;;){}
}
static U8 *map_libc(const char *path,U32 *entry)
{
 U32 size=0;U8 *raw=kernel_file(path,&size),*img=0;
 if(!raw)return 0;
 if(size<64||rd16(raw)!=0x5a4d)goto bad;
 U32 nt=rd32(raw+60);
 if(!range(nt,24,size)||rd32(raw+nt)!=0x4550||rd16(raw+nt+4)!=0x14c)goto bad;
 U32 ns=rd16(raw+nt+6),opts=rd16(raw+nt+20),o=nt+24;
 if(!ns||ns>96||opts<144||!range(o,opts,size)||rd16(raw+o)!=0x10b||rd32(raw+o+92)<6)goto bad;
 U32 sec=o+opts;
 if(!range(sec,ns*40,size))goto bad;
 U32 imagesize=rd32(raw+o+56),headers=rd32(raw+o+60),ep=rd32(raw+o+16);
 if(!imagesize||imagesize>64u*1024u*1024u||!ep||!range(ep,1,imagesize)||
    !range(0,headers,size)||!range(0,headers,imagesize)||headers<sec+ns*40)goto bad;
 /* The legacy libc itself is the root loader and must be self-contained. */
 if(rd32(raw+o+108)!=0 && rd32(raw+o+104)!=0)goto bad;
 img=(U8*)sys(68,12,imagesize);if(!img)goto bad;
 zero(img,imagesize);copy(img,raw,headers);
 for(U32 i=0;i<ns;++i){
  U8 *s=raw+sec+40*i;U32 va=rd32(s+12),n=rd32(s+16),off=rd32(s+20);
  if(!range(va,rd32(s+8),imagesize)||!range(va,n,imagesize)||!range(off,n,size))goto bad;
  if(n)copy(img+va,raw+off,n);
 }
 U32 delta=(U32)img-rd32(raw+o+28),rel=rd32(raw+o+136),rn=rd32(raw+o+140);
 if(!range(rel,rn,imagesize)||(!rn&&delta))goto bad;
 for(U32 at=0;at<rn;){
  if(rn-at<8)goto bad;
  U32 va=rd32(img+rel+at),block=rd32(img+rel+at+4);
  if(!block)break;
  if(block<8||block>rn-at||(block&1))goto bad;
  for(U32 i=8;i<block;i+=2){
   U32 v=rd16(img+rel+at+i),type=v>>12,off=v&4095u;
   if(!type)continue;
   if(va>0xffffffffu-off)goto bad;
   off+=va;
   if(type==3){if(!range(off,4,imagesize))goto bad;wr32(img+off,rd32(img+off)+delta);}
   else if(type==1||type==2){if(!range(off,2,imagesize))goto bad;wr16(img+off,rd16(img+off)+(type==1?delta>>16:delta));}
   else goto bad;
  }
  at+=block;
 }
 sys(68,13,(U32)raw);*entry=ep;return img;
bad:
 if(img)sys(68,13,(U32)img);
 sys(68,13,(U32)raw);return 0;
}
void ard_boot(void)
{
 if(!bounded(command_line,31)||!command_line[0])fail("Invalid SQL session");
 U32 a=68,d=0;
 __asm__ volatile("int $0x40":"+a"(a),"+d"(d):"b"(22),"c"(command_line),"S"(1):"memory","cc");
 if(!a||d<sizeof(SqlRpc))fail("SQL session unavailable");
 channel=(SqlRpc*)a;
 if(channel->magic!=RPC_MAGIC||channel->state!=RPC_START||
    !bounded(channel->libc_path,RPC_PATH)||!bounded(channel->sql_path,RPC_PATH))fail("Invalid SQL session");
 copy((U8*)sql_import_name,(U8*)channel->sql_path,RPC_PATH);
 U32 ep=0;U8 *lib=map_libc(channel->libc_path,&ep);
 if(!lib)fail("Legacy libc PE load failed");
 /* Official old libc entry initializes its runtime, links the app's
    import descriptors, then invokes the main pointer in MENUET02. */
 void (*entry)(void*)=(void(*)(void*))(lib+ep);
 entry(lib);
 fail("Legacy libc unexpectedly returned");
}
int ard_service_main(int argc,char **argv,char **envp)
{
 (void)argc;(void)argv;(void)envp;
 if(!channel||channel->magic!=RPC_MAGIC)return 1;
 rpc_barrier();channel->state=RPC_READY;
 U32 last=sys(26,9,0);
 for(;;){
  U32 state=channel->state;
  if(state==RPC_STOP)break;
  if(state==RPC_REQUEST){
   channel->state=RPC_BUSY;rpc_barrier();
   ard_rpc_dispatch(channel);rpc_barrier();
   if(channel->state==RPC_STOP)break;
   channel->state=RPC_RESPONSE;last=sys(26,9,0);
  }else {
   U32 now=sys(26,9,0);
   if((U32)(now-last)>=100u){
    if(!sys(18,21,channel->parent_pid))break;
    last=now;
   }
   sys(5,1,0);
  }
 }
 ard_rpc_cleanup();rpc_barrier();channel->state=RPC_CLOSED;
 return 0;
}
