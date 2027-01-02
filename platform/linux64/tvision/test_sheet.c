#define _XOPEN_SOURCE 700
#include "sheet_session.h"
#include "../sheet_lapack.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static void put(ArOfficeSession *s,unsigned r,unsigned c,const char *v){ar_cells_select(s,r,c,0);assert(ar_cells_set(s,v));}
static void value(ArOfficeSession *s,unsigned r,unsigned c,double n){Sv v=sheet_value(&s->doc.data.sheet,r,c);assert(v.type==SV_NUMBER&&fabs(v.number-n)<1e-8);}
static void input(ArOfficeSession *s,unsigned r,unsigned c,const char *v){assert(!strcmp(sheet_input(&s->doc.data.sheet,r,c),v));}
static void query(ArdDbWorkspace *w,const char *sql){assert(ard_workspace_statement(w,sql)&&ard_workspace_run(w));}
static void fixture(const char *p){
    ArOfficeSession s;assert(ar_office_init(&s,AR_MODE_SHEET));assert(ar_office_save(&s,p,0));ar_office_free(&s);
}
static void check(const char *p){
    ArOfficeSession s;assert(ar_office_init(&s,AR_MODE_WORD));assert(ar_office_open(&s,p,0,0)&&s.doc.mode==AR_MODE_SHEET);
    input(&s,0,0,"20");input(&s,1,0,"22");input(&s,2,0,"=SUM(A1:A2)");value(&s,2,0,42);
    input(&s,2,1,"=SUM(B1:B2)");value(&s,2,1,0);
    input(&s,0,2,"name");input(&s,0,3,"quantity");input(&s,1,2,"Alpha");value(&s,1,3,7);
    ar_office_free(&s);
}
int main(int argc,char **argv){
    if(argc==3&&!strcmp(argv[1],"--fixture")){fixture(argv[2]);return 0;}
    if(argc==3&&!strcmp(argv[1],"--check")){check(argv[2]);return 0;}
    char tmp[]="/tmp/ard-sheet-test.XXXXXX";assert(mkdtemp(tmp)&&!chdir(tmp));
    ArOfficeSession s;assert(ar_office_init(&s,AR_MODE_SHEET));
    put(&s,0,0,"20");put(&s,1,0,"22");put(&s,2,0,"=SUM(A1:A2)");value(&s,2,0,42);
    ar_cells_select(&s,0,0,0);ar_cells_select(&s,2,0,1);ArRangeStats st=ar_sheet_stats(&s.doc.data.sheet,ar_cells_range(&s));
    assert(st.numbers==3&&st.total==84);
    assert(ar_cells_copy(&s));ar_cells_select(&s,0,1,0);assert(ar_cells_paste(&s));
    input(&s,2,1,"=SUM(B1:B2)");value(&s,2,1,42);
    assert(ar_office_undo(&s,0));input(&s,0,1,"");assert(ar_office_undo(&s,1));value(&s,2,1,42);
    ar_cells_select(&s,3,0,0);put(&s,3,0,"=A1+$A$2");
    ar_cells_select(&s,4,0,1);assert(ar_cells_fill(&s,0));input(&s,4,0,"=A2+$A$2");value(&s,4,0,44);
    ar_cells_select(&s,3,0,0);ar_cells_select(&s,4,0,1);assert(ar_cells_clear(&s));input(&s,3,0,"");assert(ar_office_undo(&s,0));value(&s,4,0,44);
    put(&s,SHEET_ROWS-1,SHEET_COLS-1,"last");input(&s,SHEET_ROWS-1,SHEET_COLS-1,"last");assert(s.doc.data.sheet.count<20);
    assert(!ar_office_new(&s,AR_MODE_WORD,0));
    assert(ar_office_save(&s,"sheet.arp",0));assert(!ar_office_save(&s,"sheet.arp",0));
    assert(ar_office_new(&s,AR_MODE_WORD,0));assert(ar_office_open(&s,"sheet.arp",0,0)&&s.doc.mode==AR_MODE_SHEET);value(&s,2,1,42);
    put(&s,SHEET_ROWS-1,SHEET_COLS-1,"");
    for(unsigned r=0;r<4;r++)for(unsigned c=0;c<4;c++)put(&s,8+r,5+c,r==c?"2":"0");
    put(&s,12,5,"=MDETERM(F9:I12)");Sv det=sheet_value(&s.doc.data.sheet,12,5);
    if(ar_lapack_available()){assert(det.type==SV_NUMBER&&fabs(det.number-16)<1e-8);puts("PASS: real LAPACK matrix formula through terminal session");}
    else {assert(det.type==SV_ERROR&&det.error==SE_NA);assert(!getenv("ARDERIUS_REQUIRE_LAPACK"));puts("PASS: missing LAPACK isolated");}
    assert(ar_office_save(&s,"sheet.arp",1));assert(!access("sheet.arp.bak.1",F_OK));
    assert(ar_cells_csv_save(&s,"sheet.csv"));assert(!ar_cells_csv_save(&s,"sheet.csv"));
    assert(ar_office_pdf(&s,"sheet.pdf"));assert(!ar_office_pdf(&s,"sheet.pdf"));
    FILE *f=fopen("invalid.csv","wb");assert(f);fputs("\"unterminated",f);fclose(f);
    assert(!ar_cells_csv_open(&s,"invalid.csv",0));value(&s,2,1,42);
    assert(ar_cells_csv_open(&s,"sheet.csv",0));assert(s.dirty&&!s.path[0]);value(&s,2,1,42);
    assert(ar_office_new(&s,AR_MODE_SHEET,1));
    FILE *ids=fopen("ids.csv","wb");assert(ids);fputs("Code,Value\n00123,10.50\n",ids);assert(!fclose(ids));
    assert(ar_cells_csv_open(&s,"ids.csv",1));
    assert(sheet_value(&s.doc.data.sheet,1,0).type==SV_TEXT&&!strcmp(sheet_text_value(&s.doc.data.sheet,1,0),"00123"));
    put(&s,1,2,"=A2&\"-X\"");assert(!strcmp(sheet_text_value(&s.doc.data.sheet,1,2),"00123-X"));
    assert(ar_office_undo(&s,0)&&sheet_value(&s.doc.data.sheet,1,2).type==SV_BLANK);
    assert(ar_office_undo(&s,1)&&!strcmp(sheet_text_value(&s.doc.data.sheet,1,2),"00123-X"));
    put(&s,1,3,"=ISLOGICAL(TRUE())");assert(sheet_value(&s.doc.data.sheet,1,3).type==SV_BOOL&&sheet_value(&s.doc.data.sheet,1,3).number==1);
    put(&s,1,4,"=IF(1,2,3+)");assert(sheet_value(&s.doc.data.sheet,1,4).error==SE_PARSE);
    value(&s,1,1,10.5);assert(ar_office_new(&s,AR_MODE_SHEET,1));unlink("ids.csv");

    ArdDbWorkspace w={0};assert(ard_workspace_open(&w,"data.db",1));
    query(&w,"CREATE TABLE records(name TEXT, category TEXT, quantity INTEGER)");
    query(&w,"INSERT INTO records VALUES('Alpha','X',7),('Alpha','Y',4),('Beta','X',3),('=1+1','Y',2)");
    query(&w,"SELECT name,quantity FROM records ORDER BY quantity DESC");
    char msg[160];assert(ar_cells_import_sql(&s,&w.grid,NULL,msg,sizeof msg));input(&s,0,0,"name");value(&s,1,1,7);input(&s,4,0,"'=1+1");
    assert(!ar_cells_import_sql(&s,&w.grid,NULL,msg,sizeof msg));assert(ar_office_undo(&s,0));assert(!s.doc.data.sheet.count);
    query(&w,"SELECT '00123' AS code, '123456789012345678' AS identifier, '=1+1' AS literal");
    assert(ar_cells_import_sql(&s,&w.grid,NULL,msg,sizeof msg));
    assert(sheet_value(&s.doc.data.sheet,1,0).type==SV_TEXT&&!strcmp(sheet_text_value(&s.doc.data.sheet,1,0),"00123"));
    assert(!strcmp(sheet_text_value(&s.doc.data.sheet,1,1),"123456789012345678")&&!strcmp(sheet_text_value(&s.doc.data.sheet,1,2),"=1+1"));
    assert(ar_office_undo(&s,0)&&!s.doc.data.sheet.count);

    ArdPivotSpec spec={.table="records",.row="name",.column="category",.value="quantity",.aggregate=ARD_PIVOT_SUM};
    ArdPivotTable p;assert(ard_workspace_pivot(&w,&spec,&p));
    assert(ar_cells_import_sql(&s,NULL,&p,msg,sizeof msg));assert(p.rows==4&&p.cols==3);assert(ar_office_undo(&s,0));assert(!s.doc.data.sheet.count);
    ard_workspace_close(&w);ar_office_free(&s);
    unlink("sheet.arp");unlink("sheet.arp.bak.1");unlink("invalid.csv");unlink("sheet.csv");unlink("sheet.pdf");unlink("data.db");assert(!chdir("/"));assert(!rmdir(tmp));
    puts("PASS: shared sheet session, formula translation, range history, sparse coordinates, ARP mode switch, CSV/PDF, SQLite import and cross-tab Pivot");
}
