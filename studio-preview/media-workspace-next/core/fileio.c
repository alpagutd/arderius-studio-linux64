#include "fileio.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#ifdef AR_HOST_TEST
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#endif
#ifdef AR_HOST_TEST
static _Thread_local char error_text[160];
#else
static char error_text[160];
#endif
const char *ar_io_error(void){return error_text[0]?error_text:"Invalid or unsupported file";}
void ar_io_clear(void){error_text[0]=0;}
void ar_io_fail(const char *message){snprintf(error_text,sizeof error_text,"%s",message);}
static void fail(const char *action,int rc){
 const char *why=rc==2?"unsupported/read-only disk":rc==3?"unknown filesystem":rc==4?"bad path":rc==5?"file not found":rc==6?"unexpected end":rc==7?"bad memory":rc==8?"disk full":rc==9?"filesystem error":rc==10?"access denied":rc==11?"device error":"I/O error";
 snprintf(error_text,sizeof error_text,"%s: %s (FS %d)",action,why,rc);
}
#ifdef AR_HOST_TEST
static int errcode(void){return errno==ENOENT?5:errno==ENOSPC?8:errno==EACCES||errno==EPERM||errno==EROFS?10:errno==ENOTDIR?4:11;}
/* Native contract emulator: rename destination is relative to source parent,
   never an absolute host path. Enables same core and rollback tests. */
