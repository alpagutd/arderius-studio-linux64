#ifndef ARD_TVISION_WORD_H
#define ARD_TVISION_WORD_H
#ifdef __cplusplus
extern "C" {
#endif
#include "office_session.h"
typedef ArOfficeSession ArWordSession;
int ar_word_init(ArWordSession *);
void ar_word_free(ArWordSession *);
int ar_word_new(ArWordSession *,int discard);
int ar_word_open(ArWordSession *,const char *,int discard);
int ar_word_save(ArWordSession *,const char *,int replace);
/* Reuse rich story editing for a selected DTP text frame, including linked roots. */
Frame *ar_word_frame(ArWordSession *);
const char *ar_word_text(ArWordSession *);
void ar_word_select(ArWordSession *,size_t pos,int extend);
size_t ar_word_start(const ArWordSession *);
size_t ar_word_end(const ArWordSession *);
int ar_word_replace(ArWordSession *,const char *text,size_t length);
int ar_word_erase(ArWordSession *,int backward);
int ar_word_format(ArWordSession *,ArFormat,unsigned clear,int paragraph);
int ar_word_preset(ArWordSession *,ArParagraphPreset);
int ar_word_font(ArWordSession *,const char *name);
int ar_word_size(ArWordSession *,unsigned point);
const char *ar_word_current_font(ArWordSession *);
unsigned ar_word_current_size(ArWordSession *);
void ar_word_clear_pending(ArWordSession *);
int ar_word_undo(ArWordSession *,int redo);
int ar_word_layout(ArWordSession *,ArOfficeLayout);
int ar_word_pdf(ArWordSession *,const char *);
#ifdef __cplusplus
}
#endif
#endif
