#ifdef ARD_LINUX_LUA
#include "office_lua.h"
#endif
#include "../core/fileio.h"
#include <kolibrios/syscall.h>
#include <stdint.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "page.h"
#include "changes.h"
#include "office_tools.h"
#include "export.h"
#include "wizard.h"
#include "../core/chart.h"
#include "../core/viewport.h"
#include "../core/filebrowse.h"
#include "../core/dropmenu.h"
#include "../core/story.h"
#include "../core/toolbar.h"
#include "../core/workspace.h"
#include "../core/resources.h"
#ifdef ARD_LINUX_OFFICE_LIBS
#include "office_libraries.h"
#define IMAGE_FILTER ".bmp|.png|.jpg|.jpeg"
#define IMAGE_MENU_LABEL "Picture (BMP/PNG/JPEG)..."
#define IMAGE_PICKER_LABEL "Import Picture (BMP/PNG/JPEG)"
#define IMAGE_PATH_LABEL "IMPORT IMAGE - BMP, PNG or JPEG path"
#define IMAGE_HINT "Opaque picture embedded"
#else
#define IMAGE_FILTER ".bmp"
#define IMAGE_MENU_LABEL "Picture (BMP)..."
#define IMAGE_PICKER_LABEL "Import Picture (BMP)"
#define IMAGE_PATH_LABEL "IMPORT IMAGE - enter BMP file path"
#define IMAGE_HINT "BMP 24/32-bit; original embedded"
#endif
#ifdef ARD_LINUX_DATABASE
#include "db_workspace.h"
#include "db_sheet.h"
#include <sys/stat.h>
#endif
#define BG 0xEDF1F3
#define PAPER 0xFFFFFF
#define INK 0x24343D
#define MUTED 0x536A77
#define EDGE 0xBDC9CD
#define HEADER 0xDCE6E8
#define ACCENT 0x227C78
#define SELECT 0xDCF1E9
#define WARN 0x9A4337
#define GX 48
#define GY 120
#define CW ((int)(model.mode==AR_MODE_SHEET?model.layout.sheet_width:80))
#define RH ((int)(model.mode==AR_MODE_SHEET?model.layout.sheet_height:28))
#define W 799
#define H 559
static int win_w=W+1,win_h=H+1;
static ArWorkspace office_word_ws=AR_WORKSPACE_INIT(AR_WS_RIGHT,0,222,0);
static ArWorkspace office_sheet_ws=AR_WORKSPACE_INIT(AR_WS_RIGHT,0,222,0);
static ArWorkspace office_dtp_ws=AR_WORKSPACE_INIT(AR_WS_RIGHT,52,222,0);
static ArWorkspace office_vector_ws=AR_WORKSPACE_INIT(AR_WS_RIGHT|AR_WS_LEFT,52,222,0);
/* All right docks share the same geometry and can reserve space for the
 * document independently of the built-in controls' 211-unit design grid. */
enum { OFFICE_DOCK_MIN=222, OFFICE_DOCK_MAX=420, OFFICE_DOCK_DESIGN=211 };
static int office_right(const ArWorkspace *w){return ar_ws_extent(w,AR_WS_RIGHT,win_w,320+((w==&office_dtp_ws||w==&office_vector_ws)&&ar_ws_visible(w,AR_WS_LEFT)?52:0),OFFICE_DOCK_MIN);}
static int office_dock_x(const ArWorkspace *w){int n=office_right(w);return win_w-(n?n:10);}
static int office_dock_width(const ArWorkspace *w){int n=office_right(w);return n?n-11:0;}
static int office_dock_hit(const ArWorkspace *w,int x){int start=office_dock_x(w),width=office_dock_width(w);return width&&x>=start&&x<start+width;}
static int office_dock_hit_x(const ArWorkspace *w,int x){int start=office_dock_x(w);return start+ar_ws_unmap_axis(x-start,OFFICE_DOCK_DESIGN,office_dock_width(w));}
static int dock_origin,dock_draw_width;
static void office_dock_begin(const ArWorkspace *w){dock_origin=office_dock_x(w);dock_draw_width=office_dock_width(w);}
static void office_dock_end(void){dock_draw_width=0;}
static int office_dock_map_x(int x){return dock_draw_width&&x>=dock_origin?dock_origin+ar_ws_map_axis(x-dock_origin,OFFICE_DOCK_DESIGN,dock_draw_width):x;}
static ArWorkspaceResize office_dock_drag;
static ArWorkspace *office_drag_owner;

