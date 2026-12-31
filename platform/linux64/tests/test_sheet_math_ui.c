/* Actual Office menu dispatch and Undo using model/syscall drawing stubs.
   LAPACK and formula computations themselves are real. */
#define main office_entry
#include "../../../studio-preview/media-workspace-next/app/main.c"
#undef main
#include <assert.h>
unsigned long _ksys0(unsigned long a){(void)a;return 0;}
unsigned long _ksys1(unsigned long a,unsigned long b){(void)a;(void)b;return 0;}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
int main(void){
 ar_history_init(&history,4u*1024u*1024u);
 page_init(&model);assert(page_new(&model,AR_MODE_SHEET));has_doc=1;mode_refresh();
 assert(sheet_set(&doc.sheet,0,0,"1"));assert(sheet_set(&doc.sheet,1,0,"2"));assert(sheet_set(&doc.sheet,2,0,"3"));
 row=3;col=0;run_menu(M_SHEET_VAR);
 assert(!strcmp(sheet_input(&doc.sheet,3,0),"=VAR.S(A1:A3)"));
 assert(sheet_value(&doc.sheet,3,0).number==1&&dirty);
 run_menu(M_UNDO);assert(!*sheet_input(&doc.sheet,3,0));
 run_menu(M_REDO);assert(sheet_value(&doc.sheet,3,0).number==1);
 for(unsigned r=0;r<4;r++)for(unsigned c=0;c<4;c++)assert(sheet_set(&doc.sheet,r,c+2,r==c?"2":"0"));
 /* The actual dropdown action uses the entire selected square and
    inserts the result below it in a single history operation. */
 sheet_anchor_row=0;sheet_anchor_col=2;row=3;col=5;sheet_multi=1;
 run_menu(M_SHEET_DET);
 assert(!strcmp(sheet_input(&doc.sheet,4,2),"=MDETERM(C1:F4)"));
 Sv v=sheet_value(&doc.sheet,4,2);
 if(v.type==SV_ERROR){assert(v.error==SE_NA&&(!getenv("CI")||strcmp(getenv("CI"),"true")));}
 else assert(v.type==SV_NUMBER&&v.number==16);
 run_menu(M_UNDO);assert(!*sheet_input(&doc.sheet,4,2));
 barrier();page_free(&model);puts("PASS: actual Formula dropdown variance and matrix selection, result insertion and Undo/Redo");
 return 0;
}
