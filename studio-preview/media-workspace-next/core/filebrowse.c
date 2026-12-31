#include "filebrowse.h"
#include "fileio.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#ifdef AR_HOST_TEST
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
int ar_dir_list(const char *path,ArDirVisit visit,void *ctx){DIR *d=opendir(path);if(!d)return 0;struct dirent *e;int ok=1;while((e=readdir(d))!=NULL){char p[AR_FILE_PATH];struct stat st;if(!ar_file_join(p,sizeof p,path,e->d_name)||stat(p,&st))continue;if(!visit(e->d_name,S_ISDIR(st.st_mode),ctx)){ok=0;break;}}closedir(d);return ok;}
#else
#include <kolibrios/syscall.h>
static uint32_t r32(const unsigned char *p){uint32_t v;memcpy(&v,p,4);return v;}
/* ISO SysFuncs.txt 70.1: CP866 BDFE = 304 bytes, header = 32. Includes virtual disks. */
int ar_dir_list(const char *path,ArDirVisit visit,void *ctx){unsigned char buf[32+16*304];uint32_t off=0;
 for(;;){memset(buf,0,sizeof buf);unsigned rc=(unsigned)ar_fs_request(1,((uint64_t)1<<32)|off,16,buf,path,NULL),count=r32(buf+4);
 if((rc!=0&&rc!=6)||count>16)return 0;for(unsigned i=0;i<count;i++){unsigned char *e=buf+32+i*304;char *name=(char*)e+40;name[263]=0;uint32_t attr=r32(e);if(attr&8)continue;if(!visit(name,!!(attr&16),ctx))return 0;}
 if(rc==6||count<16)return 1;if(off>UINT32_MAX-count)return 0;off+=count;}
}
#endif
void ar_file_init(ArFileBrowser *b){memset(b,0,sizeof *b);b->selected=-1;}
void ar_file_free(ArFileBrowser *b){free(b->items);ar_file_init(b);}
int ar_file_join(char *out,size_t n,const char *folder,const char *name){if(!out||!n||!folder||!name||!*name)return 0;int k;if(*name=='/')k=snprintf(out,n,"%s",name);else k=snprintf(out,n,"%s%s%s",folder,*folder&&folder[strlen(folder)-1]!='/'?"/":"",name);return k>=0&&(size_t)k<n;}
int ar_file_has_suffix(const char *name,const char *suffix){if(!suffix||!*suffix)return 1;size_t a=strlen(name);while(*suffix){size_t n=strcspn(suffix,"|");if(n&&n<=a){size_t i=0;while(i<n&&tolower((unsigned char)suffix[i])==tolower((unsigned char)name[a-n+i]))i++;if(i==n)return 1;}suffix+=n;if(*suffix=='|')suffix++;}return 0;}
static int cmp(const void *a,const void *b){const ArFileEntry *x=a,*y=b;if(x->dir!=y->dir)return y->dir-x->dir;return strcmp(x->name,y->name);}
static int entry(const char *name,int dir,void *ctx){ArFileBrowser *b=ctx;if(!name[0]||!strcmp(name,".")||!strcmp(name,"..")||strchr(name,'/')||strlen(name)>=AR_FILE_NAME)return 1;if(!dir&&!ar_file_has_suffix(name,b->filter))return 1;
 if(b->count==b->capacity){size_t n=b->capacity?b->capacity*2:32;if(n<b->capacity||n>SIZE_MAX/sizeof *b->items)return 0;ArFileEntry *p=realloc(b->items,n*sizeof *p);if(!p)return 0;b->items=p;b->capacity=n;}ArFileEntry *p=b->items+b->count++;strcpy(p->name,name);p->dir=dir;return 1;}
