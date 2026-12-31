#include "recipe.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
static int word(const char *a,const char *b){size_t n=strlen(b);for(size_t i=0;a[i];i++){if(i&&isalnum((unsigned char)a[i-1]))continue;size_t j=0;while(j<n&&a[i+j]&&tolower((unsigned char)a[i+j])==tolower((unsigned char)b[j]))j++;if(j==n&&!isalnum((unsigned char)a[i+j]))return 1;}return 0;}
ArIntent ar_intent(const char *text){if(!text)return AR_INTENT_UNKNOWN;if(word(text,"catalog")||word(text,"katalog"))return AR_INTENT_CATALOG;if(word(text,"report")||word(text,"rapor")||word(text,"sales")||word(text,"satis"))return AR_INTENT_REPORT;return AR_INTENT_UNKNOWN;}
void ar_ranges_init(ArRanges *r,unsigned g){memset(r,0,sizeof *r);r->group=g?g:1;}
void ar_ranges_free(ArRanges *r){free(r->starts);memset(r,0,sizeof *r);}
int ar_ranges_offer(ArRanges *r,uint32_t row){if(!row)return 1;uint32_t first=1+((row-1)/r->group)*r->group;if(r->count&&r->starts[r->count-1]==first)return 1;if(r->count&&r->starts[r->count-1]>first)return 0;if(r->count==r->capacity){size_t c=r->capacity?r->capacity*2:8;if(c<r->capacity||c>SIZE_MAX/sizeof *r->starts)return 0;uint32_t *p=realloc(r->starts,c*sizeof *p);if(!p)return 0;r->starts=p;r->capacity=c;}r->starts[r->count++]=first;return 1;}
