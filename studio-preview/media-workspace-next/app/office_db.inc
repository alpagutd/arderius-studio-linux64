/* Optional Linux64 SQL palette. Shared database semantics are in db_workspace.
   Document-specific import owns the undo boundary and cell protection. */
static ArdDbWorkspace office_db;
static ArdPivotSpec office_pivot={.table="records",.row="name",.value="quantity"};
static ArdPivotTable office_pivot_table;
static int office_db_panel,office_db_dialog,office_db_field,office_db_replace,office_db_pivot_ready,office_db_template=2;
static char office_db_input[ARD_SQL_QUERY];
static void office_db_note(void){snprintf(status,sizeof status,"%.127s",office_db.status);}
static void office_db_reset(void){ard_workspace_close(&office_db);office_db_panel=office_db_dialog=office_db_pivot_ready=0;}
static void office_db_prompt(int mode,const char *seed){
 office_db_dialog=mode;office_db_replace=1;office_db_field=0;snprintf(office_db_input,sizeof office_db_input,"%s",seed?seed:"");
}
static int office_db_same(const char *a,const char *b){
 struct stat x,y;return a&&b&&*a&&*b&&(!strcmp(a,b)||(stat(a,&x)==0&&stat(b,&y)==0&&x.st_dev==y.st_dev&&x.st_ino==y.st_ino));
}
static void office_db_open(int create){
 if(office_db_same(office_db_input,document_path)){message("Choose a separate SQLite database");return;}
 if(ard_workspace_open(&office_db,office_db_input,create))office_db_pivot_ready=0;
 office_db_note();
}
static void office_db_run(void){office_db_pivot_ready=0;ard_workspace_run(&office_db);office_db_note();}
static char *pivot_field(int f,size_t *cap){
 switch(f){
 case 0:*cap=sizeof office_pivot.table;return office_pivot.table;
 case 1:*cap=sizeof office_pivot.row;return office_pivot.row;
 case 2:*cap=sizeof office_pivot.column;return office_pivot.column;
 case 3:*cap=sizeof office_pivot.value;return office_pivot.value;
 case 4:*cap=sizeof office_pivot.filter_field;return office_pivot.filter_field;
 default:*cap=sizeof office_pivot.filter_value;return office_pivot.filter_value;
 }
}
static void office_db_pivot_run(void){office_db_pivot_ready=ard_workspace_pivot(&office_db,&office_pivot,&office_pivot_table);office_db_note();}
static void office_db_toggle(void){if(!commit())return;office_db_panel=!office_db_panel;message(office_db_panel?"Database palette: SQL and Pivot":"Table layout palette");}
static int office_db_import(int pivot){
 if(!commit())return 0;
 if(pivot&&!office_db_pivot_ready){message("Build a pivot first");return 0;}
 ArtSqlGrid *g=&office_db.grid;int nr=pivot?office_pivot_table.rows:g->rows+1,nc=pivot?office_pivot_table.cols:g->columns;
 if((!pivot&&g->more)||!nc||!nr){message("No complete result; narrow SQL query or filter");return 0;}
 if(nr>(int)(SHEET_ROWS-row)||nc>(int)(SHEET_COLS-col)){message("Result does not fit the worksheet");return 0;}
 ArCellEdit edits[ARD_PIVOT_SIZE*ARD_PIVOT_SIZE];char values[ARD_PIVOT_SIZE*ARD_PIVOT_SIZE][ARTSQL_USER_CELL+2];size_t n=0;
 for(int r=0;r<nr;r++)for(int c=0;c<nc;c++){
  if(*sheet_input(&doc.sheet,row+r,col+c)){message("Target contains data; select an empty range");return 0;}
  const char *v=pivot?office_pivot_table.cell[r][c]:r?g->cells[r-1][c]:g->headers[c];
  if(!*v)continue;
  /* Treat external formula-like content as literal. Preserve data and prevent
     CSV/worksheet formula injection; genuine numeric negatives remain numeric. */
  char *end=NULL;strtod(v,&end);int numeric=end&&end!=v&&!*end;
  snprintf(values[n],sizeof values[n],"%s%s",!numeric&&(*v=='='||*v=='+'||*v=='-'||*v=='@')?"'":"",v);
  edits[n]=(ArCellEdit){row+(uint32_t)r,col+(uint32_t)c,values[n]};++n;
 }
 if(!change_cells(&model,&history,edits,n)){message("Cell import failed without partial changes");return 0;}
 dirty=1;message(pivot?"Pivot imported (one Undo)":"SQL result imported (one Undo)");return 1;
}
static const char *const office_db_buttons[]={"New Database","Open Database","Close Database","Tables / Views","Fields","SQL Editor","Execute SQL","SQL Templates","Import Result","Pivot Table","Import Pivot"};
static void office_db_draw(void){
 int x=CHART_X;rect(x,94,211,win_h-160,HEADER);label(x+8,102,INK,"SQL / DATABASE");
 cliptext(x+8,123,MUTED,office_db.path[0]?office_db.path:"No database open",24);
 for(int i=0;i<11;i++){
 int y=140+i*27;int live=i<2||i==5||office_db.db;side_button(x+8,y,195,office_db_buttons[i],live&&((i==8&&office_db.grid.columns&&!office_db.grid.more)||(i==10&&office_db_pivot_ready)));
 }
 char b[64];snprintf(b,sizeof b,"Result: %d rows x %d cols",office_db.grid.rows,office_db.grid.columns);
 cliptext(x+8,442,MUTED,b,24);
 cliptext(x+8,460,MUTED,office_db.query[0]?office_db.query:"Enter SQL",24);
 cliptext(x+8,479,MUTED,office_db_pivot_ready?"Pivot ready":office_db.grid.more?"Result truncated":"Import into empty cells",24);
}
static int office_db_click(int x,int y){
 if(x<CHART_X||y<140||y>=437)return 1;int i=(y-140)/27;
 if(i>=2&&i!=5&&!office_db.db){message("Open or create a database first");return 1;}
 switch(i){
 case 0:office_db_prompt(1,"data.db");break;
 case 1:office_db_prompt(2,"data.db");break;
 case 2:ard_workspace_close(&office_db);office_db_pivot_ready=0;message("Database closed");break;
 case 3:ard_workspace_statement(&office_db,ard_workspace_template(0));office_db_run();break;
 case 4:office_db_prompt(3,ard_workspace_template(1));break;
 case 5:office_db_prompt(3,office_db.query[0]?office_db.query:"SELECT 1;");break;
 case 6:office_db_run();break;
 case 7:office_db_prompt(3,ard_workspace_template(office_db_template));office_db_template=office_db_template==6?2:office_db_template+1;break;
 case 8:office_db_import(0);break;
 case 9:office_db_prompt(4,"");break;
 case 10:office_db_import(1);break;
 }
 return 1;
}
static void office_db_dialog_draw(void){
 int x=150,y=115,w=500,h=office_db_dialog==4?342:168;
 rect(x-1,y-1,w+2,h+2,INK);rect(x,y,w,h,PAPER);rect(x,y,w,26,ACCENT);
 label(x+10,y+6,PAPER,office_db_dialog==4?"SQL Pivot Table":office_db_dialog==3?"SQL Editor (one statement)":office_db_dialog==1?"Create User Database":"Open User Database");
 if(office_db_dialog==4){
 static const char *const names[]={"Table","Row field","Column (optional)","Value field","Filter field","Filter value","Aggregate"};
 static const char *const agg[]={"SUM","COUNT","AVG","MIN","MAX"};
 for(int i=0;i<7;i++){
 int yy=y+35+i*35;label(x+10,yy+4,INK,names[i]);rect(x+175,yy,w-190,28,office_db_field==i?SELECT:HEADER);
 size_t cap=0;const char *v=i==6?agg[office_pivot.aggregate]:pivot_field(i,&cap);
 cliptext(x+180,yy+7,INK,v,37);
 }
 label(x+12,y+287,INK,"Tab / click: field  |  Space: change aggregate");
 side_button(x+12,y+310,120,"Build Pivot",1);side_button(x+144,y+310,100,"Cancel",0);
 }else{
 rect(x+12,y+42,w-24,71,HEADER);size_t n=strlen(office_db_input);
 size_t offset=n>172?n-172:0;for(int i=0;i<3;i++){size_t a=offset+(size_t)i*57;if(a>=n)break;cliptext(x+17,y+47+i*17,INK,office_db_input+a,57);}
 side_button(x+12,y+126,120,office_db_dialog==3?"Use SQL":"Confirm",1);side_button(x+144,y+126,100,"Cancel",0);
 }
}
static void office_db_dialog_submit(void){
 int mode=office_db_dialog;office_db_dialog=0;
 if(mode==1||mode==2)office_db_open(mode==1);
 else if(mode==3){if(!ard_workspace_statement(&office_db,office_db_input))message("SQL empty or too long");else office_db_note();}
 else if(mode==4)office_db_pivot_run();
}
static void office_db_dialog_key(unsigned long k){
 if(k&255)return;unsigned ch=(k>>8)&255,scan=(k>>16)&255;
 if(scan==1){office_db_dialog=0;return;}
 if(scan==28||ch==13){office_db_dialog_submit();return;}
 if(office_db_dialog==4&&(scan==15||ch==9)){office_db_field=(office_db_field+1)%7;office_db_replace=1;return;}
 if(office_db_dialog==4&&office_db_field==6){if(ch==32||scan==75||scan==77)office_pivot.aggregate=(office_pivot.aggregate+1)%5;return;}
 size_t cap=sizeof office_db_input;char *s=office_db_dialog==4?pivot_field(office_db_field,&cap):office_db_input;
 size_t n=strlen(s);
 if(scan==14||ch==8){if(office_db_replace){*s=0;office_db_replace=0;}else if(n)s[n-1]=0;}
 else if(ch>=32&&ch<=126){if(office_db_replace){n=0;*s=0;office_db_replace=0;}if(n+1<cap){s[n]=(char)ch;s[n+1]=0;}}
}
static int office_db_dialog_mouse(int x,int y,int press){
 if(!press)return 1;
 if(office_db_dialog==4){if(y>=150&&y<150+7*35&&x>=325&&x<635){office_db_field=(y-150)/35;office_db_replace=1;if(office_db_field==6)office_pivot.aggregate=(office_pivot.aggregate+1)%5;}
 else if(y>=425&&y<448){if(x>=162&&x<282)office_db_dialog_submit();else if(x>=294&&x<394)office_db_dialog=0;}}
 else if(y>=241&&y<264){if(x>=162&&x<282)office_db_dialog_submit();else if(x>=294&&x<394)office_db_dialog=0;}
 return 1;
}
