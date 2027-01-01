#ifndef ARD_GIT_SERVICE_H
#define ARD_GIT_SERVICE_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Native Git engine for the session CLI and frontends. Run as the ordinary
   account, never privileged. The caller supplies an open workspace directory. */
typedef struct {
    char *text; size_t length;
    int code, truncated;
} ArGitResult;
int ar_git_run(int workspace, const char *operation, const char *argument, ArGitResult *result);
void ar_git_free(ArGitResult *result);
int ar_git_clone(int workspace, const char *remote, ArGitResult *result);
int ar_git_readonly(const char *operation);
int ar_git_view(const char *operation,ArGitResult *result);
size_t ar_git_page(const ArGitResult *result,size_t first,size_t rows,size_t columns,char *out,size_t cap);
#ifdef __cplusplus
}
#endif
#endif