#define CHART_X (win_w-(model.mode==AR_MODE_SHEET?(office_right(&office_sheet_ws)?office_right(&office_sheet_ws):10):sheet_chart_visible()?262:10))
#define COLS ((unsigned)((CHART_X-GX-10)/CW))
#define ROWS ((unsigned)((win_h-48-GY-RH)/RH))
#define STATUS_Y (win_h-48)
#define TOO_SMALL (win_w<800||win_h<560)
static uint32_t readu32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void window_metrics(void){unsigned char b[1024]={0};_ksys2(9,(unsigned long)b,(unsigned long)-1);uint32_t w=readu32(b+42),h=readu32(b+46);if(w>=100&&w<32767&&h>=100&&h<32767){win_w=(int)w+1;win_h=(int)h+1;}}
static void visible(void);
static void action(int a);
static char title[160];
static char document_path[AR_FILE_PATH],home_path[AR_FILE_PATH];
static ArFileBrowser browser;static ArMenu menu;
static int picker_mode,inline_edit,place_kind,placing;
enum {PATH_TOOL_NONE,PATH_TOOL_PEN,PATH_TOOL_NODE};
static int path_tool,pen_drag,node_drag,node_chosen;
static ArPen pen;
static ArPenNode pen_pending;
static ArPathHandle node_handle;
static ArNodeSelection node_selection;
static uint16_t node_x,node_y,node_origin_x,node_origin_y;
static int node_screen_x,node_screen_y;
static void path_ui_reset(void){path_tool=pen_drag=node_drag=node_chosen=0;node_selection=(ArNodeSelection){0};pen.count=0;}
static unsigned long ui_pos,ui_event;static int mouse_was_left;
static void ui_initialize(void);
static void ui_overlay(void);
static void picker_open(int which);
static void picker_key(unsigned long k);
static void save_current(void);
static void picker_cancel(void);
static void confirm_key(unsigned long k);
static void confirm_cancel(void);
static int ui_dispatch_mouse(void);
static void ui_cleanup(void);
static PageDoc model;
static ArWorkspace *graphics_workspace(void){return model.mode==AR_MODE_VECTOR?&office_vector_ws:&office_dtp_ws;}
static int has_doc=0,sheet_chart=0;

