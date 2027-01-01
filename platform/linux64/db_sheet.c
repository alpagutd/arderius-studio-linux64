#include "db_sheet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int note(char *out,size_t cap,const char *s,int ok){if(out&&cap)snprintf(out,cap,"%s",s);return ok;}
int ard_db_sheet_import(PageDoc *d,ArHistory *h,uint32_t row,uint32_t col,const ArtSqlGrid *g,const ArdPivotTable *p,char *out,size_t cap){
    if(!d||!h||(!g&&!p))return note(out,cap,"Run a query or build a pivot first",0);
    if(!p&&(g->more||g->rows<0||g->rows>ARTSQL_USER_ROWS||g->columns<1||g->columns>ARTSQL_USER_COLS))
        return note(out,cap,"No complete result; narrow SQL query or filter",0);
    int nr=p?p->rows:g->rows+1,nc=p?p->cols:g->columns;
    if(nr<1||nc<1||nr>ARD_PIVOT_SIZE||nc>ARD_PIVOT_SIZE||row>=SHEET_ROWS||col>=SHEET_COLS||
       (uint32_t)nr>SHEET_ROWS-row||(uint32_t)nc>SHEET_COLS-col)
        return note(out,cap,"Result does not fit the worksheet",0);
    size_t count=(size_t)nr*nc,n=0;
    ArCellEdit *edits=calloc(count,sizeof *edits);
    char (*values)[ARTSQL_USER_CELL+2]=calloc(count,sizeof *values);
    if(!edits||!values){free(edits);free(values);return note(out,cap,"Not enough memory",0);}
    int ok=0;const char *msg="Cell import failed without partial changes";
    for(int r=0;r<nr;r++)for(int c=0;c<nc;c++){
        if(*sheet_input(&d->data.sheet,row+r,col+c)){msg="Target contains data; select an empty range";goto done;}
        const char *v=p?p->cell[r][c]:r?g->cells[r-1][c]:g->headers[c];
        if(!memchr(v,0,ARTSQL_USER_CELL)){msg="Invalid result cell";goto done;}
        if(!*v)continue;
        char *end=NULL;strtod(v,&end);int numeric=end&&end!=v&&!*end;
        snprintf(values[n],sizeof values[n],"%s%s",(sheet_import_text_marker(v)||(!numeric&&(*v=='='||*v=='+'||*v=='-'||*v=='@')))?"'":"",v);
        edits[n]=(ArCellEdit){row+(uint32_t)r,col+(uint32_t)c,values[n]};n++;
    }
    ok=change_cells(d,h,edits,n);
    if(ok)msg=p?"Pivot imported (one Undo)":"SQL result imported (one Undo)";
done:
    free(edits);free(values);return note(out,cap,msg,ok);
}
