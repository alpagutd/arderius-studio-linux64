#ifndef ARD_STORY_H
#define ARD_STORY_H
#include <stddef.h>
typedef struct {size_t start,end,next;} ArStoryLine;
typedef struct {ArStoryLine *lines;size_t count,capacity;} ArStory;
/* Wrap without dropping any content; newline is represented by next > end. */
int ar_story_build(ArStory *s,const char *text,unsigned columns);
void ar_story_free(ArStory *s);
size_t ar_story_line_at(const ArStory *s,size_t cursor);
#endif
