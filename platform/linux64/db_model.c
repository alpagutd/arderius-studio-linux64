#define _POSIX_C_SOURCE 200809L
#include "db_model.h"
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static int ident(const char *s){
 if(!s||!s[0]||!((s[0]>='a'&&s[0]<='z')||s[0]=='_'))return 0;
 for(;*s;s++)if(!((*s>='a'&&*s<='z')||(*s>='0'&&*s<='9')||*s=='_'))return 0;
 return 1;
}
static int bounded(const char *p,size_t n){return memchr(p,0,n)!=NULL&&p[0];}
int ard_db_profile_valid(const ArdDbProfile *p){
 if(!p||!bounded(p->table,sizeof p->table)||!ident(p->table)||!strncmp(p->table,"sqlite_",7)||
 !bounded(p->title,sizeof p->title)||p->count<1||p->count>ARD_DB_FIELDS||p->operations<0||p->operations>7||
 p->layout<1||p->layout>3)return 0;
 for(int i=0;i<p->count;i++){
 const ArdDbField *f=&p->fields[i];
 if(!bounded(f->ident,sizeof f->ident)||!ident(f->ident)||!strcmp(f->ident,"id")||
 !bounded(f->label,sizeof f->label)||(f->type!=0&&f->type!=1))return 0;
 for(int j=0;j<i;j++)if(!strcmp(p->fields[j].ident,f->ident))return 0;
 }return 1;
}
static int copy(char *out,size_t n,const char *val){
 if(!val||strlen(val)>=n)return 0;strcpy(out,val);return 1;
}
int ard_db_profile_load(ArtDb *catalog,int cid,ArdDbProfile *out){
 if(!catalog||!out)return 0;ArdDbProfile p={0};ArtStmt *s=NULL;
 if(!art_sql_prepare(catalog,"SELECT table_name,title FROM data_schema WHERE category=?",&s))return 0;
 int ok=art_sql_int(s,1,cid)&&art_sql_step(s)==ARTSQL_ROW&&copy(p.table,sizeof p.table,art_sql_col_text(s,0))&&copy(p.title,sizeof p.title,art_sql_col_text(s,1));
 art_sql_finish(s);if(!ok)return 0;
 if(!art_sql_prepare(catalog,"SELECT ident,label,type FROM data_field WHERE category=? ORDER BY ordinal",&s))return 0;
 ok=art_sql_int(s,1,cid);int rc;
 while(ok&&(rc=art_sql_step(s))==ARTSQL_ROW){
 if(p.count==ARD_DB_FIELDS){ok=0;break;}ArdDbField *f=&p.fields[p.count++];
 ok=copy(f->ident,sizeof f->ident,art_sql_col_text(s,0))&&copy(f->label,sizeof f->label,art_sql_col_text(s,1));
 f->type=art_sql_col_int(s,2);
 }
 art_sql_finish(s);if(!ok||rc!=ARTSQL_DONE)return 0;
 p.operations=7;p.layout=1;p.background=0xFFFFFF;p.accent=0x3879B9;p.button=0xE8E8E8;p.text=0x202020;
 if(!ard_db_profile_valid(&p))return 0;*out=p;return 1;
}
typedef struct {char buf[2048];size_t len;int ok;} Sql;
static void add(Sql *q,const char *fmt,...){
 if(!q->ok)return;va_list args;va_start(args,fmt);int n=vsnprintf(q->buf+q->len,sizeof q->buf-q->len,fmt,args);va_end(args);
 if(n<0||(size_t)n>=sizeof q->buf-q->len)q->ok=0;else q->len+=(size_t)n;
}
static int error(ArdDbModel *m,const char *s){snprintf(m->error,sizeof m->error,"%s",s?s:"Database error");return 0;}
static int sqlerr(ArdDbModel *m){return error(m,art_sql_error(m->db));}
int ard_db_new(const char *path,ArtDb **db){
 if(!db||!path||!*path)return 0;*db=NULL;
 int f=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);if(f<0)return 0;
 if(close(f))return 0;
 /* Force SQLite's persistent database header so a newly created empty
    database is valid even before the first user-created table. */
 if(!art_sql_open_existing(path,db))return 0;
 if(!art_sql_exec(*db,"PRAGMA user_version=0")){art_sql_close(*db);*db=NULL;return 0;}
 return 1;
}
static int schema(ArdDbModel *m){
 Sql q={{0},0,1};add(&q,"PRAGMA table_info(\"%s\")",m->profile.table);
 ArtStmt *st=NULL;if(!q.ok||!art_sql_prepare(m->db,q.buf,&st))return sqlerr(m);
 int n=0,rc,ok=1;
 while((rc=art_sql_step(st))==ARTSQL_ROW){
 const char *name=art_sql_col_text(st,1),*type=art_sql_col_text(st,2);
 if(!name||!type||n>m->profile.count){ok=0;break;}
 if(n==0)ok=!strcmp(name,"id")&&!strcmp(type,"INTEGER")&&art_sql_col_int(st,5)==1;
 else {const ArdDbField *f=&m->profile.fields[n-1];ok=!strcmp(name,f->ident)&&!strcmp(type,f->type?"INTEGER":"TEXT")&&art_sql_col_int(st,3)==1;}
 if(!ok)break;++n;
 }art_sql_finish(st);
 return ok&&rc==ARTSQL_DONE&&n==m->profile.count+1?1:error(m,"Database schema does not match this application");
}
int ard_db_open(ArdDbModel *m,const ArdDbProfile *p,const char *path){
 if(!m||!ard_db_profile_valid(p)||!path||!*path)return 0;
 memset(m,0,sizeof *m);m->profile=*p;
 struct stat st;int exists=stat(path,&st)==0;
 if(exists){if(!S_ISREG(st.st_mode)||!art_sql_open_existing(path,&m->db))return error(m,"Cannot open database");}
 else if(!ard_db_new(path,&m->db))return error(m,"Cannot create new database");
 if(!exists){
 Sql q={{0},0,1};add(&q,"CREATE TABLE \"%s\"(id INTEGER PRIMARY KEY",p->table);
 for(int i=0;i<p->count;i++)add(&q,",\"%s\" %s NOT NULL",p->fields[i].ident,p->fields[i].type?"INTEGER":"TEXT");
 add(&q,")");
 if(!q.ok||!art_sql_exec(m->db,q.buf)){sqlerr(m);ard_db_close(m);return 0;}
 }
 if(!schema(m)){ard_db_close(m);return 0;}return 1;
}
void ard_db_close(ArdDbModel *m){if(m&&m->db){art_sql_close(m->db);m->db=NULL;}}
static int inttext(const char *v){
 if(!*v||isspace((unsigned char)*v))return 0;char *end;errno=0;
 (void)strtoll(v,&end,10);return !errno&&!*end;
}
static int values_ok(ArdDbModel *m,char v[ARD_DB_FIELDS][ARD_DB_VALUE]){
 for(int i=0;i<m->profile.count;i++){
 if(!memchr(v[i],0,ARD_DB_VALUE))return error(m,"Field is too long");
 if(m->profile.fields[i].type&&!inttext(v[i]))return error(m,"Integer field requires a whole number");
 }return 1;
}
static int identifier_value(const char *id){return id&&strlen(id)<24&&inttext(id);}
static int change(ArdDbModel *m,const char *id,char v[ARD_DB_FIELDS][ARD_DB_VALUE],int op){
 if(!m||!m->db)return 0;m->error[0]=0;
 if(!(m->profile.operations&op))return error(m,"Operation disabled by selected recipe");
 if(op!=ARD_DB_ADD&&!identifier_value(id))return error(m,"Select a record");
 if(op!=ARD_DB_REMOVE&&!values_ok(m,v))return 0;
 Sql q={{0},0,1};
 if(op==ARD_DB_ADD){add(&q,"INSERT INTO \"%s\"(",m->profile.table);for(int i=0;i<m->profile.count;i++)add(&q,"%s\"%s\"",i?",":"",m->profile.fields[i].ident);add(&q,") VALUES(");for(int i=0;i<m->profile.count;i++)add(&q,"%s?",i?",":"");add(&q,")");}
 else if(op==ARD_DB_EDIT){add(&q,"UPDATE \"%s\" SET ",m->profile.table);for(int i=0;i<m->profile.count;i++)add(&q,"%s\"%s\"=?",i?",":"",m->profile.fields[i].ident);add(&q," WHERE id=?");}
 else add(&q,"DELETE FROM \"%s\" WHERE id=?",m->profile.table);
 ArtStmt *s=NULL;if(!q.ok||!art_sql_prepare(m->db,q.buf,&s))return sqlerr(m);
 int ok=1,index=1;
 if(op!=ARD_DB_REMOVE)for(int i=0;i<m->profile.count;i++)ok=ok&&art_sql_text(s,index++,v[i]);
 if(op!=ARD_DB_ADD)ok=ok&&art_sql_text(s,index,id);
 ok=ok&&art_sql_step(s)==ARTSQL_DONE;if(!ok)sqlerr(m);art_sql_finish(s);return ok;
}
int ard_db_add(ArdDbModel *m,char v[ARD_DB_FIELDS][ARD_DB_VALUE]){return change(m,NULL,v,ARD_DB_ADD);}
int ard_db_update(ArdDbModel *m,const char *id,char v[ARD_DB_FIELDS][ARD_DB_VALUE]){return change(m,id,v,ARD_DB_EDIT);}
int ard_db_delete(ArdDbModel *m,const char *id){return change(m,id,NULL,ARD_DB_REMOVE);}
int ard_db_list(ArdDbModel *m,const char *search,int offset,ArdDbRows *out){
 if(!m||!m->db||!out||offset<0||offset>INT_MAX-ARD_DB_ROWS)return 0;memset(out,0,sizeof *out);m->error[0]=0;
 Sql q={{0},0,1};add(&q,"SELECT id");for(int i=0;i<m->profile.count;i++)add(&q,",\"%s\"",m->profile.fields[i].ident);
 add(&q," FROM \"%s\"",m->profile.table);
 if(search&&*search){
 add(&q," WHERE (");for(int i=0;i<m->profile.count;i++)add(&q,"%sinstr(lower(CAST(\"%s\" AS TEXT)),lower(?))>0",i?" OR ":"",m->profile.fields[i].ident);add(&q,")");
 }
 add(&q," ORDER BY id LIMIT %d OFFSET ?",ARD_DB_ROWS+1);
 ArtStmt *s=NULL;if(!q.ok||!art_sql_prepare(m->db,q.buf,&s))return sqlerr(m);
 int ok=1,idx=1;if(search&&*search)for(int i=0;i<m->profile.count;i++)ok=ok&&art_sql_text(s,idx++,search);
 ok=ok&&art_sql_int(s,idx,offset);int rc=ARTSQL_DONE;
 while(ok&&(rc=art_sql_step(s))==ARTSQL_ROW){
 if(out->count==ARD_DB_ROWS){out->more=1;break;}
 ArdDbRow *r=&out->row[out->count++];
 if(!copy(r->id,sizeof r->id,art_sql_col_text(s,0))){ok=0;break;}
 for(int i=0;i<m->profile.count;i++){
   const char *v=art_sql_col_text(s,i+1);if(!v){ok=0;break;}if(strlen(v)>=ARD_DB_VALUE){ok=0;break;}strcpy(r->value[i],v);
 }
 }if(!ok||(rc!=ARTSQL_DONE&&!out->more)){sqlerr(m);if(ok==0)error(m,"Record exceeds editor field limits");ok=0;}
 art_sql_finish(s);return ok;
}
static int cstr(FILE *f,const char *s){
 if(fputc('"',f)==EOF)return 0;for(const unsigned char *p=(const unsigned char*)s;*p;p++){
 if(*p=='"'||*p=='\\'){if(fputc('\\',f)==EOF||fputc(*p,f)==EOF)return 0;}
 else if(*p<32||*p>=127){if(fprintf(f,"\\%03o",*p)<0)return 0;}
 else if(fputc(*p,f)==EOF)return 0;
 }return fputc('"',f)!=EOF;
}
int ard_db_export_c(const ArdDbProfile *p,const char *path){
 if(!ard_db_profile_valid(p)||!path||!*path)return 0;
 /* O_EXCL guarantees user source is not overwritten. */
 int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0644);if(fd<0)return 0;FILE *f=fdopen(fd,"w");
 if(!f){close(fd);unlink(path);return 0;}
 int ok=fprintf(f,"/* Arderius Database Wizard: edit this profile to customize. */\n#include <kolibrios/syscall.h>\n#include \"db_app.h\"\nstatic const ArdDbProfile profile = {\n .table=")>=0;
 ok=ok&&cstr(f,p->table)&&fprintf(f,",\n .title=")>=0&&cstr(f,p->title);
 ok=ok&&fprintf(f,",\n .count=%d,.operations=%d,.layout=%d,\n .background=0x%06x,.accent=0x%06x,.button=0x%06x,.text=0x%06x,\n .fields={\n",p->count,p->operations,p->layout,p->background&0xffffff,p->accent&0xffffff,p->button&0xffffff,p->text&0xffffff)>=0;
 for(int i=0;ok&&i<p->count;i++){
 ok=fprintf(f,"  {")>=0&&cstr(f,p->fields[i].ident)&&fprintf(f,",")>=0&&cstr(f,p->fields[i].label)&&fprintf(f,",%d},\n",p->fields[i].type)>=0;
 }
 ok=ok&&fprintf(f," }\n};\nint main(int argc,char **argv){return ard_db_app_main(&profile,argc,argv);}\n")>=0;
 if(fclose(f))ok=0;
 if(!ok)unlink(path);return ok;
}