static int sheet_chart_visible(void){return model.mode==AR_MODE_DTP||sheet_chart;}
static void mode_refresh(void);
static void word_reset(void);
static uint32_t story_edit_id;
#ifdef ARD_LINUX_TYPOGRAPHY
static void story_edit_begin(uint32_t);
#endif
static void story_edit_end(void);
static void word_clip_free(void);
static int layer_view=1; /* 0 properties, 1 object/layer list, 2 Arrange */
static ArDtpSelection arrange_selection;
static unsigned snap_flags=AR_SNAP_ALL;static int snap_on=0,snap_grid=10,snap_pixels=6;
static ArSnapResult snap_feedback;
static size_t arrange_first;
static int selection_gesture,selection_x,selection_y,selection_end_x,selection_end_y,selection_append;
static size_t layer_first;
static void free_page_preview(void);
static void draw_home(void);
static int home_mouse(void);
static ArHistory history;
static ArResourceProfile resource_profile=AR_RESOURCE_BALANCED;
static void barrier(void){ar_history_clear(&history);}
static ArTransform drag_before;
#define doc model.data
static int page_mode=1;
static uint32_t current_page,selected,link_from,table_focus;
static int modal,ratio_lock=1,dragging;
static int drag_x,drag_y;
static ArRect original;
static void draw_page(void);
static void page_key(unsigned long k);
static int page_mouse(void);
static uint32_t row,col,top,left;
static uint32_t sheet_anchor_row,sheet_anchor_col;
static int sheet_multi,sheet_drag;
static ArSheetClip sheet_clip;
static int tool_dialog,tool_field,tool_case,tool_whole;
/* Zoom/pan are transient view state, never document attributes. */
static int word_view_zoom=-1,dtp_view_zoom=0,word_pan_x,dtp_pan_x,dtp_pan_y,view_percent=100;
static int is_word_view(void){return model.mode==AR_MODE_WORD||story_edit_id;}
static int current_zoom(void){return is_word_view()?word_view_zoom:dtp_view_zoom;}
static void message(const char *s);
static void zoom_set(int z){if(is_word_view()){
#ifdef ARD_LINUX_TYPOGRAPHY
 if(z!=-1&&!ar_type_available()){message("Word zoom requires Pango/Cairo.");return;}
#else
 if(z!=-1){message("Word zoom requires Pango/Cairo.");return;}
#endif
word_view_zoom=z;word_pan_x=0;}else{dtp_view_zoom=z;dtp_pan_x=dtp_pan_y=0;}}
static void zoom_step(int dir){static const int steps[]={25,50,75,100,125,150,200,300,400};int z=current_zoom();if(z<=0)z=view_percent;if(dir>0){for(size_t i=0;i<sizeof steps/sizeof *steps;i++)if(steps[i]>z){zoom_set(steps[i]);return;}zoom_set(400);}else{for(size_t i=sizeof steps/sizeof *steps;i>0;i--)if(steps[i-1]<z){zoom_set(steps[i-1]);return;}zoom_set(25);}}
static void zoom_pan(int dx,int dy){if(is_word_view())word_pan_x+=dx;else{dtp_pan_x+=dx;dtp_pan_y+=dy;}}
static void paper_open(void);
static void zoom_open(void);
static char tool_find[256],tool_replace[256],tool_address[256],tool_note[128];
static void pro_open(int which);
static void pro_find_next(void);
static void pro_key(unsigned long k);
static void pro_draw(void);
static int pro_mouse(int x,int y,int press);
static int history_action(int redo);
static int editing,dirty,quit,pending,save_after_action;
static char *input;static size_t length,capacity;
static char status[128]="Edit any number to see formulas and chart update.";
static void message(const char *s){snprintf(status,sizeof status,"%s",s);}
static void rect(int x,int y,int w,int h,unsigned color){if(w<=0||h<=0)return;if(dock_draw_width&&x>=dock_origin){int end=office_dock_map_x(x+w);x=office_dock_map_x(x);w=end-x;}_ksys4(SF_DRAW_RECT,((unsigned long)x<<16)|(unsigned)(w-1),((unsigned long)y<<16)|(unsigned)(h-1),color,0);}
static void txt(int x,int y,unsigned color,const char *s,size_t n){if(!s||!n)return;x=office_dock_map_x(x);_ksys5(SF_DRAW_TEXT,((unsigned long)x<<16)|(unsigned)y,0x10000000UL|(color&0xffffffUL),(unsigned long)s,0,n);}
static void label(int x,int y,unsigned color,const char *s){txt(x,y,color,s,strlen(s));}
static int start_draw(void){const char *mode=!has_doc?"Choose Workspace":model.mode==AR_MODE_WORD?"Word Processor":model.mode==AR_MODE_SHEET?"Spreadsheet":model.mode==AR_MODE_VECTOR?"Vector Drawing":"DTP / Page Layout";const char *name=strrchr(document_path,'/');name=name?name+1:document_path;snprintf(title,sizeof title,"Arderius Office 0.01 - %s%s%.65s",mode,has_doc?" - ":"",has_doc&&*name?name:has_doc?"Untitled":"");_ksys1(SF_REDRAW,SSF_BEGIN_DRAW);_ksys5(SF_CREATE_WINDOW,(30UL<<16)|W,(30UL<<16)|H,0x13000000UL|BG,(unsigned long)title,0);window_metrics();if(TOO_SMALL){label(12,39,INK,"Resize or maximize the window (minimum 800 x 560).");_ksys1(SF_REDRAW,SSF_END_DRAW);return 0;}return 1;}
static void cliptext(int x,int y,unsigned color,const char *s,size_t limit){size_t n=strlen(s);if(n>limit)n=limit;txt(x,y,color,s,n);}
static void button(int x,int w,const char *s,int strong){ar_tool_button(rect,cliptext,x,52,w,26,s,ar_tool_name(s),strong);}
static void word_tool(int x,int y,int w,const char *s,ArToolIcon icon,int active){ar_tool_button(rect,cliptext,x,y,w,23,s,icon,active);}
#ifdef ARD_LINUX_TYPOGRAPHY
static void font_picker_open(void);
static void word_size_open(void);
static void word_all(void);
#endif
static void office_dock_handle(const ArWorkspace *w,int top){
 int width=office_right(w);if(!width)return;int x=office_dock_x(w)-5,h=win_h-66-top;
 rect(x,top,4,h,office_drag_owner==w?ACCENT:EDGE);
 int y=top+h/2;for(int i=-1;i<=1;i++)rect(x+1,y+i*5,2,3,INK);
}
static void palette_rule(int x){rect(x,54,1,22,EDGE);}
static void side_button(int x,int y,int w,const char *s,int on){rect(x,y,w,23,on?ACCENT:0xFAFCFC);rect(x,y,w,1,on?ACCENT:PAPER);rect(x,y+22,w,1,EDGE);rect(x,y+1,1,21,EDGE);rect(x+w-1,y+1,1,21,EDGE);cliptext(x+5,y+5,on?PAPER:INK,s,(size_t)(w-8)/8);}
static int reserve(size_t n){if(n<=capacity)return 1;size_t c=capacity?capacity:64;while(c<n){if(c>SIZE_MAX/2)return 0;c*=2;}char *p=realloc(input,c);if(!p)return 0;capacity=c;input=p;return 1;}
static int begin(int keep){const char *s=keep?sheet_input(&doc.sheet,row,col):"";size_t n=strlen(s);if(!reserve(n+1)){message("Not enough memory");return 0;}memcpy(input,s,n+1);length=n;editing=1;return 1;}
static int commit(void){if(!editing)return 1;if(!input)return 0;if(strcmp(sheet_input(&doc.sheet,row,col),input)){if(!change_cell(&model,&history,row,col,input)){message("Cell update failed");return 0;}dirty=1;message("Calculated values and chart refreshed.");}editing=0;return 1;}
static void visible(void){if(TOO_SMALL)return;if(col<left)left=col;if(col>=left+COLS)left=col-COLS+1;if(row<top)top=row;if(row>=top+ROWS)top=row-ROWS+1;}
static void move(int dx,int dy){if(dx<0&&col)col--;if(dx>0&&col+1<SHEET_COLS)col++;if(dy<0&&row)row--;if(dy>0&&row+1<SHEET_ROWS)row++;visible();}
static ArCellRange sheet_range(void){uint32_t ar=sheet_multi?sheet_anchor_row:row,ac=sheet_multi?sheet_anchor_col:col;return (ArCellRange){ar<row?ar:row,ac<col?ac:col,ar>row?ar:row,ac>col?ac:col};}
static void sheet_select(uint32_t r,uint32_t c,int extend){if(extend){if(!sheet_multi){sheet_anchor_row=row;sheet_anchor_col=col;}sheet_multi=1;}else{sheet_multi=0;sheet_anchor_row=r;sheet_anchor_col=c;}row=r;col=c;visible();}
static void sheet_cmd(int op){if(!commit())return;ArCellRange a=sheet_range();int ok=0;
 if(op==1){ok=ar_sheet_copy(&sheet_clip,&doc.sheet,a);message(ok?"Range copied. Paste preserves relative/absolute references.":"Copy failed.");return;}
 if(op==2){ok=ar_sheet_paste(&model,&history,&sheet_clip,a.r0,a.c0);if(ok)message("Range pasted. Undo restores all cells.");}
 if(op==3){ok=ar_sheet_clear(&model,&history,a);if(ok)message("Selected cells cleared.");}
 if(op==4||op==5){ok=ar_sheet_fill(&model,&history,a,op==5);if(ok)message("Filled selection from first row or column.");}
 if(ok)dirty=1;else message("Operation rejected: check selection or clipboard.");
}
static void draw_chart(void){
 char b[64],cl[16];sheet_column(doc.chart_col,cl,sizeof cl);snprintf(b,sizeof b,"Source: %s%u:%s%u",cl,doc.chart_row+1,cl,doc.chart_row+6<=SHEET_ROWS?doc.chart_row+6:SHEET_ROWS);
 int cx=CHART_X;rect(cx,91,251,STATUS_Y-103,PAPER);rect(cx,91,251,32,HEADER);label(cx+12,101,INK,"LIVE CHART");cliptext(cx+12,139,MUTED,b,28);
 ChartPoint p[6];ChartScale scale=chart_collect(office_chart_read,&doc,p,6);int x0=cx+69,x1=cx+233,zero=x0+(int)((x1-x0)*chart_fraction(scale,0));
 rect(zero,176,1,220,EDGE);
 for(size_t i=0;i<6;i++){int y=179+(int)i*36;cliptext(cx+12,y+4,MUTED,p[i].label,7);if(p[i].valid){int x=x0+(int)((x1-x0)*chart_fraction(scale,p[i].value));int l=x<zero?x:zero,r=x>zero?x:zero;rect(l,y,r-l,16,p[i].value<0?0xC87961:ACCENT);snprintf(b,sizeof b,"%.9g",p[i].value);cliptext(cx+69,y+17,INK,b,20);}else label(cx+69,y+4,MUTED,"- ");}
 rect(cx+12,410,225,1,EDGE);label(cx+12,426,MUTED,"Bind: select first value,");label(cx+12,444,MUTED,"then click Bind chart.");
}
static int layout_apply(ArOfficeLayout layout){if(!memcmp(&layout,&model.layout,sizeof layout))return 1;if(!change_layout(&model,&history,layout)){message("Page size or margins cannot fit the existing content/objects.");return 0;}dirty=1;message("Layout updated.");return 1;}
static void sheet_calc(const char *fn){
 if(!commit())return;uint32_t r0=row,c0=col,r1=row,c1=col;
 uint32_t target_r=row,target_c=col;
 if(model.mode==AR_MODE_SHEET&&sheet_multi&&(sheet_anchor_row!=row||sheet_anchor_col!=col)){ArCellRange a=sheet_range();r0=a.r0;r1=a.r1;c0=a.c0;c1=a.c1;if(r1+1>=SHEET_ROWS||*sheet_input(&doc.sheet,r1+1,c0)){message("Result cell below selection is occupied or unavailable.");return;}target_r=r1+1;target_c=c0;}
 else if(row&&*sheet_input(&doc.sheet,row-1,col)){r1=row-1;r0=r1;while(r0&&*sheet_input(&doc.sheet,r0-1,col))--r0;}
 else if(col&&*sheet_input(&doc.sheet,row,col-1)){c1=col-1;c0=c1;while(c0&&*sheet_input(&doc.sheet,row,c0-1))--c0;}
 else{message("Select an empty result cell below or beside values.");return;}
 char l[16],rr[16],formula[96];sheet_column(c0,l,sizeof l);sheet_column(c1,rr,sizeof rr);snprintf(formula,sizeof formula,"=%s(%s%u:%s%u)",fn,l,r0+1,rr,r1+1);
 if(change_cell(&model,&history,target_r,target_c,formula)){dirty=1;sheet_select(target_r,target_c,0);message("Formula inserted; recalculates with source cells.");}
}
#ifdef ARD_LINUX_DATABASE
#include "office_db.inc"
#endif
static void sheet_panel(void){
#ifdef ARD_LINUX_DATABASE
 if(office_db_panel){office_db_draw();return;}
#endif
 int x=CHART_X;char b[64],cl[16];rect(x,94,211,win_h-160,HEADER);label(x+8,103,INK,"TABLE LAYOUT");sheet_column(col,cl,sizeof cl);snprintf(b,sizeof b,"Cell %s%u",cl,row+1);label(x+8,126,MUTED,b);
 snprintf(b,sizeof b,"Column width: %u",model.layout.sheet_width);label(x+8,151,INK,b);side_button(x+8,172,95,"Narrower",0);side_button(x+108,172,95,"Wider",0);
 snprintf(b,sizeof b,"Row height: %u",model.layout.sheet_height);label(x+8,201,INK,b);side_button(x+8,222,95,"Shorter",0);side_button(x+108,222,95,"Taller",0);
 side_button(x+8,251,195,model.layout.sheet_grid?"Grid lines: ON":"Grid lines: OFF",model.layout.sheet_grid);
 side_button(x+8,282,95,"Bind chart",0);side_button(x+108,282,95,sheet_chart?"Chart off":"Chart on",sheet_chart);
 if(sheet_chart){ChartPoint p[6];ChartScale sc=chart_collect(office_chart_read,&doc,p,6);int l=x+66,rr=x+198,zero=l+(int)((rr-l)*chart_fraction(sc,0));label(x+8,315,INK,"LIVE CHART");sheet_column(doc.chart_col,cl,sizeof cl);snprintf(b,sizeof b,"%s%u:%s%u",cl,doc.chart_row+1,cl,doc.chart_row+6<=SHEET_ROWS?doc.chart_row+6:SHEET_ROWS);label(x+8,334,MUTED,b);for(size_t i=0;i<6;i++){int y=356+(int)i*20;cliptext(x+8,y,MUTED,p[i].label,6);if(p[i].valid){int xx=l+(int)((rr-l)*chart_fraction(sc,p[i].value));int a=xx<zero?xx:zero,z=xx<zero?zero:xx;rect(a,y,z-a,14,p[i].value<0?WARN:ACCENT);}rect(zero,y,1,14,EDGE);}}
 else{ArCellRange q=sheet_range();ArRangeStats t=ar_sheet_stats(&doc.sheet,q);char first[16],last[16];sheet_column(q.c0,first,sizeof first);sheet_column(q.c1,last,sizeof last);label(x+8,315,INK,"SELECTION");snprintf(b,sizeof b,"%s%u : %s%u",first,q.r0+1,last,q.r1+1);cliptext(x+8,335,MUTED,b,24);snprintf(b,sizeof b,"Count: %lu",(unsigned long)t.filled);label(x+8,353,INK,b);snprintf(b,sizeof b,"Sum: %.10g",t.total);cliptext(x+8,371,INK,b,24);snprintf(b,sizeof b,"Avg: %.10g",t.numbers?t.total/t.numbers:0.0);cliptext(x+8,389,INK,b,24);side_button(x+8,414,95,"Copy",0);side_button(x+108,414,95,"Paste",0);side_button(x+8,443,95,"Fill down",0);side_button(x+108,443,95,"Fill right",0);side_button(x+8,472,195,"Go to cell...",0);}
}
static int sheet_panel_click(int x,int y){
 if(!commit())return 1;
#ifdef ARD_LINUX_DATABASE
 if(office_db_panel)return office_db_click(x,y);
#endif
int rx=x-CHART_X;ArOfficeLayout a=model.layout;
 if(y>=172&&y<195){if(rx<108&&a.sheet_width>48)a.sheet_width-=8;else if(rx>=108&&a.sheet_width<160)a.sheet_width+=8;}
 else if(y>=222&&y<245){if(rx<108&&a.sheet_height>18)a.sheet_height=a.sheet_height>=22?a.sheet_height-4:18;else if(rx>=108&&a.sheet_height<44)a.sheet_height+=4;}
 else if(y>=251&&y<274)a.sheet_grid^=1;
 else if(y>=282&&y<305){if(rx<108){action(5);}else sheet_chart=!sheet_chart;return 1;}
 else if(!sheet_chart&&y>=414&&y<437){sheet_cmd(rx<108?1:2);return 1;}
 else if(!sheet_chart&&y>=443&&y<466){sheet_cmd(rx<108?4:5);return 1;}
 else if(!sheet_chart&&y>=472&&y<495){tool_address[0]=0;pro_open(2);return 1;}
 if(a.sheet_width<48)a.sheet_width=48;if(a.sheet_width>160)a.sheet_width=160;if(a.sheet_height>44)a.sheet_height=44;layout_apply(a);visible();return 1;
}
static void draw_sheet(void){char b[80],cl[16],cell[128];if(!start_draw())return;visible();ArCellRange selection=sheet_range();
 rect(8,28,win_w-20,52,HEADER);button(12,64,"Demo",0);button(81,64,"New",0);button(150,64,"Open",0);button(219,64,"Save",0);palette_rule(285);
 if(model.mode==AR_MODE_DTP){button(288,112,"Bind chart",1);button(417,100,"Page view",0);button(525,125,"Import .ars",0);}
 else{button(288,52,"Undo",0);button(345,52,"Redo",0);palette_rule(399);button(403,52,"Sum",0);button(460,52,"Avg",0);button(517,52,"fx Edit",0);button(574,69,"Chart",sheet_chart);button(648,66,"PDF",0); 
#ifdef ARD_LINUX_DATABASE
button(719,76,"Database",office_db_panel);
#else
button(719,64,"Clear",0);
#endif
if(office_right(&office_sheet_ws))label(CHART_X+8,78,MUTED,"SPREADSHEET");}
 sheet_column(col,cl,sizeof cl);snprintf(b,sizeof b,"%s%u",cl,row+1);rect(8,77,92,28,PAPER);label(15,85,INK,b);int formula_right=CHART_X-12;
#ifdef ARD_LINUX_TYPOGRAPHY
 if(model.mode==AR_MODE_SHEET){formula_right-=176;ArSheetFont sf=page_sheet_font(&model,row,col);char pts[16];snprintf(pts,sizeof pts,"%u pt",sf.point?sf.point:13);ar_tool_field(rect,cliptext,formula_right+4,78,110,26,sf.font?sf.font:"Sans",0);ar_tool_field(rect,cliptext,formula_right+118,78,62,26,pts,0);}
#endif
 rect(108,77,formula_right-108,28,editing?SELECT:PAPER);label(115,85,ACCENT,"fx");const char *s=editing?input:sheet_input(&doc.sheet,row,col);size_t n=strlen(s);size_t max=(size_t)(formula_right-174)/8;const char *v=editing&&n>max?s+n-max:s;cliptext(141,85,INK,v,max);if(editing){size_t vis=strlen(v);if(vis>max)vis=max;rect(141+(int)vis*8,83,1,16,ACCENT);}
 rect(8,GY,40,RH,HEADER);for(unsigned c=0;c<COLS&&left+c<SHEET_COLS;c++){int x=GX+(int)c*CW;sheet_column(left+c,cl,sizeof cl);rect(x,GY,CW-1,RH-1,left+c>=selection.c0&&left+c<=selection.c1?SELECT:HEADER);label(x+7,GY+8,INK,cl);}
 for(unsigned r=0;r<ROWS&&top+r<SHEET_ROWS;r++){int y=GY+RH+(int)r*RH;snprintf(b,sizeof b,"%u",top+r+1);rect(8,y,39,RH-1,top+r>=selection.r0&&top+r<=selection.r1?SELECT:HEADER);cliptext(11,y+8,MUTED,b,5);for(unsigned c=0;c<COLS&&left+c<SHEET_COLS;c++){int x=GX+(int)c*CW;int selected=row==top+r&&col==left+c;int inrange=model.mode==AR_MODE_SHEET&&top+r>=selection.r0&&top+r<=selection.r1&&left+c>=selection.c0&&left+c<=selection.c1;rect(x,y,CW-(model.mode==AR_MODE_SHEET&&!model.layout.sheet_grid?0:1),RH-(model.mode==AR_MODE_SHEET&&!model.layout.sheet_grid?0:1),(selected||inrange)?SELECT:PAPER);sheet_format(&doc.sheet,top+r,left+c,cell,sizeof cell); 
#ifdef ARD_LINUX_TYPOGRAPHY
 ArSheetFont sf=page_sheet_font(&model,top+r,left+c);
 if(model.mode!=AR_MODE_SHEET||!ar_type_cell_font(ar_linux_cairo_context(),cell,x+4,y,CW-8,RH-1,(ArTextStyle){cell[0]=='#'?WARN:INK,1,0,0},sf.font,sf.point?sf.point:13))
#endif
 cliptext(x+4,y+(RH-14)/2,cell[0]=='#'?WARN:INK,cell,(size_t)(CW-8)/8);if(selected){rect(x,y,CW-1,1,ACCENT);rect(x,y+RH-2,CW-1,1,ACCENT);rect(x,y,1,RH-1,ACCENT);rect(x+CW-2,y,1,RH-1,ACCENT);}}}
 if(model.mode==AR_MODE_SHEET){if(office_right(&office_sheet_ws)){office_dock_begin(&office_sheet_ws);sheet_panel();office_dock_end();office_dock_handle(&office_sheet_ws,94);}}else if(sheet_chart_visible())draw_chart();rect(8,STATUS_Y,win_w-20,1,EDGE);cliptext(12,STATUS_Y+9,pending?WARN:MUTED,status,(size_t)(win_w-40)/8);label(12,win_h-20,INK,"Shift+arrows select | Ctrl+C / V | Ctrl+G go to | F2 edit");if(dirty)label(win_w-96,win_h-20,WARN,"Modified");ui_overlay();_ksys1(SF_REDRAW,SSF_END_DRAW);}
