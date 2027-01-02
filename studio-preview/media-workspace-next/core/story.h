#ifndef ARD_STORY_H
#define ARD_STORY_H
#include <stddef.h>
#include <stdint.h>
typedef struct ArPieceText ArPieceText;
ArPieceText *ar_piece_create(const char *);
void ar_piece_free(ArPieceText *);
const char *ar_piece_view(ArPieceText *);
size_t ar_piece_length(const ArPieceText *);
size_t ar_piece_count(const ArPieceText *);
size_t ar_piece_bytes(const ArPieceText *);
int ar_piece_splice(ArPieceText *,size_t at,size_t remove,const char *,size_t n);
typedef struct {size_t start,end,next;} ArStoryLine;
typedef struct {ArStoryLine *lines;size_t count,capacity;} ArStory;
/* Wrap without dropping any content; newline is represented by next > end. */
int ar_story_build(ArStory *s,const char *text,unsigned columns);
void ar_story_free(ArStory *s);
size_t ar_story_line_at(const ArStory *s,size_t cursor);
/* Sparse, non-overlapping UTF-8 byte runs. Unset fields inherit the frame style. */
enum { AR_R_FONT=1,AR_R_SIZE=2,AR_R_BOLD=4,AR_R_ITALIC=8,AR_R_UNDER=16,
 AR_R_COLOR=32,AR_R_ALIGN=64,AR_R_INDENT=128,AR_R_SPACE=256,AR_R_AFTER=512,
 AR_R_CHAR=63,AR_R_PARA=960,AR_R_ALL=1023 };
typedef struct {uint32_t mask,font,size,bold,italic,under,color,align,indent,space,after;} ArFormat;
typedef struct {uint32_t start,end;ArFormat format;} ArRichRun;
typedef struct {ArRichRun *runs;size_t count,capacity;char **fonts;size_t font_count,font_capacity;} ArRich;
/* Six reserved legacy IDs; additional IDs are local to the story, never system font indices. */
#define AR_FONT_PRESETS 6u
int ar_font_name_valid(const char *);
const char *ar_rich_font_name(const ArRich *,uint32_t);
int ar_rich_font_intern(ArRich *,const char *,uint32_t *);
int ar_rich_font_remap(ArRich *dst,const ArRich *src,ArFormat *);
size_t ar_rich_bytes(const ArRich *);
void ar_rich_free(ArRich *);
int ar_rich_clone(ArRich *,const ArRich *);
int ar_rich_equal(const ArRich *,const ArRich *);
int ar_rich_valid(const ArRich *,const char *);
ArFormat ar_rich_at(const ArRich *,size_t byte);
int ar_rich_apply(ArRich *,size_t start,size_t end,ArFormat patch,unsigned clear);
int ar_rich_splice(ArRich *,size_t at,size_t remove,size_t insert);
void ar_paragraph_range(const char *,size_t *,size_t *);
/* Built-in paragraph presets resolve to ordinary ARP rich-text attributes. */
typedef enum { AR_P_BODY, AR_P_TITLE, AR_P_HEADING1, AR_P_HEADING2, AR_P_QUOTE, AR_P_CAPTION, AR_P_COUNT } ArParagraphPreset;
int ar_paragraph_preset(ArParagraphPreset,ArFormat *);
#endif
