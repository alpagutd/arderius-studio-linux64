/* One native widget/event runtime for generated C and Free Pascal forms.
 * This reuses the Linux64 X11 bridge rather than loading a desktop toolkit. */
#include "rad_runtime.h"
#include <kolibrios/syscall.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef struct {int kind,x,y,w,h,checked,choice;uint32_t id;char *text;} Widget;
static struct {char *title;int w,h,quit,dirty;uint32_t bg,accent,button,ink,focus;Widget *items;size_t count,cap;ArRadCallback cb;} app;
static char *duptext(const char *s){size_t n=strlen(s)+1;char *p=malloc(n);if(p)memcpy(p,s,n);return p;}
static Widget *get(uint32_t id){for(size_t i=0;i<app.count;i++)if(app.items[i].id==id)return app.items+i;return NULL;}
static void dispatch(uint32_t id,int event,int value){if(app.cb)app.cb(id,event,value);}
static void cleanup(void){for(size_t i=0;i<app.count;i++)free(app.items[i].text);free(app.items);free(app.title);memset(&app,0,sizeof app);}
int ard_rad_open(const char *title,int w,int h,uint32_t bg,uint32_t accent,uint32_t button,uint32_t ink){if(!title||w<32||h<32||w>32000||h>32000||app.title)return 0;if(!(app.title=duptext(title)))return 0;app.w=w;app.h=h;app.bg=bg;app.accent=accent;app.button=button;app.ink=ink;app.dirty=1;return 1;}
int ard_rad_add(int kind,uint32_t id,int x,int y,int w,int h,const char *text){
 if(!app.title||kind<0||kind>8||!id||get(id)||x<0||y<0||w<1||h<1||x>app.w||y>app.h||w>app.w-x||h>app.h-y||!text)return 0;char *copy=duptext(text);if(!copy)return 0;
 if(app.count==app.cap){size_t n=app.cap?app.cap*2:8;if(n<app.cap||n>SIZE_MAX/sizeof(Widget)){free(copy);return 0;}Widget *p=realloc(app.items,n*sizeof *p);if(!p){free(copy);return 0;}app.items=p;app.cap=n;}
 app.items[app.count++]=(Widget){kind,x,y,w,h,0,0,id,copy};app.dirty=1;return 1;
}
static const char *line_at(const char *s,int row,size_t *len){while(row>0){const char *end=strchr(s,'\n');if(!end)break;s=end+1;row--;}if(row){*len=0;return NULL;}*len=strcspn(s,"\n");return s;}
const char *ard_rad_text(uint32_t id){Widget *w=get(id);return w?w->text:"";}
int ard_rad_set_text(uint32_t id,const char *s){Widget *w=get(id);if(!w||!s)return 0;char *p=duptext(s);if(!p)return 0;free(w->text);w->text=p;w->choice=0;app.dirty=1;return 1;}
int ard_rad_choice(uint32_t id){Widget *w=get(id);return w&&(w->kind==5||w->kind==6)?w->choice:-1;}
int ard_rad_set_choice(uint32_t id,int n){Widget *w=get(id);size_t len;if(!w||(w->kind!=5&&w->kind!=6)||n<0||!line_at(w->text,n,&len))return 0;w->choice=n;app.dirty=1;return 1;}
int ard_rad_checked(uint32_t id){Widget *w=get(id);return w?w->checked:0;}
int ard_rad_set_checked(uint32_t id,int value){Widget *w=get(id);if(!w||(w->kind!=3&&w->kind!=4))return 0;if(w->kind==4&&value)for(size_t i=0;i<app.count;i++)if(app.items[i].kind==4)app.items[i].checked=0;w->checked=!!value;app.dirty=1;return 1;}
void ard_rad_close(void){app.quit=1;}
static void bar(int x,int y,int w,int h,uint32_t color){if(w>0&&h>0)_ksys4(SF_DRAW_RECT,((unsigned long)x<<16)|(unsigned)(w-1),((unsigned long)y<<16)|(unsigned)(h-1),color,0);}
static void text(int x,int y,int width,const char *s,size_t n){if(width<8||!s)return;if(n>(size_t)width/8)n=(size_t)width/8;_ksys5(SF_DRAW_TEXT,((unsigned long)x<<16)|(unsigned)y,0x10000000UL|app.ink,(unsigned long)s,0,n);}
static void paint(void){_ksys1(SF_REDRAW,SSF_BEGIN_DRAW);_ksys5(SF_CREATE_WINDOW,(30UL<<16)|(unsigned)(app.w+1),(30UL<<16)|(unsigned)(app.h+24),0x13000000UL|app.bg,(unsigned long)app.title,0);
 for(size_t i=0;i<app.count;i++){Widget *w=app.items+i;int x=w->x+1,y=w->y+24;int focus=w->id==app.focus;
  if(w->kind==3||w->kind==4){bar(x,y+3,14,14,app.accent);bar(x+2,y+5,10,10,w->checked?app.accent:0xffffff);text(x+18,y+3,w->w-18,w->text,strlen(w->text));continue;}
  if(w->kind!=1){bar(x,y,w->w,w->h,focus?0x1969B8:app.accent);bar(x+1,y+1,w->w-2,w->h-2,w->kind==0||w->kind==7?app.button:app.bg);}
  if(w->kind==5||w->kind==8){int rows=(w->h-4)/16;for(int j=0;j<rows;j++){size_t n;const char *s=line_at(w->text,j,&n);if(!s)break;if(w->kind==5&&j==w->choice)bar(x+2,y+2+j*16,w->w-4,16,0xDCE8F5);text(x+4,y+3+j*16,w->w-8,s,n);}}
  else if(w->kind==6){size_t n;const char *s=line_at(w->text,w->choice,&n);text(x+4,y+3,w->w-14,s,n);text(x+w->w-12,y+3,10,"v",1);}
  else text(x+4,y+3,w->w-8,w->text,strcspn(w->text,"\n"));
  if(focus&&(w->kind==2||w->kind==8)){size_t n=strlen(w->text);const char *last=strrchr(w->text,'\n');size_t col=last?n-(size_t)(last-w->text)-1:n;int row=0;for(const char *q=w->text;*q;q++)row+=*q=='\n';if(col<(size_t)(w->w>8?(w->w-8)/8:0)&&row<(w->h-4)/16)bar(x+4+(int)col*8,y+3+row*16,1,13,app.accent);}
 }
 _ksys1(SF_REDRAW,SSF_END_DRAW);app.dirty=0;
}
static void focus(uint32_t id){if(id==app.focus)return;uint32_t old=app.focus;app.focus=id;if(old)dispatch(old,ARD_RAD_BLUR,0);if(id)dispatch(id,ARD_RAD_FOCUS,0);app.dirty=1;}
static int interactive(const Widget *w){return w->kind!=1&&w->kind!=7;}
static void tab(int reverse){if(!app.count)return;size_t start=app.count;for(size_t i=0;i<app.count;i++)if(app.items[i].id==app.focus)start=i;
 for(size_t j=0;j<app.count;j++){size_t i=start==app.count?(reverse?app.count-1-j:j):(reverse?(start+app.count-1-j)%app.count:(start+1+j)%app.count);if(interactive(app.items+i)){focus(app.items[i].id);return;}}}
