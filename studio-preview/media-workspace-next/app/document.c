#include "../core/fileio.h"
#include "document.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void office_init(OfficeDoc *d){sheet_init(&d->sheet);d->chart_row=1;d->chart_col=3;}
void office_free(OfficeDoc *d){sheet_free(&d->sheet);}
int office_demo(OfficeDoc *d){OfficeDoc t;office_init(&t);const char *head[]={"Month","Units","Price","Revenue","Cost","Profit"};const char *months[]={"Jan","Feb","Mar","Apr","May","Jun"};char v[80];int ok=1;for(unsigned c=0;c<6;c++)ok&=sheet_set(&t.sheet,0,c,head[c]);for(unsigned r=1;r<=6;r++){ok&=sheet_set(&t.sheet,r,0,months[r-1]);snprintf(v,sizeof v,"%u",25+r*r*3);ok&=sheet_set(&t.sheet,r,1,v);ok&=sheet_set(&t.sheet,r,2,"14.5");snprintf(v,sizeof v,"=B%u*C%u",r+1,r+1);ok&=sheet_set(&t.sheet,r,3,v);snprintf(v,sizeof v,"=B%u*8.25",r+1);ok&=sheet_set(&t.sheet,r,4,v);snprintf(v,sizeof v,"=D%u-E%u",r+1,r+1);ok&=sheet_set(&t.sheet,r,5,v);}ok&=sheet_set(&t.sheet,7,0,"Total");ok&=sheet_set(&t.sheet,8,0,"Average");for(unsigned c=1;c<6;c++){char l[8];sheet_column(c,l,sizeof l);
 if(c==2)continue;snprintf(v,sizeof v,"=SUM(%s2:%s7)",l,l);ok&=sheet_set(&t.sheet,7,c,v);snprintf(v,sizeof v,"=AVERAGE(%s2:%s7)",l,l);ok&=sheet_set(&t.sheet,8,c,v);}if(!ok){office_free(&t);return 0;}office_free(d);*d=t;return 1;}
static int put32(ArFile *f,uint32_t x){unsigned char b[4]={(unsigned char)x,(unsigned char)(x>>8),(unsigned char)(x>>16),(unsigned char)(x>>24)};return ar_fwrite(b,1,4,f)==4;}
static int get32(ArFile *f,uint32_t *x){unsigned char b[4];
 if(ar_fread(b,1,4,f)!=4)return 0;*x=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;return 1;}
int office_save(const OfficeDoc *d,const char *path){
 if(d->sheet.count>UINT32_MAX)return 0;ArFile *f=ar_stage_open(path,1);if(!f)return 0;int ok=ar_fwrite("ARDSH01\n",1,8,f)==8&&put32(f,d->chart_row)&&put32(f,d->chart_col)&&put32(f,(uint32_t)d->sheet.count);
 for(size_t i=0;ok&&i<d->sheet.count;i++){const SheetCell *c=&d->sheet.cells[i];size_t n=strlen(c->input);ok=n<=UINT32_MAX&&put32(f,c->row)&&put32(f,c->col)&&put32(f,(uint32_t)n)&&ar_fwrite(c->input,1,n,f)==n;}
 return ar_stage_finish(f,path,ok,1);
}
int office_load(OfficeDoc *d,const char *path){
 ar_io_clear();
 ArFile *f=ar_fopen(path,"rb");
 if(!f)return 0;OfficeDoc t;office_init(&t);char magic[8];uint32_t count=0;int ok=ar_fseek(f,0,SEEK_END)==0;long len=ok?ar_ftell(f):-1;ok=ok&&len>=20&&ar_fseek(f,0,SEEK_SET)==0&&ar_fread(magic,1,8,f)==8&&!memcmp(magic,"ARDSH01\n",8)&&get32(f,&t.chart_row)&&get32(f,&t.chart_col)&&get32(f,&count)&&t.chart_row<SHEET_ROWS&&t.chart_col<SHEET_COLS&&count<=(unsigned long)(len-20)/13;
 for(uint32_t i=0;ok&&i<count;i++){uint32_t r,c,n;ok=get32(f,&r)&&get32(f,&c)&&get32(f,&n);long at=ar_ftell(f);
 if(!ok||at<0||at>len||!n||n>(unsigned long)(len-at)||r>=SHEET_ROWS||c>=SHEET_COLS||*sheet_input(&t.sheet,r,c)){ok=0;break;}char *buf=malloc((size_t)n+1);
 if(!buf){ok=0;break;}ok=ar_fread(buf,1,n,f)==n&&!memchr(buf,0,n);buf[n]=0;
 if(ok)ok=sheet_set(&t.sheet,r,c,buf);free(buf);}
 ok=ok&&ar_ftell(f)==len;ar_fclose(f);
 if(!ok){office_free(&t);return 0;}office_free(d);*d=t;return 1;
}
int office_chart_read(void *ctx,size_t index,double *value,char *label,size_t n){OfficeDoc *d=ctx;
 if(index>=SHEET_ROWS-d->chart_row)return 0;uint32_t r=d->chart_row+(uint32_t)index;sheet_format(&d->sheet,r,0,label,n);
 if(n&&!*label)snprintf(label,n,"%u",r+1);Sv v=sheet_value(&d->sheet,r,d->chart_col);
 if(v.type!=SV_NUMBER)return 0;*value=v.number;return 1;}
