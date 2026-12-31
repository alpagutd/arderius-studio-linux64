#include "toolchains.h"
#include "../config.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#ifndef ARD_TOOLS_HOST
#include <kolibrios/syscall.h>
#endif

static const char *const names[ARD_TOOL_COUNT]={"Free Pascal","Tiny C","XDPascal","SQLite DLL","legacy libc","SQLite CLI"};
static const char *const paths[][8]={
 {"develop/fpc/ppc386.kex","develop/fpc/fpc.kex","fpc/bin/fpc.kex","compiler/fpc/bin/fpc.kex","fpc.kex","ppc386.kex",0},
 {"develop/tcc/tcc","develop/tcc/tcc.kex","tcc/tcc","tcc","tcc.kex",0},
 {"develop/XDPascal/xdpk.kex","XDPascal/xdpk.kex","xdpk.kex",0},
 {"lib/sqlite3.dll","library/sqlite3.dll","sqlite3.dll",0},
 {"lib/libc.dll","library/libc.dll","libc.dll",0},
 {"develop/sqlite3/sqlite3","sqlite3/sqlite3","sqlite3",0}
};
typedef struct {
 ArdTools *out;ArdList list;ArdCheck check;void *ctx;
 char device[ARD_PATH];
} Scan;
static int join(char *out,size_t n,const char *base,const char *part)
{
 int r=snprintf(out,n,"%s%s%s",base,*base&&base[strlen(base)-1]!='/'?"/":"",part);
 return r>=0&&(size_t)r<n;
}
static void scan_base(Scan *s,const char *base)
{
 char p[ARD_PATH];
 for(int i=0;i<ARD_TOOL_COUNT;++i){
  if(s->out->path[i][0])continue;
  for(int k=0;paths[i][k];++k)
   if(join(p,sizeof(p),base,paths[i][k])&&s->check(p,i,s->ctx)){
    strcpy(s->out->path[i],p);break;
   }
 }
}
static int is_part(const char *n)
{
 if(!*n)return 0;
 for(;*n;++n)if(*n<'0'||*n>'9')return 0;
 return 1;
}
static int part_visit(const char *name,void *ctx)
{
 Scan *s=ctx;char base[ARD_PATH],extra[ARD_PATH];
 if(!is_part(name)||!join(base,sizeof(base),s->device,name))return 1;
 if(join(extra,sizeof(extra),base,"kolibrios"))scan_base(s,extra);
 scan_base(s,base);
 return 1;
}
static int root_visit(const char *name,void *ctx)
{
 Scan *s=ctx;
 if(!*name||name[0]=='.'||strchr(name,'/')||strchr(name,'\\'))return 1;
 if(!strcmp(name,"sys")||!strcmp(name,"kolibrios"))return 1;
 if(join(s->device,sizeof(s->device),"/",name))
  s->list(s->device,part_visit,s,s->ctx);
 return 1;
}
void ard_tools_discover(ArdTools *out,ArdList list,ArdCheck check,void *ctx)
{
 memset(out,0,sizeof(*out));Scan s={out,list,check,ctx,{0}};
 /* Explicit overrides are preferred only when they are native programs. */
 const char *secs[]={"pascal","c"};
 for(int i=0;i<2;++i){
  char p[ARD_PATH];
  if((config_ini_get("config/compiler.ini",secs[i],"executable",p,sizeof(p))&&*p&&check(p,i,ctx))||
     (config_ini_get("config/compiler.ini",secs[i],"path",p,sizeof(p))&&*p&&check(p,i,ctx)))
   strcpy(out->path[i],p);
 }
 scan_base(&s,"/kolibrios");scan_base(&s,"/sys");
 /* Current directory contains optional installed companions. */
 scan_base(&s,"");
 if(list)list("/",root_visit,&s,ctx);
 out->scanned=1;
}

int ard_native_check(const char *path,int type,void *unused)
{
 (void)unused;
 unsigned char b[8];FILE *f=fopen(path,"rb");if(!f)return 0;
 size_t n=fread(b,1,sizeof(b),f);fclose(f);
 if(n!=sizeof(b))return 0;
 if(!memcmp(b,"KPCK",4))return 1; /* unpacked format is validated by native loader */
 if(type==ARD_SQLITE||type==ARD_LIBC)return b[0]=='M'&&b[1]=='Z';
 return !memcmp(b,"MENUET01",8)||!memcmp(b,"MENUET02",8);
}
#ifndef ARD_TOOLS_HOST
typedef struct __attribute__((packed)) {
 uint32_t op,offset,encoding,count,buf;uint8_t zero;uint32_t path;
} DirReq;
_Static_assert(offsetof(DirReq,path)==21,"Kolibri directory ABI");
static unsigned get32(const unsigned char *p){uint32_t v;memcpy(&v,p,4);return v;}
static int native_list(const char *path,ArdVisit visit,void *state,void *unused)
{
 (void)unused;
 unsigned char buf[32+16*304];unsigned offset=0;
 for(;;){
  memset(buf,0,sizeof(buf));
  DirReq r={1,offset,1,16,(uint32_t)(uintptr_t)buf,0,(uint32_t)(uintptr_t)path};
  unsigned rc=_ksys1(70,(unsigned long)&r),count=get32(buf+4);
  if((rc!=0&&rc!=6)||count>16)return 0;
  for(unsigned i=0;i<count;++i){
   unsigned char *e=buf+32+i*304;
   char *name=(char*)e+40;name[263]=0;
   if((get32(e)&0x10)&&!(get32(e)&0x40)&&!visit(name,state))return 1;
  }
  if(rc==6||count<16)return 1;
  if(offset>UINT32_MAX-count)return 0;
  offset+=count;
 }
}
#endif
const ArdTools *ard_tools(int refresh)
{
 static ArdTools found;
 if(refresh||!found.scanned)
#ifdef ARD_TOOLS_HOST
  ard_tools_discover(&found,NULL,ard_native_check,NULL);
#else
  ard_tools_discover(&found,native_list,ard_native_check,NULL);
#endif
 return &found;
}
void ard_tools_report(char *summary,size_t n,int refresh)
{
 const ArdTools *t=ard_tools(refresh);
 snprintf(summary,n,"FPC:%s C:%s XD:%s SQL:%s Lua:built-in",
  *t->path[ARD_FPC]?"OK":"-",
  *t->path[ARD_TCC]?"OK":"-",
  *t->path[ARD_XDP]?"OK":"-",
  *t->path[ARD_SQLITE]&&*t->path[ARD_LIBC]?"found":"-");
 FILE *f=fopen("toolchains.txt","w");
 if(f){
  for(int i=0;i<ARD_TOOL_COUNT;++i)
   fprintf(f,"%s: %s\n",names[i],*t->path[i]?t->path[i]:"Not found");
  fprintf(f,"Lua: embedded 5.4\nFound is not the same as runtime verified.\n");fclose(f);
 }
}
