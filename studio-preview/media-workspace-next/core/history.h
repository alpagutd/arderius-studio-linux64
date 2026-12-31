#ifndef ARD_HISTORY_H
#define ARD_HISTORY_H
#include <stddef.h>
typedef int (*ArChangeApply)(void *ctx,void *payload,int forward);
typedef void (*ArChangeFree)(void *payload);
typedef struct {void *payload;ArChangeApply apply;ArChangeFree dispose;size_t bytes;} ArChange;
typedef struct {ArChange *entries;size_t count,cursor,capacity,bytes,soft_budget;} ArHistory;
void ar_history_init(ArHistory *h,size_t soft_budget);
void ar_history_clear(ArHistory *h);
/* Ownership transfers only on success. The change has already been applied. */
int ar_history_record(ArHistory *h,ArChange c);
int ar_history_undo(ArHistory *h,void *ctx);
int ar_history_redo(ArHistory *h,void *ctx);
#endif
