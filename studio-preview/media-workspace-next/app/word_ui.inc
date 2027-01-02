/* A word-processing surface, not the DTP frame editor. Shared story and document history. */
static ArStory word_legacy_lines;
#ifdef ARD_LINUX_TYPOGRAPHY
static ArTypeLayout word_type;
static int word_shaped;
static double word_zoom=1.;
#define word_lines (*(word_shaped?&word_type.story:&word_legacy_lines))
#else
#define word_lines word_legacy_lines
#endif
static size_t word_cursor,word_anchor,word_top;
static int word_selecting,word_drag;
#ifdef ARD_LINUX_TYPOGRAPHY
static char *word_pending_font;
static unsigned word_pending_size;
static void word_font_clear(void){free(word_pending_font);word_pending_font=NULL;}
#endif
static int word_x,word_y,word_width,word_height,word_cw,word_lh,word_paper_x,word_paper_w,word_paper_y,word_paper_h;
static ArRect word_area;
static void word_rect(int x,int y,int w,int h,unsigned c){ArRect r;if(ar_intersect((ArRect){x,y,w,h},word_area,&r))rect(r.x,r.y,r.w,r.h,c);}
static char *word_clip;
static ArRich word_clip_rich;
static void word_clip_free(void){free(word_clip);word_clip=NULL;ar_rich_free(&word_clip_rich);}
static unsigned word_rows;
static Frame *word_target(void){if(story_edit_id){Frame *f=page_find(&model,story_edit_id);Frame *root=f&&f->kind==F_TEXT?page_find(&model,f->text_root):NULL;return page_frame_editable(&model,f)&&page_frame_editable(&model,root)?root:NULL;}return page_word(&model);}
static void word_reset(void){word_cursor=word_anchor=word_top=0;word_selecting=word_drag=0;ar_story_free(&word_legacy_lines);
#ifdef ARD_LINUX_TYPOGRAPHY
 ar_type_free(&word_type);word_shaped=0;word_font_clear();word_pending_size=0;
#endif
}
#ifdef ARD_LINUX_TYPOGRAPHY
static void story_edit_begin(uint32_t id){word_reset();story_edit_id=id;inline_edit=0;mode_refresh();message("Story editor: select text and apply formatting. Esc returns to layout.");}
#endif
static void story_edit_end(void){story_edit_id=0;word_reset();mode_refresh();message("Page layout: story changes retained.");}
static int word_layout(void){
 Frame *f=word_target();if(!f)return 0;
 ArPaperGeometry g;if(!page_paper_geometry(model.mode,model.layout,&g))return 0;
 int area=win_w-(office_right(&office_word_ws)?office_right(&office_word_ws):10),target=g.w,margin=(int)model.layout.word_margin;word_area=(ArRect){10,112,area-20,STATUS_Y-129};
 if(target<=2*margin+8)margin=(target-24)/2;
 word_cw=(int)(AR_GLYPH_W*f->style.scale);word_lh=(int)(AR_GLYPH_H*f->style.scale)+5;
 const char *s=page_text(&model,f);size_t n=strlen(s);if(word_cursor>n)word_cursor=n;if(word_anchor>n)word_anchor=n;
 #ifdef ARD_LINUX_TYPOGRAPHY
 word_shaped=ar_type_build_rich(&word_type,s,0,target-2*margin,f->style,4,&f->rich,g.point_scale);
 if(word_shaped){
  ArViewport v;int py=0;ar_viewport_zoom(&v,word_area,target,g.h,word_view_zoom,&word_pan_x,&py);
  word_zoom=(double)v.screen.w/target;view_percent=(int)lround(word_zoom*100);
  word_paper_x=v.screen.x;word_paper_w=v.screen.w;word_paper_y=v.screen.y;word_paper_h=v.screen.h;
  word_x=word_paper_x+(int)lround(margin*word_zoom);word_width=(int)lround(word_type.width*word_zoom);
  word_y=word_paper_y+(int)lround(margin*word_zoom);word_height=word_area.y+word_area.h-word_y;
  int inner=(int)lround((g.h-2*margin)*word_zoom);if(word_height>inner)word_height=inner;if(word_height<1)word_height=1;
  word_lh=(int)ceil(word_type.height*word_zoom);if(word_lh<1)word_lh=1;
 }else ar_type_free(&word_type);
 if(!word_shaped)
#endif
 {
  /* Basic bitmap fallback keeps its native font grid; full zoom needs Pango. */
  word_paper_w=area-24;if(word_paper_w>target)word_paper_w=target;word_paper_x=(area-word_paper_w)/2;
  word_paper_y=word_area.y;word_paper_h=word_area.h;word_x=word_paper_x+margin;word_width=word_paper_w-2*margin;
  word_y=122;word_height=STATUS_Y-word_y-22;view_percent=word_paper_w*100/target;
  if(!ar_story_build(&word_legacy_lines,s,(unsigned)(word_width/word_cw>0?word_width/word_cw:1)))return 0;
 }
 word_rows=(unsigned)(word_height/word_lh);if(!word_rows)word_rows=1;
 size_t line=ar_story_line_at(&word_lines,word_cursor);
 if(word_top>line)word_top=line;
#ifdef ARD_LINUX_TYPOGRAPHY
 if(word_shaped){int h=(int)floor(word_height/word_zoom);while(word_top<line&&ar_type_line_y(&word_type,word_top,line)+ar_type_line_height(&word_type,line)>h)word_top++;size_t fit=ar_type_fit(&word_type,word_top,h);word_rows=(unsigned)(fit?fit:1);return 1;}
#endif
 if(line-word_top>=word_rows)word_top=line-word_rows+1;return 1;
}
static size_t word_lo(void){return word_selecting&&word_anchor<word_cursor?word_anchor:word_cursor;}
static size_t word_hi(void){return word_selecting&&word_anchor>word_cursor?word_anchor:word_cursor;}
#ifdef ARD_LINUX_TYPOGRAPHY
typedef struct {int y,h;} WordSelection;
static void word_selection_range(void *v,int x,int width){WordSelection *r=v;int left=(int)floor(x*word_zoom),right=(int)ceil((x+width)*word_zoom);word_rect(word_x+left,r->y,right-left,r->h,SELECT);}
#endif
static int word_origin(const Frame *f,ArStoryLine l){int used=(int)(l.end-l.start)*word_cw;return word_x+(f->style.align==AR_TEXT_CENTER?(word_width-used)/2:f->style.align==AR_TEXT_RIGHT?word_width-used:0);}
static void word_move(size_t pos,int extend){
#ifdef ARD_LINUX_TYPOGRAPHY
 if(pos!=word_cursor||extend){word_font_clear();word_pending_size=0;}
#endif
if(extend){if(!word_selecting)word_anchor=word_cursor;word_selecting=1;}else word_selecting=0;word_cursor=pos;}
static int word_replace(size_t a,size_t b,const char *s,size_t n){Frame *f=word_target();if(!f||b<a)return 0;int ok;
#ifdef ARD_LINUX_TYPOGRAPHY
 if(n&&(word_pending_font||word_pending_size)){ArRich r={0};ArFormat q={0};int good=ar_rich_clone(&r,&f->rich)&&ar_rich_splice(&r,a,b-a,n);if(word_pending_font){q.mask|=AR_R_FONT;good=good&&ar_rich_font_intern(&r,word_pending_font,&q.font);}if(word_pending_size){q.mask|=AR_R_SIZE;q.size=word_pending_size;}ok=good&&ar_rich_apply(&r,a,a+n,q,0)&&change_text_with_rich(&model,&history,f->id,a,b-a,s,n,&r);ar_rich_free(&r);if(ok){word_font_clear();word_pending_size=0;}}else
#endif
 ok=change_text_range(&model,&history,f->id,a,b-a,s,n);if(!ok){message("Text update failed.");return 0;}word_cursor=a+n;word_selecting=0;dirty=1;return 1;}
