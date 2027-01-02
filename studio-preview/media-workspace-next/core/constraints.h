#ifndef ARD_CONSTRAINTS_H
#define ARD_CONSTRAINTS_H
#include <stdint.h>
#include <limits.h>
/* Local deterministic constraints shared across document, form and time
 * adapters. All values remain in the domain's integer units. */
typedef enum { AR_ANCHOR_START, AR_ANCHOR_CENTER, AR_ANCHOR_END } ArAnchor;
static inline int ar_constraint_anchor(int start,int span,int extent,ArAnchor a){
    int64_t v=start, gap=(int64_t)span-extent;
    if(a==AR_ANCHOR_CENTER)v+=gap/2;
    else if(a==AR_ANCHOR_END)v+=gap;
    return v<INT_MIN?INT_MIN:v>INT_MAX?INT_MAX:(int)v;
}
static inline uint64_t ar_constraint_snap_u64(uint64_t v,uint32_t grid,int nearest){
    if(!grid)return v;
    uint64_t floor=v/grid*grid;
    if(nearest&&v-floor>=(grid+1ull)/2&&floor<=UINT64_MAX-grid)return floor+grid;
    return floor;
}
static inline int ar_constraint_snap_i(int v,int grid){
    if(v<0||grid<=1)return v;
    uint64_t n=ar_constraint_snap_u64((uint64_t)v,(uint32_t)grid,1);
    return n>INT_MAX?v:(int)n;
}
#endif
