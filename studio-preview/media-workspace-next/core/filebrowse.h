#ifndef ARD_FILEBROWSE_H
#define ARD_FILEBROWSE_H
#include <stddef.h>
#define AR_FILE_PATH 1024
#define AR_FILE_NAME 264
typedef struct {char name[AR_FILE_NAME];int dir;} ArFileEntry;
typedef struct {char folder[AR_FILE_PATH];const char *filter;ArFileEntry *items;size_t count,capacity,first;int selected;} ArFileBrowser;
typedef int (*ArDirVisit)(const char *,int,void *);
int ar_dir_list(const char *path,ArDirVisit visit,void *ctx);
void ar_file_init(ArFileBrowser *b);
void ar_file_free(ArFileBrowser *b);
int ar_file_join(char *out,size_t n,const char *folder,const char *name);
int ar_file_has_suffix(const char *name,const char *suffix);
int ar_file_scan(ArFileBrowser *b,const char *folder,const char *filter);
int ar_file_up(ArFileBrowser *b);
int ar_file_enter(ArFileBrowser *b,size_t i);
int ar_file_choose(const ArFileBrowser *b,const char *name,char *out,size_t n);
int ar_file_home(char *out,size_t n,const char *marker);
int ar_file_resolve(const ArFileBrowser *b,const char *name,int save,char *out,size_t n);
#endif