int ar_fs_request(unsigned op,uint64_t off,uint32_t n,void *data,const char *path,uint32_t *done){
 if(done)*done=0;
#ifdef AR_FS_FAULT_TEST
 extern int ar_test_fault(unsigned,const char *,const void *);
 int injected=ar_test_fault(op,path,data);if(injected)return injected;
#endif
 if(op==5){struct stat st;if(stat(path,&st))return errcode();unsigned char *b=data;memset(b,0,40);uint32_t a=(S_ISDIR(st.st_mode)?16:0)|((st.st_mode&0222)?0:1);uint64_t size=(uint64_t)st.st_size;memcpy(b,&a,4);memcpy(b+32,&size,8);return 0;}
 if(op==8)return remove(path)?errcode():0;
 if(op==10){const char *base=data,*slash=strrchr(path,'/');size_t prefix=slash?(size_t)(slash-path+1):0;if(!*base||strchr(base,'/'))return 4;size_t n=strlen(base);char *p=malloc(prefix+n+1);if(!p)return 7;memcpy(p,path,prefix);memcpy(p+prefix,base,n+1);struct stat st;int rc=stat(p,&st)==0?10:rename(path,p)?errcode():0;free(p);return rc;}
 if(op==2){int fd=open(path,O_CREAT|O_EXCL|O_WRONLY,0666);if(fd<0)return errcode();size_t wrote=0;while(wrote<n){ssize_t v=write(fd,(const char*)data+wrote,n-wrote);if(v<=0){int rc=errcode();close(fd);return rc;}wrote+=(size_t)v;}if(done)*done=(uint32_t)wrote;return close(fd)?11:0;}
 if(op!=0&&op!=3)return 2;
 FILE *f=fopen(path,op==0?"rb":"r+b");if(!f)return errcode();if(off>LONG_MAX||fseek(f,(long)off,SEEK_SET)){fclose(f);return 4;}
 size_t k=op==0?fread(data,1,n,f):fwrite(data,1,n,f);int rc=k==n?0:op==0&&!ferror(f)?6:11;if(fclose(f)&&!rc)rc=11;if(done)*done=(uint32_t)k;return rc;
}
#else
typedef struct __attribute__((packed)){uint32_t op,low,high,count,buffer;uint8_t zero;uint32_t path;} ArFsReq;
_Static_assert(offsetof(ArFsReq,path)==21&&sizeof(ArFsReq)==25,"Kolibri function 70 ABI");
int ar_fs_request(unsigned op,uint64_t off,uint32_t n,void *data,const char *path,uint32_t *done){
 uint8_t dummy=0;ArFsReq req={op,(uint32_t)off,(uint32_t)(off>>32),n,(uint32_t)(uintptr_t)(data?data:&dummy),0,(uint32_t)(uintptr_t)path};
 unsigned long a=70,b=(unsigned long)&req;
 __asm__ volatile("int $0x40":"+a"(a),"+b"(b)::"memory","cc");
 if(done)*done=(uint32_t)b;return (int)a;
}
#endif
int ar_fs_info(const char *path,uint64_t *size,unsigned *attrs){if(!path||!*path)return 4;unsigned char b[40]={0};int rc=ar_fs_request(5,0,0,b,path,NULL);if(!rc){uint32_t attr;memcpy(&attr,b,4);if(attrs)*attrs=attr;if(size)memcpy(size,b+32,8);}return rc;}
int ar_fs_exists(const char *p){return ar_fs_info(p,NULL,NULL)==0;}
int ar_fs_remove(const char *p){return ar_fs_request(8,0,0,NULL,p,NULL);}
int ar_fs_rename(const char *from,const char *to){const char *a=strrchr(from,'/'),*b=strrchr(to,'/');size_t na=a?(size_t)(a-from+1):0,nb=b?(size_t)(b-to+1):0;if(na!=nb||memcmp(from,to,na)||!to[nb])return 4;int rc=ar_fs_info(to,NULL,NULL);if(rc!=5)return rc?rc:10;return ar_fs_request(10,0,0,(void*)(to+nb),from,NULL);}
#define BLOCK 8192u
struct ArFile {char *path;uint64_t pos,size,base;size_t used;int writing,bad;unsigned char buffer[BLOCK];};
static char *suffix(const char *s,const char *tail){size_t a=strlen(s),b=strlen(tail);if(a>SIZE_MAX-b-1)return NULL;char *p=malloc(a+b+1);if(p){memcpy(p,s,a);memcpy(p+a,tail,b+1);}return p;}
ArFile *ar_fopen(const char *path,const char *mode){
 if(!path||!*path||!mode||(strcmp(mode,"rb")&&strcmp(mode,"wb"))){ar_io_fail("Invalid file name or mode");return NULL;}
 int writing=mode[0]=='w';unsigned attrs=0;uint64_t len=0;int rc=ar_fs_info(path,&len,&attrs);
 if(writing?rc!=5:rc!=0){if(writing&&!rc)ar_io_fail("File already exists");else fail(writing?"Check destination":"Open",rc);return NULL;}
 if(!writing&&(attrs&16)){ar_io_fail("Choose a file, not a folder");return NULL;}
 ArFile *f=calloc(1,sizeof *f);if(!f){ar_io_fail("Not enough memory");return NULL;}f->path=suffix(path,"");if(!f->path){free(f);ar_io_fail("Not enough memory");return NULL;}
 f->writing=writing;f->size=writing?0:len;
 if(writing&&(rc=ar_fs_request(2,0,0,NULL,path,NULL))!=0){fail("Create",rc);free(f->path);free(f);return NULL;}
 return f;
}
static int flush(ArFile *f){if(f->bad)return 0;if(!f->used)return 1;uint32_t done=0;int rc=ar_fs_request(3,f->base,(uint32_t)f->used,f->buffer,f->path,&done);if(rc||done!=f->used){fail("Write",rc?rc:11);f->bad=1;return 0;}f->used=0;f->base=f->pos;return 1;}
size_t ar_fwrite(const void *p,size_t s,size_t n,ArFile *f){if(!s||!n)return 0;if(!f||!f->writing||f->bad||n>SIZE_MAX/s)return 0;size_t total=s*n,k=0;if(total>UINT32_MAX-f->pos){ar_io_fail("File exceeds FAT size limit");f->bad=1;return 0;}while(k<total){size_t take=BLOCK-f->used;if(take>total-k)take=total-k;memcpy(f->buffer+f->used,(const char*)p+k,take);f->used+=take;f->pos+=take;k+=take;if(f->used==BLOCK&&!flush(f))break;}return f->bad?0:k/s;}
size_t ar_fread(void *p,size_t s,size_t n,ArFile *f){if(!s||!n)return 0;if(!f||f->writing||f->bad||n>SIZE_MAX/s)return 0;size_t total=s*n,k=0;while(k<total&&f->pos<f->size){
 if(f->pos<f->base||f->pos-f->base>=f->used){f->base=f->pos;uint32_t amount=f->size-f->pos>BLOCK?BLOCK:(uint32_t)(f->size-f->pos),done=0;int rc=ar_fs_request(0,f->base,amount,f->buffer,f->path,&done);if((rc&&rc!=6)||done!=amount){fail("Read",rc?rc:11);f->bad=1;break;}f->used=done;}
 size_t at=(size_t)(f->pos-f->base),take=f->used-at;if(take>total-k)take=total-k;memcpy((char*)p+k,f->buffer+at,take);f->pos+=take;k+=take;
 }return k/s;}
