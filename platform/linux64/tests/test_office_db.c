#include <assert.h>
#define main office_application_main
#include "../../../studio-preview/media-workspace-next/app/main.c"
#undef main
static unsigned long mouse_xy;
unsigned long _ksys0(unsigned long a){(void)a;return 0;}
unsigned long _ksys1(unsigned long a,unsigned long b){if(a==SF_MOUSE_GET)return b==SSF_WINDOW_POSITION?mouse_xy:b==SSF_BUTTON_EXT?1<<8:0;return 0;}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
static void click(int x,int y){mouse_xy=((unsigned long)x<<16)|(unsigned)y;ui_pos=mouse_xy;ui_event=1UL<<8;assert(mouse());}
static void panel(int i){click(CHART_X+20,145+i*27);}
static void type(const char *s){for(;*s;++s)office_db_dialog_key((unsigned long)(unsigned char)*s<<8);}
static void enter(void){office_db_dialog_key(28UL<<16);}
static void tab(void){office_db_dialog_key(15UL<<16);}
static void query(const char *s){panel(5);assert(office_db_dialog==3);type(s);enter();panel(6);assert(!office_db.grid.error[0]);}
int main(void){
 page_init(&model);ar_history_init(&history,4u*1024u*1024u);assert(page_new(&model,AR_MODE_SHEET));activate_document();reset_selection();
 click(750,65);assert(office_db_panel);panel(0);assert(office_db_dialog==1);type("spreadsheet.db");enter();assert(office_db.db);
 query("CREATE TABLE records(dept TEXT,month TEXT,quantity INTEGER)");
 query("INSERT INTO records VALUES('A','Jan',10),('A','Jan',5),('A','Feb',4),('B','Jan',6)");
 query("SELECT dept,month,quantity FROM records ORDER BY rowid");
 assert(office_db.grid.rows==4);panel(8);assert(!strcmp(sheet_input(&doc.sheet,0,0),"dept"));assert(sheet_value(&doc.sheet,1,2).number==10);
 assert(history_action(0));assert(!*sheet_input(&doc.sheet,0,0));assert(history_action(1));assert(!strcmp(sheet_input(&doc.sheet,0,0),"dept"));
 row=0;col=0;panel(8);assert(strstr(status,"Target contains data"));
 row=10;col=0;panel(9);assert(office_db_dialog==4);
 /* Choose row and column dimensions, value and SUM. */
 type("records");tab();type("dept");tab();type("month");tab();type("quantity");enter();
 assert(office_db_pivot_ready&&office_pivot_table.rows==3&&office_pivot_table.cols==3);
 panel(10);assert(!strcmp(sheet_input(&doc.sheet,10,0),"dept"));assert(!strcmp(sheet_input(&doc.sheet,10,1),"Feb"));assert(!strcmp(sheet_input(&doc.sheet,10,2),"Jan"));
 assert(sheet_value(&doc.sheet,11,1).number==4&&sheet_value(&doc.sheet,11,2).number==15&&sheet_value(&doc.sheet,12,2).number==6);
 assert(history_action(0)&&!*sheet_input(&doc.sheet,10,0));assert(history_action(1)&&sheet_value(&doc.sheet,11,2).number==15);
 row=20;col=0;query("SELECT '=1+1' AS raw");panel(8);assert(sheet_value(&doc.sheet,21,0).type==SV_TEXT);
 office_db_reset();ar_history_clear(&history);page_free(&model);puts("PASS: Spreadsheet Database toolbar/right palette, real SQL, grouped undoable import, non-overwrite, cross-tab SUM, and literal safety.");return 0;
}