int ar_file_scan(ArFileBrowser *b,const char *folder,const char *filter){if(!folder||!*folder||strlen(folder)>=sizeof b->folder)return 0;ArFileBrowser t;ar_file_init(&t);strcpy(t.folder,folder);t.filter=filter;if(!ar_dir_list(folder,entry,&t)){ar_file_free(&t);return 0;}if(t.count>1)qsort(t.items,t.count,sizeof *t.items,cmp);ar_file_free(b);*b=t;return 1;}
int ar_file_up(ArFileBrowser *b){char p[AR_FILE_PATH];strcpy(p,b->folder);size_t n=strlen(p);while(n>1&&p[n-1]=='/')p[--n]=0;char *s=strrchr(p,'/');if(!s)return ar_file_scan(b,"/",b->filter);if(s==p)p[1]=0;else *s=0;return ar_file_scan(b,p,b->filter);}
int ar_file_enter(ArFileBrowser *b,size_t i){char p[AR_FILE_PATH];return i<b->count&&b->items[i].dir&&ar_file_join(p,sizeof p,b->folder,b->items[i].name)&&ar_file_scan(b,p,b->filter);}
int ar_file_choose(const ArFileBrowser *b,const char *name,char *out,size_t n){return name&&*name&&ar_file_has_suffix(name,b->filter)&&ar_file_join(out,n,b->folder,name);}
#ifndef AR_HOST_TEST
static int marker_in(const char *folder,const char *marker){char p[AR_FILE_PATH];if(!ar_file_join(p,sizeof p,folder,marker))return 0;unsigned attr;return !ar_fs_info(p,NULL,&attr)&&!(attr&16);}
/* First try the inherited working folder. Otherwise locate the actual installed
   executable in a partition root, instead of assuming /hd1/1. */
typedef struct{char *out;size_t n;const char *marker;char device[AR_FILE_PATH];int found;} Search;
static int partition(const char *name,int dir,void *ctx){Search *s=ctx;if(s->found||!dir||name[0]=='.'||strchr(name,'/'))return 1;char p[AR_FILE_PATH];if(ar_file_join(p,sizeof p,s->device,name)&&marker_in(p,s->marker)&&strlen(p)<s->n){strcpy(s->out,p);s->found=1;}return 1;}
static int disk(const char *name,int dir,void *ctx){Search *s=ctx;if(s->found||!dir||name[0]=='.'||strchr(name,'/'))return 1;if(ar_file_join(s->device,sizeof s->device,"/",name)){if(marker_in(s->device,s->marker)&&strlen(s->device)<s->n){strcpy(s->out,s->device);s->found=1;}else ar_dir_list(s->device,partition,s);}return 1;}
#endif
int ar_file_home(char *out,size_t n,const char *marker){char cwd[AR_FILE_PATH]={0};if(!out||n<2)return 0;
#ifdef AR_HOST_TEST
 (void)marker;if(getcwd(cwd,sizeof cwd)&&strlen(cwd)<n){strcpy(out,cwd);return 1;}
#else
 _ksys3(30,2,(unsigned long)cwd,sizeof cwd);cwd[sizeof cwd-1]=0;if(cwd[0]=='/'&&marker_in(cwd,marker)&&strlen(cwd)<n){strcpy(out,cwd);return 1;}
 for(unsigned i=0;i<8;i++)for(unsigned j=1;j<=4;j++){char p[32];snprintf(p,sizeof p,"/hd%u/%u",i,j);if(marker_in(p,marker)&&strlen(p)<n){strcpy(out,p);return 1;}}
 Search s={out,n,marker,{0},0};ar_dir_list("/",disk,&s);if(s.found)return 1;
#endif
 strcpy(out,"/");return 1;}

int ar_file_resolve(const ArFileBrowser *b,const char *name,int save,char *out,size_t n){
 ar_io_clear();
 if(!name||!*name){ar_io_fail("Select a file or enter a name");return 0;}
 char temp[AR_FILE_PATH];const char *base=strrchr(name,'/');base=base?base+1:name;
 if(!*base||!strcmp(base,".")||!strcmp(base,"..")){ar_io_fail("Enter a filename, not a folder");return 0;}
 if(save&&b->filter&&!strchr(base,'.')){int k=snprintf(temp,sizeof temp,"%s%.*s",name,(int)strcspn(b->filter,"|"),b->filter);if(k<0||(size_t)k>=sizeof temp){ar_io_fail("Filename too long");return 0;}name=temp;}
 if(!ar_file_choose(b,name,out,n)){ar_io_fail("Wrong extension or path too long");return 0;}
 if(save){
#ifndef AR_HOST_TEST
 const char *p=out; if(*p=='/')p++;const char *a=strchr(p,'/');if(!a||!strchr(a+1,'/')){ar_io_fail("Choose a writable disk partition first");return 0;}
 if((p[0]=='c'||p[0]=='C')&&(p[1]=='d'||p[1]=='D')){ar_io_fail("CD is read-only; choose a hard disk");return 0;}
#endif
 }else{unsigned attr;int rc=ar_fs_info(out,NULL,&attr);if(rc||attr&16){ar_io_fail(rc==5?"File not found in selected folder":rc?"Cannot access file on this disk":"Select a file, not a folder");return 0;}}
 return 1;
}
