#ifndef ARD_RESOURCES_H
#define ARD_RESOURCES_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
/* Resource policy is independent of document/authoritative output.
 * History limits are soft (always retain the newest reversible action). */
typedef enum { AR_RESOURCE_LOW, AR_RESOURCE_BALANCED, AR_RESOURCE_HIGH } ArResourceProfile;
static inline ArResourceProfile ar_resource_profile(const char *name){
    if(name&&!strcmp(name,"low"))return AR_RESOURCE_LOW;
    if(name&&!strcmp(name,"high"))return AR_RESOURCE_HIGH;
    return AR_RESOURCE_BALANCED;
}
static inline size_t ar_resource_history_budget(ArResourceProfile profile,size_t baseline){
    if(!baseline)return 0;
    if(profile==AR_RESOURCE_LOW)return baseline/4?baseline/4:1;
    if(profile==AR_RESOURCE_HIGH)return baseline<=SIZE_MAX/2?baseline*2:SIZE_MAX;
    return baseline;
}
static inline int ar_resource_keep_preview(ArResourceProfile profile){return profile!=AR_RESOURCE_LOW;}
#endif