static void reset_selection(void){path_ui_reset();
#ifdef ARD_LINUX_DATABASE
 office_db_reset();
#endif
 sheet_multi=sheet_drag=tool_dialog=0;word_view_zoom=-1;dtp_view_zoom=0;word_pan_x=dtp_pan_x=dtp_pan_y=0;sheet_anchor_row=sheet_anchor_col=0;row=col=top=left=current_page=selected=link_from=table_focus=0;layer_view=1;layer_first=0;ar_dtp_selection_reset(&arrange_selection,0);arrange_first=0;selection_gesture=0;snap_feedback.axes=0;inline_edit=place_kind=placing=dragging=modal=editing=0;story_edit_id=0;word_reset();}
static void activate_document(void){has_doc=1;page_mode=ar_graphics_mode(model.mode);sheet_chart=0;free_page_preview();mode_refresh();}
/* execute_action never prompts. Call only after a clean document or an explicit
   Discard / successful Save choice. Open/import remain transactional. */
static void execute_action(int a){path_ui_reset();
 table_focus=0;inline_edit=place_kind=placing=0;pending=0;
 if(a==1){
   if(has_doc&&model.mode==AR_MODE_SHEET){PageDoc t;page_init(&t);t.mode=AR_MODE_SHEET;if(office_demo(&t.data)){page_free(&model);model=t;barrier();dirty=0;document_path[0]=0;reset_selection();activate_document();message("Spreadsheet demo loaded.");}else{page_free(&t);message("Demo failed.");}}
   else if(page_demo(&model)){barrier();dirty=0;document_path[0]=0;reset_selection();activate_document();message("DTP demo loaded. Sheet edits update live page objects.");}else message("Demo failed: not enough memory.");
 }
 else if(a==2||(a>=21&&a<=24)){
   ArOfficeMode target=a==2?(has_doc?model.mode:AR_MODE_DTP):(ArOfficeMode)(a-20);
   if(page_new(&model,target)){barrier();dirty=0;document_path[0]=0;reset_selection();activate_document();message(target==AR_MODE_WORD?"New text document. Start typing.":target==AR_MODE_SHEET?"New spreadsheet. Select a cell and type a value or formula.":target==AR_MODE_VECTOR?"New vector artboard. Draw rectangles or ellipses.":"New blank document. Insert text, table, image or shape.");}else message("Cannot allocate new document.");
 }
 else if(a==3)picker_open(2);
 else if(a==6)quit=1;
 else if(a==7)picker_open(5);
 else if(a==8)picker_open(6);
 else if(a==9)picker_open(8);
}
static void action(int a){
 if(!commit())return;path_ui_reset();inline_edit=place_kind=placing=0;
 if(a==4){if(has_doc)save_current();return;}
 if(a==5){if(!has_doc||model.mode==AR_MODE_WORD)return;barrier();doc.chart_col=col;doc.chart_row=row;sheet_chart=1;dirty=1;message("Live chart bound to selected column and six rows.");return;}
 if(dirty){pending=a;menu.open=menu.hover=-1;message("Unsaved changes. Save, discard or cancel.");return;}
 execute_action(a);
}
static int history_action(int redo){int ok=redo?ar_history_redo(&history,&model):ar_history_undo(&history,&model);if(ok){node_drag=node_chosen=0;node_selection=(ArNodeSelection){0};if(ar_graphics_mode(model.mode))ar_dtp_selection_prune(&model,&arrange_selection);if(ar_graphics_mode(model.mode)&&(!page_frame_editable(&model,page_find(&model,selected))||(selected&&page_object_in_scope(&model,selected,arrange_selection.scope)!=selected)))selected=table_focus=inline_edit=link_from=0;dirty=1;message(redo?"Redo complete.":"Undo complete.");}else message(redo?"Nothing to redo.":"Nothing to undo (structural changes reset history).");return ok;}
static void key(unsigned long k){if(k&255)return;unsigned ch=(k>>8)&255,scan=(k>>16)&255,mods=(unsigned)_ksys1(66,3);int ctrl=!!(mods&12),shift=!!(mods&3);
 if(scan==1){editing=sheet_multi=0;pending=0;message("Cancelled.");return;}if(pending)pending=0;
 if(editing){if(scan==28||ch==13||scan==15){if(commit()){sheet_multi=0;move(scan==15?(shift?-1:1):0,scan==15?0:1);}}else if(scan==14||ch==8){if(length)input[--length]=0;}else if(ch>=32&&ch<=126&&!ctrl){if(reserve(length+2)){input[length++]=(char)ch;input[length]=0;}else message("Not enough memory.");}return;}
 if(ctrl&&scan==31){action(4);return;}if(scan==65||scan==66||(ctrl&&(scan==44||scan==21))){history_action(scan==66||scan==21);return;}
 if(model.mode==AR_MODE_SHEET&&ctrl){if(scan==46){sheet_cmd(1);return;}if(scan==47){sheet_cmd(2);return;}if(scan==32){sheet_cmd(4);return;}if(scan==19){sheet_cmd(5);return;}if(scan==34){tool_address[0]=0;pro_open(2);return;}if(scan==30){sheet_anchor_row=sheet_anchor_col=0;sheet_multi=1;row=0;col=0;for(size_t i=0;i<doc.sheet.count;i++){SheetCell *c=doc.sheet.cells+i;if(c->row>row)row=c->row;if(c->col>col)col=c->col;}visible();return;}if(scan==71){sheet_select(0,0,shift);return;}if(scan==79){uint32_t r=0,c=0;for(size_t i=0;i<doc.sheet.count;i++){if(doc.sheet.cells[i].row>r)r=doc.sheet.cells[i].row;if(doc.sheet.cells[i].col>c)c=doc.sheet.cells[i].col;}sheet_select(r,c,shift);return;}}
 if(scan==60||scan==28||ch==13){sheet_multi=0;begin(1);return;}
 if(scan==75||scan==77||scan==72||scan==80||scan==15||scan==73||scan==81){if(shift&&scan!=15&&model.mode==AR_MODE_SHEET){if(!sheet_multi){sheet_anchor_row=row;sheet_anchor_col=col;}sheet_multi=1;}else sheet_multi=0;
  if(scan==73||scan==81){unsigned n=ROWS?ROWS:1;if(scan==73)row=row>n?row-n:0;else row=row>SHEET_ROWS-1-n?SHEET_ROWS-1:row+n;visible();}
  else move(scan==75||(scan==15&&shift)?-1:scan==77||scan==15?1:0,scan==72?-1:scan==80?1:0);
 }else if(scan==83){if(model.mode==AR_MODE_SHEET)sheet_cmd(3);else if(change_cell(&model,&history,row,col,""))dirty=1;}else if(!ctrl&&ch>=32&&ch<=126&&begin(0)){sheet_multi=0;if(reserve(2)){input[0]=(char)ch;input[1]=0;length=1;}}}
