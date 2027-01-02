#ifndef AR_TOOLBAR_H
#define AR_TOOLBAR_H

/* Native, resolution-independent pixel strokes. No external icon/font assets.
 * Shared across the IDE, document workspaces and media frontends. */
#include <string.h>
#include <stddef.h>
typedef void (*ArToolRect)(int,int,int,int,unsigned);
typedef void (*ArToolText)(int,int,unsigned,const char *,size_t);
typedef enum {
 AR_TI_NONE,AR_TI_NEW,AR_TI_OPEN,AR_TI_SAVE,AR_TI_UNDO,AR_TI_REDO,
 AR_TI_BUILD,AR_TI_PLAY,AR_TI_STOP,AR_TI_FIND,AR_TI_CUT,AR_TI_COPY,
 AR_TI_PASTE,AR_TI_BOLD,AR_TI_ITALIC,AR_TI_UNDER,AR_TI_LEFT,AR_TI_CENTER,
 AR_TI_RIGHT,AR_TI_JUSTIFY,AR_TI_PDF,AR_TI_CHART,AR_TI_TABLE,AR_TI_TEXT,
 AR_TI_IMAGE,AR_TI_RECT,AR_TI_ELLIPSE,AR_TI_DELETE,AR_TI_DB,AR_TI_AUDIO,
 AR_TI_VIDEO,AR_TI_MIDI,AR_TI_MIXER,AR_TI_PLUS,AR_TI_MINUS,AR_TI_EXPORT,
 AR_TI_BACK,AR_TI_NEXT,AR_TI_LOOP,AR_TI_SPLIT,AR_TI_COLOR,AR_TI_CHECK,
 AR_TI_FONT,AR_TI_SIZE,AR_TI_SELECT,AR_TI_SETTINGS,AR_TI_FLAG,AR_TI_HOME,
 AR_TI_EFFECT,AR_TI_SUM,AR_TI_AVG,AR_TI_FORMULA,AR_TI_LINE,AR_TI_CURVE,AR_TI_PEN,AR_TI_NODE
} ArToolIcon;
static inline void ar_t_line(ArToolRect r,int x,int y,int a,int b,int c,int d,unsigned color){
 int dx=c>a?c-a:a-c,sx=a<c?1:-1,dy=d>b?b-d:d-b,sy=b<d?1:-1,e=dx+dy;
 for(;;){r(x+a,y+b,1,1,color);if(a==c&&b==d)break;int q=2*e;if(q>=dy){e+=dy;a+=sx;}if(q<=dx){e+=dx;b+=sy;}}
}
static inline void ar_tool_icon(ArToolRect r,int x,int y,ArToolIcon id,unsigned c){
 #define R(a,b,w,h) r(x+(a),y+(b),(w),(h),c)
 #define L(a,b,d,e) ar_t_line(r,x,y,a,b,d,e,c)
 #define BOX(a,b,w,h) R(a,b,w,1);R(a,(b)+(h)-1,w,1);R(a,b,1,h);R((a)+(w)-1,b,1,h)
 switch(id){
 case AR_TI_NEW: BOX(3,1,10,14);R(5,5,6,1);R(5,8,6,1);R(5,11,5,1);break;
 case AR_TI_OPEN: R(1,4,5,2);BOX(1,5,14,9);L(1,13,4,7);R(4,7,10,1);break;
 case AR_TI_SAVE: BOX(2,1,12,14);BOX(5,2,6,4);BOX(4,9,8,5);break;
 case AR_TI_UNDO:case AR_TI_REDO:{int k=id==AR_TI_UNDO?1:-1,o=k==1?0:15;L(o+k*1,6,o+k*5,2);L(o+k*1,6,o+k*5,10);L(o+k*1,6,o+k*10,6);L(o+k*10,6,o+k*14,10);L(o+k*14,10,o+k*10,14);break;}
 case AR_TI_BUILD: L(2,13,11,4);L(3,14,12,5);R(8,1,6,4);R(10,5,4,2);break;
 case AR_TI_PLAY: for(int i=0;i<10;i++)R(3+i,2+i/2,1,12-i);break;
 case AR_TI_STOP: R(3,3,10,10);break;
 case AR_TI_FIND: BOX(2,1,10,10);L(11,10,15,14);L(10,11,14,15);break;
 case AR_TI_CUT: BOX(1,11,5,4);BOX(10,11,5,4);L(3,11,13,1);L(12,11,3,1);break;
 case AR_TI_COPY: BOX(2,1,9,11);BOX(6,5,9,10);break;
 case AR_TI_PASTE: BOX(3,3,11,12);BOX(6,1,5,4);R(5,8,7,1);R(5,11,7,1);break;
 case AR_TI_BOLD: R(3,2,2,12);R(5,2,6,2);R(11,4,2,3);R(5,7,6,2);R(11,9,2,3);R(5,12,6,2);break;
 case AR_TI_ITALIC: R(6,2,8,1);L(10,3,5,12);L(11,3,6,12);R(2,13,8,1);break;
 case AR_TI_UNDER: R(3,2,2,9);R(11,2,2,9);R(5,10,6,2);R(2,14,12,1);break;
 case AR_TI_LEFT:case AR_TI_CENTER:case AR_TI_RIGHT:case AR_TI_JUSTIFY:
  for(int i=0;i<4;i++){int w=i%2&&id!=AR_TI_JUSTIFY?8:14, a=id==AR_TI_CENTER?(16-w)/2:id==AR_TI_RIGHT?15-w:1;R(a,2+i*4,w,1);}break;
 case AR_TI_PDF: BOX(3,1,10,14);L(5,10,8,4);L(8,4,11,11);R(5,10,7,1);break;
 case AR_TI_CHART: L(1,1,1,14);R(1,14,14,1);R(3,8,3,6);R(7,4,3,10);R(11,6,3,8);break;
 case AR_TI_TABLE: BOX(1,2,14,12);R(1,6,14,1);R(1,10,14,1);R(5,2,1,12);R(10,2,1,12);break;
 case AR_TI_TEXT:case AR_TI_FONT: L(2,13,7,2);L(7,2,13,13);R(4,9,7,1);break;
 case AR_TI_SIZE: L(1,13,6,3);L(6,3,10,13);R(3,9,6,1);L(11,6,14,2);L(14,2,15,6);break;
 case AR_TI_IMAGE: BOX(1,2,14,12);R(10,4,3,3);L(2,12,6,7);L(6,7,10,12);L(10,12,12,9);L(12,9,14,12);break;
 case AR_TI_PEN: L(2,14,5,6);L(5,6,12,1);L(12,1,15,4);L(15,4,9,11);L(9,11,2,14);L(2,14,8,8);R(7,7,3,3);break;
 case AR_TI_NODE: L(2,13,7,6);L(7,6,14,4);BOX(0,11,4,4);BOX(5,4,4,4);BOX(12,2,4,4);break;
 case AR_TI_LINE: L(2,13,13,2);R(1,12,3,3);R(12,1,3,3);break;
 case AR_TI_CURVE: L(1,13,4,12);L(4,12,7,8);L(7,8,10,3);L(10,3,14,2);R(0,12,3,3);R(13,1,3,3);break;
 case AR_TI_RECT: BOX(2,3,12,10);break;
 case AR_TI_ELLIPSE: R(5,2,6,1);R(5,13,6,1);R(2,5,1,6);R(13,5,1,6);L(2,5,5,2);L(10,2,13,5);L(2,10,5,13);L(10,13,13,10);break;
 case AR_TI_DELETE: R(2,3,12,2);R(6,1,4,1);BOX(4,5,8,10);R(7,7,1,6);R(9,7,1,6);break;
 case AR_TI_DB: R(4,1,8,1);R(2,3,12,1);R(2,3,1,10);R(13,3,1,10);R(3,7,10,1);R(3,11,10,1);R(4,14,8,1);break;
 case AR_TI_AUDIO: for(int i=0;i<7;i++){int h=(i==3?13:i%2?8:4);R(1+2*i,(16-h)/2,1,h);}break;
 case AR_TI_VIDEO: BOX(1,3,11,10);L(12,6,15,3);L(15,3,15,13);L(15,13,12,10);break;
 case AR_TI_MIDI: R(6,2,2,10);R(7,2,7,3);R(12,4,2,6);R(2,10,6,4);R(8,9,6,4);break;
 case AR_TI_MIXER: for(int i=0;i<3;i++){int a=3+i*5,b=3+(i*5)%8;R(a,1,1,14);R(a-2,b,5,3);}break;
 case AR_TI_PLUS: R(7,2,2,12);R(2,7,12,2);break;
 case AR_TI_MINUS: R(2,7,12,2);break;
 case AR_TI_EXPORT: R(1,11,14,1);R(1,8,1,5);R(14,8,1,5);R(7,1,2,9);L(4,4,8,0);L(8,0,12,4);break;
 case AR_TI_BACK:case AR_TI_NEXT:{int k=id==AR_TI_BACK?1:-1,o=k==1?0:15;L(o+k*3,8,o+k*10,1);L(o+k*3,8,o+k*10,14);break;}
 case AR_TI_LOOP: BOX(2,3,12,10);L(9,1,13,3);L(9,5,13,3);L(6,11,2,13);L(6,15,2,13);break;
 case AR_TI_SPLIT: R(1,5,5,6);R(10,5,5,6);for(int i=1;i<15;i+=3)R(7,i,1,2);break;
 case AR_TI_COLOR: BOX(2,2,12,12);R(4,4,8,4);R(4,10,8,2);break;
 case AR_TI_CHECK: L(2,8,6,12);L(6,12,14,3);L(2,9,6,13);L(6,13,14,4);break;
 case AR_TI_SELECT: for(int i=1;i<15;i+=4){R(i,1,2,1);R(i,14,2,1);R(1,i,1,2);R(14,i,1,2);}break;
 case AR_TI_SETTINGS: BOX(4,4,8,8);R(7,1,2,3);R(7,12,2,3);R(1,7,3,2);R(12,7,3,2);break;
 case AR_TI_FLAG: R(2,1,1,14);BOX(3,2,10,7);break;
 case AR_TI_HOME: L(1,7,8,1);L(8,1,15,7);BOX(3,7,10,7);R(7,10,2,4);break;
 case AR_TI_EFFECT: L(8,1,8,14);L(1,8,14,8);L(3,3,13,13);L(3,13,13,3);break;
 case AR_TI_SUM: R(2,2,12,1);L(2,2,9,8);L(9,8,2,14);R(2,14,12,1);break;
 case AR_TI_AVG: L(1,13,7,2);L(7,2,13,13);R(4,8,7,1);R(1,1,14,1);break;
 case AR_TI_FORMULA: L(4,14,8,2);R(6,2,6,1);R(2,7,9,1);L(10,9,15,14);L(15,9,10,14);break;
 default:break;
 }
 #undef R
 #undef L
 #undef BOX
}
/* Exact action names, not prefix matching (so B is never confused with Back). */
typedef struct {const char *label;ArToolIcon icon;} ArToolName;
static inline ArToolIcon ar_tool_name(const char *s){
 static const ArToolName names[]={
 {"New",AR_TI_NEW},{"Open",AR_TI_OPEN},{"Save",AR_TI_SAVE},{"Save project",AR_TI_SAVE},
 {"Undo",AR_TI_UNDO},{"Redo",AR_TI_REDO},{"Undo FX",AR_TI_UNDO},{"Build",AR_TI_BUILD},
 {"Run",AR_TI_PLAY},{"Play",AR_TI_PLAY},{"Preview",AR_TI_PLAY},{"Stop",AR_TI_STOP},
 {"Find",AR_TI_FIND},{"Replace",AR_TI_FIND},{"Cut",AR_TI_CUT},{"Copy",AR_TI_COPY},{"Paste",AR_TI_PASTE},
 {"Bold",AR_TI_BOLD},{"Italic",AR_TI_ITALIC},{"Underline",AR_TI_UNDER},{"L",AR_TI_LEFT},{"C",AR_TI_CENTER},{"R",AR_TI_RIGHT},
 {"Justify",AR_TI_JUSTIFY},{"PDF",AR_TI_PDF},{"PDF out",AR_TI_PDF},{"Export PDF",AR_TI_PDF},
 {"Chart",AR_TI_CHART},{"Chart+",AR_TI_CHART},{"Bind chart",AR_TI_CHART},{"Sheet",AR_TI_TABLE},{"Table+",AR_TI_TABLE},
 {"Text+",AR_TI_TEXT},{"Image+",AR_TI_IMAGE},{"Rect+",AR_TI_RECT},{"Ellipse+",AR_TI_ELLIPSE},
 {"Delete",AR_TI_DELETE},{"Del",AR_TI_DELETE},{"Clear",AR_TI_DELETE},{"Clear FX",AR_TI_DELETE},{"Database",AR_TI_DB},
 {"Audio/DAW",AR_TI_AUDIO},{"Audio",AR_TI_AUDIO},{"Audio+",AR_TI_AUDIO},{"Video Maker",AR_TI_VIDEO},{"Video+",AR_TI_VIDEO},
 {"MIDI / Piano",AR_TI_MIDI},{"MIDI",AR_TI_MIDI},{"MIDI in",AR_TI_MIDI},{"Piano",AR_TI_MIDI},{"Mixer",AR_TI_MIXER},
 {"Media Kit",AR_TI_SETTINGS},{"Zoom+",AR_TI_PLUS},{"Zoom-",AR_TI_MINUS},{"A+",AR_TI_PLUS},{"A-",AR_TI_MINUS},
 {"SVG out",AR_TI_EXPORT},{"WAV out",AR_TI_EXPORT},{"AVI out",AR_TI_EXPORT},{"MIDI out",AR_TI_EXPORT},{"Export",AR_TI_EXPORT},{"Export WAV",AR_TI_EXPORT},{"Export src",AR_TI_EXPORT},
 {"Back",AR_TI_BACK},{"Layout",AR_TI_BACK},{"Page view",AR_TI_BACK},{"Prev",AR_TI_BACK},{"Prev < ",AR_TI_BACK},{"Next",AR_TI_NEXT},{"Next >",AR_TI_NEXT},
 {"Left",AR_TI_BACK},{"Right",AR_TI_NEXT},{"Go start",AR_TI_BACK},{"Go end",AR_TI_NEXT},{"Loop",AR_TI_LOOP},{"Split",AR_TI_SPLIT},
 {"Text color",AR_TI_COLOR},{"Select all",AR_TI_SELECT},{"All",AR_TI_SELECT},{"Mark A",AR_TI_FLAG},{"Mark B",AR_TI_FLAG},
 {"Home",AR_TI_HOME},{"Demo",AR_TI_NEW},{"Sum",AR_TI_SUM},{"Avg",AR_TI_AVG},{"fx Edit",AR_TI_FORMULA},{"Import .ars",AR_TI_OPEN},
 {"DAW tools",AR_TI_SETTINGS},{"Hide tools",AR_TI_SETTINGS},{"Open editor",AR_TI_MIDI},{"Arrangement",AR_TI_TABLE},
 {"Copy part",AR_TI_COPY},{"Delete part",AR_TI_DELETE},{"Import audio",AR_TI_AUDIO},{"Play / Stop",AR_TI_PLAY},
 {"All pitch +1",AR_TI_PLUS},{"All pitch -1",AR_TI_MINUS},{"All velocity+",AR_TI_PLUS},{"All velocity-",AR_TI_MINUS},
 {"Add part",AR_TI_PLUS},{"Arrange",AR_TI_TABLE},{"Quantize",AR_TI_CHECK},{"Length",AR_TI_SIZE},{"Gray",AR_TI_EFFECT},{"Bright",AR_TI_EFFECT},{"Bright+",AR_TI_EFFECT},{"Contrast",AR_TI_EFFECT},{"Invert",AR_TI_EFFECT},{"Flip X",AR_TI_EFFECT},
 {"Benchmark",AR_TI_SETTINGS},{"Run benchmark",AR_TI_SETTINGS},{"Back to mixer",AR_TI_BACK},{"Back to MIDI",AR_TI_BACK},{"Rescan",AR_TI_LOOP}
 };
 for(size_t i=0;i<sizeof names/sizeof *names;i++)if(!strcmp(s,names[i].label))return names[i].icon;
 return AR_TI_NONE;
}
typedef struct {int x,y,limit,active,tipx,tipy;const char *tip;} ArToolHover;
static ArToolHover ar_tool_hover;
static inline void ar_tool_begin(int x,int y,int limit,int enabled){ar_tool_hover=(ArToolHover){.x=x,.y=y,.limit=limit,.active=enabled};}
static inline void ar_tool_remember(int x,int y,int w,int h,const char *s){
 if(ar_tool_hover.active&&y<ar_tool_hover.limit&&s&&*s&&ar_tool_hover.x>=x&&ar_tool_hover.x<x+w&&ar_tool_hover.y>=y&&ar_tool_hover.y<y+h){
  ar_tool_hover.tip=s;ar_tool_hover.tipx=x;ar_tool_hover.tipy=y+h+2;
 }
}
static inline void ar_tool_tip(ArToolRect r,ArToolText t,int width){
 if(!ar_tool_hover.tip)return;size_t n=strlen(ar_tool_hover.tip);int w=(int)n*8+14,x=ar_tool_hover.tipx,y=ar_tool_hover.tipy;if(x+w>width-4)x=width-w-4;if(x<0)x=0;
 r(x,y,w,22,0x273B43);r(x+1,y+1,w-2,20,0xFFFBE9);t(x+7,y+4,0x273B43,ar_tool_hover.tip,n);
}
static inline void ar_tool_button(ArToolRect r,ArToolText t,int x,int y,int w,int h,const char *s,ArToolIcon id,int active){
 unsigned ink=active<0?0x9CA9AC:active?0xFFFFFF:0x273B43,bg=active<0?0xEDF1F3:active?0x227C78:0xFAFCFC,edge=active>0?0x176662:0xBAC9CE;
 ar_tool_remember(x,y,w,h,s);
 if(w<8||h<16)return;
 r(x,y,w,h,bg);r(x,y,w,1,edge);r(x,y+h-1,w,1,edge);r(x,y,1,h,edge);r(x+w-1,y,1,h,edge);
 size_t n=strlen(s);int iy=y+(h-16)/2,ty=y+(h-14)/2;
 if(id!=AR_TI_NONE&&w>=22){
  if(n&&w>=(int)n*8+26){ar_tool_icon(r,x+5,iy,id,ink);t(x+24,ty,ink,s,n);}
  else ar_tool_icon(r,x+(w-16)/2,iy,id,ink);
 }else {size_t cap=(size_t)(w-8)/8;if(n>cap)n=cap;if(n)t(x+(w-(int)n*8)/2,ty,ink,s,n);}
}
static inline void ar_tool_field(ArToolRect r,ArToolText t,int x,int y,int w,int h,const char *s,int on){
 unsigned c=0x273B43;r(x,y,w,h,on?0xDCF1E9:0xFFFFFF);r(x,y,w,1,0x9CAFB5);r(x,y+h-1,w,1,0x9CAFB5);r(x,y,1,h,0x9CAFB5);r(x+w-1,y,1,h,0x9CAFB5);
 size_t n=strlen(s),cap=(size_t)(w>22?w-22:0)/8;if(n>cap)n=cap;
 if(n)t(x+5,y+(h-14)/2,c,s,n);int k=x+w-12,yy=y+h/2-2;ar_t_line(r,k,yy,0,0,4,4,c);ar_t_line(r,k,yy,4,4,8,0,c);
}
/* Fixed-grid interface typography. Document formatting uses the separate
 * rich-text font catalogue. Presets are bounded to avoid clipped controls. */
