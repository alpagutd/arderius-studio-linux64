#include "../core/fileio.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static int fault;
int ar_test_fault(unsigned op,const char *path,const void *data){
 if(fault==1&&op==10&&strstr(path,".new")&&!strcmp(data,"doc.arp"))return 10;
 if(fault==2&&op==3)return 8;
 if(fault==3&&op==0)return 11;
 return 0;
}
static int store(const char *path,const void *data,size_t size){ArFile *f=ar_stage_open(path,1);return f&&ar_stage_finish(f,path,ar_fwrite(data,1,size,f)==size,1);}
static void check(const char *path,const void *data,size_t n){ArFile *f=ar_fopen(path,"rb");assert(f);unsigned char *b=malloc(n);assert(b&&ar_fread(b,1,n,f)==n&&!memcmp(data,b,n)&&ar_fgetc(f)==EOF&&!ar_ferror(f));free(b);assert(!ar_fclose(f));}
int main(void){
 assert(!mkdir("nested",0700));size_t n=3*8192+19;unsigned char *b=malloc(n);assert(b);for(size_t i=0;i<n;i++)b[i]=(unsigned char)i;
 assert(store("nested/doc.arp",b,n));check("nested/doc.arp",b,n);
 assert(store("nested/doc.arp","new",3));check("nested/doc.arp.bak.1",b,n);check("nested/doc.arp","new",3);
 fault=1;assert(!store("nested/doc.arp","recovery",8));fault=0;check("nested/doc.arp","new",3);check("nested/doc.arp.new","recovery",8);assert(!store("nested/doc.arp","no",2));assert(!ar_fs_remove("nested/doc.arp.new"));
 fault=2;assert(!store("nested/doc.arp",b,n));fault=0;check("nested/doc.arp","new",3);assert(!ar_fs_exists("nested/doc.arp.new"));
 ArFile *f=ar_fopen("nested/doc.arp.bak.1","rb");assert(f&&ar_fseek(f,8190,SEEK_SET)==0);unsigned char bytes[8];assert(ar_fread(bytes,1,8,f)==8&&!memcmp(bytes,b+8190,8));assert(!ar_fclose(f));
 f=ar_fopen("nested/doc.arp","rb");assert(f);fault=3;assert(ar_fread(bytes,1,3,f)==0&&ar_ferror(f));fault=0;assert(ar_fclose(f)!=0);
 assert(!ar_stage_open("nested/doc.arp",0));free(b);
 puts("PASS: native-style same-parent rename, buffered streaming, seek, backup/restore, recovery protection, disk full and read failure");return 0;
}
