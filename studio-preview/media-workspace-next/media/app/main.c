#if defined(AR_MEDIA_MENUS)
#define _POSIX_C_SOURCE 200809L
#endif
#ifdef ARD_LINUX_LUA
#include "media_lua.h"
#include "midi_lua.h"
#endif
#include <kolibrios/syscall.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/media.h"
#include "../core/analysis.h"
#include "../../core/filebrowse.h"
#include "../../core/fileio.h"
#include "../../core/timeview.h"
#include "../../core/resources.h"
#include "../../core/toolbar.h"
#ifndef AR_UNIFIED
#define AR_UNIFIED 0
#endif
#ifndef AR_VIDEO_APP
#define AR_VIDEO_APP 0
#endif
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
#define YOFF 54
#else
#define YOFF (AR_UNIFIED?30:0)
#endif
static int unified_mode;
#define VIDEO_MODE (AR_UNIFIED?unified_mode==1:AR_VIDEO_APP)
#define BG 0xEDF1F3
#define WHITE 0xFFFFFF
#define INK 0x24343D
#define MUTED 0x536A77
#define EDGE 0xBDC9CD
#define PANEL 0xDCE6E8
#define ACCENT 0x227C78
#define AUDIO 0x287B78
#define VIDEO 0x3B629A
#define WARNING 0xA64B38
#define TX 116
#define TW 671
#define TY 314
#define TH (AR_UNIFIED?24:26)

static ArTimeline tl;
static ArHistory history;
static uint32_t selected;static unsigned track;
static uint64_t cursor,scroll;static unsigned step=480;
static int dirty,quit,confirm,playing,modal;
static uint32_t last_tick;
static char status[150]="Import media | Space preview | J/L move | I/K track | F7/F8 history";
static char input[AR_PATH],project[AR_PATH],home[AR_FILE_PATH],approved[AR_PATH];
static ArFileBrowser browser;
static unsigned char frame[AR_VBYTES];
static int wave[256],wave_ok;static uint32_t wave_id;
static uint64_t wave_in,wave_len;
static int left_was,drag,drag_x;static uint64_t drag_start;
static const char *const name= AR_UNIFIED?"Arderius Media Workspace 0.03":AR_VIDEO_APP?"Arderius Video 0.01 - timeline":"Arderius DAW 0.01 - audio montage";
static void msg(const char *s){snprintf(status,sizeof status,"%.*s",(int)sizeof status-1,s);}
static void rect(int x,int y,int w,int h,unsigned c){if(x<0||y+YOFF<0||w<=0||h<=0)return;_ksys4(SF_DRAW_RECT,((unsigned long)x<<16)|(unsigned)(w-1),((unsigned long)(y+YOFF)<<16)|(unsigned)(h-1),c,0);}
static void text(int x,int y,unsigned c,const char *s,size_t limit){size_t n=strlen(s);if(n>limit)n=limit;if(n)_ksys5(SF_DRAW_TEXT,((unsigned long)x<<16)|(unsigned)(y+YOFF),0x10000000UL|c,(unsigned long)s,0,n);}
static void txt(int x,int y,unsigned c,const char *s){text(x,y,c,s,90);}
static void button(int x,int y,int w,const char *s,int active){ar_tool_button(rect,text,x,y,w,23,s,ar_tool_name(s),active);}
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
static ArToolDisplay media_display={0,2,0};
static void media_display_apply(void){char pt[8];snprintf(pt,sizeof pt,"%u",ar_display_points[media_display.point]);setenv("ARDERIUS_UI_FONT",ar_display_families[media_display.family],1);setenv("ARDERIUS_UI_POINT",pt,1);}
#endif
static int session_synth_stale=1;
static int pcm_active(void),pcm_supported(void),pcm_toggle(int midi),pcm_poll(void),pcm_peaks(unsigned peak[2]);
enum {PCM_LOOP_MIDI_TOGGLE=1,PCM_LOOP_ASSET,PCM_LOOP_WHOLE,PCM_LOOP_A,PCM_LOOP_B,PCM_LOOP_OFF};
static void pcm_loop_command(int command),pcm_loop_reset(void);
static int pcm_loop_range(uint64_t *begin,uint64_t *end);
static void pcm_stop(void),pcm_view(void),pcm_init(void),pcm_config_apply(void),pcm_config_draw(void);
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
static void pcm_config_open(void);
#endif
#include "midi_workspace.inc"
static void picrun(void *unused,int x,int y,int w,const unsigned char *p){(void)unused;_ksys3(SF_PUT_IMAGE,(unsigned long)p,((unsigned long)w<<16)|1,((unsigned long)x<<16)|(unsigned)(y+YOFF));}
static ArTimeView viewport(void){ArTimeView v={0};ar_timeview_init(&v,TX,TW,step,scroll);return v;}
static uint64_t span(void){return ar_timeview_span(viewport());}
static int px(uint64_t v){return ar_timeview_pixel(viewport(),v);}
static uint64_t timeat(int x){return ar_timeview_time(viewport(),x);}
static void reveal(void){scroll=ar_timeview_reveal(viewport(),cursor);}
static void posstr(char *b,size_t n,uint64_t v){unsigned long s=(unsigned long)(v/AR_RATE),ms=(unsigned long)((v%AR_RATE)*1000/AR_RATE);snprintf(b,n,"%lu:%02lu.%03lu",s/60,s%60,ms);}
static ArClip *sel(void){return ar_clip(&tl,selected);}
static int snapshot(ArTimeline *before){ar_timeline_init(before);if(!ar_timeline_clone(before,&tl)){msg("Not enough memory.");return 0;}return 1;}
static void done(ArTimeline *before,int ok,const char *s){if(!ok){ar_timeline_free(&tl);tl=*before;ar_timeline_init(before);msg("Edit rejected.");}else if(!ar_record(&history,&tl,before))msg("Edit rolled back: history allocation failed.");else {dirty=1;msg(s);}ar_timeline_free(before);if(!sel())selected=0;wave_ok=0;}
static void samplewave(void){ArClip *c=sel();if(!c||c->kind!=AR_AUDIO){wave_ok=0;return;}if(wave_ok&&wave_id==c->id&&wave_in==c->in&&wave_len==c->len)return;
 wave_ok=0;ArSource s;if(!ar_source_open(&s,AR_AUDIO,c->path))return;int ok=ar_audio_wave(&s,c->in,c->len,256,128,wave);
 ar_source_close(&s);wave_id=c->id;wave_in=c->in;wave_len=c->len;wave_ok=ok;}