typedef struct {unsigned family,point,open;} ArToolDisplay;
static const char *const ar_display_families[]={"Monospace","Sans","Serif"};
static const char *const ar_display_short[]={"Mono","Sans","Serif"};
static const unsigned ar_display_points[]={8,9,10,11};
static inline void ar_display_fields(ArToolRect r,ArToolText t,const ArToolDisplay *d,int x,int y,int h){
 char pt[8];unsigned v=ar_display_points[d->point];pt[0]=(char)(v>=10?'1':'0'+v);pt[1]=(char)(v>=10?'0'+v-10:0);pt[v>=10?2:1]=0;
 ar_tool_field(r,t,x,y,72,h,ar_display_short[d->family],d->open==1);
 ar_tool_field(r,t,x+76,y,44,h,pt,d->open==2);
}
static inline void ar_display_popup(ArToolRect r,ArToolText t,const ArToolDisplay *d,int x,int y,int h){
 if(!d->open)return;int xx=d->open==1?x:x+76,ww=d->open==1?120:44,hh=22;
 for(unsigned i=0;i<(d->open==1?3u:4u);i++){const char *label;char pt[8];if(d->open==1)label=ar_display_families[i];else{unsigned v=ar_display_points[i];pt[0]=(char)(v>=10?'1':'0'+v);pt[1]=(char)(v>=10?'0'+v-10:0);pt[v>=10?2:1]=0;label=pt;}ar_tool_button(r,t,xx,y+h+(int)i*hh,ww,hh,label,AR_TI_NONE,d->open==1?i==d->family:i==d->point);}
}
/* Return 2 for a changed setting, 1 for a consumed click, or 0 for other controls. */
static inline int ar_display_click(ArToolDisplay *d,int x,int y,int h,int mx,int my,int press){
 if(!press)return 0;
 if(d->open){int field=d->open==1?x:x+76,ww=d->open==1?120:44,count=d->open==1?3:4;
  if(mx>=field&&mx<field+ww&&my>=y+h&&my<y+h+count*22){unsigned i=(unsigned)(my-y-h)/22;if(d->open==1)d->family=i;else d->point=i;d->open=0;return 2;}d->open=0;return 1;}
 if(my>=y&&my<y+h&&mx>=x&&mx<x+120){if(mx<x+72)d->open=1;else if(mx>=x+76)d->open=2;return 1;}return 0;
}
#endif
