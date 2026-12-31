#include "story.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
void ar_story_free(ArStory *s){free(s->lines);memset(s,0,sizeof *s);}
int ar_story_build(ArStory *s,const char *text,unsigned columns){
 if(!columns||!text)return 0;size_t at=0,len=strlen(text);s->count=0;
 for(;;){size_t end=at,space=at;
  while(end<len&&end-at<columns&&text[end]!='\n'){if(text[end]==' ')space=end+1;end++;}
  size_t next=end;
  if(end<len&&text[end]=='\n')next=end+1;
  else if(end<len&&end-at==columns&&space>at&&text[space-1]==' '&&text[end]!=' ')end=next=space;
  if(s->count==s->capacity){size_t cap=s->capacity?s->capacity*2:64;if(cap<s->capacity||cap>SIZE_MAX/sizeof *s->lines){s->count=0;return 0;}ArStoryLine *p=realloc(s->lines,cap*sizeof *p);if(!p){s->count=0;return 0;}s->lines=p;s->capacity=cap;}
  s->lines[s->count++]=(ArStoryLine){at,end,next};
  if(next==len&&!(end<len&&text[end]=='\n'))return 1;
  at=next;
 }
}
size_t ar_story_line_at(const ArStory *s,size_t cursor){if(!s->count)return 0;size_t lo=0,hi=s->count;while(lo+1<hi){size_t m=lo+(hi-lo)/2;if(s->lines[m].start<=cursor)lo=m;else hi=m;}return lo;}