static void reset(void);
#include "session_workspace.inc"
#include "pcm_workspace.inc"
#include "automation_workspace.inc"
static void preview(void){
 rect(12,75,342,201,0x16262C);ArClip *c=sel();char b[100];ArMedia media;int ok=(!pcm_active()||VIDEO_MODE)&&open_combined(&media);
 if(VIDEO_MODE){if(ok&&ar_frame(&media,cursor,frame)){ArImage im={AR_VW,AR_VH,frame};ar_raster_image(&im,(ArTransform){{23,85,320,180},0,0},(ArRect){23,85,320,180},picrun,NULL);}else txt(35,162,WHITE,"Missing media source");}
 else {samplewave();if(wave_ok){rect(36,174,256,1,0x536A77);for(int i=0;i<256;i++){int p=wave[i]*73/32768;rect(36+i,174-p,1,2*p+1,0x78CABB);}txt(23,85,WHITE,"Selected source waveform");}else txt(40,150,WHITE,"Select an imported audio clip");}
 int16_t mix[2*AR_BLOCK];ArAudioStats meter;ar_audio_stats_init(&meter);if(!pcm_peaks(meter.peak)&&ok&&ar_mix(&media,cursor,AR_BLOCK,mix))ar_audio_stats_push(&meter,mix,AR_BLOCK);if(ok)ar_media_close(&media);
 unsigned *peak=meter.peak;
 rect(366,75,421,201,WHITE);txt(379,83,INK,"TRANSPORT / CLIP");
 posstr(b,sizeof b,cursor);txt(379,105,ACCENT,b);txt(485,105,MUTED,playing?(pcm_supported()?"ALSA PCM playing":"Preview clock (silent)"):AR_UNIFIED?"Shared MIDI + PCM":"Stopped");
 for(int i=0;i<2;i++){txt(379,130+16*i,MUTED,i?"R":"L");rect(395,131+16*i,206,11,PANEL);rect(395,131+16*i,peak[i]*206/32768,11,peak[i]>=32767?WARNING:ACCENT);}
 if(c){text(379,163,INK,c->path,49);char a[32],d[32];posstr(a,sizeof a,c->in);posstr(d,sizeof d,c->len);snprintf(b,sizeof b,"In %s   Len %s",a,d);txt(379,184,MUTED,b);snprintf(b,sizeof b,"Gain %d%%  Pan %+d  Fades %lums/%lums",c->gain,c->pan,(unsigned long)(c->fadein/48),(unsigned long)(c->fadeout/48));text(379,205,INK,b,49);}
 else txt(379,181,MUTED,"Click a clip to edit it.");
 button(379,235,55,"Gain-",0);button(438,235,55,"Gain+",0);button(498,235,47,"Pan-",0);button(549,235,47,"Pan+",0);button(600,235,47,"Fade",0);button(651,235,63,"Trim L",0);button(718,235,64,"Trim R",0);
}
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
static void media_menu_draw(void);
static void mixer_draw(void);
static void benchmark_draw(void);
#ifdef AR_LINUX_SOUNDFONTS
static void soundfonts_draw(void);
#endif
#endif
static void draw(void){
 unsigned long mp=_ksys1(SF_MOUSE_GET,SSF_WINDOW_POSITION);ar_tool_begin((int16_t)(mp>>16),(int16_t)mp-YOFF,60,!modal&&!(_ksys1(SF_MOUSE_GET,2)&1));
 _ksys1(SF_REDRAW,SSF_BEGIN_DRAW);_ksys5(SF_CREATE_WINDOW,(30UL<<16)|799,(30UL<<16)|(559+YOFF),0x13000000UL|BG,(unsigned long)name,0);
 if(AR_UNIFIED){rect(12,5,775,29,PANEL);button(12,8,126,"Audio/DAW",unified_mode==0);button(143,8,126,"Video Maker",unified_mode==1);button(274,8,126,"MIDI / Piano",unified_mode==2);button(405,8,126,"Media Kit",unified_mode==3);
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
 button(536,8,126,"Mixer",unified_mode==4);ar_display_fields(rect,text,&media_display,668,8,23);
#else
 text(548,13,INK,"Shared .arm project",28);
#endif
 }
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
#ifdef AR_LINUX_SOUNDFONTS
 if(unified_mode==6)soundfonts_draw();else
#endif
 if(unified_mode==5)benchmark_draw();else if(unified_mode==4)mixer_draw();else
#endif
 if(AR_UNIFIED&&unified_mode==3)kit_draw();else if(midi_mode){mdraw();}else{
 button(12,37,47,"New",0);button(63,37,48,"Open",0);button(115,37,48,"Save",0);button(167,37,62,"Audio+",0);if(VIDEO_MODE)button(233,37,64,"Video+",0);else button(233,37,64,"MIDI",1);
 button(302,37,55,playing?"Stop":"Play",playing);button(361,37,54,"Split",0);button(419,37,47,"Del",0);button(470,37,54,"Undo",0);button(528,37,54,"Redo",0);button(586,37,78,VIDEO_MODE?"AVI out":"WAV out",1);button(672,37,49,"Zoom-",0);button(725,37,58,"Zoom+",0);
 preview();
 rect(12,286,775,26,PANEL);txt(18,292,MUTED,"TRACKS");uint64_t unit=step<=240?AR_RATE/2:step<=960?AR_RATE:AR_RATE*5;uint64_t first=scroll/unit*unit;if(first<scroll)first+=unit;for(uint64_t q=first;q<scroll+span();q+=unit){int x=px(q);char s[32];posstr(s,sizeof s,q);rect(x,306,1,6,EDGE);if(x+64<TX+TW)text(x+2,289,MUTED,s,8);}
 uint64_t la,lz;if(pcm_loop_range(&la,&lz)){
  if(la>=scroll&&la<scroll+span()){int x=px(la);rect(x,286,2,24,WARNING);txt(x+3,292,WARNING,"A");}
  if(lz>=scroll&&lz<scroll+span()){int x=px(lz);rect(x,286,2,24,WARNING);txt(x+3,292,WARNING,"B");}
 }
 for(unsigned t=0;t<AR_TRACKS;t++){int y=TY+t*TH;rect(12,y,775,TH-1,t==track?0xD5E6E4:(t&1?0xE4EBED:WHITE));char b[12];snprintf(b,sizeof b,"T%u",t+1);txt(19,y+5,INK,b);button(49,y+1,30,"M",!!(tl.mute&(1u<<t)));button(82,y+1,30,"S",!!(tl.solo&(1u<<t)));}
 for(size_t i=0;i<tl.count;i++){ArClip *c=tl.clips+i;if(c->start+c->len<=scroll||c->start>=scroll+span())continue;int x=px(c->start),r=px(c->start+c->len),y=TY+c->track*TH+2;if(x<TX)x=TX;if(r<=x)r=x+1;rect(x,y,r-x,TH-5,c->kind==AR_AUDIO?AUDIO:VIDEO);if(c->id==selected){rect(x,y,r-x,2,0xF1C974);rect(x,y+TH-7,r-x,2,0xF1C974);}const char *p=strrchr(c->path,'/');p=p?p+1:c->path;if(r-x>12)text(x+3,y+3,WHITE,p,(size_t)(r-x-4)/8);}
 if(AR_UNIFIED){int y=TY+TH*AR_TRACKS;rect(12,y,775,19,PANEL);txt(19,y+2,INK,"MIDI BUS");for(size_t j=0;j<song.count;j++){ArPart *p=song.parts+j;uint64_t a,b;if(!ar_session_sample(&song,p->start,&a)||!ar_session_sample(&song,p->start+p->length,&b)||b<=scroll||a>=scroll+span())continue;int x=px(a),r=px(b);if(r<=x)r=x+1;rect(x,y+4,r-x,10,0x895AA0);}}
 if(cursor>=scroll&&cursor<scroll+span())rect(px(cursor),286,2,236,WARNING);
 rect(12,526,775,1,EDGE);text(14,534,confirm?WARNING:MUTED,status,86);if(dirty)txt(713,534,WARNING,"Modified");
 }
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
 media_menu_draw();
#endif
 if(modal==16)mcontrol_draw();else if(modal==17)pcm_config_draw();else if(modal==18||modal==19||modal==20)automation_draw();else if(modal){
  rect(50,90,700,410,INK);rect(52,92,696,406,WHITE);rect(52,92,696,25,PANEL);
  const char *title=modal==15?"Run Lua Macro":modal==1?"Import 48 kHz PCM16 WAV":modal==2?"Import ARV video":modal==3?"Open timeline project":modal==4?"Save timeline project":modal==5?"Export WAV":modal==6?"Export AVI":modal==7?"Open MIDI project":modal==8?"Save MIDI project":modal==9?"Import SMF0/1 notes / tempo / meter":modal==10?(mexport_format?"Export MIDI SMF1":"Export MIDI SMF0"):modal==11?"Render WAV":modal==12?"Open shared media project":modal==13?"Save shared media project":"Export source range";
  txt(63,96,INK,title);button(62,123,46,"Up",0);button(112,123,56,"Disks",0);button(172,123,56,"Home",0);button(644,123,45,"Prev",0);button(693,123,45,"Next",0);text(236,128,MUTED,browser.folder,50);
  rect(62,158,676,210,PANEL);
  for(size_t i=0;i<10&&browser.first+i<browser.count;i++){size_t j=browser.first+i;ArFileEntry *e=browser.items+j;int y=158+(int)i*21;rect(63,y,674,20,browser.selected==(int)j?0xD5E6E4:WHITE);txt(67,y+3,e->dir?ACCENT:MUTED,e->dir?"DIR":"FILE");text(112,y+3,INK,e->name,76);}
  txt(62,385,INK,"Name");rect(112,380,626,25,PANEL);size_t n=strlen(input);text(118,385,INK,input+(n>76?n-76:0),76);
  button(62,442,100,(modal==4||modal==5||modal==6||modal==8||modal==10||modal==11||modal==13||modal==14)?"Save":"Open",1);button(168,442,100,"Cancel",0);
  rect(62,470,676,25,0xF1E3DB);text(66,476,WARNING,status,83);
 }
 _ksys1(SF_REDRAW,SSF_END_DRAW);
}
static int save_action(int m){return m==4||m==5||m==6||m==8||m==10||m==11||m==13||m==14;}
static const char *filter(int m){if(m==15)return ".lua";if(m==12||m==13)return ".arm";if(m==14)return kit_info.kind==AR_VIDEO?".avi":".wav";return m==1||m==5||m==11?".wav":m==2?".arv":m==6?".avi":m==7||m==8?".ams":m==9||m==10?".mid":".atl";}
static void prompt(int which,const char *def){pcm_stop();mdrag=0;modal=which;approved[0]=0;snprintf(input,sizeof input,"%s",def);confirm=0;
 char folder[AR_FILE_PATH];snprintf(folder,sizeof folder,"%s",browser.folder[0]?browser.folder:home);
 if(!ar_file_scan(&browser,folder,filter(which))&&!ar_file_scan(&browser,"/",filter(which))){msg("Cannot list directories.");modal=0;return;}msg("Select a file or enter name; F2 clears. Enter confirms.");
}
static void reset(void){pcm_stop();ar_timeline_free(&tl);ar_history_clear(&history);cursor=scroll=0;selected=0;track=0;dirty=0;wave_ok=0;}
static void openprompt(void){if(dirty&&confirm!=2){confirm=2;msg("Unsaved edits. Open again to discard, or Save.");return;}prompt(3,project);}
static void newproject(void){if(dirty&&confirm!=1){confirm=1;msg("Unsaved edits. New again to discard, or Save.");return;}reset();confirm=0;msg("New timeline.");}
static void modal_apply(void){int action=modal;if(action==16){mcontrol_apply();return;}if(action==17){pcm_config_apply();return;}if(action==18||action==19||action==20){automation_apply();return;}char path[AR_PATH];if(!ar_file_resolve(&browser,input,save_action(action),path,sizeof path)){msg(ar_io_error());return;}
#ifdef ARD_LINUX_LUA
 if(action==15){char note[512];int changed=0;ArFrameFx *fx=unified_mode==3?&kit_fx:NULL;int ok=midi_mode?ar_midi_macro(&song,&mh,mpart,path,note,sizeof note,&changed):ar_media_macro(&tl,&history,fx,fx?kit_selected:selected,fx?kit_cursor:cursor,path,note,sizeof note,&changed);if(!ok){msg(note);return;}if(changed&&!fx){if(midi_mode){midi_dirty=1;session_synth_stale=1;ar_note_selection_clear(&mselection);mnote=SIZE_MAX;}else{dirty=1;wave_ok=0;}}modal=0;msg(note[0]?note:changed?"Lua macro applied.":"Lua macro completed.");return;}
#endif
 if(AR_UNIFIED&&action>=12){if(!session_file(action,path))return;modal=0;approved[0]=0;return;}
 if(action>=7){if(!mfile(action,path))return;modal=0;approved[0]=0;return;}
 if(action==1||action==2){ArSource s;unsigned kind=action==1?AR_AUDIO:AR_VIDEO;if(!ar_source_open(&s,kind,path)){msg(ar_io_error());return;}uint64_t len=s.ticks;ar_source_close(&s);ArTimeline b;if(!snapshot(&b))return;uint32_t id=ar_add(&tl,kind,track,cursor,len,path);int paired=0,ok=id!=0;
 if(ok&&kind==AR_VIDEO){size_t n=strlen(path);if(n>4&&ar_file_has_suffix(path,".arv")){char audio[AR_PATH];memcpy(audio,path,n-4);memcpy(audio+n-4,".wav",5);ArSource a;if(ar_source_open(&a,AR_AUDIO,audio)){uint64_t alen=a.ticks<len?a.ticks:len;ar_source_close(&a);paired=1;ok=ar_add(&tl,AR_AUDIO,track+1<AR_TRACKS?track+1:track-1,cursor,alen,audio)!=0;}}}
 if(ok)selected=id;done(&b,ok,paired?"Video and matching audio added on adjacent tracks.":"Media added at playhead.");if(!ok)return;}
 else if(action==3){if(!ar_load(&tl,path)){msg(ar_io_error());return;}ar_history_clear(&history);snprintf(project,sizeof project,"%s",path);dirty=0;cursor=scroll=0;selected=0;wave_ok=0;confirm=0;msg("Project loaded. Media paths are external references.");}
 else if(action==4){if(ar_fs_exists(path)&&strcmp(project,path)&&strcmp(approved,path)){snprintf(approved,sizeof approved,"%s",path);msg("File exists. Save again to replace with backup.");return;}if(!ar_save(&tl,path)){msg(ar_io_error());return;}snprintf(project,sizeof project,"%s",path);dirty=0;confirm=0;msg("Project saved.");}
 else {ArMedia m;if(!open_combined(&m)){msg(ar_io_error());return;}ar_io_clear();int ok=action==5?ar_export_wav(&m,path):ar_export_avi(&m,path);ar_media_close(&m);if(!ok){msg(ar_io_error());return;}msg("Export complete. Output is a real media file.");}
 modal=0;approved[0]=0;}
