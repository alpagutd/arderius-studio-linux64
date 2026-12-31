/* Lexical identifier completion and document outline. Reuses the highlighter
 * so comments and strings do not become suggestions. No compiler daemon. */
typedef struct {char *name;size_t offset;} AssistEntry;
static AssistEntry *assist_entries;
static size_t assist_count,assist_capacity,assist_selected,assist_start,assist_end;
static int assist_symbols;
#define ASSIST_ROWS 10
static void assist_close(void){
 for(size_t i=0;i<assist_count;i++)free(assist_entries[i].name);
 free(assist_entries);assist_entries=NULL;assist_count=assist_capacity=assist_selected=0;
}
static int aid(unsigned char c){return isalnum(c)||c=='_';}
static int eqn(const char *a,const char *b,size_t n){
 for(size_t i=0;i<n;i++)if(active_language==0?tolower((unsigned char)a[i])!=tolower((unsigned char)b[i]):a[i]!=b[i])return 0;return 1;
}
static int assist_add(const char *s,size_t n,size_t pos){
 if(!n||isdigit((unsigned char)*s))return 1;
 size_t prefix=assist_symbols?0:editor.cursor-assist_start;
 if(n<prefix||!eqn(s,editor.data+assist_start,prefix))return 1;
 if(!assist_symbols){
  if(n==assist_end-assist_start&&eqn(s,editor.data+assist_start,n))return 1;
  for(size_t i=0;i<assist_count;i++)if(strlen(assist_entries[i].name)==n&&eqn(assist_entries[i].name,s,n))return 1;
 }else for(size_t i=0;i<assist_count;i++)if(assist_entries[i].offset==pos)return 1;
 /* A popup is an interactive working set, not a project-wide index. */
 if(assist_count==512)return 1;
 if(assist_count==assist_capacity){size_t z=assist_capacity?assist_capacity*2:32;AssistEntry *p=realloc(assist_entries,z*sizeof *p);if(!p)return 0;assist_entries=p;assist_capacity=z;}
 char *p=malloc(n+1);if(!p)return 0;memcpy(p,s,n);p[n]=0;assist_entries[assist_count++]=(AssistEntry){p,pos};return 1;
}
static int assist_word(const char *s,size_t n,const char *word){return strlen(word)==n&&eqn(s,word,n);}
static int assist_open(int symbols){
 assist_close();assist_symbols=symbols;assist_start=assist_end=editor.cursor;
 if(!symbols){while(assist_start&&aid((unsigned char)editor.data[assist_start-1]))assist_start--;
  while(assist_end<editor.length&&aid((unsigned char)editor.data[assist_end]))assist_end++;}
 PascalLexerState ps={0,0};GenericLexerState gs={0,0};int declaration=0;
 for(size_t start=0;start<editor.length;){
  size_t n=strcspn(editor.data+start,"\n");const char *line=editor.data+start;PasToken tokens[PAS_MAX_TOKENS];
  size_t count=active_language==0?(pascal_lib_ready?pascal_lex_line(&pascal_lib,line,n,&ps,tokens,PAS_MAX_TOKENS):0):generic_lex_line(active_language,line,n,&gs,tokens,PAS_MAX_TOKENS);
  for(size_t i=0;i<count;i++){
   PasToken t=tokens[i];if(t.type==PAS_STRING||t.type==PAS_COMMENT||t.type==PAS_NUMBER||t.type==PAS_SYMBOL)continue;
   const char *s=line+t.start;if(!t.length||t.start+t.length>n||(!isalpha((unsigned char)*s)&&*s!='_'))continue;
   size_t len=0;while(len<t.length&&aid((unsigned char)s[len]))len++;if(len!=t.length)continue;
   if(!symbols){if(!assist_add(s,len,start+t.start))goto fail;}
   else if(active_language==0||active_language==2){
    if(declaration){if(!assist_add(s,len,start+t.start))goto fail;declaration=0;}
    else if(assist_word(s,len,"function")||(active_language==0&&(assist_word(s,len,"procedure")||assist_word(s,len,"program")||assist_word(s,len,"unit"))))declaration=1;
   }else{
    /* C outline: declaration/definition-shaped identifiers, not calls.
       Deliberately lexical; macros and multiline declarators need a parser. */
    size_t k=t.start+len;while(k<n&&isspace((unsigned char)line[k]))k++;
    if(k<n&&line[k]=='('){int depth=1;for(++k;k<n&&depth;k++){if(line[k]=='(')depth++;else if(line[k]==')')depth--;}
     while(k<n&&isspace((unsigned char)line[k]))k++;
     if(k<n&&line[k]=='{'&&t.type!=PAS_CONTROL&& !assist_add(s,len,start+t.start))goto fail;}
   }
  }
  start+=n+(start+n<editor.length);
 }
 if(!symbols){
  static const char *const words[]={
    "begin end procedure function var const type uses program unit interface implementation integer string boolean writeln readln for while repeat until if then else case record class",
    "int char void double float long unsigned const static struct enum typedef size_t return if else for while switch break continue printf fprintf snprintf malloc calloc realloc free strlen strcmp memcpy fopen fclose",
    "local function return end if then elseif else for in while repeat until do pairs ipairs print require table string math assert type tostring tonumber pcall"
  };
  const char *s=words[active_language];while(*s){size_t n=strcspn(s," ");if(!assist_add(s,n,0))goto fail;s+=n;if(*s)s++;}
 }
 if(!assist_count){set_status(symbols?"No document symbols found":"No matching identifiers");return 0;}
 set_status(symbols?"Document outline: choose a symbol":"Code completion: choose an identifier");return 1;
 fail:assist_close();set_status("Cannot allocate completion list");return 0;
}
static void assist_apply(void){
 if(!assist_count)return;
 AssistEntry *e=assist_entries+assist_selected;
 if(assist_symbols){editor_selection_clear(&editor);editor.cursor=e->offset;editor.preferred_column_valid=0;set_status("Moved to symbol");}
 else{editor_history_begin(&editor);editor_selection_clear(&editor);editor.cursor=assist_start;editor_selection_begin(&editor);editor.cursor=assist_end;
  set_status(editor_insert_text(&editor,e->name)?"Identifier completed":"Cannot insert identifier");}
 assist_close();
}
static int assist_key(unsigned scan,unsigned ch,int ctrl){
 if(ctrl&&scan==57){assist_open(0);return 1;}if(!assist_count)return 0;
 if(scan==1){assist_close();return 1;}if(scan==72||scan==80){
  if(scan==72&&assist_selected)assist_selected--;else if(scan==80&&assist_selected+1<assist_count)assist_selected++;return 1;}
 if(scan==28||ch==13){assist_apply();return 1;}assist_close();return 0;
}
static size_t assist_first(void){return assist_selected>=ASSIST_ROWS?assist_selected-ASSIST_ROWS+1:0;}
static void assist_draw(void){
 if(!assist_count)return;
 int rows=(int)(assist_count<ASSIST_ROWS?assist_count:ASSIST_ROWS);
 rect(300,150,470,37+rows*20,BORDER);rect(301,151,468,35+rows*20,WHITE);
 rect(301,151,468,24,MENU);if(assist_symbols)T(308,157,TEXT,"Document Symbols");else T(308,157,TEXT,"Code Completion");
 size_t first=assist_first();for(int row=0;row<rows&&first+(size_t)row<assist_count;row++){
  size_t i=first+(size_t)row;int y=177+row*20;const char *s=assist_entries[i].name;
  if(i==assist_selected)rect(302,y,466,20,0xDCE8F5);
  size_t n=strlen(s);if(n>55)n=55;txt(309,y+3,TEXT,s,(unsigned)n);
 }
 T(309,181+rows*20,MUTED,"Up/Down, Enter: select   Esc: close");
}
static int assist_mouse(int x,int y,int pressed){
 if(!assist_count||!pressed)return 0;
 size_t i=assist_first()+(size_t)(y>=177?(y-177)/20:ASSIST_ROWS);
 if(x>=302&&x<768&&y>=177&&y<177+ASSIST_ROWS*20&&i<assist_count){assist_selected=i;assist_apply();return 1;}
 assist_close();return 0;
}