static int mouse(void){if(TOO_SMALL)return 0;unsigned long pos=ui_pos,e=ui_event;int press=!!(e&(1UL<<8)),held=!!(e&1);int x=(int16_t)(pos>>16),y=(int16_t)pos;if(y<0)return 0;
 int grid=x>=GX&&x<GX+CW*(int)COLS&&y>=GY+RH&&y<GY+RH*((int)ROWS+1);
 if(!press){if(sheet_drag&&held&&grid){uint32_t nr=top+(unsigned)(y-GY-RH)/RH,nc=left+(unsigned)(x-GX)/CW;if(nr<SHEET_ROWS&&nc<SHEET_COLS&&(nr!=row||nc!=col)){sheet_select(nr,nc,1);return 1;}}if(!held)sheet_drag=0;return 0;}
 sheet_drag=0;
 if(y>=52&&y<78){if(x>=12&&x<76)action(1);else if(x>=81&&x<145)action(2);else if(x>=150&&x<214)action(3);else if(x>=219&&x<283)action(4);
 else if(model.mode==AR_MODE_DTP){if(x>=288&&x<400)action(5);else if(x>=417&&x<517&&commit()){page_mode=1;pending=0;message("Page view: select or add an object.");}else if(x>=525&&x<650)action(7);}
 else if(commit()){if(x>=288&&x<340)history_action(0);else if(x>=345&&x<397)history_action(1);else if(x>=403&&x<455)sheet_calc("SUM");else if(x>=460&&x<512)sheet_calc("AVERAGE");else if(x>=517&&x<569){sheet_multi=0;begin(1);}else if(x>=574&&x<643){if(!sheet_chart||ar_ws_visible(&office_sheet_ws,AR_WS_RIGHT))sheet_chart=!sheet_chart;ar_ws_show(&office_sheet_ws,AR_WS_RIGHT);}else if(x>=648&&x<714)picker_open(4);else if(x>=719&&x<795){
#ifdef ARD_LINUX_DATABASE
 office_db_toggle();
#else
 if(x<783)sheet_cmd(3);
#endif
}}return 1;}
 if(model.mode==AR_MODE_SHEET&&office_dock_hit(&office_sheet_ws,x)&&y>=94&&y<STATUS_Y)return sheet_panel_click(office_dock_hit_x(&office_sheet_ws,x),y);
 pending=0;if(y>=77&&y<105&&x>=8&&x<100&&model.mode==AR_MODE_SHEET){if(commit()){tool_address[0]=0;pro_open(2);}return 1;}
 #ifdef ARD_LINUX_TYPOGRAPHY
 if(model.mode==AR_MODE_SHEET&&y>=78&&y<104&&x>=CHART_X-184&&x<CHART_X-4){if(commit()){if(x<CHART_X-72)font_picker_open();else if(ar_type_available())word_size_open();else message("Point size needs Linux typography.");}return 1;}
#endif
 if(y>=77&&y<105&&x>=108&&x<CHART_X-12){if(!editing){sheet_multi=0;begin(1);}return 1;}if(grid&&commit()){uint32_t nr=top+(unsigned)(y-GY-RH)/RH,nc=left+(unsigned)(x-GX)/CW;if(nr<SHEET_ROWS&&nc<SHEET_COLS){sheet_select(nr,nc,model.mode==AR_MODE_SHEET&&!!(_ksys1(66,3)&3));sheet_drag=model.mode==AR_MODE_SHEET&&held;}return 1;}return 0;}