static int picker_click(int x,int y,int press,int dbl){
 if(!press)return 0;
 if(modal>=16&&modal<=20){if(y>=442&&y<465){if(x>=62&&x<172){if(modal==17)pcm_config_apply();else if(modal==18||modal==19||modal==20)automation_apply();else mcontrol_apply();}else if(x>=178&&x<278){modal=0;msg("Cancelled.");}}return 1;}
 if(y>=123&&y<146){int ok=1;if(x>=62&&x<108)ok=ar_file_up(&browser);else if(x>=112&&x<168)ok=ar_file_scan(&browser,"/",filter(modal));else if(x>=172&&x<228)ok=ar_file_scan(&browser,home,filter(modal));else if(x>=644&&x<689)browser.first=browser.first>10?browser.first-10:0;else if(x>=693&&x<738&&browser.first+10<browser.count)browser.first+=10;if(!ok)msg("Cannot open folder.");return 1;}
 if(x>=62&&x<738&&y>=158&&y<368){size_t i=browser.first+(unsigned)(y-158)/21;if(i<browser.count){ArFileEntry *e=browser.items+i;approved[0]=0;if(e->dir){if(!ar_file_enter(&browser,i))msg("Cannot open folder.");else if(!save_action(modal))input[0]=0;}else if(strlen(e->name)<sizeof input){browser.selected=(int)i;strcpy(input,e->name);if(dbl&&!save_action(modal))modal_apply();}else msg("Filename too long.");}return 1;}
 if(y>=442&&y<465){if(x>=62&&x<162)modal_apply();else if(x>=168&&x<268){modal=0;msg("Cancelled.");}}return 1;
}
static void undo(int redo){if(redo?ar_history_redo(&history,&tl):ar_history_undo(&history,&tl)){dirty=1;selected=0;wave_ok=0;msg(redo?"Redo":"Undo");}else msg("No history entry.");}
static void change(int op){
 ArClip *c=sel();if(!c){msg("Select a clip first.");return;}ArTimeline b;if(!snapshot(&b))return;int ok=1;uint32_t id;
 switch(op){case 1:id=ar_split(&tl,selected,cursor);if(id)selected=id;else ok=0;break;case 2:ok=ar_remove(&tl,selected);selected=0;break;
 case 3:c->gain=c->gain>=10?c->gain-10:0;break;case 4:c->gain=c->gain<=190?c->gain+10:200;break;
 case 5:c->pan=c->pan>=-90?c->pan-10:-100;break;case 6:c->pan=c->pan<=90?c->pan+10:100;break;
 case 7:if(c->fadein||c->fadeout)c->fadein=c->fadeout=0;else c->fadein=c->fadeout=c->len/2<12000?c->len/2:12000;break;
 case 8:ok=c->len>AR_VSTEP&&ar_trim(&tl,selected,AR_VSTEP,c->len);break;case 9:ok=c->len>AR_VSTEP&&ar_trim(&tl,selected,0,c->len-AR_VSTEP);break;
 case 10:ok=ar_move(&tl,selected,c->track,c->start>=AR_VSTEP?c->start-AR_VSTEP:0);break;case 11:ok=ar_move(&tl,selected,c->track,c->start+AR_VSTEP);break;
 case 12:ok=c->track>0&&ar_move(&tl,selected,c->track-1,c->start);if(ok)track=c->track;break;case 13:ok=c->track+1<AR_TRACKS&&ar_move(&tl,selected,c->track+1,c->start);if(ok)track=c->track;break;default:ok=0;}
 done(&b,ok,op==1?"Clip split non-destructively.":op==2?"Clip removed. Source unchanged.":"Clip updated.");}
