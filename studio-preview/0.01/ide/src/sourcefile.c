#include "sourcefile.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Linux Studio links the canonical Office/Media storage engine. Keep the
 * legacy standalone build available until the Kolibri build is migrated. */
#ifdef ARDERIUS_SHARED_FILEIO
#include "fileio.h"
typedef ArFile SourceStream;
#define source_open_stream ar_fopen
#define source_read_stream ar_fread
#define source_close_stream ar_fclose
#define source_stream_error ar_ferror
#define source_stream_eof ar_feof
#else
typedef FILE SourceStream;
#define source_open_stream fopen
#define source_read_stream fread
#define source_close_stream fclose
#define source_stream_error ferror
#define source_stream_eof feof

static int exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f); return 1;
}

static char *suffix(const char *path, const char *tail) {
    size_t a = strlen(path), b = strlen(tail);
    if (a > SIZE_MAX - b - 1) return NULL;
    char *p = malloc(a + b + 1);
    if (p) { memcpy(p, path, a); memcpy(p + a, tail, b + 1); }
    return p;
}

#endif

char *sourcefile_read(const char *path, size_t limit) {
#ifdef ARDERIUS_SHARED_FILEIO
    ar_io_clear();
#endif
    if (!path || !limit) return NULL;
    SourceStream *f = source_open_stream(path, "rb");
    if (!f) return NULL;
    size_t capacity=limit<4096?limit:4096,n=0;
    char *p=malloc(capacity);
    if(!p){source_close_stream(f);return NULL;}
    int valid=1;
    for(;;){
        size_t got=source_read_stream(p+n,1,capacity-n,f);
        n+=got;
        if(source_stream_error(f)||n==limit){valid=0;break;}
        if(source_stream_eof(f))break;
        if(n<capacity){valid=0;break;}
        size_t next=capacity>limit/2?limit:capacity*2;
        char *grow=realloc(p,next);
        if(!grow){valid=0;break;}
        p=grow;capacity=next;
    }
    source_close_stream(f);
    if(!valid||memchr(p,0,n)){free(p);return NULL;}
    if(n==capacity){
        char *grow=realloc(p,n+1);if(!grow){free(p);return NULL;}p=grow;
    }
    /* Normalize CRLF and CR so keyboard/line operations stay correct. */
    size_t j = 0;
    for (size_t i = 0; i < n; ++i) {
        if (p[i] == '\r') {
            if (i + 1 < n && p[i + 1] == '\n') ++i;
            p[j++] = '\n';
        } else p[j++] = p[i];
    }
    p[j] = 0;
    char *smaller=realloc(p,j+1);
    return smaller?smaller:p;
}

int sourcefile_write(const char *path, const char *text, size_t length, int replace) {
    if (!path || !*path || !text) return 0;
#ifdef ARDERIUS_SHARED_FILEIO
    ar_io_clear();
    if (memchr(text, 0, length)) {
        ar_io_fail("Source contains embedded NUL bytes");
        return 0;
    }
    if (!replace && ar_fs_exists(path)) {
        ar_io_fail("Destination exists; choose a new name");
        return -1;
    }
    /* Preserve the existing sourcefile return convention for recovery-file
       collisions, but let the common engine own validation and commit. */
    size_t n = strlen(path);
    if (n > SIZE_MAX - 5) return 0;
    char *recovery = malloc(n + 5);
    if (!recovery) return 0;
    memcpy(recovery, path, n);
    memcpy(recovery + n, ".new", 5);
    int pending = ar_fs_exists(recovery);
    free(recovery);
    if (pending) {
        ar_io_fail("Recovery .new file exists; choose another name");
        return -1;
    }
    ArFile *out = ar_stage_open(path, replace);
    if (!out) return 0;
    int ok = ar_fwrite(text, 1, length, out) == length;
    return ar_stage_finish(out, path, ok, replace);
#else
    int present = exists(path);
    if (present && !replace) return -1;
    char *tmp = suffix(path, ".new");
    char *backup = NULL;
    if (!tmp) return 0;
    if (exists(tmp)) { free(tmp); return -1; }
    FILE *f = fopen(tmp, "wb");
    if (!f) { free(tmp); return 0; }
    int ok = fwrite(text, 1, length, f) == length;
    if (fclose(f)) ok = 0;
    if (!ok) goto done;
    if (present) {
        for (unsigned long i = 1; i; ++i) {
            char ext[48];
            snprintf(ext, sizeof(ext), ".bak.%lu", i);
            backup = suffix(path, ext);
            if (!backup || !exists(backup)) break;
            free(backup); backup = NULL;
        }
        if (!backup || rename(path, backup)) { ok = 0; goto done; }
    }
    if (rename(tmp, path)) {
        /* Keep recovery files if the original could not be restored. */
        if (backup && rename(backup, path)) {
            free(backup); free(tmp); return 0;
        }
        ok = 0;
    }
done:
    if (!ok) remove(tmp);
    free(backup); free(tmp);
    return ok;
#endif
}
