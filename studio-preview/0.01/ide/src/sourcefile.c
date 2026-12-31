#include "sourcefile.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

char *sourcefile_read(const char *path, size_t limit) {
    if (!path || !limit) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    size_t capacity=limit<4096?limit:4096,n=0;
    char *p=malloc(capacity);
    if(!p){fclose(f);return NULL;}
    int valid=1;
    for(;;){
        size_t got=fread(p+n,1,capacity-n,f);
        n+=got;
        if(ferror(f)||n==limit){valid=0;break;}
        if(feof(f))break;
        if(n<capacity){valid=0;break;}
        size_t next=capacity>limit/2?limit:capacity*2;
        char *grow=realloc(p,next);
        if(!grow){valid=0;break;}
        p=grow;capacity=next;
    }
    fclose(f);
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
}