static void transport(void){if(pcm_toggle(0))return;if(playing){playing=0;msg("Preview stopped.");}else if(session_end()){if(cursor>=session_end())cursor=0;last_tick=(uint32_t)_ksys1(26,9);playing=1;msg("Silent timeline preview; audio export available.");}else msg("Import media first.");}
static void zoom(int in){if(in&&step>120)step/=2;if(!in&&step<AR_RATE*2)step*=2;scroll=cursor/(span()/2)*(span()/2);reveal();}
static void exit_action(void){pcm_stop();if((dirty||midi_dirty)&&confirm!=3){confirm=midi_confirm=3;msg("Unsaved edits. Close again to discard, or Save.");}else quit=1;}
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
#include "media_menus.inc"
#endif
static int key(unsigned long k){
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
 if(media_display.open){media_display.open=0;return 1;}
#endif
if(k&255)return 0;unsigned ch=(k>>8)&255,scan=(k>>16)&255;
 if(modal){size_t n=strlen(input);if(ch!=13&&scan!=28)approved[0]=0;if(scan==1){modal=0;msg("Cancelled.");}else if(scan==60){input[0]=0;}else if(ch==13||scan==28)modal_apply();else if(ch==8||scan==14){if(n)input[n-1]=0;}else if(ch==32&&n+1<sizeof input){input[n]=' ';input[n+1]=0;}else if(ch>32&&ch<=126&&n+1<sizeof input){input[n]=(char)ch;input[n+1]=0;}return 1;}
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
 media_menu_init();int command=0;
 if(ar_menu_key(&media_menu,scan,ch,media_menu_enabled,&command)){if(command)media_menu_action(command);return 1;}
 if(unified_mode==5||unified_mode==6)return 0;
 if(unified_mode==4){if(scan==65){undo(0);return 1;}if(scan==66){undo(1);return 1;}if(ch=='d'){stock_open(auto_strip);return 1;}if(ch=='a'){automation_open(auto_strip);return 1;}if(ch=='c'){automation_cursor_open();return 1;}if(ch==' '){transport();return 1;}if(scan==1){pcm_stop();msg("Stopped.");return 1;}return 0;}
#endif
 if(AR_UNIFIED)session_confirm=0;
 if(AR_UNIFIED&&unified_mode==3)return 0;
 if(midi_mode)return mkey(k);
 if(scan==1){confirm=0;pcm_stop();msg("Stopped.");return 1;}confirm=0;
 if(ch==' ')transport();else if(scan==65)undo(0);else if(scan==66)undo(1);else if(scan==83)change(2);else if(ch=='s'||ch=='S')change(1);
 else if(ch=='j')change(10);else if(ch=='l')change(11);else if(ch=='i')change(12);else if(ch=='k')change(13);
 else if(scan==75){cursor=cursor>=AR_VSTEP?cursor-AR_VSTEP:0;reveal();}else if(scan==77){cursor+=AR_VSTEP;reveal();}else if(scan==71){cursor=scroll=0;}else if(scan==79){cursor=session_end();reveal();}else return 0;return 1;}