static void changed(Widget *w,int value){uint32_t id=w->id;app.dirty=1;dispatch(id,ARD_RAD_CHANGE,value);}
static void choose(Widget *w,int n){size_t z;if(n<0||!line_at(w->text,n,&z)||n==w->choice)return;w->choice=n;changed(w,n);}
static void activate(Widget *w,int local_y){if(!w)return;uint32_t id=w->id;if(w->kind==3||w->kind==4){int next=w->kind==4?1:!w->checked;if(next!=w->checked){ard_rad_set_checked(id,next);changed(w,next);}}
 else if(w->kind==5&&local_y>=0)choose(w,local_y/16);else if(w->kind==6){size_t n;choose(w,line_at(w->text,w->choice+1,&n)?w->choice+1:0);}dispatch(id,ARD_RAD_CLICK,0);}
static void key_input(unsigned long key){if(key&255)return;int ch=(int)((key>>8)&255),scan=(int)((key>>16)&255);uint32_t id=app.focus;dispatch(id,ARD_RAD_KEYDOWN,(int)((key>>8)&65535));if(app.quit)return;
 if(scan==15){tab(!!(_ksys1(66,3)&3));return;}Widget *w=get(id);if(!w)return;
 if((w->kind==2||w->kind==8)&&(ch==8||scan==14||(ch>=32&&ch<=126)||(w->kind==8&&(ch==13||scan==28)))){size_t n=strlen(w->text);
  if(ch==8||scan==14){if(!n)return;size_t j=n-1;while(j&&((unsigned char)w->text[j]&0xc0)==0x80)j--;w->text[j]=0;}
  else{if(n==SIZE_MAX-2)return;char *p=realloc(w->text,n+2);if(!p)return;w->text=p;p[n]=ch==13||scan==28?'\n':(char)ch;p[n+1]=0;}changed(w,0);return;}
 if(w->kind==5||w->kind==6){if(scan==72)choose(w,w->choice-1);else if(scan==80)choose(w,w->choice+1);}
 if((scan==28||ch==' ')&&(w->kind==0||w->kind==3||w->kind==4||w->kind==6))activate(w,-1);
}
int ard_rad_loop(ArRadCallback cb){if(!app.title)return 0;app.cb=cb;_ksys2(66,1,0);_ksys1(SF_SET_EVENTS_MASK,0xC0000027UL);paint();dispatch(0,ARD_RAD_CREATE,0);
 while(!app.quit){if(app.dirty)paint();unsigned long e=_ksys0(SF_WAIT_EVENT);if(e==1)app.dirty=1;else if(e==2)key_input(_ksys0(SF_GET_KEY));else if(e==3&&(_ksys0(SF_GET_BUTTON)>>8)==1)app.quit=1;
  else if(e==6&&(_ksys1(37,3)&256)){unsigned long p=_ksys1(37,1);int x=(int16_t)(p>>16)-1,y=(int16_t)p-24;if(x<0||y<0||x>=app.w||y>=app.h)continue;Widget *w=NULL;for(size_t i=app.count;i;i--){Widget *q=app.items+i-1;if(x>=q->x&&x<q->x+q->w&&y>=q->y&&y<q->y+q->h){w=q;break;}}uint32_t id=w?w->id:0;int yy=w?y-w->y-2:0;focus(w&&interactive(w)?id:0);if(w)activate(get(id),yy);else dispatch(0,ARD_RAD_CLICK,0);}
 }
 if(app.focus)dispatch(app.focus,ARD_RAD_BLUR,0);dispatch(0,ARD_RAD_CLOSE,0);cleanup();return 1;
}
