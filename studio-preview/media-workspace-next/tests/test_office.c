#include "../core/sheet.h"
#include "../core/chart.h"
#include "../app/document.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static void eq(Sheet *s,unsigned r,unsigned c,double n){Sv v=sheet_value(s,r,c);if(v.type!=SV_NUMBER||fabs(v.number-n)>1e-8){fprintf(stderr,"(%u,%u) expected %g got type %d number %g error %d\n",r,c,n,v.type,v.number,v.error);assert(0);}}
static void set(Sheet *s,unsigned r,unsigned c,const char *v){assert(sheet_set(s,r,c,v));}
static void error(Sheet *s,unsigned r,unsigned c,SvError e){Sv v=sheet_value(s,r,c);assert(v.type==SV_ERROR&&v.error==e);}
int main(int argc,char **argv){assert(argc==2);OfficeDoc d;office_init(&d);Sheet *s=&d.sheet;
 set(s,0,0,"10");set(s,1,0,"20");set(s,2,0,"hello");set(s,0,1,"=SUM(A1:A999999)");eq(s,0,1,30);set(s,1,1,"=AVERAGE(A1:A3)");eq(s,1,1,15);set(s,2,1,"=COUNT(A1:A3,5)");eq(s,2,1,3);set(s,3,1,"=MIN(A1:A3,5)+MAX(A1:A3)");eq(s,3,1,25);set(s,4,1,"=A1*2+3*(A2-10)");eq(s,4,1,50);set(s,5,1,"=-2^2+2^3^2+50%");eq(s,5,1,508.5);set(s,6,1,"=SQRT(81)+ROUND(1.234,2)+POWER(2,3)+ABS(-5)+MOD(9,4)");eq(s,6,1,24.23);set(s,7,1,"=SIN(PI()/2)+COS(0)+LOG10(100)+LN(EXP(2))+INT(2.9)");eq(s,7,1,8);set(s,0,0,"11");eq(s,0,1,31);eq(s,1,1,15.5);set(s,8,1,"=$A$1+A2");eq(s,8,1,31);puts("PASS: arithmetic, scientific functions, sparse ranges, cached dependency recalculation");
 set(s,0,2,"=C2");set(s,1,2,"=C1");error(s,0,2,SE_CYCLE);set(s,1,2,"5");eq(s,0,2,5);set(s,2,2,"=1/0");error(s,2,2,SE_DIV0);set(s,3,2,"=A3*2");error(s,3,2,SE_VALUE);set(s,4,2,"=SQRT(-1)");error(s,4,2,SE_NUM);set(s,5,2,"=1+");error(s,5,2,SE_PARSE);set(s,6,2,"=SUM(C1:C5)");error(s,6,2,SE_DIV0);set(s,7,2,"=XFE1");error(s,7,2,SE_REF);char deep[400];memset(deep,'(',190);deep[0]='=';deep[190]='1';memset(deep+191,')',189);deep[380]=0;set(s,8,2,deep);error(s,8,2,SE_DEPTH);set(s,SHEET_ROWS-1,SHEET_COLS-1,"99");eq(s,SHEET_ROWS-1,SHEET_COLS-1,99);assert(s->count<30&&s->capacity<64);puts("PASS: formula errors, cycles, recursion guard, high-coordinate sparse cell");
 assert(office_demo(&d));ChartPoint p[6];ChartScale scale=chart_collect(office_chart_read,&d,p,6);assert(p[0].valid&&p[0].value==406&&scale.min==0);assert(sheet_set(s,1,1,"100"));eq(s,1,3,1450);chart_collect(office_chart_read,&d,p,6);assert(p[0].value==1450);set(s,2,3,"-10");scale=chart_collect(office_chart_read,&d,p,6);assert(scale.min==-10&&chart_fraction(scale,-10)==0&&chart_fraction(scale,0)>0);puts("PASS: live chart binding and signed values");
 char path[512];assert(snprintf(path,sizeof path,"%s/test.ars",argv[1])<(int)sizeof path);assert(office_save(&d,path));assert(sheet_set(s,1,1,"1"));assert(office_load(&d,path));eq(s,1,3,1450);assert(!strcmp(sheet_input(s,1,3),"=B2*C2"));assert(d.chart_col==3&&d.chart_row==1);assert(office_save(&d,path));FILE *f=fopen(path,"wb");assert(f);fputs("bad",f);fclose(f);assert(!office_load(&d,path));eq(s,1,3,1450);office_free(&d);puts("PASS: document roundtrip, backup and invalid-file isolation");return 0;}
