#ifndef ARD_OFFICE_LIBRARIES_H
#define ARD_OFFICE_LIBRARIES_H
#include <stddef.h>
#include "raster.h"

/* Linux-only optional services. No document or editor state is retained. */
int ar_linux_image_load(const char *path, ArImage *out);

typedef struct {
    size_t start, end;
    char suggestion[128];
} ArSpellMatch;

/* 1 = misspelling found, 0 = end, -1 = engine/dictionary unavailable.
   Offsets remain bytes, matching the current ASCII editor. Non-ASCII words
   are skipped intact until the shared Unicode text pipeline is implemented. */
int ar_spell_next(const char *text, size_t from, const char *lang,
                  ArSpellMatch *match);
#endif
