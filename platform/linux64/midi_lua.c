#include "midi_lua.h"
#include "studio_lua.h"
#include <stdio.h>
typedef struct {ArSong *song;ArSong staged;uint32_t selected;int edited;} Context;
static Context *ctx(lua_State *L){return lua_touserdata(L,lua_upvalueindex(1));}
static uint32_t number(lua_State *L,int i){lua_Integer v=luaL_checkinteger(L,i);if(v<0||v>UINT32_MAX)luaL_argerror(L,i,"value out of range");return (uint32_t)v;}
static int bound(lua_State *L,int i,int lo,int hi){lua_Integer v=luaL_checkinteger(L,i);if(v<lo||v>hi)luaL_argerror(L,i,"value out of range");return (int)v;}
static ArSong *current(Context *c){return c->edited?&c->staged:c->song;}
static void stage(lua_State *L,Context *c){if(!c->edited){if(!ar_song_clone(&c->staged,c->song))luaL_error(L,"Cannot stage MIDI arrangement");c->edited=1;}}
static ArPart *part(lua_State *L,Context *c,uint32_t id){ArPart *p=ar_part(current(c),id);if(!p)luaL_error(L,"Unknown MIDI part");return p;}
static void field(lua_State *L,const char *name,lua_Integer v){lua_pushinteger(L,v);lua_setfield(L,-2,name);}
static int selected(lua_State *L){lua_pushinteger(L,ctx(L)->selected);return 1;}
static int parts(lua_State *L){ArSong *s=current(ctx(L));lua_newtable(L);for(size_t i=0;i<s->count;i++){ArPart *p=s->parts+i;lua_newtable(L);field(L,"id",p->id);field(L,"track",p->track+1);field(L,"start",p->start);field(L,"length",p->length);field(L,"notes",p->pattern->notes.count);field(L,"pattern",p->pattern->id);field(L,"instances",p->pattern->refs);lua_rawseti(L,-2,(lua_Integer)i+1);}return 1;}
static int notes(lua_State *L){ArPart *p=part(L,ctx(L),number(L,1));lua_newtable(L);for(size_t i=0;i<p->pattern->notes.count;i++){AmNote *n=p->pattern->notes.notes+i;lua_newtable(L);field(L,"start",n->start);field(L,"length",n->length);field(L,"key",n->key);field(L,"velocity",n->velocity);field(L,"channel",n->channel+1);lua_rawseti(L,-2,(lua_Integer)i+1);}return 1;}
static int transpose(lua_State *L){Context *c=ctx(L);uint32_t id=number(L,1);int d=bound(L,2,-127,127);stage(L,c);ArPart *p=part(L,c,id);for(size_t i=0;i<p->pattern->notes.count;i++){int key=p->pattern->notes.notes[i].key+d;if(key<0||key>127)return luaL_error(L,"Transposition out of MIDI range");p->pattern->notes.notes[i].key=(uint8_t)key;}return 0;}
static int velocity(lua_State *L){Context *c=ctx(L);uint32_t id=number(L,1);int d=bound(L,2,1,127);stage(L,c);ArPart *p=part(L,c,id);for(size_t i=0;i<p->pattern->notes.count;i++)p->pattern->notes.notes[i].velocity=(uint8_t)d;return 0;}
static int quantize(lua_State *L){Context *c=ctx(L);uint32_t id=number(L,1),grid=number(L,2);stage(L,c);if(!ar_song_quantize(&c->staged,id,grid))return luaL_error(L,"Quantize rejected");return 0;}
static int note(lua_State *L){Context *c=ctx(L);uint32_t id=number(L,1);AmNote n={.start=number(L,2),.length=number(L,3),.key=bound(L,4,0,127),.velocity=bound(L,5,1,127),.channel=bound(L,6,1,16)-1};stage(L,c);if(!ar_song_note(&c->staged,id,n))return luaL_error(L,"Note rejected");return 0;}
static int copy_part(lua_State *L){Context *c=ctx(L);uint32_t id=number(L,1),start=number(L,3);unsigned track=bound(L,2,1,16)-1;int linked=lua_toboolean(L,4);stage(L,c);uint32_t n=linked?ar_song_link_duplicate(&c->staged,id,track,start):ar_song_duplicate(&c->staged,id,track,start);if(!n)return luaL_error(L,"Copy rejected");lua_pushinteger(L,n);return 1;}
static int independent(lua_State *L){Context *c=ctx(L);uint32_t id=number(L,1);stage(L,c);if(!ar_song_unlink(&c->staged,id))return luaL_error(L,"Make independent rejected");return 0;}
static int setup(lua_State *L,void *p){static const luaL_Reg api[]={{"selected",selected},{"parts",parts},{"notes",notes},{"transpose",transpose},{"velocity",velocity},{"quantize",quantize},{"add_note",note},{"copy_part",copy_part},{"make_independent",independent},{NULL,NULL}};ar_lua_bind(L,"midi",api,p);lua_getglobal(L,"midi");field(L,"ppqn",current(p)->ppqn);lua_pop(L,1);return 0;}
int ar_midi_macro(ArSong *s,ArHistory *h,uint32_t selected_id,const char *path,char *out,size_t cap,int *changed){
 Context c={.song=s,.selected=selected_id};ar_song_init(&c.staged);*changed=0;
 int ok=ar_lua_run_file(path,setup,&c,5000,out,cap);
 if(ok&&c.edited){if(!ar_song_valid(&c.staged)){snprintf(out,cap,"Invalid MIDI arrangement");ok=0;}else{ArSong before=*s;*s=c.staged;ar_song_init(&c.staged);if(!ar_song_record(h,s,&before)){snprintf(out,cap,"Cannot record macro undo");ok=0;}else *changed=1;ar_song_free(&before);}}
 ar_song_free(&c.staged);return ok;
}
