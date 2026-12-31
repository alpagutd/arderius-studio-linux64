#include "media_lua.h"
#include "studio_lua.h"
#include <string.h>
#include <stdio.h>
typedef struct {ArTimeline *timeline;ArTimeline staged;ArFrameFx *fx,recipe;uint32_t selected;uint64_t playhead;int edited;} Context;
static Context *ctx(lua_State *L){return lua_touserdata(L,lua_upvalueindex(1));}
static uint64_t num(lua_State *L,int i){lua_Integer n=luaL_checkinteger(L,i);if(n<0)luaL_argerror(L,i,"negative value");return (uint64_t)n;}
static uint32_t id(lua_State *L,int i){uint64_t v=num(L,i);if(v>UINT32_MAX)luaL_argerror(L,i,"invalid clip id");return (uint32_t)v;}
static unsigned track(lua_State *L,int i){uint64_t v=num(L,i);if(v<1||v>AR_TRACKS)luaL_argerror(L,i,"track out of range");return (unsigned)v-1;}
static void writable(lua_State *L,Context *c){if(c->fx)luaL_error(L,"Timeline edits belong in DAW, Video or Mixer");if(!c->edited){if(!ar_timeline_clone(&c->staged,c->timeline))luaL_error(L,"Cannot stage timeline");c->edited=1;}}
static ArClip *clip(lua_State *L,Context *c){uint32_t v=id(L,1);writable(L,c);ArClip *p=ar_clip(&c->staged,v);if(!p)luaL_error(L,"Unknown clip");return p;}
static int bounded(lua_State *L,int i,int lo,int hi){lua_Integer n=luaL_checkinteger(L,i);if(n<lo||n>hi)luaL_argerror(L,i,"value out of range");return (int)n;}
static void field(lua_State *L,const char *k,lua_Integer v){lua_pushinteger(L,v);lua_setfield(L,-2,k);}
static int clips(lua_State *L){Context *c=ctx(L);ArTimeline *t=c->edited?&c->staged:c->timeline;lua_newtable(L);for(size_t i=0;i<t->count;i++){ArClip *p=t->clips+i;lua_newtable(L);field(L,"id",p->id);field(L,"track",p->track+1);field(L,"start",p->start);field(L,"length",p->len);field(L,"inpoint",p->in);field(L,"gain",p->gain);field(L,"pan",p->pan);lua_pushstring(L,p->kind==AR_AUDIO?"audio":"video");lua_setfield(L,-2,"kind");lua_rawseti(L,-2,(lua_Integer)i+1);}return 1;}
static int selected(lua_State *L){lua_pushinteger(L,ctx(L)->selected);return 1;}
static int playhead(lua_State *L){lua_pushinteger(L,ctx(L)->playhead);return 1;}
static int gain(lua_State *L){int v=bounded(L,2,0,200);ArClip *p=clip(L,ctx(L));p->gain=v;return 0;}
static int pan(lua_State *L){int v=bounded(L,2,-100,100);clip(L,ctx(L))->pan=v;return 0;}
static int move(lua_State *L){uint32_t v=id(L,1);unsigned t=track(L,2);uint64_t at=num(L,3);Context *c=ctx(L);writable(L,c);if(!ar_move(&c->staged,v,t,at))return luaL_error(L,"Move rejected");return 0;}
static int trim(lua_State *L){uint32_t v=id(L,1);uint64_t a=num(L,2),b=num(L,3);Context *c=ctx(L);writable(L,c);if(!ar_trim(&c->staged,v,a,b))return luaL_error(L,"Trim rejected");return 0;}
static int split(lua_State *L){uint32_t v=id(L,1);uint64_t at=num(L,2);Context *c=ctx(L);writable(L,c);uint32_t next=ar_split(&c->staged,v,at);if(!next)return luaL_error(L,"Split rejected");lua_pushinteger(L,next);return 1;}
static int fade(lua_State *L){uint64_t a=num(L,2),b=num(L,3);ArClip *p=clip(L,ctx(L));if(a>p->len||b>p->len)return luaL_error(L,"Fade exceeds clip");p->fadein=a;p->fadeout=b;return 0;}
static int route(lua_State *L,int solo){unsigned t=track(L,1);luaL_checktype(L,2,LUA_TBOOLEAN);Context *c=ctx(L);writable(L,c);unsigned *m=solo?&c->staged.solo:&c->staged.mute;if(lua_toboolean(L,2))*m|=1u<<t;else *m&=~(1u<<t);return 0;}
static int mute(lua_State *L){return route(L,0);}static int solo(lua_State *L){return route(L,1);}
static int effect(lua_State *L){Context *c=ctx(L);if(!c->fx)return luaL_error(L,"Open a video source in Media Kit first");static const char *names[]={"gray","brightness","contrast","invert","flip_x",NULL};int kind=luaL_checkoption(L,1,NULL,names)+1;int value=lua_isnoneornil(L,2)?0:bounded(L,2,-255,300);if(!ar_fx_add(&c->recipe,(unsigned)kind,value))return luaL_error(L,"Effect rejected");return 0;}
static int clear(lua_State *L){Context *c=ctx(L);if(!c->fx)return luaL_error(L,"Open a video source first");memset(&c->recipe,0,sizeof c->recipe);return 0;}
static int setup(lua_State *L,void *p){static const luaL_Reg api[]={{"clips",clips},{"selected",selected},{"playhead",playhead},{"gain",gain},{"pan",pan},{"fade",fade},{"move",move},{"trim",trim},{"split",split},{"mute",mute},{"solo",solo},{"effect",effect},{"clear_effects",clear},{NULL,NULL}};ar_lua_bind(L,"media",api,p);lua_getglobal(L,"media");field(L,"rate",AR_RATE);lua_pop(L,1);return 0;}
int ar_media_macro(ArTimeline *t,ArHistory *h,ArFrameFx *fx,uint32_t s,uint64_t at,const char *path,char *out,size_t cap,int *changed){
 Context c={.timeline=t,.fx=fx,.selected=s,.playhead=at};*changed=0;
 if(fx)c.recipe=*fx;
 int ok=ar_lua_run_file(path,setup,&c,5000,out,cap);
 if(ok&&c.edited){if(!ar_timeline_valid(&c.staged)){snprintf(out,cap,"Invalid timeline");ok=0;}else{ArTimeline before=*t;*t=c.staged;ar_timeline_init(&c.staged);if(!ar_record(h,t,&before)){snprintf(out,cap,"Cannot record macro undo");ok=0;}else{ar_timeline_free(&before);*changed=1;}}}
 if(ok&&fx&&memcmp(fx,&c.recipe,sizeof *fx)){*fx=c.recipe;*changed=1;}
 ar_timeline_free(&c.staged);return ok;
}