static void word_undo(int redo){
#ifdef ARD_LINUX_TYPOGRAPHY
 word_font_clear();word_pending_size=0;
#endif
 history_action(redo);word_selecting=0;if(story_edit_id&&!word_target())story_edit_end();}
static void word_legacy_style(int op){Frame *f=word_target();if(!f)return;ArTextStyle before=f->style;if(op==1)f->style.bold^=1;else if(op==2&&f->style.scale>1)f->style.scale--;else if(op==3&&f->style.scale<AR_STYLE_MAX_SCALE)f->style.scale++;else if(op==4)f->style.align=(f->style.align+1)%3;else if(op>=10&&op<=12)f->style.align=(unsigned)(op-10);else if(op==5){unsigned colors[]={INK,0x285F99,0x267D61,WARN};unsigned i=0;while(i<4&&colors[i]!=f->style.color)i++;f->style.color=colors[(i+1)%4];}record_style(&history,f,before);if(memcmp(&before,&f->style,sizeof before))dirty=1;}

#ifdef ARD_LINUX_TYPOGRAPHY
static ArFormat word_effective(Frame *f,size_t pos){
 size_t n=strlen(frame_text(f));if(pos==n&&pos)pos--;ArFormat q=ar_rich_at(&f->rich,pos);
 if(!(q.mask&AR_R_BOLD))q.bold=f->style.bold;if(!(q.mask&AR_R_SIZE)){ArPaperGeometry g;page_paper_geometry(model.mode,model.layout,&g);q.size=(unsigned)lround(13.*f->style.scale/g.point_scale);}
 if(!(q.mask&AR_R_COLOR))q.color=f->style.color;if(!(q.mask&AR_R_ALIGN))q.align=f->style.align;
 return q;
}
#endif
#ifdef ARD_LINUX_TYPOGRAPHY
static const char *word_current_font(void){if(model.mode==AR_MODE_SHEET&&!story_edit_id){ArSheetFont sf=page_sheet_font(&model,row,col);return sf.font?sf.font:"Sans";}Frame *f=word_target();if(word_pending_font)return word_pending_font;if(f){ArFormat q=word_effective(f,word_lo());if(q.mask&AR_R_FONT){const char *name=ar_rich_font_name(&f->rich,q.font);if(name)return name;}}const char *name=getenv("ARDERIUS_TEXT_FONT");return name&&*name?name:"Sans";}
static void word_apply_font(const char *name){
 if(model.mode==AR_MODE_SHEET&&!story_edit_id){ArCellRange a=sheet_range();ArSheetStyle q={.r0=a.r0,.r1=a.r1,.c0=a.c0,.c1=a.c1};if(!name||strlen(name)>=sizeof q.font||!ar_font_name_valid(name))return;strcpy(q.font,name);if(change_sheet_style(&model,&history,q)){dirty=1;message("Font applied to selected cells. Undo available.");}else message("Cell font update failed.");return;}
 Frame *f=word_target();if(!f||!ar_font_name_valid(name))return;size_t a=word_lo(),b=word_hi(),len=strlen(frame_text(f));if(a>len)a=len;if(b>len)b=len;if(a==b)ar_paragraph_range(frame_text(f),&a,&b);
 if(a==b){char *copy=malloc(strlen(name)+1);if(!copy){message("Not enough memory.");return;}strcpy(copy,name);word_font_clear();word_pending_font=copy;message("Font selected for next text.");return;}
 if(change_font(&model,&history,f->id,a,b,name)){word_font_clear();dirty=1;message("Font applied. Undo available.");}else message("Font update failed; document unchanged.");
}
#endif
#ifdef ARD_LINUX_TYPOGRAPHY
static unsigned word_current_size(void){if(model.mode==AR_MODE_SHEET&&!story_edit_id){ArSheetFont sf=page_sheet_font(&model,row,col);return sf.point?sf.point:13;}Frame *f=word_target();return word_pending_size?word_pending_size:f?word_effective(f,word_lo()).size:14;}
static void word_apply_size(unsigned size){
 if(model.mode==AR_MODE_SHEET&&!story_edit_id){if(size>=6&&size<=24){ArCellRange a=sheet_range();ArSheetStyle q={.r0=a.r0,.r1=a.r1,.c0=a.c0,.c1=a.c1,.point=size};if(change_sheet_style(&model,&history,q)){dirty=1;message("Point size applied to selected cells. Undo available.");}else message("Cell point size update failed.");}else message("Spreadsheet supports 6 to 24 pt.");return;}
 Frame *f=word_target();if(!f||size<4||size>144)return;size_t a=word_lo(),b=word_hi(),len=strlen(frame_text(f));if(a>len)a=len;if(b>len)b=len;
 if(a==b)ar_paragraph_range(frame_text(f),&a,&b);
 if(a==b){word_pending_size=size;message("Point size selected for next text.");return;}
 if(change_format(&model,&history,f->id,a,b,(ArFormat){.mask=AR_R_SIZE,.size=size},0)){word_pending_size=0;dirty=1;message("Point size applied. Undo available.");}else message("Point size update failed.");
}
#endif
static void word_preset(ArParagraphPreset preset){
#ifdef ARD_LINUX_TYPOGRAPHY
 Frame *f=word_target();if(f&&ar_type_available()&&change_paragraph_preset(&model,&history,f->id,word_lo(),word_hi(),preset)){
  word_font_clear();word_pending_size=0;dirty=1;message("Paragraph style applied. Undo available.");return;
 }
#else
 (void)preset;
#endif
 message("Style unavailable: select a nonempty paragraph and use native typography.");
}
static void word_style(int op){
 Frame *f=word_target();if(!f)return;
 if(op==36||op==37){word_preset(op==36?AR_P_HEADING1:AR_P_BODY);return;}
#ifdef ARD_LINUX_TYPOGRAPHY
 if(ar_type_available()){
  if(op>=20&&op<=25){word_apply_font(ar_rich_font_name(&f->rich,(unsigned)(op-20)));return;}
  if(op==26){word_font_clear();word_pending_size=0;}
  size_t a=word_lo(),b=word_hi(),len=strlen(frame_text(f));if(a>len)a=len;if(b>len)b=len;
  int para=op==4||(op>=10&&op<=13)||(op>=30&&op<=35);
  if(para||a==b)ar_paragraph_range(frame_text(f),&a,&b);
  if(a==b){if(op==1||op==2||op==3||op==4||op==5||(op>=10&&op<=12)){word_legacy_style(op);return;}message("Type text first, then apply formatting.");return;}
  ArFormat q=word_effective(f,a),patch={0};unsigned clear=0;
  if(op==1){patch.mask=AR_R_BOLD;patch.bold=!q.bold;}
  else if(op==2||op==3){patch.mask=AR_R_SIZE;int pt=(int)q.size+(op==2?-2:2);patch.size=pt<4?4:pt>144?144:(unsigned)pt;}
  else if(op==4|| (op>=10&&op<=13)){patch.mask=AR_R_ALIGN;patch.align=op==4?(q.align+1)%4:(unsigned)(op-10);}
  else if(op==5){unsigned colors[]={INK,0x285F99,0x267D61,WARN};unsigned i=0;while(i<4&&colors[i]!=q.color)i++;patch.mask=AR_R_COLOR;patch.color=colors[(i+1)%4];}
  else if(op==6){patch.mask=AR_R_ITALIC;patch.italic=!q.italic;}
  else if(op==7){patch.mask=AR_R_UNDER;patch.under=!q.under;}
  else if(op>=20&&op<=25){patch.mask=AR_R_FONT;patch.font=(unsigned)(op-20);}
  else if(op==26)clear=AR_R_CHAR;
  else if(op==30||op==31){patch.mask=AR_R_INDENT;int n=(int)q.indent+(op==30?-6:6);patch.indent=n<0?0:n>120?120:(unsigned)n;}
  else if(op==32||op==33){patch.mask=AR_R_SPACE;int n=(int)q.space+(op==32?-3:3);patch.space=n<0?0:n>48?48:(unsigned)n;}
  else if(op==34||op==35){patch.mask=AR_R_AFTER;int n=(int)q.after+(op==34?-6:6);patch.after=n<0?0:n>72?72:(unsigned)n;}
  else if(op==38){ar_paragraph_range(frame_text(f),&a,&b);clear=AR_R_PARA;}
  else return;
  if(change_format(&model,&history,f->id,a,b,patch,clear)){dirty=1;message(para||word_lo()==word_hi()?"Paragraph formatting applied. Undo available.":"Selection formatted. Undo available.");}
  else message("Formatting failed; document unchanged.");return;
 }
#else
 (void)op;
#endif
 if(op<=5||(op>=10&&op<=12))word_legacy_style(op);else message("Advanced formatting needs Pango and Cairo.");
}
static void word_all(void){Frame *f=word_target();if(f){word_anchor=0;word_cursor=strlen(page_text(&model,f));word_selecting=1;}}
static void word_clip_action(int op){
 Frame *f=word_target();if(!f)return;size_t a=word_lo(),b=word_hi(),len=strlen(frame_text(f));if(a>len)a=len;if(b>len)b=len;if(op==3){
  if(!word_clip){message("Clipboard is empty.");return;}size_t n=strlen(word_clip);
  if(!word_clip_rich.count){word_replace(a,b,word_clip,n);return;}
  ArRich rich={0};int ok=ar_rich_clone(&rich,&f->rich)&&ar_rich_splice(&rich,a,b-a,n)&&ar_rich_apply(&rich,a,a+n,(ArFormat){0},AR_R_CHAR);
  for(size_t i=0;i<word_clip_rich.count&&ok;i++){ArRichRun q=word_clip_rich.runs[i];ok=ar_rich_font_remap(&rich,&word_clip_rich,&q.format)&&ar_rich_apply(&rich,a+q.start,a+q.end,q.format,0);}
  if(ok)ok=change_text_with_rich(&model,&history,f->id,a,b-a,word_clip,n,&rich);ar_rich_free(&rich);
  if(ok){word_cursor=a+n;word_selecting=0;dirty=1;}else message("Paste failed; document unchanged.");return;}
 if(a==b){message("Select text first.");return;}char *p=malloc(b-a+1);if(!p){message("Not enough memory.");return;}memcpy(p,page_text(&model,f)+a,b-a);p[b-a]=0;ArRich rich={0};int ok=1;for(size_t i=0;i<f->rich.count&&ok;i++){ArRichRun q=f->rich.runs[i];size_t from=q.start>a?q.start:a,to=q.end<b?q.end:b;if(from<to){q.format.mask&=AR_R_CHAR;ok=ar_rich_font_remap(&rich,&f->rich,&q.format)&&ar_rich_apply(&rich,from-a,to-a,q.format,0);}}
 if(!ok){free(p);ar_rich_free(&rich);message("Not enough memory.");return;}free(word_clip);ar_rich_free(&word_clip_rich);word_clip_rich=rich;word_clip=p;if(op==1)word_replace(a,b,"",0);message(op==1?"Text cut.":"Text copied.");
}
#ifdef ARD_LINUX_OFFICE_LIBS
static const char *word_spell_language(void){
 const char *s=getenv("ARDERIUS_SPELL_LANGUAGE");return s&&*s?s:"en_US";
}
static void word_spell(int replace){
 Frame *f=word_target();if(!f)return;
 const char *s=page_text(&model,f);ArSpellMatch m;
 size_t from=replace?word_lo():word_hi();
 if(replace&&word_lo()==word_hi()){message("Select a misspelled word first.");return;}
 int result=ar_spell_next(s,from,word_spell_language(),&m);
 if(result<0){message("Spelling unavailable: install enchant and an appropriate dictionary.");return;}
 if(!result){message("No further spelling errors. Ctrl+Home to restart.");return;}
 if(replace){
  if(m.start!=word_lo()||m.end!=word_hi()||!m.suggestion[0]){message("No replacement suggestion for this selection.");return;}
  if(word_replace(m.start,m.end,m.suggestion,strlen(m.suggestion)))message("Spelling corrected. Undo is available.");
  return;
 }
 word_anchor=m.start;word_cursor=m.end;word_selecting=1;
 char b[sizeof status];
 /* Show the proposed replacement, not the entire original document. */
 snprintf(b,sizeof b,"Spelling: %.*s | Suggestion: %.64s",(int)((m.end-m.start)>34?34:m.end-m.start),s+m.start,m.suggestion[0]?m.suggestion:"(none)");
 message(b);
}
#endif
static void word_panel(Frame *f){
 unsigned align=f->style.align;
#ifdef ARD_LINUX_TYPOGRAPHY
 if(word_shaped)align=word_effective(f,word_lo()).align;
#endif
 int x=office_dock_x(&office_word_ws);char b[64];rect(x,110,211,win_h-176,HEADER);label(x+8,118,INK,"PAGE LAYOUT");snprintf(b,sizeof b,"Paper: %s",page_paper_name(model.layout.paper));ar_tool_field(rect,cliptext,x+8,139,195,23,b,0);
 side_button(x+8,165,95,"Portrait",!model.layout.word_landscape);side_button(x+108,165,95,"Landscape",model.layout.word_landscape);
 snprintf(b,sizeof b,"Margin: %u units",model.layout.word_margin);label(x+8,202,INK,b);side_button(x+8,223,95,"Smaller",0);side_button(x+108,223,95,"Larger",0);
 label(x+8,261,INK,"Paragraph alignment");side_button(x+8,282,62,"Left",align==AR_TEXT_LEFT);side_button(x+74,282,62,"Center",align==AR_TEXT_CENTER);side_button(x+140,282,63,"Right",align==AR_TEXT_RIGHT);
 ArPaperGeometry pg;page_paper_geometry(model.mode,model.layout,&pg);int pw=pg.w,ph=pg.h,m=(int)model.layout.word_margin;ArStory printed={0};
 unsigned cols=(unsigned)(pw-2*m)/(AR_GLYPH_W*f->style.scale),rows=(unsigned)(ph-2*m-20)/(AR_GLYPH_H*f->style.scale+4);
 #ifdef ARD_LINUX_TYPOGRAPHY
 if(word_shaped){size_t pages=ar_type_pages(&word_type,ph-2*m-20);snprintf(b,sizeof b,"Print pages: %lu",(unsigned long)pages);label(x+8,322,INK,b);}
 else
#endif
 if(cols&&rows&&ar_story_build(&printed,page_text(&model,f),cols)){snprintf(b,sizeof b,"Print pages: %lu",(unsigned long)((printed.count-1)/rows+1));label(x+8,322,INK,b);}
 ar_story_free(&printed);ArWordStats st=ar_word_stats(page_text(&model,f));snprintf(b,sizeof b,"Words: %lu",(unsigned long)st.words);label(x+8,347,INK,b);snprintf(b,sizeof b,"Paragraphs: %lu",(unsigned long)st.paragraphs);label(x+8,369,MUTED,b);snprintf(b,sizeof b,"%d%%",view_percent);side_button(x+8,425,41,"-",0);ar_tool_field(rect,cliptext,x+54,425,103,23,b,0);side_button(x+162,425,41,"+",0);
 side_button(x+8,451,95,"Fit Page",word_view_zoom==0);side_button(x+108,451,95,"Fit Width",word_view_zoom==-1);
 side_button(x+8,477,95,"Pan left",0);side_button(x+108,477,95,"Pan right",0);
#ifdef ARD_LINUX_TYPOGRAPHY

#endif
 side_button(x+8,398,195,"Export PDF",0);
}
static int word_panel_click(int x,int y){int rx=x-(office_dock_x(&office_word_ws));ArOfficeLayout a=model.layout;
 if(y>=139&&y<162){paper_open();return 1;}
 if(y>=425&&y<448){if(rx<49)zoom_step(-1);else if(rx>=162)zoom_step(1);else zoom_open();return 1;}
 if(y>=451&&y<474){zoom_set(rx<108?0:-1);return 1;}
 if(y>=477&&y<500){zoom_pan(rx<108?-100:100,0);return 1;}
 if(y>=165&&y<188)a.word_landscape=rx>=108;
 else if(y>=223&&y<246){if(rx<108&&a.word_margin>15)a.word_margin-=10;else if(rx>=108&&a.word_margin<75)a.word_margin+=10;if(a.word_margin<15)a.word_margin=15;if(a.word_margin>75)a.word_margin=75;}
 else if(y>=282&&y<305){word_style(rx<74?10:rx<140?11:12);return 1;}
 else if(y>=398&&y<421){export_pdf();return 1;}
 layout_apply(a);return 1;
}
static void word_key(unsigned long k){
 if(k&255)return;unsigned ch=(k>>8)&255,scan=(k>>16)&255,control=(unsigned)_ksys1(66,3);int shift=!!(control&3),ctrl=!!(control&12);
 Frame *f=word_target();if(!f)return;const char *s=page_text(&model,f);size_t n=strlen(s);
 if(scan==1){if(story_edit_id){story_edit_end();return;}pending=0;word_selecting=0;message("Cancelled.");return;}pending=0;
 if(ctrl&&scan==33){pro_open(1);return;}if(ctrl&&scan==35){pro_open(1);tool_field=1;return;}if(scan==61){pro_find_next();return;}if(ctrl&&scan==48){word_style(1);return;}if(ctrl&&scan==23){word_style(6);return;}if(ctrl&&scan==22){word_style(7);return;}if(ctrl&&(scan==38||scan==18||scan==19)){word_style(scan==38?10:scan==18?11:12);return;}if(ctrl&&scan==24){if(story_edit_id)story_edit_end();else action(3);return;}if(ctrl&&scan==49){if(story_edit_id)story_edit_end();else action(2);return;}
 if(ctrl&&scan==30){word_all();return;}if(ctrl&&(scan==45||scan==46||scan==47)){word_clip_action(scan==45?1:scan==46?2:3);return;}if(scan==65||(ctrl&&scan==44)){word_undo(0);return;}if(scan==66||(ctrl&&scan==21)){word_undo(1);return;}if(ctrl&&scan==31){save_current();return;}
 if(ctrl&&(ch=='+'||ch=='-'||scan==13||scan==12)){zoom_step(ch=='-'||scan==12?-1:1);return;}
 if(!word_layout())return;size_t a=word_lo(),b=word_hi(),line=ar_story_line_at(&word_lines,word_cursor),pos=word_cursor;
 ArStoryLine l=word_lines.lines[line];size_t column=word_cursor-l.start;
 if(scan==75){if(ctrl){while(pos&&!isalnum((unsigned char)s[pos-1]))pos--;while(pos&&isalnum((unsigned char)s[pos-1]))pos--;}else pos=(!shift&&a<b)?a:
#ifdef ARD_LINUX_TYPOGRAPHY
 ar_type_prev(s,pos);
#else
 (pos?pos-1:0);
#endif
 }
 else if(scan==77){if(ctrl){while(pos<n&&isalnum((unsigned char)s[pos]))pos++;while(pos<n&&!isalnum((unsigned char)s[pos]))pos++;}else pos=(!shift&&a<b)?b:
#ifdef ARD_LINUX_TYPOGRAPHY
 ar_type_next(s,pos);
#else
 (pos<n?pos+1:n);
#endif
 }
 else if(scan==71)pos=ctrl?0:l.start;
 else if(scan==79)pos=ctrl?n:l.end;
 else if(scan==72||scan==80||scan==73||scan==81){size_t target=line,step=(scan==73||scan==81)?word_rows:1;if(scan==72||scan==73)target=target>step?target-step:0;else target=step<word_lines.count-target?target+step:word_lines.count-1;ArStoryLine q=word_lines.lines[target];size_t c=q.end-q.start; 
#ifdef ARD_LINUX_TYPOGRAPHY
 if(word_shaped)pos=ar_type_hit(&word_type,target,ar_type_x(&word_type,line,word_cursor));
 else
#endif
 pos=q.start+(column<c?column:c);}
 else if(scan==14||ch==8){if(a==b&&a){
#ifdef ARD_LINUX_TYPOGRAPHY
 a=ar_type_prev(s,a);
#else
 a--;
#endif
 }if(a!=b)word_replace(a,b,"",0);return;}
 else if(scan==83){if(a==b&&b<n){
#ifdef ARD_LINUX_TYPOGRAPHY
 b=ar_type_next(s,b);
#else
 b++;
#endif
 }if(a!=b)word_replace(a,b,"",0);return;}
 else {if(ctrl)return;if(scan==28||ch==13){word_replace(a,b,"\n",1);return;}if(scan==15||ch==9){word_replace(a,b,"    ",4);return;}if(ch>=32&&ch<=126){char c=(char)ch;word_replace(a,b,&c,1);}return;}
 #ifdef ARD_LINUX_TYPOGRAPHY
 while(pos<n&&((unsigned char)s[pos]&0xc0)==0x80)pos=ar_type_next(s,pos);
#endif
 word_move(pos,shift);
}
static void draw_word(void){
 if(!start_draw())return;rect(8,28,win_w-20,52,HEADER);button(10,60,story_edit_id?"Back":"New",0);button(75,60,story_edit_id?"Layout":"Open",0);button(140,60,"Save",0);button(205,70,"Undo",0);button(280,70,"Redo",0);
 Frame *f=word_target();if(!f){_ksys1(SF_REDRAW,SSF_END_DRAW);return;}
 unsigned bold=f->style.bold,italic=0,under=0,align=f->style.align,color=f->style.color,pt=14*f->style.scale;
 const char *family="Sans";
#ifdef ARD_LINUX_TYPOGRAPHY
 if(ar_type_available()){ArFormat q=word_effective(f,word_lo());bold=q.bold;italic=q.italic;under=q.under;align=q.align;color=q.color;family=word_current_font();pt=word_current_size();}
#endif
 char ptext[20];snprintf(ptext,sizeof ptext,"%u pt",pt);
 palette_rule(352);ar_tool_field(rect,cliptext,355,52,145,26,family,0);ar_tool_field(rect,cliptext,505,52,64,26,ptext,0);
 word_tool(575,53,31,"Bold",AR_TI_BOLD,bold);word_tool(610,53,31,"Italic",AR_TI_ITALIC,italic);word_tool(645,53,31,"Underline",AR_TI_UNDER,under);button(680,109,"PDF out",0);
 rect(8,80,win_w-20,30,HEADER);
 word_tool(10,83,40,"Cut",AR_TI_CUT,0);word_tool(54,83,54,"Copy",AR_TI_COPY,0);word_tool(112,83,55,"Paste",AR_TI_PASTE,0);word_tool(171,83,80,"Select all",AR_TI_SELECT,0);
 word_tool(255,83,31,"Align left",AR_TI_LEFT,align==0);word_tool(290,83,31,"Align center",AR_TI_CENTER,align==1);word_tool(325,83,31,"Align right",AR_TI_RIGHT,align==2);word_tool(360,83,31,"Justify",AR_TI_JUSTIFY,align==3);
 word_tool(395,83,38,"Text color",AR_TI_COLOR,0);rect(437,88,15,15,color);word_tool(457,83,70,"Find",AR_TI_FIND,0);word_tool(531,83,88,"Replace",AR_TI_FIND,0);
 word_tool(623,83,31,"Smaller text",AR_TI_MINUS,0);word_tool(658,83,31,"Larger text",AR_TI_PLUS,0);word_tool(693,83,43,"Go to start",AR_TI_BACK,0);word_tool(740,83,48,"Go to end",AR_TI_NEXT,0);
 if(!word_layout()){message("Text layout unavailable.");ui_overlay();_ksys1(SF_REDRAW,SSF_END_DRAW);return;}
 word_rect(word_paper_x,word_paper_y,word_paper_w,word_paper_h,PAPER);word_rect(word_x-2,word_y-2,1,word_height+4,EDGE);word_rect(word_x+word_width+1,word_y-2,1,word_height+4,EDGE);
 const char *s=page_text(&model,f);size_t caretline=ar_story_line_at(&word_lines,word_cursor),a=word_lo(),b=word_hi();
 for(unsigned row=0;row<word_rows&&word_top+row<word_lines.count;row++){size_t i=word_top+row;ArStoryLine l=word_lines.lines[i];int x=word_origin(f,l),y=word_y+(int)row*word_lh;size_t n=l.end-l.start;
#ifdef ARD_LINUX_TYPOGRAPHY
  if(word_shaped){
   y=word_y+(int)lround(ar_type_line_y(&word_type,word_top,i)*word_zoom);
   int lh=(int)ceil(ar_type_line_height(&word_type,i)*word_zoom);if(lh>word_y+word_height-y)lh=word_y+word_height-y;
   WordSelection r={y,lh};if(a<b)ar_type_selection(&word_type,i,a,b,word_selection_range,&r);
   ar_type_paint_clipped(ar_linux_cairo_context(),&word_type,i,word_x,y,word_zoom,word_area);
   if(i==caretline){int dx=(int)lround(ar_type_x(&word_type,i,word_cursor)*word_zoom);if(dx>=word_width)dx=word_width-1;word_rect(word_x+dx,y,2,lh>2?lh-2:1,ACCENT);}continue;
  }
#endif
  if(a<b&&a<l.next&&b>l.start){size_t from=a>l.start?a:l.start,to=b<l.end?b:l.end;if(to>from)rect(x+(int)(from-l.start)*word_cw,y,(int)(to-from)*word_cw,word_lh,SELECT);}
  unsigned long color=0x10000000UL|((unsigned long)(f->style.scale-1)<<24)|(f->style.color&0xffffffUL);
  if(n){_ksys5(SF_DRAW_TEXT,((unsigned long)x<<16)|(unsigned)y,color,(unsigned long)(s+l.start),0,n);if(f->style.bold)_ksys5(SF_DRAW_TEXT,((unsigned long)(x+1)<<16)|(unsigned)y,color,(unsigned long)(s+l.start),0,n);}
  if(i==caretline){size_t c=word_cursor-l.start;if(c>n)c=n;rect(x+(int)c*word_cw,y,2,word_lh-2,ACCENT);}
 }
 char bfr[100];unsigned size=14*f->style.scale;
#ifdef ARD_LINUX_TYPOGRAPHY
 if(word_shaped)size=word_effective(f,word_lo()).size;
#endif
 snprintf(bfr,sizeof bfr,"%s   Line %lu / %lu   |   Size %u pt",story_edit_id?"STORY EDITOR":"WORD PROCESSOR",(unsigned long)caretline+1,(unsigned long)word_lines.count,size);cliptext(12,STATUS_Y-17,MUTED,bfr,(size_t)(win_w-245)/8);if(office_right(&office_word_ws)){office_dock_begin(&office_word_ws);if(story_edit_id){int x=office_dock_x(&office_word_ws);rect(x,110,211,win_h-176,HEADER);label(x+8,118,INK,"LINKED TEXT STORY");label(x+8,145,MUTED,"Format selected text");side_button(x+8,165,95,"Italic",0);side_button(x+108,165,95,"Underline",0);side_button(x+8,200,195,"Back to layout",0);label(x+8,240,MUTED,"Esc returns to page.");}else word_panel(f);office_dock_end();office_dock_handle(&office_word_ws,110);}
 rect(8,STATUS_Y,win_w-20,1,EDGE);cliptext(12,STATUS_Y+9,pending?WARN:MUTED,status,(size_t)(win_w-40)/8);
 ArWordStats st=ar_word_stats(s);snprintf(bfr,sizeof bfr,"%lu words | %lu characters | Ctrl+F find | Ctrl+H replace",(unsigned long)st.words,(unsigned long)st.characters);cliptext(12,win_h-20,INK,bfr,(size_t)(win_w-120)/8);if(dirty)label(win_w-96,win_h-20,WARN,"Modified");
 ui_overlay();_ksys1(SF_REDRAW,SSF_END_DRAW);
}
static int word_mouse(void){
 int x=(int16_t)(ui_pos>>16),y=(int16_t)ui_pos,press=!!(ui_event&(1UL<<8)),held=!!(ui_event&1);
 if(!held&&!press){word_drag=0;return 0;}
 if(press&&y>=52&&y<78){word_drag=0;
  if(x>=10&&x<70){if(story_edit_id)story_edit_end();else action(2);}else if(x>=75&&x<135){if(story_edit_id)story_edit_end();else action(3);}else if(x>=140&&x<200)action(4);else if(x>=205&&x<275)word_undo(0);else if(x>=280&&x<350)word_undo(1);
  else if(x>=355&&x<500){
#ifdef ARD_LINUX_TYPOGRAPHY
   font_picker_open();
#else
   message("System fonts require Linux typography.");
#endif
  }else if(x>=505&&x<569){
#ifdef ARD_LINUX_TYPOGRAPHY
   if(ar_type_available())word_size_open();else message("Point size requires Linux typography.");
#else
   message("Point size requires Linux typography.");
#endif
  }else if(x>=575&&x<606)word_style(1);else if(x>=610&&x<641)word_style(6);else if(x>=645&&x<676)word_style(7);else if(x>=680&&x<789)export_pdf();return 1;}
 if(press&&y>=83&&y<106){word_drag=0;if(x>=10&&x<50)word_clip_action(1);else if(x>=54&&x<108)word_clip_action(2);else if(x>=112&&x<167)word_clip_action(3);else if(x>=171&&x<251)word_all();else if(x>=255&&x<286)word_style(10);else if(x>=290&&x<321)word_style(11);else if(x>=325&&x<356)word_style(12);else if(x>=360&&x<391)word_style(13);else if(x>=395&&x<453)word_style(5);else if(x>=457&&x<527)pro_open(1);else if(x>=531&&x<619){pro_open(1);tool_field=1;}else if(x>=623&&x<654)word_style(2);else if(x>=658&&x<689)word_style(3);else if(x>=693&&x<736)word_move(0,0);else if(x>=740&&x<788){Frame *f=word_target();if(f)word_move(strlen(page_text(&model,f)),0);}return 1;}
 if(press&&office_dock_hit(&office_word_ws,x)&&y>=110&&y<STATUS_Y){x=office_dock_hit_x(&office_word_ws,x);if(story_edit_id){if(y>=165&&y<188)word_style(x-(office_dock_x(&office_word_ws))<108?6:7);else if(y>=200&&y<223)story_edit_end();return 1;}return word_panel_click(x,y);}
 if((press||word_drag)&&y>=word_y&&y<word_y+word_height&&x>=word_area.x&&x<word_area.x+word_area.w&&x>=word_x-25&&x<word_x+word_width+25&&word_layout()){Frame *f=word_target();size_t j=word_top+(unsigned)(y-word_y)/word_lh;if(j>=word_lines.count)j=word_lines.count-1;ArStoryLine l=word_lines.lines[j];int col=(x-word_origin(f,l)+word_cw/2)/word_cw;if(col<0)col=0;size_t pos=l.start+(size_t)col;if(pos>l.end)pos=l.end;
#ifdef ARD_LINUX_TYPOGRAPHY
 if(word_shaped){int yy=(int)floor((y-word_y)/word_zoom);j=word_top;while(j+1<word_lines.count&&ar_type_line_y(&word_type,word_top,j+1)<=yy)j++;pos=ar_type_hit(&word_type,j,(int)lround((x-word_x)/word_zoom));}
#endif
 word_move(pos,!press&&word_drag);word_drag=held;pending=0;return 1;}if(press)word_drag=0;return 0;
}