int ar_fseek(ArFile *f,long off,int whence){if(!f||f->writing||f->bad)return -1;uint64_t base=whence==SEEK_SET?0:whence==SEEK_END?f->size:whence==SEEK_CUR?f->pos:UINT64_MAX;if(base==UINT64_MAX)return -1;uint64_t p;if(off<0){uint64_t mag=(uint64_t)(-(off+1))+1;if(mag>base)return -1;p=base-mag;}else{if((uint64_t)off>UINT64_MAX-base)return -1;p=base+off;}if(p>f->size)return -1;f->pos=p;return 0;}
long ar_ftell(ArFile *f){return f&&f->pos<=LONG_MAX?(long)f->pos:-1;}
int ar_ferror(ArFile *f){return !f||f->bad;}
int ar_feof(ArFile *f){return f&&!f->writing&&f->pos>=f->size;}
int ar_fputc(int ch,ArFile *f){unsigned char c=(unsigned char)ch;return ar_fwrite(&c,1,1,f)==1?c:EOF;}
int ar_fputs(const char *s,ArFile *f){size_t n=strlen(s);return ar_fwrite(s,1,n,f)==n?0:EOF;}
int ar_fprintf(ArFile *f,const char *fmt,...){va_list args;va_start(args,fmt);int n=ar_vfprintf(f,fmt,args);va_end(args);return n;}
int ar_fgetc(ArFile *f){unsigned char c;return ar_fread(&c,1,1,f)==1?c:EOF;}
int ar_fclose(ArFile *f){if(!f)return -1;int ok=!f->bad;if(f->writing&&ok){ok=flush(f);if(ok){uint64_t size;int rc=ar_fs_info(f->path,&size,NULL);if(rc||size!=f->pos){fail("Verify file size",rc?rc:11);ok=0;}}}free(f->path);free(f);return ok?0:-1;}
int ar_vfprintf(ArFile *f,const char *fmt,va_list args){char small[512];va_list cp;va_copy(cp,args);int n=vsnprintf(small,sizeof small,fmt,cp);va_end(cp);if(n<0)return -1;if((size_t)n<sizeof small)return ar_fwrite(small,1,n,f)==(size_t)n?n:-1;char *p=malloc((size_t)n+1);if(!p){ar_io_fail("Not enough memory");return -1;}va_copy(cp,args);int k=vsnprintf(p,(size_t)n+1,fmt,cp);va_end(cp);int ok=k==n&&ar_fwrite(p,1,n,f)==(size_t)n;free(p);return ok?n:-1;}
ArFile *ar_stage_open(const char *path,int replace){ar_io_clear();if(!path||!*path){ar_io_fail("Enter a filename");return NULL;}unsigned attrs=0;int rc=ar_fs_info(path,NULL,&attrs);if(rc!=0&&rc!=5){fail("Check destination",rc);return NULL;}if(!rc&&(!replace||(attrs&17))){ar_io_fail(!replace?"Destination exists; choose a new name":"Destination is read-only or a folder");return NULL;}
 char *tmp=suffix(path,".new");if(!tmp){ar_io_fail("Not enough memory");return NULL;}rc=ar_fs_info(tmp,NULL,NULL);if(rc!=5){if(!rc)ar_io_fail("Recovery .new file exists; choose another name");else fail("Check recovery file",rc);free(tmp);return NULL;}ArFile *f=ar_fopen(tmp,"wb");free(tmp);return f;}
int ar_stage_finish_checked(ArFile *f,const char *path,int ok,int replace,ArFileCheck check,void *ctx){if(!f)return 0;char *tmp=suffix(f->path,"");int closed=ar_fclose(f)==0;if(!tmp){ar_io_fail("Not enough memory; recovery file kept");return 0;}if(!ok||!closed){if(!error_text[0])ar_io_fail("Write failed; document not changed");ar_fs_remove(tmp);free(tmp);return 0;}
 if(check&&!check(tmp,ctx)){if(!error_text[0])ar_io_fail("Staged file failed validation");ar_fs_remove(tmp);free(tmp);return 0;}
 char *bak=NULL;unsigned attrs=0;int rc=ar_fs_info(path,NULL,&attrs);if(rc!=0&&rc!=5){fail("Check destination",rc);goto reject;}if(!rc){if(!replace||(attrs&17)){ar_io_fail("Destination appeared or is read-only; .new kept");goto reject;}
 for(unsigned i=1;i;i++){char ext[32];snprintf(ext,sizeof ext,".bak.%u",i);bak=suffix(path,ext);if(!bak){ar_io_fail("Not enough memory; recovery kept");goto reject;}rc=ar_fs_info(bak,NULL,NULL);if(rc==5)break;if(rc){fail("Check backup",rc);goto reject;}free(bak);bak=NULL;}
 if(!bak){ar_io_fail("No backup name available");goto reject;}rc=ar_fs_rename(path,bak);if(rc){fail("Backup rename",rc);goto reject;}}
 rc=ar_fs_rename(tmp,path);if(rc){if(bak&&ar_fs_rename(bak,path))ar_io_fail("Commit and restore failed; .bak and .new kept");else fail("Commit rename; .new kept",rc);goto reject;}free(bak);free(tmp);ar_io_clear();return 1;
 reject:free(bak);free(tmp);return 0;
}

int ar_stage_finish(ArFile *f,const char *path,int ok,int replace){return ar_stage_finish_checked(f,path,ok,replace,NULL,NULL);}
