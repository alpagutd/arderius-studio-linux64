#define _GNU_SOURCE
#include "sheet.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ARD_LINUX_MATH
#include <dlfcn.h>
#endif
static void put(Sheet *s,unsigned r,unsigned c,const char *t){assert(sheet_set(s,r,c,t));}
static void number(Sheet *s,const char *formula,double expected){
 put(s,0,30,formula);Sv v=sheet_value(s,0,30);
 if(v.type!=SV_NUMBER||fabs(v.number-expected)>1e-10*fmax(1,fabs(expected))){
  fprintf(stderr,"%s: expected %.17g, got %.17g (%s)\n",formula,expected,v.number,sheet_error(v.error));abort();
 }
}
static void error(Sheet *s,const char *formula,SvError e){
 put(s,0,30,formula);Sv v=sheet_value(s,0,30);
 if(v.type!=SV_ERROR||v.error!=e){fprintf(stderr,"%s: expected %s, got %.17g (%s)\n",formula,sheet_error(e),v.number,sheet_error(v.error));abort();}
}
#ifdef ARD_LINUX_MATH
static int loaded(void){void *h=dlopen("liblapack.so.3",RTLD_NOW|RTLD_NOLOAD);if(h)dlclose(h);return h!=NULL;}
#endif
int main(void){
 Sheet s;sheet_init(&s);
 for(unsigned i=0;i<4;i++){char b[20];snprintf(b,sizeof b,"%u",i+1);put(&s,i,0,b);snprintf(b,sizeof b,"%u",3+2*i);put(&s,i,1,b);}
 number(&s,"=SUM(A1:A4)",10);
 number(&s,"=VAR.S(A1:A4)",5.0/3);
 number(&s,"=VAR.P(A1:A4)",1.25);
 number(&s,"=STDEV.S(A1:A4)",sqrt(5.0/3));
 number(&s,"=STDEV.P(1,2,3,4)",sqrt(1.25));
 number(&s,"=CORREL(A1:A4,B1:B4)",1);
 number(&s,"=PEARSON(A1:A4,B1:B4)",1);
 number(&s,"=COVARIANCE.P(A1:A4,B1:B4)",2.5);
 number(&s,"=COVARIANCE.S(A1:A4,B1:B4)",10.0/3);
 number(&s,"=SLOPE(B1:B4,A1:A4)",2);
 number(&s,"=INTERCEPT(B1:B4,A1:A4)",1);
 number(&s,"=RSQ(B1:B4,A1:A4)",1);
 number(&s,"=FORECAST.LINEAR(6,B1:B4,A1:A4)",13);
 number(&s,"=SUMPRODUCT(A1:A1048576,B1:B1048576)",70);
 number(&s,"=NORM.DIST(0,0,1,TRUE())",0.5);
 number(&s,"=NORM.S.DIST(0,FALSE())",1/sqrt(2*acos(-1.0)));
 number(&s,"=GAMMA(6)",120);number(&s,"=ERF(0)",0);
 error(&s,"=NORM.DIST(0,0,0,1)",SE_NUM);
 error(&s,"=VAR.S(1)",SE_DIV0);
 error(&s,"=CORREL(A1:A3,B1:B4)",SE_VALUE);
 put(&s,9,1,"=1/0");error(&s,"=SUMPRODUCT(A1:A10,B1:B10)",SE_DIV0);put(&s,9,1,"");
 put(&s,0,2,"1");put(&s,0,3,"2");put(&s,1,2,"3");put(&s,1,3,"4");
 number(&s,"=MDETERM(C1:D2)",-2);
 number(&s,"=INDEX(MINVERSE(C1:D2),1,2)",1);
 number(&s,"=INDEX(MINVERSE(C1:D2),2,1)",1.5);
 number(&s,"=INDEX(A1:B4,3,2)",7);
 error(&s,"=MDETERM(A1:B4)",SE_VALUE);
 error(&s,"=INDEX(A1:B4,5,1)",SE_REF);
 put(&s,6,2,"=MDETERM(C7:C7)");assert(sheet_value(&s,6,2).error==SE_CYCLE);
 put(&s,0,3,"2");put(&s,1,3,"6");number(&s,"=MDETERM(C1:D2)",0);
 error(&s,"=INDEX(MINVERSE(C1:D2),2,1)",SE_NUM);
 puts("PASS: basic formulas, stable statistics, distributions, sparse product, tiny matrices and errors");
#ifdef ARD_LINUX_MATH
 assert(!loaded());puts("PASS: LAPACK remains unloaded for small/basic calculations");
#endif
 const int values[4][4]={{0,2,0,0},{3,0,0,0},{0,0,4,0},{0,0,0,5}};
 for(unsigned r=0;r<4;r++)for(unsigned c=0;c<4;c++){char b[20];snprintf(b,sizeof b,"%d",values[r][c]);put(&s,r,5+c,b);}
 put(&s,0,30,"=MDETERM(F1:I4)");Sv v=sheet_value(&s,0,30);
#ifdef ARD_LINUX_MATH
 int missing=getenv("ARD_TEST_EXPECT_MISSING")!=NULL;
 if(missing){assert(v.type==SV_ERROR&&v.error==SE_NA&&!loaded());puts("PASS: simulated missing LAPACK; basic worksheet calculations intact");}
 else if(v.type==SV_ERROR&&v.error==SE_NA){assert(!getenv("CI")||strcmp(getenv("CI"),"true"));puts("SKIP: system LAPACK not installed");}
 else{
  assert(loaded());assert(v.type==SV_NUMBER&&v.number==-120);
  number(&s,"=INDEX(MINVERSE(F1:I4),1,2)",1.0/3);
  number(&s,"=INDEX(MINVERSE(F1:I4),2,1)",0.5);
  put(&s,3,8,"10");number(&s,"=MDETERM(F1:I4)",-240);
  /* diagonal values whose intermediate product would overflow a double */
  for(unsigned r=0;r<4;r++)for(unsigned c=0;c<4;c++)put(&s,r,5+c,r!=c?"0":r<2?"1e200":"1e-200");
  number(&s,"=MDETERM(F1:I4)",1);
  put(&s,3,8,"0");number(&s,"=MDETERM(F1:I4)",0);
  error(&s,"=INDEX(MINVERSE(F1:I4),1,1)",SE_NUM);
  puts("PASS: actual LAPACK lazy load, LU pivot sign, scaled determinant, inverse element, recalculation and singularity");
 }
#else
 assert(v.type==SV_ERROR&&v.error==SE_NA);assert(!strcmp(sheet_error(v.error),"#N/A"));
 puts("PASS: portable backend reports unavailable advanced matrix functions");
#endif
 put(&s,2,7,"");error(&s,"=MDETERM(F1:I4)",SE_VALUE);
 sheet_free(&s);return 0;
}
