#ifndef ARD_TVISION_DTP_SESSION_H
#define ARD_TVISION_DTP_SESSION_H
#ifdef __cplusplus
extern "C" {
#endif
#include "office_session.h"
Frame *ar_dtp_selected(ArOfficeSession *);
int ar_dtp_page(ArOfficeSession *,uint32_t);
int ar_dtp_append_page(ArOfficeSession *);
int ar_dtp_select(ArOfficeSession *,uint32_t);
int ar_dtp_cycle(ArOfficeSession *,int forward);
int ar_dtp_convert_path(ArOfficeSession *);
int ar_dtp_path(ArOfficeSession *,const char *);
int ar_dtp_pen(ArOfficeSession *,const char *);
int ar_dtp_node(ArOfficeSession *,ArPathHandle,unsigned,unsigned);
int ar_dtp_path_edit(ArOfficeSession *,const char *);
int ar_dtp_stroke(ArOfficeSession *,unsigned);
int ar_dtp_add(ArOfficeSession *,FrameKind);
int ar_dtp_image(ArOfficeSession *,const char *);
int ar_dtp_transform(ArOfficeSession *,ArTransform);
int ar_dtp_step(ArOfficeSession *,int dx,int dy,int resize);
int ar_dtp_arrange(ArOfficeSession *,const char *);
int ar_dtp_delete(ArOfficeSession *);
int ar_dtp_layer(ArOfficeSession *,int forward);
int ar_dtp_link(ArOfficeSession *,uint32_t target);
int ar_dtp_bind(ArOfficeSession *,uint32_t row,uint32_t col);
int ar_dtp_cell(ArOfficeSession *,uint32_t row,uint32_t col,const char *);
int ar_dtp_color(ArOfficeSession *,unsigned);
const char *ar_dtp_kind(FrameKind);
#ifdef __cplusplus
}
#endif
#endif
