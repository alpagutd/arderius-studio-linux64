#ifndef ARD_TVISION_OFFICE_SESSION_H
#define ARD_TVISION_OFFICE_SESSION_H
#ifdef __cplusplus
extern "C" {
#endif
#include "../../../studio-preview/media-workspace-next/app/office_tools.h"
#include "../../../studio-preview/media-workspace-next/app/export.h"
/* One active document for all three workspaces. The canonical Office model,
   delta history and safe file writer are independent of the frontend. */
typedef struct {
    PageDoc doc;
    ArHistory history;
    char path[4096];
    int dirty;
    size_t cursor,anchor;
    int selecting;
    char pending_font[256];
    unsigned pending_point;
    uint32_t row,col,anchor_row,anchor_col;
    ArSheetClip clip;
    uint32_t dtp_page,dtp_selected;
    ArDtpSelection dtp_selection;
} ArOfficeSession;
int ar_office_init(ArOfficeSession *,ArOfficeMode);
void ar_office_free(ArOfficeSession *);
int ar_office_new(ArOfficeSession *,ArOfficeMode,int discard);
/* wanted=0 accepts any supported terminal workspace; other values are strict. */
int ar_office_open(ArOfficeSession *,const char *,ArOfficeMode wanted,int discard);
int ar_office_save(ArOfficeSession *,const char *,int replace);
int ar_office_undo(ArOfficeSession *,int redo);
int ar_office_pdf(ArOfficeSession *,const char *);
#ifdef __cplusplus
}
#endif
#endif