static int mouse(void){unsigned long pos=_ksys1(SF_MOUSE_GET,SSF_WINDOW_POSITION);unsigned long e=_ksys1(SF_MOUSE_GET,SSF_BUTTON_EXT);int left=!!(_ksys1(SF_MOUSE_GET,2)&1);int x=(int16_t)(pos>>16),y=(int16_t)pos-YOFF;
 int press=!!(e&(1ul<<8))||(left&&!left_was);int release=!!(e&(1ul<<16))||(!left&&left_was);left_was=left;
 if(drag&&release){drag=0;ArClip *c=sel();if(c&&x>=TX&&x<TX+TW&&y>=TY&&y<TY+TH*AR_TRACKS&&(x-drag_x>3||drag_x-x>3||track!=(unsigned)(y-TY)/TH)){ArTimeline b;if(snapshot(&b)){int64_t start=(int64_t)drag_start+(int64_t)(x-drag_x)*step;if(start<0)start=0;track=(unsigned)(y-TY)/TH;done(&b,ar_move(&tl,selected,track,(uint64_t)start),"Clip moved.");}}return 1;}
 if(modal)return picker_click(x,y,press,!!(e&(1ul<<24)));
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
 media_menu_init();int command=0,was_open=media_menu.open>=0;
 int menu_changed=ar_menu_mouse(&media_menu,800,x,y+YOFF,press,media_menu_enabled,&command);
 if(command)media_menu_action(command);
 if(menu_changed||was_open)return menu_changed;
 int choice=ar_display_click(&media_display,668,8,23,x,y,press);if(choice){if(choice==2){media_display_apply();msg("Media display typography updated.");}return 1;}
#endif
 if(!press&&!left&&((y>=8&&y<60)||ar_tool_hover.tip))return 1;
 if(AR_UNIFIED&&press&&y>=8&&y<31){if(x>=12&&x<138)session_cursor(0);else if(x>=143&&x<269)session_cursor(1);else if(x>=274&&x<400)session_cursor(2);else if(x>=405&&x<531)session_cursor(3);
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
 else if(x>=536&&x<662)session_cursor(4);
#endif
 return 1;}
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
#ifdef AR_LINUX_SOUNDFONTS
 if(unified_mode==6)return soundfonts_mouse(x,y,press);
#endif
 if(unified_mode==5)return benchmark_mouse(x,y,press);
 if(unified_mode==4)return mixer_mouse(x,y,press);
#endif
 if(AR_UNIFIED&&press&&y>=37&&y<60){
  if(midi_mode){if(x>=12&&x<66){session_cursor(0);return 1;}if(x>=70&&x<113){session_new();return 1;}if(x>=117&&x<165){session_open();return 1;}if(x>=169&&x<217){prompt(13,session_path);return 1;}}
  else if(unified_mode==3){if(x>=12&&x<66){session_new();return 1;}if(x>=70&&x<124){session_open();return 1;}if(x>=128&&x<182){prompt(13,session_path);return 1;}}
  else {if(x>=12&&x<59){session_new();return 1;}if(x>=63&&x<111){session_open();return 1;}if(x>=115&&x<163){prompt(13,session_path);return 1;}if(unified_mode==0&&x>=233&&x<297){session_cursor(2);return 1;}}
 }
 if(AR_UNIFIED&&press)session_confirm=0;
 if(AR_UNIFIED&&unified_mode==3)return kit_mouse(x,y,press);
 if(midi_mode)return mmouse(x,y,press,release,left,!!(e&(1ul<<24)));
 if(!press)return 0;
 if(y>=37&&y<60){if(x>=12&&x<59)newproject();else if(x>=63&&x<111)openprompt();else if(x>=115&&x<163)prompt(4,project);else if(x>=167&&x<229)prompt(1,"");else if(x>=233&&x<297){if(VIDEO_MODE)prompt(2,"");else{playing=0;drag=0;midi_mode=1;msg("MIDI arrangement. Audio montage remains in memory.");}}else if(x>=302&&x<357)transport();else if(x>=361&&x<415)change(1);else if(x>=419&&x<466)change(2);else if(x>=470&&x<524)undo(0);else if(x>=528&&x<582)undo(1);else if(x>=586&&x<664)prompt(VIDEO_MODE?6:5,VIDEO_MODE?"video.avi":"mix.wav");else if(x>=672&&x<721)zoom(0);else if(x>=725&&x<783)zoom(1);return 1;}
 confirm=0;
 if(y>=235&&y<258){if(x>=379&&x<434)change(3);else if(x>=438&&x<493)change(4);else if(x>=498&&x<545)change(5);else if(x>=549&&x<596)change(6);else if(x>=600&&x<647)change(7);else if(x>=651&&x<714)change(8);else if(x>=718&&x<782)change(9);return 1;}
 if(y>=286&&y<TY&&x>=TX){cursor=timeat(x);return 1;}
 if(AR_UNIFIED&&y>=TY+TH*AR_TRACKS&&y<525&&x>=TX&&x<TX+TW){cursor=timeat(x);session_cursor(2);return 1;}
 if(y>=TY&&y<TY+TH*AR_TRACKS){track=(unsigned)(y-TY)/TH;if(x>=49&&x<112){ArTimeline b;if(snapshot(&b)){if(x<81)tl.mute^=1u<<track;else tl.solo^=1u<<track;done(&b,1,"Track routing changed.");}return 1;}if(x>=TX&&x<TX+TW){if(pcm_active())pcm_stop();cursor=timeat(x);selected=0;for(size_t j=tl.count;j>0;j--){ArClip *c=tl.clips+j-1;if(c->track==track&&cursor>=c->start&&cursor-c->start<c->len){selected=c->id;drag=left;drag_x=x;drag_start=c->start;break;}}wave_ok=0;return 1;}}return 0;}
