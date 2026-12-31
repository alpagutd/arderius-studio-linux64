#include "db_workspace.h"
#include <stdio.h>
#include <string.h>
static int status(ArdDbWorkspace *w,const char *s,int ok){snprintf(w->status,sizeof w->status,"%s",s);return ok;}
int ard_workspace_open(ArdDbWorkspace *w,const char *path,int create){
 if(!w||!path||!*path||strlen(path)>=sizeof w->path)return 0;
 ArtDb *db=NULL;
 if(!(create?ard_db_new(path,&db):art_sql_open_existing(path,&db)))return status(w,create?"Create failed (file protected or path unavailable)":"Open failed (existing SQLite database required)",0);
 if(w->db)art_sql_close(w->db);w->db=db;strcpy(w->path,path);w->grid=(ArtSqlGrid){0};w->col_offset=0;
 strcpy(w->query,ard_workspace_template(0));return status(w,create?"Database created":"Database opened",1);
}
void ard_workspace_close(ArdDbWorkspace *w){if(w){if(w->db)art_sql_close(w->db);memset(w,0,sizeof *w);}}
int ard_workspace_statement(ArdDbWorkspace *w,const char *sql){
 if(!w||!sql||!*sql||strlen(sql)>=sizeof w->query)return 0;
 memmove(w->query,sql,strlen(sql)+1);return status(w,"Statement ready; Execute to run",1);
}
int ard_workspace_run(ArdDbWorkspace *w){
 if(!w)return 0;
 if(!w->db)return status(w,"Create or open a database first",0);
 ArtSqlGrid grid;
 if(!art_sql_user_query(w->db,w->query,&grid)){w->grid=(ArtSqlGrid){0};w->col_offset=0;return status(w,grid.error,0);}
 w->grid=grid;w->col_offset=0;
 char m[160];
 if(grid.columns)snprintf(m,sizeof m,"%d row(s)%s, %d visible column(s)",grid.rows,grid.more?" (preview truncated)":"",grid.columns);
 else snprintf(m,sizeof m,"SQL completed%s; %d changed row(s)",grid.readonly?" (read only)":"",grid.changes);
 return status(w,m,1);
}
const char *ard_workspace_template(int k){
 static const char *const templates[]={
 "SELECT name, type FROM sqlite_master WHERE type IN ('table','view') ORDER BY name;",
 "PRAGMA table_info(records);",
 "CREATE TABLE records (id INTEGER PRIMARY KEY, name TEXT NOT NULL, quantity INTEGER NOT NULL);",
 "INSERT INTO records(name,quantity) VALUES('Example',10);",
 "SELECT * FROM records ORDER BY id;",
 "UPDATE records SET quantity=15 WHERE id=1;",
 "DELETE FROM records WHERE id=1;"
 };return k>=0&&k<7?templates[k]:"SELECT 1;";
}
#include <ctype.h>
static int pivot_ident(const char *s,size_t n){
 if(!memchr(s,0,n)||!(isalpha((unsigned char)*s)||*s=='_'))return 0;
 for(;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='_')return 0;return 1;
}
static int literal(char *out,size_t cap,const char *s){
 size_t n=0;if(cap<3)return 0;out[n++]='\'';
 for(;*s;s++){if(n+3>=cap)return 0;out[n++]=*s;if(*s=='\'')out[n++]='\'';}
 out[n++]='\'';out[n]=0;return 1;
}
static int key_index(char list[ARD_PIVOT_SIZE][ARTSQL_USER_CELL],int *n,const char *key){
 for(int i=0;i<*n;i++)if(!strcmp(list[i],key))return i;
 if(*n>=ARD_PIVOT_SIZE-1)return -1;strcpy(list[*n],key);return (*n)++;
}
int ard_workspace_pivot(ArdDbWorkspace *w,const ArdPivotSpec *p,ArdPivotTable *out){
 if(!w||!p||!out||!w->db)return 0;memset(out,0,sizeof *out);
 if(!pivot_ident(p->table,sizeof p->table)||!pivot_ident(p->row,sizeof p->row)||
 (p->column[0]&&!pivot_ident(p->column,sizeof p->column))||p->aggregate<0||p->aggregate>4||
 (p->aggregate!=ARD_PIVOT_COUNT&&!pivot_ident(p->value,sizeof p->value))||
 (p->filter_field[0]&&!pivot_ident(p->filter_field,sizeof p->filter_field))||
 !memchr(p->filter_value,0,sizeof p->filter_value))return status(w,"Enter valid table and field identifiers",0);
 static const char *const agg[]={"SUM","COUNT","AVG","MIN","MAX"};
 char measure[128],group[192],other[192]="",filter[384]="",quote[260];
 if(p->aggregate==ARD_PIVOT_COUNT)strcpy(measure,"COUNT(*)");
 else snprintf(measure,sizeof measure,"%s(\"%s\")",agg[p->aggregate],p->value);
 snprintf(group,sizeof group,"CAST(\"%s\" AS TEXT)",p->row);
 if(p->column[0])snprintf(other,sizeof other,", CAST(\"%s\" AS TEXT)",p->column);
 if(p->filter_field[0]){
 if(!literal(quote,sizeof quote,p->filter_value))return status(w,"Filter too long",0);
 snprintf(filter,sizeof filter," WHERE \"%s\"=%s",p->filter_field,quote);}
 char q[ARD_SQL_QUERY];int n=snprintf(q,sizeof q,"SELECT %s%s, %s AS value FROM \"%s\"%s GROUP BY %s%s ORDER BY %s%s;",group,other,measure,p->table,filter,group,other,group,other);
 if(n<0||(size_t)n>=sizeof q||!ard_workspace_statement(w,q)||!ard_workspace_run(w))return 0;
 if(w->grid.more)return status(w,"Pivot exceeds preview limit; narrow the filter",0);
 if(w->grid.columns!=(p->column[0]?3:2))return status(w,"Incomplete pivot result",0);
 if(!p->column[0]){
    strcpy(out->cell[0][0],p->row);strcpy(out->cell[0][1],agg[p->aggregate]);out->rows=w->grid.rows+1;out->cols=2;
    for(int i=0;i<w->grid.rows;i++){strcpy(out->cell[i+1][0],w->grid.cells[i][0]);strcpy(out->cell[i+1][1],w->grid.cells[i][1]);}
    return status(w,"Pivot ready; import into empty cells",1);
 }
 char rl[ARD_PIVOT_SIZE][ARTSQL_USER_CELL]={{0}},cl[ARD_PIVOT_SIZE][ARTSQL_USER_CELL]={{0}};int nr=0,nc=0;
 unsigned char seen[ARD_PIVOT_SIZE][ARD_PIVOT_SIZE]={{0}};
 for(int i=0;i<w->grid.rows;i++){
    int r=key_index(rl,&nr,w->grid.cells[i][0]),c=key_index(cl,&nc,w->grid.cells[i][1]);
    if(r<0||c<0||seen[r][c])return status(w,"Pivot labels ambiguous or too many",0);
    seen[r][c]=1;strcpy(out->cell[r+1][c+1],w->grid.cells[i][2]);
 }
 strcpy(out->cell[0][0],p->row);
 for(int r=0;r<nr;r++)strcpy(out->cell[r+1][0],rl[r]);for(int c=0;c<nc;c++)strcpy(out->cell[0][c+1],cl[c]);
 out->rows=nr+1;out->cols=nc+1;return status(w,"Pivot ready; import into empty cells",1);
}
