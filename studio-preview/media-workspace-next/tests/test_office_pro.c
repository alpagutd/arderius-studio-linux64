#include "../app/office_tools.h"
#include "../core/dropmenu.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void writef(const char *path,const char *s){FILE *f=fopen(path,"wb");assert(f&&fputs(s,f)>=0&&!fclose(f));}
static void formula(const char *src,int dr,int dc,const char *expected){char *p=ar_formula_shift(src,dr,dc);assert(p&&!strcmp(p,expected));free(p);}
static double value(Sheet *s,unsigned r,unsigned c){Sv v=sheet_value(s,r,c);assert(v.type==SV_NUMBER);return v.number;}
static void text_is(Sheet *s,unsigned r,unsigned c,const char *expected){Sv v=sheet_value(s,r,c);assert(v.type==SV_TEXT&&v.text&&!strcmp(v.text,expected)&&!strcmp(sheet_text_value(s,r,c),expected));}
static int enabled(int c){return c!=2;}
int main(void){
 const ArMenuItem a[]={{"Open",1},{"Save",2},{"Exit",3}},b[]={{"Find",4}};const ArMenuGroup groups[]={{"File",a,3},{"Edit",b,1}};ArMenu menu;ar_menu_init(&menu,groups,2);int cmd;assert(ar_menu_key(&menu,68,0,enabled,&cmd)&&menu.hover==0);assert(ar_menu_key(&menu,80,0,enabled,&cmd)&&menu.hover==2);assert(ar_menu_key(&menu,77,0,enabled,&cmd)&&menu.open==1&&menu.hover==0);assert(ar_menu_key(&menu,28,13,enabled,&cmd)&&cmd==4&&menu.open<0);
 size_t at,n;ArWordStats st=ar_word_stats("Stock stock\n\nStockroom, ten.\n");assert(st.words==4&&st.paragraphs==2&&st.lines==4);
 assert(ar_word_find("Stock stock STOCKROOM","stock",1,0,1,&at)&&at==6);assert(!ar_word_find("Stockroom","stock",0,0,1,&at));assert(!ar_word_find("Stock","stock",0,1,0,&at));
 char *p=ar_word_replace_all("Stock stock stockroom","stock","Asset",0,1,&n);assert(p&&n==2&&!strcmp(p,"Asset Asset stockroom"));free(p);
 formula("=SUM(A1:B2)+$C3+D$4+$E$5+1E3+LOG10(100)",2,1,"=SUM(B3:C4)+$C5+E$4+$E$5+1E3+LOG10(100)");
 formula("=A1",-1,0,"=#REF!");formula("plain A1",8,9,"plain A1");
 uint32_t r,c;assert(ar_cell_address(" $XFD$1048576 ",&r,&c)&&r==SHEET_ROWS-1&&c==SHEET_COLS-1);assert(!ar_cell_address("XFE1",&r,&c)&&!ar_cell_address("A0",&r,&c));
 PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_SHEET));Sheet *s=&d.data.sheet;ArHistory h;ar_history_init(&h,1024*1024);
 assert(sheet_set(s,0,0,"10")&&sheet_set(s,0,1,"=A1*$A$1")&&sheet_set(s,1,0,"20")&&sheet_set(s,2,0,"30"));
 assert(ar_sheet_fill(&d,&h,(ArCellRange){0,1,2,1},0));assert(h.count==1&&value(s,1,1)==200&&value(s,2,1)==300);
 assert(ar_history_undo(&h,&d)&&!*sheet_input(s,2,1));assert(ar_history_redo(&h,&d)&&value(s,2,1)==300);
 ArSheetClip clip={0};assert(ar_sheet_copy(&clip,s,(ArCellRange){0,0,1,1}));assert(ar_sheet_paste(&d,&h,&clip,3,0));assert(value(s,3,1)==100&&value(s,4,1)==200&&!strcmp(sheet_input(s,4,1),"=A5*$A$1"));
 assert(ar_sheet_clear(&d,&h,(ArCellRange){3,0,4,1})&&!*sheet_input(s,4,0));assert(ar_history_undo(&h,&d)&&value(s,4,1)==200);
 assert(ar_sheet_fill(&d,&h,(ArCellRange){0,1,0,3},1));assert(!strcmp(sheet_input(s,0,3),"=C1*$A$1"));assert(value(s,0,3)==10000);
 ArRangeStats stats=ar_sheet_stats(s,(ArCellRange){0,0,2,0});assert(stats.numbers==3&&stats.total==60);
 assert(sheet_set(s,6,0,"=IF(A1>5,ROUND(2.345,2),1/0)")&&value(s,6,0)==2.35);
 assert(sheet_set(s,6,1,"=IF(A1<5,1/0,AND(A1>=10,NOT(A1=5)))")&&value(s,6,1)==1);
 assert(sheet_set(s,6,2,"=IF(1,3,IF(0,1/0,2))")&&value(s,6,2)==3);
 assert(sheet_set(s,6,3,"=#REF!")&&sheet_value(s,6,3).error==SE_REF);
 assert(sheet_set(s,6,4,"=IF(0,A7,7)")&&value(s,6,4)==7);
 assert(sheet_set(s,7,0,"=MOD(-5,3)")&&value(s,7,0)==1);
 assert(sheet_set(s,7,1,"=MOD(5,-3)")&&value(s,7,1)==-1);
 assert(sheet_set(s,7,2,"=MOD(-6,3)")&&value(s,7,2)==0);
 assert(sheet_set(s,7,3,"=MOD(5,0)")&&sheet_value(s,7,3).error==SE_DIV0);
 /* Typed formula values: identifiers and UTF-8 are text end-to-end. */
 assert(sheet_set(s,10,0,"'000123"));
 assert(sheet_set(s,10,1,"=A11"));text_is(s,10,1,"000123");
 assert(sheet_set(s,10,2,"=\"Code \"&B11&\" / \"&(1+2)"));text_is(s,10,2,"Code 000123 / 3");
 assert(sheet_set(s,10,3,"=IF(A11=\"000123\",\"OK\",\"BAD\")"));text_is(s,10,3,"OK");
 assert(sheet_set(s,10,4,"=IF(1,\"x,y(\"\"q\"\")\",1/0)"));text_is(s,10,4,"x,y(\"q\")");
 assert(sheet_set(s,10,5,"=IF(0,\"ignored,(\" , \"good\")"));text_is(s,10,5,"good");
 assert(sheet_set(s,10,6,"=\"A1\"&A11"));text_is(s,10,6,"A1000123");
 assert(sheet_set(s,10,7,"=A11+1")&&sheet_value(s,10,7).error==SE_VALUE);
 assert(sheet_set(s,10,8,"=SUM(A11:B11)")&&value(s,10,8)==0);
 assert(sheet_set(s,10,9,"=\"\""));text_is(s,10,9,"");
 assert(sheet_set(s,10,10,"=\"x")&&sheet_value(s,10,10).error==SE_PARSE);
 assert(sheet_set(s,10,11,"=\"AbC\"=\"abc\"")&&value(s,10,11)==1);
 assert(sheet_set(s,10,12,"=\"1\"=1")&&value(s,10,12)==0);
 assert(sheet_set(s,10,13,"=N11&\"x\"")&&sheet_value(s,10,13).error==SE_CYCLE);
 assert(sheet_set(s,10,14,"=\"Türkçe \"&\"metin\""));text_is(s,10,14,"Türkçe metin");
 assert(sheet_set(s,10,15,"=\"x\"&A99"));text_is(s,10,15,"x");
 formula("=\"A1 \"\"B2\"\"\"&A11&$B$2",2,1,"=\"A1 \"\"B2\"\"\"&B13&$B$2");
 assert(ar_sheet_copy(&clip,s,(ArCellRange){10,6,10,6}));
 assert(ar_sheet_paste(&d,&h,&clip,11,6));assert(!strcmp(sheet_input(s,11,6),"=\"A1\"&A12"));
 assert(sheet_set(s,10,0,"'000999"));text_is(s,10,2,"Code 000999 / 3");text_is(s,10,3,"BAD");
 assert(sheet_set(s,10,0,""));assert(value(s,10,1)==0);text_is(s,10,2,"Code 0 / 3");
 assert(sheet_set(s,10,1,"=\"replacement\""));text_is(s,10,2,"Code replacement / 3");
 char displayed[64];sheet_format(s,10,2,displayed,sizeof displayed);assert(!strcmp(displayed,"Code replacement / 3"));
 /* Bound intermediate text growth and recover after an edit. */
 char *large=malloc(1024*1024+2);assert(large);large[0]='\'';memset(large+1,'x',1024*1024);large[1024*1024+1]=0;
 assert(sheet_set(s,20,0,large));free(large);assert(sheet_set(s,20,1,"=A21&\"x\"")&&sheet_value(s,20,1).error==SE_NUM);
 assert(sheet_set(s,20,0,"short"));text_is(s,20,1,"shortx");
 ar_sheet_clip_free(&clip);ar_history_clear(&h);
 writef("input.csv","Item,Quantity,Unit,Total\r\n\"Spare, part\",3,10,=B2*C2\r\n\"Quote \"\"a\"\"\",,5,\r\n\"Two\nlines\",1,8,8\r\n");
 assert(ar_csv_load(s,"input.csv"));assert(s->count==14);assert(!strcmp(sheet_input(s,1,0),"Spare, part")&&value(s,1,3)==30);assert(!strcmp(sheet_input(s,2,0),"Quote \"a\""));assert(!strcmp(sheet_input(s,3,0),"Two\nlines"));
 assert(ar_csv_export(s,"output.csv")&&!ar_csv_export(s,"output.csv"));Sheet round;sheet_init(&round);assert(ar_csv_load(&round,"output.csv")&&value(&round,1,3)==30&&!strcmp(sheet_input(&round,3,0),"Two\nlines"));sheet_free(&round);
 writef("bad.csv","Malformed,\"unterminated");assert(!ar_csv_load(s,"bad.csv")&&value(s,1,3)==30);
 /* Inbound identifiers, a quoted formula, and a literal apostrophe survive
    export/import and the native project format. Normal amounts still calculate. */
 writef("ids.csv","\xef\xbb\xbf" "Code,ID,Note,Amount,Calc,Name,Date\r\n000123,123456789012345678,\"=A1+1\",12.3400,=D2*2,'Alice,2027-01-01\r\n\"001\",42,plain,3,=1/7,Bob,2027-01-02");
 assert(ar_csv_load(s,"ids.csv"));
 assert(!strcmp(sheet_input(s,0,0),"Code"));
 assert(sheet_value(s,1,0).type==SV_TEXT&&!strcmp(sheet_text_value(s,1,0),"000123"));
 assert(sheet_value(s,1,1).type==SV_TEXT&&!strcmp(sheet_text_value(s,1,1),"123456789012345678"));
 assert(sheet_value(s,1,2).type==SV_TEXT&&!strcmp(sheet_text_value(s,1,2),"=A1+1"));
 assert(!strcmp(sheet_text_value(s,1,5),"'Alice")&&!strcmp(sheet_text_value(s,1,6),"2027-01-01"));
 assert(value(s,1,3)==12.34&&value(s,1,4)==24.68&&value(s,2,1)==42);
 assert(sheet_value(s,2,0).type==SV_TEXT&&!strcmp(sheet_text_value(s,2,0),"001"));
 char shown[64];sheet_format(s,1,0,shown,sizeof shown);assert(!strcmp(shown,"000123"));
 assert(sheet_set(s,1,7,"=A2"));text_is(s,1,7,"000123");assert(sheet_set(s,1,8, "=\"=literal\""));text_is(s,1,8,"=literal");
 assert(page_save(&d,"ids.arp"));PageDoc loaded;page_init(&loaded);assert(page_load(&loaded,"ids.arp"));assert(!strcmp(sheet_text_value(&loaded.data.sheet,1,1),"123456789012345678"));text_is(&loaded.data.sheet,1,7,"000123");text_is(&loaded.data.sheet,1,8,"=literal");page_free(&loaded);
 assert(ar_csv_export(s,"ids-out.csv"));sheet_init(&round);assert(ar_csv_load(&round,"ids-out.csv"));
 assert(!strcmp(sheet_text_value(&round,1,0),"000123")&&!strcmp(sheet_text_value(&round,1,1),"123456789012345678"));
 assert(!strcmp(sheet_text_value(&round,1,2),"=A1+1")&&!strcmp(sheet_text_value(&round,1,5),"'Alice"));
 text_is(&round,1,7,"000123");text_is(&round,1,8,"=literal");
 assert(!strcmp(sheet_input(&round,1,3),"12.3400")&&value(&round,2,4)==value(s,2,4));sheet_free(&round);
 writef("empty.csv","");sheet_init(&round);assert(ar_csv_load(&round,"empty.csv")&&!round.count);sheet_free(&round);
 writef("utf8.txt","\xef\xbb\xbf" "Türkçe\r\n");p=ar_text_load("utf8.txt");assert(p&&!strcmp(p,"Türkçe\n"));free(p);

 writef("doc.txt","Inventory\r\nFirst item\rSecond item\n");p=ar_text_load("doc.txt");assert(p&&!strcmp(p,"Inventory\nFirst item\nSecond item\n"));assert(ar_text_export(p,"doc-out.txt")&&!ar_text_export(p,"doc-out.txt"));free(p);
 page_free(&d);puts("PASS: whole-word find/replace, statistics, sparse range copy/fill/clear, grouped undo/redo, anchored formulas, conditional calculations, CSV and text roundtrip, malformed input isolation");return 0;
}
