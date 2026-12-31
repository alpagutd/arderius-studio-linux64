#include "dropmenu.h"
#include <string.h>
#define MENU_Y 28
#define MENU_H 21
#define ROW_H 22
void ar_menu_init(ArMenu *m,const ArMenuGroup *g,size_t n){*m=(ArMenu){g,n,-1,-1};}
ArRect ar_menu_head(const ArMenu *m,size_t i){int x=8;for(size_t j=0;j<i&&j<m->count;j++)x+=(int)strlen(m->groups[j].label)*8+22;return (ArRect){x,MENU_Y,i<m->count?(int)strlen(m->groups[i].label)*8+22:0,MENU_H};}
ArRect ar_menu_panel(const ArMenu *m,int w){if(m->open<0||(size_t)m->open>=m->count)return (ArRect){0};const ArMenuGroup *g=m->groups+m->open;int pw=160;for(size_t i=0;i<g->count;i++)if(g->items[i].label){int z=(int)strlen(g->items[i].label)*8+28;if(z>pw)pw=z;}if(pw>w-12)pw=w-12;int x=ar_menu_head(m,(size_t)m->open).x;if(x+pw>w-6)x=w-6-pw;return (ArRect){x,MENU_Y+MENU_H,pw,(int)g->count*ROW_H+4};}
ArRect ar_menu_row(const ArMenu *m,int w,size_t i){ArRect p=ar_menu_panel(m,w);return (ArRect){p.x+2,p.y+2+(int)i*ROW_H,p.w-4,ROW_H};}
static int inside(ArRect a,int x,int y){return x>=a.x&&y>=a.y&&x-a.x<a.w&&y-a.y<a.h;}
int ar_menu_mouse(ArMenu *m,int w,int x,int y,int press,ArMenuEnabled enabled,int *cmd){*cmd=0;for(size_t i=0;i<m->count;i++)if(inside(ar_menu_head(m,i),x,y)){if(press){m->open=m->open==(int)i?-1:(int)i;m->hover=-1;return 1;}if(m->open>=0&&m->open!=(int)i){m->open=(int)i;m->hover=-1;return 1;}return 0;}
 if(m->open<0)return 0;const ArMenuGroup *g=m->groups+m->open;int hit=-1;for(size_t i=0;i<g->count;i++)if(inside(ar_menu_row(m,w,i),x,y)){hit=(int)i;break;}if(press){if(hit>=0){int a=g->items[hit].command;if(a&&(!enabled||enabled(a)))*cmd=a;else return 1;}m->open=m->hover=-1;return 1;}if(m->hover!=hit){m->hover=hit;return 1;}return 0;}
#include <ctype.h>
static int menu_item_ok(const ArMenuGroup *g,int i,ArMenuEnabled enabled){return i>=0&&(size_t)i<g->count&&g->items[i].command&&(!enabled||enabled(g->items[i].command));}
static void menu_step(ArMenu *m,int dir,ArMenuEnabled enabled){const ArMenuGroup *g=m->groups+m->open;int i=m->hover;if(!g->count)return;if(i<0)i=dir>0?-1:0;for(size_t j=0;j<g->count;j++){i=(i+dir+(int)g->count)%(int)g->count;if(menu_item_ok(g,i,enabled)){m->hover=i;return;}}m->hover=-1;}
int ar_menu_key(ArMenu *m,unsigned scan,unsigned ch,ArMenuEnabled enabled,int *cmd){
 *cmd=0;if(!m->count)return 0;
 if(scan==68&&m->open<0){m->open=0;m->hover=-1;menu_step(m,1,enabled);return 1;}
 if(m->open<0)return 0;
 if(scan==1||scan==68){m->open=m->hover=-1;return 1;}
 if(scan==75||scan==77){m->open=(m->open+(scan==75?-1:1)+(int)m->count)%(int)m->count;m->hover=-1;menu_step(m,1,enabled);return 1;}
 if(scan==72||scan==80){menu_step(m,scan==72?-1:1,enabled);return 1;}
 const ArMenuGroup *g=m->groups+m->open;
 if(scan==28||ch==13){if(menu_item_ok(g,m->hover,enabled)){*cmd=g->items[m->hover].command;m->open=m->hover=-1;}return 1;}
 if(ch>=32&&ch<=126){for(size_t i=0;i<g->count;i++){if(menu_item_ok(g,(int)i,enabled)&&tolower((unsigned char)g->items[i].label[0])==tolower((unsigned char)ch)){m->hover=(int)i;return 1;}}}
 return 1;
}
