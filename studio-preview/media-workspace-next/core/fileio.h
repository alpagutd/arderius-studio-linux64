#ifndef ARD_FILEIO_H
#define ARD_FILEIO_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
/* Shared disk ABI: status is KolibriOS error code (0 = success). */
int ar_fs_request(unsigned op,uint64_t off,uint32_t count,void *data,const char *path,uint32_t *done);
int ar_fs_info(const char *path,uint64_t *size,unsigned *attrs);
int ar_fs_exists(const char *path);
int ar_fs_remove(const char *path);
int ar_fs_rename(const char *from,const char *to);
const char *ar_io_error(void);
void ar_io_clear(void);
void ar_io_fail(const char *message);
typedef struct ArFile ArFile;
ArFile *ar_fopen(const char *path,const char *mode);
size_t ar_fread(void *p,size_t size,size_t count,ArFile *f);
size_t ar_fwrite(const void *p,size_t size,size_t count,ArFile *f);
int ar_fseek(ArFile *f,long offset,int whence);
long ar_ftell(ArFile *f);
int ar_fclose(ArFile *f);
int ar_fgetc(ArFile *f);
int ar_ferror(ArFile *f);
int ar_feof(ArFile *f);
int ar_fputc(int ch,ArFile *f);
int ar_fputs(const char *s,ArFile *f);
int ar_fprintf(ArFile *f,const char *fmt,...);
int ar_vfprintf(ArFile *f,const char *fmt,va_list args);
/* A single shared transaction: do not overwrite existing recovery files;
   preserve prior versions and retain complete staged data if commit fails. */
ArFile *ar_stage_open(const char *path,int replace);
typedef int (*ArFileCheck)(const char *staged,void *ctx);
int ar_stage_finish_checked(ArFile *f,const char *path,int ok,int replace,ArFileCheck check,void *ctx);
int ar_stage_finish(ArFile *f,const char *path,int ok,int replace);
#endif
