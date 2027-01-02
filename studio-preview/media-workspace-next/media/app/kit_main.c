#include <kolibrios/syscall.h>
#include "../core/kit.h"
#include "../../core/filebrowse.h"
#include "../../core/toolbar.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#define BG 0xEDF1F3
#define PANEL 0xDCE6E8
#define INK 0x24343D
#define WHITE 0xFFFFFF
#define DARK 0x16262C
#define ACCENT 0x227C78
#define WARN 0xA64B38
#define X 24
#define W 752
static ArFileBrowser browser;
static ArKitInfo info;
static ArFrameFx fx;
static char path[AR_PATH],input[AR_PATH],home[AR_FILE_PATH],status[160]="Open WAV, ARV or note-only MIDI.";
static int modal,quit,left_was;
static uint64_t cursor,a,b;
static unsigned char frame[AR_VBYTES];
static int wave[320],haswave;
static void msg(const char *s){snprintf(status,sizeof status,"%s",s);}
static void rect(int x,int y,int w,int h,unsigned c){if(x>=0&&y>=0&&w>0&&h>0)_ksys4(SF_DRAW_RECT,((unsigned long)x<<16)|(unsigned)(w-1),((unsigned long)y<<16)|(unsigned)(h-1),c,0);}
static void text(int x,int y,unsigned c,const char *s,size_t cap){size_t n=strlen(s);if(n>cap)n=cap;if(n)_ksys5(SF_DRAW_TEXT,((unsigned long)x<<16)|(unsigned)y,0x10000000UL|c,(unsigned long)s,0,n);}
static void btn(int x,int y,int w,const char *s,int on){ar_tool_button(rect,text,x,y,w,25,s,ar_tool_name(s),on);}
static void pos(char *s,size_t n,uint64_t t){snprintf(s,n,"%lu:%02lu.%03lu",(unsigned long)(t/AR_RATE/60),(unsigned long)(t/AR_RATE%60),(unsigned long)(t%AR_RATE*1000/AR_RATE));}
static uint64_t at(int x){uint64_t d=info.ticks;unsigned p=(unsigned)(x-X);uint64_t v=d/W*p+(d%W*p)/W;return info.kind==AR_VIDEO?v/AR_VSTEP*AR_VSTEP:v;}
static int px(uint64_t v){return !info.ticks?X:X+(int)(v*W/info.ticks);}
static void draw(void){
 _ksys1(SF_REDRAW,SSF_BEGIN_DRAW);_ksys5(SF_CREATE_WINDOW,(30UL<<16)|799,(30UL<<16)|559,0x13000000UL|BG,(unsigned long)"Arderius Media Kit 0.02 - shared media tools",0);
 btn(24,37,70,"Open",0);btn(100,37,112,"Export",info.kind!=0);btn(218,37,96,"Mark A",0);btn(320,37,96,"Mark B",0);btn(422,37,96,"All",0);btn(524,37,110,"Prev < ",0);btn(640,37,136,"Next >",0);
 rect(24,75,344,216,DARK);rect(380,75,396,216,WHITE);
 char s[120];text(391,88,INK,"SOURCE INFORMATION",48);text(391,113,INK,path,46);
 if(info.kind){
  char t[24];pos(t,sizeof t,info.ticks);
  if(info.kind==AR_AUDIO)snprintf(s,sizeof s,"PCM16 WAV | %u Hz | %u ch",info.rate,info.channels);
  else if(info.kind==AR_VIDEO)snprintf(s,sizeof s,"ARV BGR24 | %ux%u | %u fps",info.width,info.height,info.fps);
  else snprintf(s,sizeof s,"SMF0/1 notes | PPQN %u",info.ppqn);
  text(391,139,INK,s,46);snprintf(s,sizeof s,"Duration %s",t);text(391,165,INK,s,46);
  if(info.kind==AR_KIT_MIDI){snprintf(s,sizeof s,"%llu notes | mask %04X",(unsigned long long)info.notes,info.channel_mask);text(391,191,INK,s,46);snprintf(s,sizeof s,"Tempo %u us/qn",info.tempo);text(391,217,INK,s,46);}
  else{snprintf(s,sizeof s,"%llu %s",(unsigned long long)info.units,info.kind==AR_AUDIO?"samples/channel":"frames");text(391,191,INK,s,46);}
  if(info.kind==AR_AUDIO&&haswave){rect(36,185,320,1,PANEL);for(int i=0;i<320;i++){int h=wave[i]*83/32768;rect(36+i,185-h,1,h*2+1,0x78CABB);}text(36,83,WHITE,"Sampled waveform",36);}
  if(info.kind==AR_VIDEO){ArSource src;if(ar_source_open(&src,AR_VIDEO,path)){uint64_t n=cursor>=info.ticks?info.ticks-AR_VSTEP:cursor;if(ar_source_video(&src,n,frame)&&ar_fx_apply(&fx,frame,AR_VW,AR_VH,sizeof frame))_ksys3(SF_PUT_IMAGE,(unsigned long)frame,((unsigned long)AR_VW<<16)|AR_VH,((unsigned long)116<<16)|136);ar_source_close(&src);}text(36,83,WHITE,"Filtered frame preview",36);}
  if(info.kind==AR_KIT_MIDI)text(36,155,WHITE,"Note-only MIDI / offline WAV",38);
 }else{text(36,155,WHITE,"Select a file first",38);}
 rect(X,310,W,50,PANEL);if(info.kind!=AR_KIT_MIDI&&info.ticks){rect(px(a),317,px(b)-px(a),36,0x9CCAC0);rect(px(cursor)==X+W?X+W-1:px(cursor),310,2,50,WARN);}
 char q[24],r[24],t[24];pos(q,sizeof q,a);pos(r,sizeof r,b);pos(t,sizeof t,cursor);snprintf(s,sizeof s,"A %s     B %s     Cursor %s",q,r,t);text(24,374,INK,s,91);
 text(24,406,INK,"VIDEO FILTER CHAIN (in order; original untouched)",90);
 btn(24,432,90,"Gray",0);btn(120,432,90,"Bright+",0);btn(216,432,90,"Contrast",0);btn(312,432,90,"Invert",0);btn(408,432,90,"Flip X",0);btn(504,432,90,"Undo FX",0);btn(600,432,100,"Clear FX",0);
 snprintf(s,sizeof s,"Effects: %u / %u  |  Export: WAV or AVI; MIDI renders WAV",fx.count,AR_FX_LIMIT);text(24,470,INK,s,92);text(24,524,WARN,status,92);
 if(modal){
  rect(50,75,700,427,INK);rect(52,77,696,423,WHITE);text(64,88,INK,modal==1?"Open supported media":"Export new file (no overwrite)",80);
  btn(62,119,54,"Up",0);btn(122,119,64,"Disks",0);btn(192,119,64,"Home",0);btn(644,119,44,"Prev",0);btn(692,119,44,"Next",0);text(262,125,INK,browser.folder,46);
  for(size_t i=0;i<12&&browser.first+i<browser.count;i++){size_t j=browser.first+i;ArFileEntry *e=browser.items+j;int y=155+(int)i*19;rect(62,y,674,18,browser.selected==(int)j?PANEL:WHITE);text(68,y+1,INK,e->dir?"DIR":"FILE",5);text(116,y+1,INK,e->name,76);}
  rect(62,391,674,24,PANEL);size_t n=strlen(input);text(68,395,INK,input+(n>82?n-82:0),82);
  btn(62,426,100,modal==1?"Open":"Export",1);btn(168,426,100,"Cancel",0);text(64,471,WARN,status,83);
 }
 _ksys1(SF_REDRAW,SSF_END_DRAW);
}
static const char *filter(void){return modal==1?".wav|.arv|.mid|.midi":info.kind==AR_VIDEO?".avi":".wav";}
static void prompt(int m){modal=m;snprintf(input,sizeof input,"%s",m==1?"":info.kind==AR_VIDEO?"filtered.avi":"export.wav");char folder[AR_FILE_PATH];snprintf(folder,sizeof folder,"%s",browser.folder[0]?browser.folder:home);if(!ar_file_scan(&browser,folder,filter())&&!ar_file_scan(&browser,"/",filter())){modal=0;msg("Cannot list files.");}else msg("Select file or type name; Enter confirms; F2 clears.");}
static void apply(void){
 char p[AR_PATH];if(!ar_file_resolve(&browser,input,modal==2,p,sizeof p)){msg(ar_io_error());return;}
 if(modal==1){ArKitInfo next;if(!ar_kit_info(p,&next)){msg("Unsupported or invalid media. Current source unchanged.");return;}info=next;strcpy(path,p);cursor=a=0;b=info.ticks;fx.count=0;haswave=0;
  if(info.kind==AR_AUDIO){ArSource s;if(ar_source_open(&s,AR_AUDIO,path)){haswave=ar_audio_wave(&s,0,s.ticks,320,128,wave);ar_source_close(&s);}}
  msg("Source opened. Mark a range, inspect or export.");}
 else {if(ar_fs_exists(p)){msg("Output exists; choose a new name.");return;}int ok=info.kind==AR_KIT_MIDI?ar_kit_midi_wav(path,p):ar_kit_export(path,p,info.kind,a,b,info.kind==AR_VIDEO?&fx:NULL);
  if(!ok){msg("Export rejected: check range, format or disk.");return;}msg("Export complete. Source preserved.");}
 modal=0;
}
static void move(int dir){if(!info.kind||info.kind==AR_KIT_MIDI)return;uint64_t step=info.kind==AR_VIDEO?AR_VSTEP:4800;if(dir<0)cursor=cursor<step?0:cursor-step;else cursor=info.ticks-cursor<step?info.ticks:cursor+step;}
static void mouse(void){
 unsigned long p=_ksys1(SF_MOUSE_GET,SSF_WINDOW_POSITION),e=_ksys1(SF_MOUSE_GET,SSF_BUTTON_EXT);int x=(int16_t)(p>>16),y=(int16_t)p,left=!!(_ksys1(SF_MOUSE_GET,2)&1),press=!!(e&(1ul<<8))||(left&&!left_was);left_was=left;if(!press)return;
 if(modal){
  if(y>=119&&y<144){int ok=1;if(x>=62&&x<116)ok=ar_file_up(&browser);else if(x>=122&&x<186)ok=ar_file_scan(&browser,"/",filter());else if(x>=192&&x<256)ok=ar_file_scan(&browser,home,filter());else if(x>=644&&x<688)browser.first=browser.first>12?browser.first-12:0;else if(x>=692&&x<736&&browser.first+12<browser.count)browser.first+=12;if(!ok)msg("Cannot open folder.");}
  else if(x>=62&&x<736&&y>=155&&y<383){size_t j=browser.first+(unsigned)(y-155)/19;if(j<browser.count){ArFileEntry *v=browser.items+j;if(v->dir){if(!ar_file_enter(&browser,j))msg("Cannot open folder.");else if(modal==1)input[0]=0;}else if(strlen(v->name)<sizeof input){strcpy(input,v->name);browser.selected=(int)j;if(modal==1&&(e&(1ul<<24)))apply();}}}
  else if(y>=426&&y<451){if(x>=62&&x<162)apply();else if(x>=168&&x<268){modal=0;msg("Cancelled.");}}return;
 }
 if(y>=37&&y<62){if(x>=24&&x<94)prompt(1);else if(x>=100&&x<212&&info.kind)prompt(2);else if(info.kind&&info.kind!=AR_KIT_MIDI){if(x>=218&&x<314&&cursor<b)a=cursor;else if(x>=320&&x<416&&cursor>a)b=cursor;else if(x>=422&&x<518){a=0;b=info.ticks;}else if(x>=524&&x<634)move(-1);else if(x>=640&&x<776)move(1);}return;}
 if(y>=310&&y<360&&x>=X&&x<=X+W&&info.kind&&info.kind!=AR_KIT_MIDI){cursor=at(x);return;}
 if(info.kind==AR_VIDEO&&y>=432&&y<457){if(x>=24&&x<114)ar_fx_add(&fx,AR_FX_GRAY,0);else if(x>=120&&x<210)ar_fx_add(&fx,AR_FX_BRIGHTNESS,30);else if(x>=216&&x<306)ar_fx_add(&fx,AR_FX_CONTRAST,130);else if(x>=312&&x<402)ar_fx_add(&fx,AR_FX_INVERT,0);else if(x>=408&&x<498)ar_fx_add(&fx,AR_FX_FLIP_X,0);else if(x>=504&&x<594&&fx.count)fx.count--;else if(x>=600&&x<700)fx.count=0;}
}
static void key(unsigned long k){if(k&255)return;unsigned ch=(k>>8)&255,sc=(k>>16)&255;if(modal){size_t n=strlen(input);if(sc==1){modal=0;msg("Cancelled.");}else if(sc==60)input[0]=0;else if(ch==13||sc==28)apply();else if(ch==8||sc==14){if(n)input[n-1]=0;}else if(ch>=32&&ch<=126&&n+1<sizeof input){input[n]=ch;input[n+1]=0;}}else if(sc==75)move(-1);else if(sc==77)move(1);}
int main(void){ar_file_init(&browser);ar_file_home(home,sizeof home,"media-next.kex");_ksys2(66,1,0);_ksys1(SF_SET_EVENTS_MASK,0xC0000027UL);draw();
 while(!quit){unsigned long e=_ksys0(SF_WAIT_EVENT);if(e==2)key(_ksys0(SF_GET_KEY));else if(e==6)mouse();else if(e==3&&((_ksys0(SF_GET_BUTTON)>>8)==1)){if(modal)modal=0;else quit=1;}if(!quit)draw();}
 ar_file_free(&browser);return 0;}
