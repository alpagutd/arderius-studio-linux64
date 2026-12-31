#include "history.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
void ar_history_init(ArHistory *h,size_t budget){memset(h,0,sizeof *h);h->soft_budget=budget;}
static void dispose(ArChange *c){if(c->dispose)c->dispose(c->payload);}
void ar_history_clear(ArHistory *h){size_t budget=h->soft_budget;for(size_t i=0;i<h->count;i++)dispose(&h->entries[i]);free(h->entries);ar_history_init(h,budget);}
int ar_history_record(ArHistory *h,ArChange c){if(!c.apply)return 0;size_t bytes=h->bytes;for(size_t i=h->cursor;i<h->count;i++)bytes-=h->entries[i].bytes;if(c.bytes>SIZE_MAX-bytes)return 0;if(h->cursor==h->capacity){size_t n=h->capacity?h->capacity*2:16;if(n<h->capacity||n>SIZE_MAX/sizeof *h->entries)return 0;ArChange *p=realloc(h->entries,n*sizeof *p);if(!p)return 0;h->entries=p;h->capacity=n;}
 for(size_t i=h->cursor;i<h->count;i++)dispose(&h->entries[i]);h->count=h->cursor;h->bytes=bytes;h->entries[h->count++]=c;h->cursor=h->count;h->bytes+=c.bytes;
 /* Soft history budget only; retain newest action even if it alone is large. */
 while(h->soft_budget&&h->bytes>h->soft_budget&&h->count>1){h->bytes-=h->entries[0].bytes;dispose(&h->entries[0]);memmove(h->entries,h->entries+1,(h->count-1)*sizeof *h->entries);h->count--;h->cursor--;}
 return 1;}
int ar_history_undo(ArHistory *h,void *ctx){if(!h->cursor)return 0;ArChange *c=h->entries+h->cursor-1;if(!c->apply(ctx,c->payload,0))return 0;h->cursor--;return 1;}
int ar_history_redo(ArHistory *h,void *ctx){if(h->cursor>=h->count)return 0;ArChange *c=h->entries+h->cursor;if(!c->apply(ctx,c->payload,1))return 0;h->cursor++;return 1;}
