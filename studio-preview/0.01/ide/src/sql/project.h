#ifndef ARTCRAFT_SQL_PROJECT_H
#define ARTCRAFT_SQL_PROJECT_H
#include "../rad/form.h"
#include "engine.h"
#include <stddef.h>

typedef struct {
    char *path;
    int language;
    int main;
} ArtProjectFile;
typedef struct {
    ArtProjectFile *items;
    size_t count, capacity;
} ArtProjectFiles;

/* Language from extension, including include/header files. */
int art_file_language(const char *path);
int art_file_is_executable(const char *path);
size_t art_files_find(const ArtProjectFiles *files,const char *path);
int art_files_add(ArtProjectFiles *files,const char *path,int language);
int art_files_remove(ArtProjectFiles *files,size_t index);
int art_files_set_main(ArtProjectFiles *files,size_t index);
const ArtProjectFile *art_files_main(const ArtProjectFiles *files);
void art_files_free(ArtProjectFiles *files);

/* Schema v2: optional single form and a source registry.
   Existing v1 databases are read and migrated only on successful save.
   Source contents remain external; removing a registry entry never deletes it. */
int art_project_save_full(const char *path,const RadForm *form,int language,
                          const ArtProjectFiles *files,int replace);
/* Optional extension runs in the same project save transaction. */
typedef int (*ArtProjectSaveExtension)(ArtDb *db,void *context);
int art_project_save_extended(const char *path,const RadForm *form,int language,
    const ArtProjectFiles *files,int replace,ArtProjectSaveExtension extension,void *context);
int art_project_load_full(const char *path,RadForm *form,int *has_form,int *language,
                          ArtProjectFiles *files);
/* Compatibility functions for existing clients. */
int art_project_save(const char *path,const RadForm *form,int language,int replace);
int art_project_load(const char *path,RadForm *form,int *language);
#endif
