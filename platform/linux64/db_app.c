#include "db_app.h"
#include <kolibrios/syscall.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
 ArdDbModel m;ArdDbRows rows;char fields[ARD_DB_FIELDS][ARD_DB_VALUE],search[ARD_DB_VALUE],id[24];
 char status[160],path[256];int focus,offset,selected,confirm;
} Ui;
static void msg(Ui *u,const char *s){snprintf(u->status,sizeof u->status,"%s",s);}
static void refresh(Ui *u){
 if(!ard_db_list(&u->m,u->search,u->offset,&u->rows))msg(u,u->m.error);
 u->confirm=0;u->selected=-1;u->id[0]=0;
}
static void clear(Ui *u){memset(u->fields,0,sizeof u->fields);u->id[0]=0;u->selected=-1;u->confirm=0;u->focus=0;}
static void select_row(Ui *u,int i){
 if(i<0||i>=u->rows.count)return;
 u->selected=i;u->confirm=0;strcpy(u->id,u->rows.row[i].id);
 memcpy(u->fields,u->rows.row[i].value,sizeof u->fields);u->focus=0;msg(u,"Record selected");
}
static void bar(int x,int y,int w,int h,unsigned c){
 if(w>0&&h>0)_ksys4(SF_DRAW_RECT,((unsigned long)(unsigned)x<<16)|(unsigned)(w-1),((unsigned long)(unsigned)y<<16)|(unsigned)(h-1),c,0);
}
static void txt(int x,int y,int w,unsigned c,const char *s){
 size_t n=strlen(s),cap=(size_t)(w>0?w:0)/8;if(n>cap)n=cap;
 if(n)_ksys5(SF_DRAW_TEXT,((unsigned long)(unsigned)x<<16)|(unsigned)y,0x10000000UL|(c&0xffffff),(unsigned long)s,0,n);
}
static void button(const ArdDbProfile *p,int x,int y,int w,const char *s,int live){
 bar(x,y,w,24,live?p->accent:0x999999);bar(x+1,y+1,w-2,22,live?p->button:0xDDDDDD);txt(x+6,y+5,w-12,live?p->text:0x777777,s);
}
static int width(const ArdDbProfile *p){return p->layout==3?800:p->layout==2?680:760;}
static void paint(Ui *u){
 const ArdDbProfile *p=&u->m.profile;int w=width(p),col=(w-24-52)/p->count;
 _ksys1(SF_REDRAW,SSF_BEGIN_DRAW);
 _ksys5(SF_CREATE_WINDOW,(30UL<<16)|(unsigned)(w-1),(30UL<<16)|519,0x13000000UL|(p->background&0xffffff),(unsigned long)p->title,0);
 bar(0,24,w,30,p->accent);txt(12,32,w-24,0xFFFFFF,p->title);
 txt(12,61,w-24,p->text,u->path);
 for(int i=0;i<p->count;i++){
 int x=12+(i%2)*((w-24)/2),y=84+(i/2)*48,bw=(w-36)/2;
 txt(x,y,bw,p->text,p->fields[i].label);
 bar(x,y+16,bw,25,u->focus==i?p->accent:0x999999);bar(x+1,y+17,bw-2,23,p->background);
 txt(x+6,y+21,bw-12,p->text,u->fields[i]);
 }
 int y=190;
 button(p,12,y,72,"Add",p->operations&ARD_DB_ADD);
 button(p,90,y,86,"Update",(p->operations&ARD_DB_EDIT)&&*u->id);
 button(p,182,y,100,u->confirm?"Confirm":"Delete",(p->operations&ARD_DB_REMOVE)&&*u->id);
 button(p,288,y,80,"Clear",1);
 txt(382,y+5,56,p->text,"Search");
 bar(438,y,w-450,24,u->focus==p->count?p->accent:0x999999);bar(439,y+1,w-452,22,p->background);
 txt(444,y+5,w-462,p->text,u->search);
 bar(12,224,w-24,24,p->accent);txt(17,229,49,0xFFFFFF,"ID");
 for(int i=0;i<p->count;i++)txt(68+i*col,229,col-5,0xFFFFFF,p->fields[i].label);
 for(int i=0;i<u->rows.count;i++){
 int ry=248+i*18;unsigned bg=i==u->selected?p->button:i%2?0xEEEEEE:p->background;
 bar(12,ry,w-24,18,bg);txt(17,ry+2,49,p->text,u->rows.row[i].id);
 for(int k=0;k<p->count;k++)txt(68+k*col,ry+2,col-5,p->text,u->rows.row[i].value[k]);
 }
 button(p,12,470,80,"Previous",u->offset>0);button(p,98,470,64,"Next",u->rows.more);
 button(p,168,470,84,"Refresh",1);txt(268,475,w-280,p->text,u->status);
 txt(12,501,w-24,p->text,"Tab: next field  |  Enter in Search: refresh  |  Delete: confirm twice");
 _ksys1(SF_REDRAW,SSF_END_DRAW);
}
static int apply(Ui *u,int op){
 int ok=op==ARD_DB_ADD?ard_db_add(&u->m,u->fields):op==ARD_DB_EDIT?ard_db_update(&u->m,u->id,u->fields):ard_db_delete(&u->m,u->id);
 if(!ok){msg(u,u->m.error);u->confirm=0;return 0;}
 clear(u);refresh(u);msg(u,"Changes saved to database");return 1;
}
static void mouse(Ui *u,int x,int y){
 ArdDbProfile *p=&u->m.profile;int w=width(p);
 if(y<190)for(int i=0;i<p->count;i++){
 int px=12+(i%2)*((w-24)/2),py=100+(i/2)*48,bw=(w-36)/2;
 if(x>=px&&x<px+bw&&y>=py&&y<py+25){u->focus=i;u->confirm=0;return;}
 }
 if(y>=190&&y<214){
 if(x>=12&&x<84&&(p->operations&ARD_DB_ADD))apply(u,ARD_DB_ADD);
 else if(x>=90&&x<176&&(p->operations&ARD_DB_EDIT)&&*u->id)apply(u,ARD_DB_EDIT);
 else if(x>=182&&x<282&&(p->operations&ARD_DB_REMOVE)&&*u->id){if(u->confirm)apply(u,ARD_DB_REMOVE);else {u->confirm=1;msg(u,"Click Confirm to delete selected record");}}
 else if(x>=288&&x<368){clear(u);msg(u,"Fields cleared");}
 else if(x>=438&&x<w-12){u->focus=p->count;u->confirm=0;}
 }else if(y>=248&&y<248+ARD_DB_ROWS*18&&x>=12&&x<w-12)select_row(u,(y-248)/18);
 else if(y>=470&&y<494){
 if(x>=12&&x<92&&u->offset>0){u->offset-=ARD_DB_ROWS;refresh(u);}
 else if(x>=98&&x<162&&u->rows.more&&u->offset<=2147483647-ARD_DB_ROWS){u->offset+=ARD_DB_ROWS;refresh(u);}
 else if(x>=168&&x<252){u->offset=0;refresh(u);}
 }
}
static void key(Ui *u,unsigned long k){
 if(k&255)return;unsigned ch=(k>>8)&255,scan=(k>>16)&255;int n=u->m.profile.count;
 if(scan==15||ch==9){u->focus=(u->focus+1)%(n+1);u->confirm=0;return;}
 if(scan==1){u->confirm=0;return;}
 if((scan==28||ch==13)&&u->focus==n){u->offset=0;refresh(u);return;}
 char *s=u->focus==n?u->search:u->fields[u->focus];size_t len=strlen(s);
 if(scan==14||ch==8){if(len)s[len-1]=0;}else if(ch>=32&&ch<=126&&len<ARD_DB_VALUE-1){s[len]=(char)ch;s[len+1]=0;}
 u->confirm=0;
}
static int cli(ArdDbModel *m,int argc,char **argv){
 if(!argc)return 0;const char *cmd=argv[0];
 if(!strcmp(cmd,"list")||!strcmp(cmd,"search")){
 if(argc>2)return 2;ArdDbRows rows;int off=0;
 do{if(!ard_db_list(m,argc==2?argv[1]:"",off,&rows))goto fail;
 for(int r=0;r<rows.count;r++){printf("%s",rows.row[r].id);for(int i=0;i<m->profile.count;i++)printf("\t%s",rows.row[r].value[i]);puts("");}
 off+=ARD_DB_ROWS;}while(rows.more);return 0;
 }
 if(!strcmp(cmd,"delete")&&argc==2){if(ard_db_delete(m,argv[1]))return 0;goto fail;}
 int edit=!strcmp(cmd,"update");if(strcmp(cmd,"add")&&!edit)return 2;
 int start=edit?2:1;if(argc!=start+m->profile.count)return 2;
 char fields[ARD_DB_FIELDS][ARD_DB_VALUE]={{0}};
 for(int i=0;i<m->profile.count;i++){if(strlen(argv[start+i])>=ARD_DB_VALUE)return 2;strcpy(fields[i],argv[start+i]);}
 if(edit?ard_db_update(m,argv[1],fields):ard_db_add(m,fields))return 0;
fail:fprintf(stderr,"%s\n",m->error);return 1;
}
int ard_db_app_main(const ArdDbProfile *p,int argc,char **argv){
 if(!ard_db_profile_valid(p))return 1;
 Ui u={0};u.selected=-1;
 int a=1;snprintf(u.path,sizeof u.path,"%s.db",p->table);
 if(argc>2&&!strcmp(argv[1],"--db")){if(strlen(argv[2])>=sizeof u.path)return 2;strcpy(u.path,argv[2]);a=3;}
 if(!ard_db_open(&u.m,p,u.path)){fprintf(stderr,"%s\n",u.m.error);return 1;}
 if(argc>a){int rc=cli(&u.m,argc-a,argv+a);ard_db_close(&u.m);return rc;}
 refresh(&u);msg(&u,"Enter data or select a record");
 _ksys2(66,1,0);_ksys1(SF_SET_EVENTS_MASK,0xC0000027UL);paint(&u);
 for(;;){unsigned long e=_ksys0(SF_WAIT_EVENT);
 if(e==1)paint(&u);
 else if(e==2){key(&u,_ksys0(SF_GET_KEY));paint(&u);}
 else if(e==3&&(_ksys0(SF_GET_BUTTON)>>8)==1)break;
 else if(e==6&&(_ksys1(SF_MOUSE_GET,SSF_BUTTON_EXT)&(1UL<<8))){unsigned long pos=_ksys1(SF_MOUSE_GET,SSF_WINDOW_POSITION);mouse(&u,(int16_t)(pos>>16),(int16_t)pos);paint(&u);}
 }ard_db_close(&u.m);return 0;
}
