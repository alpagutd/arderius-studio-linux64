#include "../db_workspace.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main(int argc,char **argv){
 assert(argc==2);
 ArtDb *c=NULL;assert(art_sql_open(argv[1],0,&c));
 ArdDbProfile p;assert(ard_db_profile_load(c,1,&p));assert(!strcmp(p.table,"invoices"));
 assert(p.count==4&&p.fields[2].type==ARD_DB_INTEGER);
 assert(ard_db_profile_load(c,2,&p)&&!strcmp(p.table,"inventory"));
 assert(!ard_db_profile_load(c,10,&p));assert(ard_db_profile_load(c,1,&p));art_sql_close(c);
 ArdDbModel m;assert(ard_db_open(&m,&p,"accounting.db"));
 char v[ARD_DB_FIELDS][ARD_DB_VALUE]={"O'Reilly","INV-001","1492","2026-12-31"};
 assert(ard_db_add(&m,v));ArdDbRows rows;assert(ard_db_list(&m,"reilly",0,&rows)&&rows.count==1);
 assert(!strcmp(rows.row[0].value[2],"1492"));strcpy(v[2],"12x");assert(!ard_db_add(&m,v));
 strcpy(v[2],"3500");assert(ard_db_update(&m,rows.row[0].id,v));
 ard_db_close(&m);assert(ard_db_open(&m,&p,"accounting.db"));assert(ard_db_list(&m,"",0,&rows)&&!strcmp(rows.row[0].value[2],"3500"));
 assert(ard_db_delete(&m,rows.row[0].id));assert(ard_db_list(&m,"",0,&rows)&&rows.count==0);
 ard_db_close(&m);
 p.operations=ARD_DB_ADD;assert(ard_db_open(&m,&p,"accounting.db"));assert(ard_db_add(&m,v));
 assert(ard_db_list(&m,"",0,&rows)&&rows.count==1&&!ard_db_delete(&m,rows.row[0].id));ard_db_close(&m);
 p.operations=ARD_DB_CRUD;
 assert(ard_db_export_c(&p,"generated_app.c"));assert(!ard_db_export_c(&p,"generated_app.c"));
 ArdDbWorkspace w={0};assert(ard_workspace_open(&w,"user.db",1));assert(!ard_workspace_open(&w,"user.db",1));
 assert(ard_workspace_statement(&w,"CREATE TABLE records(id INTEGER PRIMARY KEY,name TEXT,q INTEGER)")&&ard_workspace_run(&w));
 assert(ard_workspace_statement(&w,"INSERT INTO records VALUES(1,'alpha',7)")&&ard_workspace_run(&w)&&w.grid.changes==1);
 assert(ard_workspace_statement(&w,"SELECT name,q FROM records")&&ard_workspace_run(&w)&&w.grid.columns==2&&w.grid.rows==1&&!strcmp(w.grid.headers[1],"q")&&!strcmp(w.grid.cells[0][1],"7"));
 assert(ard_workspace_statement(&w,"ATTACH DATABASE 'other.db' AS x")&&!ard_workspace_run(&w)&&access("other.db",F_OK)!=0);
 assert(ard_workspace_statement(&w,"DELETE FROM records; DROP TABLE records;")&&!ard_workspace_run(&w));
 assert(ard_workspace_statement(&w,"SELECT count(*) FROM records")&&ard_workspace_run(&w)&&!strcmp(w.grid.cells[0][0],"1"));
 assert(ard_workspace_statement(&w,"WITH RECURSIVE x(i) AS(VALUES(1) UNION ALL SELECT i+1 FROM x) SELECT sum(i) FROM x")&&!ard_workspace_run(&w));
 assert(ard_workspace_statement(&w,"SELECT name FROM sqlite_master WHERE type='table'")&&ard_workspace_run(&w)&&w.grid.rows==1);
 ard_workspace_close(&w);
 assert(!ard_db_open(&m,&p,"user.db"));
 puts("PASS: SQL data profiles, parameterized CRUD, validation, persistence, export non-overwrite, user SQL and isolation.");
 return 0;
}
