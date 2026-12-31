#ifndef ARD_RECIPE_H
#define ARD_RECIPE_H
#include <stddef.h>
#include <stdint.h>
typedef enum { AR_INTENT_UNKNOWN, AR_INTENT_REPORT, AR_INTENT_CATALOG } ArIntent;
typedef struct {uint32_t *starts;size_t count,capacity;unsigned group;} ArRanges;
/* Generic deterministic rule engine; caller supplies sorted populated row IDs. */
ArIntent ar_intent(const char *text);
void ar_ranges_init(ArRanges *r,unsigned group);
void ar_ranges_free(ArRanges *r);
int ar_ranges_offer(ArRanges *r,uint32_t row);
#endif
