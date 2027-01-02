#define _XOPEN_SOURCE 700
#include "office_session.h"
#include "../../../studio-preview/media-workspace-next/core/fileio.h"
#include "../../../studio-preview/media-workspace-next/core/resources.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static int supported(ArOfficeMode mode){return mode==AR_MODE_WORD||mode==AR_MODE_SHEET||ar_graphics_mode(mode);}
static void reset(ArOfficeSession *s){
    ar_history_clear(&s->history);
    ar_sheet_clip_free(&s->clip);
    s->cursor=s->anchor=0;s->selecting=s->dirty=0;
    s->pending_font[0]=0;s->pending_point=0;
    s->row=s->col=s->anchor_row=s->anchor_col=0;
    s->dtp_page=s->dtp_selected=0;ar_dtp_selection_reset(&s->dtp_selection,0);
}
int ar_office_init(ArOfficeSession *s,ArOfficeMode m){
    memset(s,0,sizeof *s);page_init(&s->doc);ar_history_init(&s->history,ar_resource_history_budget(ar_resource_profile(getenv("ARDERIUS_RESOURCE_PROFILE")),4u*1024u*1024u));
    return supported(m)&&page_new(&s->doc,m);
}
void ar_office_free(ArOfficeSession *s){reset(s);page_free(&s->doc);}
int ar_office_new(ArOfficeSession *s,ArOfficeMode m,int discard){
    if((s->dirty&&!discard)||!supported(m)||!page_new(&s->doc,m))return 0;
    reset(s);s->path[0]=0;return 1;
}
int ar_office_open(ArOfficeSession *s,const char *path,ArOfficeMode wanted,int discard){
    struct stat st;
    if((s->dirty&&!discard)||!path||stat(path,&st)||!S_ISREG(st.st_mode))return 0;
    char *abs=realpath(path,NULL);
    if(!abs||strlen(abs)>=sizeof s->path){free(abs);return 0;}
    PageDoc next;page_init(&next);
    if(!page_load(&next,abs)||!supported(next.mode)||(wanted&&next.mode!=wanted)){
        page_free(&next);free(abs);return 0;
    }
    page_free(&s->doc);s->doc=next;reset(s);strcpy(s->path,abs);free(abs);return 1;
}
int ar_office_save(ArOfficeSession *s,const char *path,int replace){
    if(!path||!*path||!supported(s->doc.mode)||strlen(path)>=sizeof s->path)return 0;
    char copy[sizeof s->path];strcpy(copy,path);
    char *slash=strrchr(copy,'/');const char *name=slash?slash+1:copy;
    if(!*name||!strcmp(name,".")||!strcmp(name,".."))return 0;
    if(slash)*slash=0;
    char *dir=realpath(slash?(*copy?copy:"/"):".",NULL);if(!dir)return 0;
    char full[sizeof s->path];int n=snprintf(full,sizeof full,"%s%s%s",dir,!strcmp(dir,"/")?"":"/",name);free(dir);
    if(n<0||(size_t)n>=sizeof full)return 0;
    struct stat st;if(!lstat(full,&st)&&(!S_ISREG(st.st_mode)||!replace))return 0;
    if(!page_save(&s->doc,full))return 0;
    strcpy(s->path,full);s->dirty=0;return 1;
}
int ar_office_undo(ArOfficeSession *s,int redo){
    if(!(redo?ar_history_redo(&s->history,&s->doc):ar_history_undo(&s->history,&s->doc)))return 0;
    ar_dtp_selection_prune(&s->doc,&s->dtp_selection);if(ar_graphics_mode(s->doc.mode)){if(!page_object_editable(&s->doc,s->dtp_page,s->dtp_selected))s->dtp_selected=0;else s->dtp_selected=page_object_in_scope(&s->doc,s->dtp_selected,s->dtp_selection.scope);}
    s->dirty=1;return 1;
}
int ar_office_pdf(ArOfficeSession *s,const char *path){return path&&*path&&!ar_fs_exists(path)&&page_pdf(&s->doc,path);}
