#define _POSIX_C_SOURCE 200809L
#include "office_lua.h"
#include "studio_lua.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef struct {Sheet sheet;int has_sheet;uint32_t root;char *text;ArPieceText *story;ArRich rich;} Change;
typedef struct {PageDoc *doc;uint32_t selected;Change *edit;} Context;
static void dispose(void *p){Change *c=p;sheet_free(&c->sheet);free(c->text);ar_piece_free(c->story);ar_rich_free(&c->rich);free(c);}
static int swap(void *ptr,void *payload,int forward){
 (void)forward;PageDoc *d=ptr;Change *c=payload;Frame *f=c->root?page_find(d,c->root):NULL;
 if(c->root&&(!f||f->kind!=F_TEXT))return 0;
 if(c->has_sheet){Sheet old=d->data.sheet;d->data.sheet=c->sheet;c->sheet=old;}
 if(f){ArPieceText *s=f->story;f->story=c->story;c->story=s;ArRich r=f->rich;f->rich=c->rich;c->rich=r;}
 return 1;
}
static Context *context(lua_State *L){return lua_touserdata(L,lua_upvalueindex(1));}
static uint32_t coordinate(lua_State *L,int index,uint32_t max){lua_Integer v=luaL_checkinteger(L,index);if(v<1||v>max)luaL_argerror(L,index,"coordinate out of range");return (uint32_t)(v-1);}
static const char *checked_text(lua_State *L,int i,size_t *n){const char *s=luaL_checklstring(L,i,n);if(memchr(s,0,*n))luaL_argerror(L,i,"embedded NUL");return s;}
static Sheet *cells(Context *c){return c->edit->has_sheet?&c->edit->sheet:&c->doc->data.sheet;}
static void stage_sheet(lua_State *L,Context *c){if(c->edit->has_sheet)return;Sheet *s=&c->doc->data.sheet;for(size_t i=0;i<s->count;i++)if(!sheet_set(&c->edit->sheet,s->cells[i].row,s->cells[i].col,s->cells[i].input))luaL_error(L,"Cannot stage worksheet");c->edit->has_sheet=1;}
static int mode(lua_State *L){Context *c=context(L);lua_pushstring(L,c->doc->mode==AR_MODE_WORD?"word":c->doc->mode==AR_MODE_SHEET?"sheet":c->doc->mode==AR_MODE_VECTOR?"vector":"dtp");return 1;}
static int cell(lua_State *L){Context *c=context(L);uint32_t r=coordinate(L,1,SHEET_ROWS),col=coordinate(L,2,SHEET_COLS);Sheet *s=cells(c);Sv v=sheet_value(s,r,col);if(v.type==SV_NUMBER)lua_pushnumber(L,v.number);else if(v.type==SV_BOOL)lua_pushboolean(L,v.number!=0);else if(v.type==SV_TEXT)lua_pushstring(L,sheet_text_value(s,r,col));else if(v.type==SV_ERROR){lua_pushnil(L);lua_pushstring(L,sheet_error(v.error));return 2;}else lua_pushnil(L);return 1;}
static int input(lua_State *L){Context *c=context(L);uint32_t r=coordinate(L,1,SHEET_ROWS),col=coordinate(L,2,SHEET_COLS);lua_pushstring(L,sheet_input(cells(c),r,col));return 1;}
static int set_cell(lua_State *L){Context *c=context(L);if(c->doc->mode==AR_MODE_WORD||c->doc->mode==AR_MODE_VECTOR)return luaL_error(L,"Worksheet not active");uint32_t r=coordinate(L,1,SHEET_ROWS),col=coordinate(L,2,SHEET_COLS);size_t n=0;const char *s=lua_isnil(L,3)?"":lua_isboolean(L,3)?(lua_toboolean(L,3)?"=TRUE()":"=FALSE()"):checked_text(L,3,&n);if(!strcmp(s,sheet_input(cells(c),r,col)))return 0;stage_sheet(L,c);if(!sheet_set(cells(c),r,col,s))return luaL_error(L,"Cannot set cell");return 0;}
static Frame *story(lua_State *L,Context *c){Frame *f=c->doc->mode==AR_MODE_WORD?page_word(c->doc):page_find(c->doc,c->selected);if(!page_frame_editable(c->doc,f)||f->kind!=F_TEXT)luaL_error(L,"Select an editable text frame first");if(f->text_root&&f->text_root!=f->id)f=page_find(c->doc,f->text_root);if(!page_frame_editable(c->doc,f)||f->kind!=F_TEXT)luaL_error(L,"Text story missing or protected");return f;}
static const char *current_text(lua_State *L,Context *c){if(c->edit->root)return c->edit->text;Frame *f=story(L,c);return frame_text(f);}
static int get_text(lua_State *L){lua_pushstring(L,current_text(L,context(L)));return 1;}
static int utf8_boundary(const char *s,size_t n,size_t i){return i<=n&&(i==n||((unsigned char)s[i]&0xc0)!=0x80);}
static int splice(lua_State *L,Context *c,size_t at,size_t del,const char *s,size_t n){
 const char *old=current_text(L,c);size_t len=strlen(old);
 if(at>len||del>len-at||!utf8_boundary(old,len,at)||!utf8_boundary(old,len,at+del)||n>UINT32_MAX-(len-del))return luaL_error(L,"Invalid UTF-8 byte range");
 if(!del&&!n)return 0;
 if(!c->edit->root){Frame *f=story(L,c);c->edit->text=strdup(old);if(!c->edit->text||!ar_rich_clone(&c->edit->rich,&f->rich))return luaL_error(L,"Cannot stage text");c->edit->root=f->id;old=c->edit->text;}
 char *newtext=malloc(len-del+n+1);if(!newtext)return luaL_error(L,"Cannot allocate text");
 memcpy(newtext,old,at);memcpy(newtext+at,s,n);memcpy(newtext+at+n,old+at+del,len-at-del+1);
 if(!ar_rich_splice(&c->edit->rich,at,del,n)||!ar_rich_valid(&c->edit->rich,newtext)){free(newtext);return luaL_error(L,"Invalid rich text edit");}
 free(c->edit->text);c->edit->text=newtext;return 0;
}
static int append_text(lua_State *L){Context *c=context(L);size_t n;const char *s=checked_text(L,1,&n);return splice(L,c,strlen(current_text(L,c)),0,s,n);}
static int replace(lua_State *L){Context *c=context(L);lua_Integer a=luaL_checkinteger(L,1),b=luaL_checkinteger(L,2);size_t n;const char *s=checked_text(L,3,&n);if(a<0||b<0)return luaL_error(L,"Negative text range");return splice(L,c,(size_t)a,(size_t)b,s,n);}
static int setup(lua_State *L,void *ctx){static const luaL_Reg api[]={{"mode",mode},{"cell",cell},{"input",input},{"set_cell",set_cell},{"text",get_text},{"append",append_text},{"replace",replace},{NULL,NULL}};ar_lua_bind(L,"office",api,ctx);return 0;}
int ar_office_macro(PageDoc *doc,ArHistory *history,uint32_t selected,const char *path,char *out,size_t cap,int *changed){
 *changed=0;Change *edit=calloc(1,sizeof *edit);if(!edit){snprintf(out,cap,"Cannot allocate macro transaction");return 0;}Context c={doc,selected,edit};
 if(!ar_lua_run_file(path,setup,&c,5000,out,cap)){dispose(edit);return 0;}
 if(!edit->has_sheet&&!edit->root){dispose(edit);return 1;}
 size_t bytes=sizeof *edit+edit->sheet.capacity*sizeof(SheetCell)+doc->data.sheet.capacity*sizeof(SheetCell)+sheet_dependency_bytes(&edit->sheet)+sheet_dependency_bytes(&doc->data.sheet);
 if(edit->has_sheet){for(size_t i=0;i<edit->sheet.count;i++)bytes+=strlen(edit->sheet.cells[i].input)+1+sheet_cell_aux_bytes(&edit->sheet.cells[i]);for(size_t i=0;i<doc->data.sheet.count;i++)bytes+=strlen(doc->data.sheet.cells[i].input)+1+sheet_cell_aux_bytes(&doc->data.sheet.cells[i]);}
 if(edit->root){Frame *f=page_find(doc,edit->root);edit->story=ar_piece_create(edit->text);if(!edit->story){dispose(edit);snprintf(out,cap,"Cannot allocate story");return 0;}free(edit->text);edit->text=NULL;bytes+=ar_piece_bytes(edit->story)+ar_piece_bytes(f->story)+ar_rich_bytes(&edit->rich)+ar_rich_bytes(&f->rich);}
 ArChange change={edit,swap,dispose,bytes};if(!swap(doc,edit,1)){dispose(edit);snprintf(out,cap,"Macro target changed");return 0;}
 if(!ar_history_record(history,change)){swap(doc,edit,0);dispose(edit);snprintf(out,cap,"Cannot record macro undo");return 0;}*changed=1;return 1;
}