int main(void){ArResourceProfile profile=AR_RESOURCE_BALANCED;
#ifdef AR_HOST_TEST
 profile=ar_resource_profile(getenv("ARDERIUS_RESOURCE_PROFILE"));
#endif
 pcm_init();ar_synth_init(&session_synth);unified_mode=AR_UNIFIED?2:(AR_VIDEO_APP?1:0);ar_song_init(&song);ar_history_init(&mh,ar_resource_history_budget(profile,1024u*1024));midi_mode=AR_UNIFIED||!VIDEO_MODE;ar_file_init(&browser);ar_file_home(home,sizeof home,AR_UNIFIED?"media-work.kex":VIDEO_MODE?"video.kex":"daw-midi.kex");ar_timeline_init(&tl);ar_history_init(&history,ar_resource_history_budget(profile,4u*1024*1024));snprintf(project,sizeof project,"%s",VIDEO_MODE?"video.atl":"audio.atl");_ksys2(66,1,0);_ksys1(SF_SET_EVENTS_MASK,0xC0000027UL);draw();
 while(!quit){unsigned long ev=(playing||midi_playing||pcm_active())?_ksys1(23,5):_ksys0(SF_WAIT_EVENT);int redraw=0;if(ev==1)redraw=1;else if(ev==2)redraw=key(_ksys0(SF_GET_KEY));else if(ev==3&&((_ksys0(SF_GET_BUTTON)>>8)==1)){if(modal)modal=0;else exit_action();redraw=1;}else if(ev==6)redraw=mouse();
 if(pcm_poll())redraw=1;
 if(!pcm_supported()&&playing){uint32_t now=(uint32_t)_ksys1(26,9),delta=now-last_tick;if(delta>=5){last_tick=now;uint64_t end=session_end(),advance=(uint64_t)delta*480;if(cursor>=end||advance>=end-cursor){cursor=end;playing=0;}else cursor+=advance;reveal();redraw=1;}}
 if(!pcm_supported()&&midi_mode&&madvance())redraw=1;
 if(redraw&&!quit)draw();}
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED && defined(AR_LINUX_SOUNDFONTS)
 ar_soundfonts_free(&system_fonts);
#endif
 pcm_stop();ar_file_free(&browser);ar_history_clear(&history);ar_timeline_free(&tl);ar_history_clear(&mh);ar_note_selection_free(&mselection);ar_song_free(&song);ar_synth_free(&session_synth);return 0;}