/* Page view uses the same event loop and spreadsheet instance. */
#include "page_ui.inc"
#include "word_ui.inc"
#include "office_pro.inc"
#include "ui_common.inc"
static void draw_active(void){unsigned long pos=_ksys1(SF_MOUSE_GET,SSF_WINDOW_POSITION);ar_tool_begin((int16_t)(pos>>16),(int16_t)pos,110,!picker_mode&&!tool_dialog&&!modal&&!pending&&menu.open<0&&!(_ksys1(SF_MOUSE_GET,2)&1));if(!has_doc)draw_home();else if(model.mode==AR_MODE_WORD||story_edit_id)draw_word();else if(page_mode)draw_page();else draw_sheet();}
int main(void){
#ifdef AR_HOST_TEST
 resource_profile=ar_resource_profile(getenv("ARDERIUS_RESOURCE_PROFILE"));
#endif
 ar_history_init(&history,ar_resource_history_budget(resource_profile,4u*1024u*1024u));page_init(&model);ui_initialize();mode_refresh();message("Choose a workspace or open an existing document.");_ksys2(66,1,0);_ksys1(SF_SET_EVENTS_MASK,0xC0000027UL);draw_active();while(!quit){unsigned long event=_ksys0(SF_WAIT_EVENT);int redraw=0;if(event==1)redraw=1;else if(event==2){unsigned long k=_ksys0(SF_GET_KEY);
#ifdef ARD_LINUX_DATABASE
if(office_db_dialog)office_db_dialog_key(k);else
#endif
if(office_drag_owner){if(((k>>16)&255)==1){ar_ws_drag_end(&office_dock_drag,office_drag_owner,1);office_drag_owner=NULL;message("Palette resize cancelled.");}}else if(picker_mode)picker_key(k);else if(tool_dialog)pro_key(k);else if(pending)confirm_key(k);else if(menu.open>=0||((k>>16)&255)==68){int cmd=0;ar_menu_key(&menu,(unsigned)((k>>16)&255),(unsigned)((k>>8)&255),enabled,&cmd);if(cmd)run_menu(cmd);}else if(!has_doc){if(((k>>16)&255)==1){pending=0;}}else if(model.mode==AR_MODE_WORD||story_edit_id)word_key(k);else if(page_mode)page_key(k);else key(k);redraw=1;}else if(event==3){if((_ksys0(SF_GET_BUTTON)>>8)==1){
#ifdef ARD_LINUX_DATABASE
 if(office_db_dialog)office_db_dialog=0;else
#endif
 if(picker_mode){picker_cancel();}else if(tool_dialog){tool_dialog=0;}else if(pending){confirm_cancel();}else if(modal){modal=0;message("Cancelled.");}else action(6);redraw=1;}}else if(event==6)redraw=ui_dispatch_mouse();if(redraw&&!quit)draw_active();} 
#ifdef ARD_LINUX_DATABASE
office_db_reset();
#endif
free(input);ar_sheet_clip_free(&sheet_clip);free_page_preview();word_reset();word_clip_free();ui_cleanup();barrier();page_free(&model);return 0;}
