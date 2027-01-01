#include "sheet_session.h"
#include <string.h>
static int is_sheet(const ArOfficeSession *s){return s->doc.mode==AR_MODE_SHEET;}
void ar_cells_select(ArOfficeSession *s,uint32_t r,uint32_t c,int extend){
    if(!is_sheet(s))return;
    s->row=r<SHEET_ROWS?r:SHEET_ROWS-1;s->col=c<SHEET_COLS?c:SHEET_COLS-1;
    if(!extend){s->anchor_row=s->row;s->anchor_col=s->col;}
}
ArCellRange ar_cells_range(const ArOfficeSession *s){
    return (ArCellRange){s->row<s->anchor_row?s->row:s->anchor_row,s->col<s->anchor_col?s->col:s->anchor_col,
        s->row>s->anchor_row?s->row:s->anchor_row,s->col>s->anchor_col?s->col:s->anchor_col};
}
static int changed(ArOfficeSession *s,int ok){if(ok)s->dirty=1;return ok;}
int ar_cells_set(ArOfficeSession *s,const char *v){
    if(!is_sheet(s)||!v)return 0;
    if(!strcmp(sheet_input(&s->doc.data.sheet,s->row,s->col),v))return 1;
    return changed(s,change_cell(&s->doc,&s->history,s->row,s->col,v));
}
int ar_cells_copy(ArOfficeSession *s){return is_sheet(s)&&ar_sheet_copy(&s->clip,&s->doc.data.sheet,ar_cells_range(s));}
int ar_cells_clear(ArOfficeSession *s){return is_sheet(s)&&changed(s,ar_sheet_clear(&s->doc,&s->history,ar_cells_range(s)));}
int ar_cells_cut(ArOfficeSession *s){return ar_cells_copy(s)&&ar_cells_clear(s);}
int ar_cells_paste(ArOfficeSession *s){return is_sheet(s)&&changed(s,ar_sheet_paste(&s->doc,&s->history,&s->clip,s->row,s->col));}
int ar_cells_fill(ArOfficeSession *s,int right){return is_sheet(s)&&changed(s,ar_sheet_fill(&s->doc,&s->history,ar_cells_range(s),right));}
int ar_cells_csv_open(ArOfficeSession *s,const char *path,int discard){
    if(s->dirty&&!discard)return 0;
    Sheet temp;sheet_init(&temp);
    if(!ar_csv_load(&temp,path)){sheet_free(&temp);return 0;}
    if(!ar_office_new(s,AR_MODE_SHEET,discard)){sheet_free(&temp);return 0;}
    sheet_free(&s->doc.data.sheet);s->doc.data.sheet=temp;s->dirty=1;return 1;
}
int ar_cells_csv_save(ArOfficeSession *s,const char *path){return is_sheet(s)&&ar_csv_export(&s->doc.data.sheet,path);}
int ar_cells_import_sql(ArOfficeSession *s,const ArtSqlGrid *g,const ArdPivotTable *p,char *msg,size_t cap){
    return is_sheet(s)&&changed(s,ard_db_sheet_import(&s->doc,&s->history,s->row,s->col,g,p,msg,cap));
}
