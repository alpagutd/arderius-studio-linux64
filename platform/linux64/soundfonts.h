#ifndef AR_LINUX_SOUNDFONTS_H
#define AR_LINUX_SOUNDFONTS_H
#include <stddef.h>
typedef struct {char **paths;size_t count,capacity;} ArSoundFonts;
/* Initialized as {0}. Scan standard XDG locations and optional explicit
 * paths. Results are canonical, sorted, readable SoundFont candidates;
 * a synthesis backend must still validate/load the complete file. */
int ar_soundfonts_scan(ArSoundFonts *);
void ar_soundfonts_free(ArSoundFonts *);
#endif
