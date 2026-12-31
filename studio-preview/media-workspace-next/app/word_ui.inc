/* A word-processing surface, not the DTP frame editor. Shared story and document history. */
static ArStory word_lines;
static size_t word_cursor,word_anchor,word_top;
static int word_selecting,word_drag;
static int word_x,word_y,word_width,word_height,word_cw,word_lh,word_paper_x,word_paper_w;
static char *word_clip;
static void word_clip_free(void){free(word_clip);word_clip=NULL;}
static unsigned word_rows;
static void word_reset(void){word_cursor=word_anchor=word_top=0;word_selecting=word_drag=0;ar_story_free(&word_lines);}
static int word_layout(void){
 Frame *f=page_word(&model);if(!f)return 0;
 int area=win_w-222;int target=model.layout.word_landscape?790:560;word_paper_w=area-24;if(word_paper_w>target)word_paper_w=target;word_paper_x=(area-word_paper_w)/2;
 int margin=(int)model.layout.word_margin;word_width=word_paper_w-2*margin;word_x=word_paper_x+margin;word_y=122;word_height=STATUS_Y-word_y-22;
 word_cw=(int)(AR_GLYPH_W*f->style.scale);word_lh=(int)(AR_GLYPH_H*f->style.scale)+5;
 word_rows=(unsigned)(word_height/word_lh);if(!word_rows)word_rows=1;
 const char *s=page_text(&model,f);size_t n=strlen(s);if(word_cursor>n)word_cursor=n;if(word_anchor>n)word_anchor=n;
 if(!ar_story_build(&word_lines,s,(unsigned)(word_width/word_cw)))return 0;
 size_t line=ar_story_line_at(&word_lines,word_cursor);
 if(word_top>line)word_top=line;if(line-word_top>=word_rows)word_top=line-word_rows+1;return 1;
}
static size_t word_lo(void){return word_selecting&&word_anchor<word_cursor?word_anchor:word_cursor;}
static size_t word_hi(void){return word_selecting&&word_anchor>word_cursor?word_anchor:word_cursor;}
static int word_origin(const Frame *f,ArStoryLine l){int used=(int)(l.end-l.start)*word_cw;return word_x+(f->style.align==AR_TEXT_CENTER?(word_width-used)/2:f->style.align==AR_TEXT_RIGHT?word_width-used:0);}
static void word_move(size_t pos,int extend){if(extend){if(!word_selecting)word_anchor=word_cursor;word_selecting=1;}else word_selecting=0;word_cursor=pos;}
static int word_replace(size_t a,size_t b,const char *s,size_t n){Frame *f=page_word(&model);if(!f||b<a)return 0;if(!change_text_range(&model,&history,f->id,a,b-a,s,n)){message("Text update failed.");return 0;}word_cursor=a+n;word_selecting=0;dirty=1;return 1;}
static void word_undo(int redo){history_action(redo);word_selecting=0;}
static void word_style(int op){Frame *f=page_word(&model);if(!f)return;ArTextStyle before=f->style;if(op==1)f->style.bold^=1;else if(op==2&&f->style.scale>1)f->style.scale--;else if(op==3&&f->style.scale<AR_STYLE_MAX_SCALE)f->style.scale++;else if(op==4)f->style.align=(f->style.align+1)%3;else if(op>=10&&op<=12)f->style.align=(unsigned)(op-10);else if(op==5){unsigned colors[]={INK,0x285F99,0x267D61,WARN};unsigned i=0;while(i<4&&colors[i]!=f->style.color)i++;f->style.color=colors[(i+1)%4];}record_style(&history,f,before);if(memcmp(&before,&f->style,sizeof before))dirty=1;}
static void word_all(void){Frame *f=page_word(&model);if(f){word_anchor=0;word_cursor=strlen(page_text(&model,f));word_selecting=1;}}
static void word_clip_action(int op){
 Frame *f=page_word(&model);if(!f)return;size_t a=word_lo(),b=word_hi();if(op==3){if(word_clip)word_replace(a,b,word_clip,strlen(word_clip));else message("Clipboard is empty.");return;}
 if(a==b){message("Select text first.");return;}char *p=malloc(b-a+1);if(!p){message("Not enough memory.");return;}memcpy(p,page_text(&model,f)+a,b-a);p[b-a]=0;free(word_clip);word_clip=p;if(op==1)word_replace(a,b,"",0);message(op==1?"Text cut.":"Text copied.");
}
#ifdef ARD_LINUX_OFFICE_LIBS
static const char *word_spell_language(void){
 const char *s=getenv("ARDERIUS_SPELL_LANGUAGE");return s&&*s?s:"en_US";
}
static void word_spell(int replace){
 Frame *f=page_word(&model);if(!f)return;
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
 int x=win_w-222;char b[64];rect(x,110,211,win_h-176,HEADER);label(x+8,118,INK,"PAGE LAYOUT");label(x+8,145,MUTED,"Paper: A4");
 side_button(x+8,165,95,"Portrait",!model.layout.word_landscape);side_button(x+108,165,95,"Landscape",model.layout.word_landscape);
 snprintf(b,sizeof b,"Margin: %u units",model.layout.word_margin);label(x+8,202,INK,b);side_button(x+8,223,95,"Smaller",0);side_button(x+108,223,95,"Larger",0);
 label(x+8,261,INK,"Paragraph alignment");side_button(x+8,282,62,"Left",f->style.align==AR_TEXT_LEFT);side_button(x+74,282,62,"Center",f->style.align==AR_TEXT_CENTER);side_button(x+140,282,63,"Right",f->style.align==AR_TEXT_RIGHT);
 int pw=model.layout.word_landscape?790:560,ph=model.layout.word_landscape?560:790,m=(int)model.layout.word_margin;ArStory printed={0};
 unsigned cols=(unsigned)(pw-2*m)/(AR_GLYPH_W*f->style.scale),rows=(unsigned)(ph-2*m-20)/(AR_GLYPH_H*f->style.scale+4);
 if(cols&&rows&&ar_story_build(&printed,page_text(&model,f),cols)){snprintf(b,sizeof b,"Print pages: %lu",(unsigned long)((printed.count-1)/rows+1));label(x+8,322,INK,b);}
 ar_story_free(&printed);ArWordStats st=ar_word_stats(page_text(&model,f));snprintf(b,sizeof b,"Words: %lu",(unsigned long)st.words);label(x+8,347,INK,b);snprintf(b,sizeof b,"Paragraphs: %lu",(unsigned long)st.paragraphs);label(x+8,369,MUTED,b);label(x+8,431,MUTED,"Style: whole document");
 side_button(x+8,398,195,"Export PDF",0);
}
static int word_panel_click(int x,int y){int rx=x-(win_w-222);ArOfficeLayout a=model.layout;
 if(y>=165&&y<188)a.word_landscape=rx>=108;
 else if(y>=223&&y<246){if(rx<108&&a.word_margin>15)a.word_margin-=10;else if(rx>=108&&a.word_margin<75)a.word_margin+=10;if(a.word_margin<15)a.word_margin=15;if(a.word_margin>75)a.word_margin=75;}
 else if(y>=282&&y<305){word_style(rx<74?10:rx<140?11:12);return 1;}
 else if(y>=398&&y<421){export_pdf();return 1;}
 layout_apply(a);return 1;
}
static void word_key(unsigned long k){
 if(k&255)return;unsigned ch=(k>>8)&255,scan=(k>>16)&255,control=(unsigned)_ksys1(66,3);int shift=!!(control&3),ctrl=!!(control&12);
 Frame *f=page_word(&model);if(!f)return;const char *s=page_text(&model,f);size_t n=strlen(s);
 if(scan==1){pending=0;word_selecting=0;message("Cancelled.");return;}pending=0;
 if(ctrl&&scan==33){pro_open(1);return;}if(ctrl&&scan==35){pro_open(1);tool_field=1;return;}if(scan==61){pro_find_next();return;}if(ctrl&&scan==48){word_style(1);return;}if(ctrl&&(scan==38||scan==18||scan==19)){word_style(scan==38?10:scan==18?11:12);return;}if(ctrl&&scan==24){action(3);return;}if(ctrl&&scan==49){action(2);return;}
 if(ctrl&&scan==30){word_all();return;}if(ctrl&&(scan==45||scan==46||scan==47)){word_clip_action(scan==45?1:scan==46?2:3);return;}if(scan==65||(ctrl&&scan==44)){word_undo(0);return;}if(scan==66||(ctrl&&scan==21)){word_undo(1);return;}if(ctrl&&scan==31){save_current();return;}
 if(!word_layout())return;size_t a=word_lo(),b=word_hi(),line=ar_story_line_at(&word_lines,word_cursor),pos=word_cursor;
 ArStoryLine l=word_lines.lines[line];size_t column=word_cursor-l.start;
 if(scan==75){if(ctrl){while(pos&&!isalnum((unsigned char)s[pos-1]))pos--;while(pos&&isalnum((unsigned char)s[pos-1]))pos--;}else pos=(!shift&&a<b)?a:(pos?pos-1:0);}
 else if(scan==77){if(ctrl){while(pos<n&&isalnum((unsigned char)s[pos]))pos++;while(pos<n&&!isalnum((unsigned char)s[pos]))pos++;}else pos=(!shift&&a<b)?b:(pos<n?pos+1:n);}
 else if(scan==71)pos=ctrl?0:l.start;
 else if(scan==79)pos=ctrl?n:l.end;
 else if(scan==72||scan==80||scan==73||scan==81){size_t target=line,step=(scan==73||scan==81)?word_rows:1;if(scan==72||scan==73)target=target>step?target-step:0;else target=step<word_lines.count-target?target+step:word_lines.count-1;ArStoryLine q=word_lines.lines[target];size_t c=q.end-q.start;pos=q.start+(column<c?column:c);}
 else if(scan==14||ch==8){if(a==b&&a)a--;if(a!=b)word_replace(a,b,"",0);return;}
 else if(scan==83){if(a==b&&b<n)b++;if(a!=b)word_replace(a,b,"",0);return;}
 else {if(ctrl)return;if(scan==28||ch==13){word_replace(a,b,"\n",1);return;}if(scan==15||ch==9){word_replace(a,b,"    ",4);return;}if(ch>=32&&ch<=126){char c=(char)ch;word_replace(a,b,&c,1);}return;}
 word_move(pos,shift);
}
static void draw_word(void){
 if(!start_draw())return;rect(8,28,win_w-20,52,HEADER);button(10,60,"New",0);button(75,60,"Open",0);button(140,60,"Save",0);button(205,70,"Undo",0);button(280,70,"Redo",0);
 Frame *f=page_word(&model);if(!f){_ksys1(SF_REDRAW,SSF_END_DRAW);return;}
 palette_rule(352);button(355,62,"Bold",f->style.bold);button(422,48,"A-",0);button(475,48,"A+",0);button(528,32,"L",f->style.align==0);button(561,32,"C",f->style.align==1);button(594,34,"R",f->style.align==2);button(633,110,"PDF out",0);
 rect(8,80,win_w-20,30,HEADER);side_button(10,83,55,"Cut",0);side_button(70,83,65,"Copy",0);side_button(140,83,65,"Paste",0);side_button(210,83,90,"Select all",0);side_button(306,83,88,"Text color",0);rect(399,88,15,15,f->style.color);side_button(423,83,69,"Find",0);side_button(497,83,89,"Replace",0);side_button(591,83,92,"Go start",0);side_button(688,83,94,"Go end",0);
 if(!word_layout()){message("Text layout unavailable.");ui_overlay();_ksys1(SF_REDRAW,SSF_END_DRAW);return;}
 rect(word_paper_x,word_y-10,word_paper_w,word_height+30,PAPER);rect(word_x-2,word_y-2,1,word_height+4,EDGE);rect(word_x+word_width+1,word_y-2,1,word_height+4,EDGE);
 const char *s=page_text(&model,f);size_t caretline=ar_story_line_at(&word_lines,word_cursor),a=word_lo(),b=word_hi();
 for(unsigned row=0;row<word_rows&&word_top+row<word_lines.count;row++){size_t i=word_top+row;ArStoryLine l=word_lines.lines[i];int x=word_origin(f,l),y=word_y+(int)row*word_lh;size_t n=l.end-l.start;
  if(a<b&&a<l.next&&b>l.start){size_t from=a>l.start?a:l.start,to=b<l.end?b:l.end;if(to>from)rect(x+(int)(from-l.start)*word_cw,y,(int)(to-from)*word_cw,word_lh,SELECT);}
  unsigned long color=0x10000000UL|((unsigned long)(f->style.scale-1)<<24)|(f->style.color&0xffffffUL);
  if(n){_ksys5(SF_DRAW_TEXT,((unsigned long)x<<16)|(unsigned)y,color,(unsigned long)(s+l.start),0,n);if(f->style.bold)_ksys5(SF_DRAW_TEXT,((unsigned long)(x+1)<<16)|(unsigned)y,color,(unsigned long)(s+l.start),0,n);}
  if(i==caretline){size_t c=word_cursor-l.start;if(c>n)c=n;rect(x+(int)c*word_cw,y,2,word_lh-2,ACCENT);}
 }
 char bfr[100];snprintf(bfr,sizeof bfr,"WORD PROCESSOR   Line %lu / %lu   |   Size x%u",(unsigned long)caretline+1,(unsigned long)word_lines.count,f->style.scale);cliptext(12,STATUS_Y-17,MUTED,bfr,(size_t)(win_w-245)/8);word_panel(f);
 rect(8,STATUS_Y,win_w-20,1,EDGE);cliptext(12,STATUS_Y+9,pending?WARN:MUTED,status,(size_t)(win_w-40)/8);
 ArWordStats st=ar_word_stats(s);snprintf(bfr,sizeof bfr,"%lu words | %lu characters | Ctrl+F find | Ctrl+H replace",(unsigned long)st.words,(unsigned long)st.characters);cliptext(12,win_h-20,INK,bfr,(size_t)(win_w-120)/8);if(dirty)label(win_w-96,win_h-20,WARN,"Modified");
 ui_overlay();_ksys1(SF_REDRAW,SSF_END_DRAW);
}
static int word_mouse(void){
 int x=(int16_t)(ui_pos>>16),y=(int16_t)ui_pos,press=!!(ui_event&(1UL<<8)),held=!!(ui_event&1);
 if(!held&&!press){word_drag=0;return 0;}
 if(press&&y>=52&&y<78){word_drag=0;if(x>=10&&x<70)action(2);else if(x>=75&&x<135)action(3);else if(x>=140&&x<200)action(4);else if(x>=205&&x<275)word_undo(0);else if(x>=280&&x<350)word_undo(1);else if(x>=355&&x<417)word_style(1);else if(x>=422&&x<470)word_style(2);else if(x>=475&&x<523)word_style(3);else if(x>=528&&x<561)word_style(10);else if(x>=561&&x<594)word_style(11);else if(x>=594&&x<628)word_style(12);else if(x>=633&&x<743)export_pdf();return 1;}
 if(press&&y>=83&&y<106){word_drag=0;if(x>=10&&x<65)word_clip_action(1);else if(x>=70&&x<135)word_clip_action(2);else if(x>=140&&x<205)word_clip_action(3);else if(x>=210&&x<300)word_all();else if(x>=306&&x<394)word_style(5);else if(x>=423&&x<492)pro_open(1);else if(x>=497&&x<586){pro_open(1);tool_field=1;}else if(x>=591&&x<683)word_move(0,0);else if(x>=688&&x<782){Frame *f=page_word(&model);if(f)word_move(strlen(page_text(&model,f)),0);}return 1;}
 if(press&&x>=win_w-222&&y>=110&&y<STATUS_Y)return word_panel_click(x,y);
 if((press||word_drag)&&y>=word_y&&y<word_y+word_height&&x>=word_x-25&&x<word_x+word_width+25&&word_layout()){Frame *f=page_word(&model);size_t j=word_top+(unsigned)(y-word_y)/word_lh;if(j>=word_lines.count)j=word_lines.count-1;ArStoryLine l=word_lines.lines[j];int col=(x-word_origin(f,l)+word_cw/2)/word_cw;if(col<0)col=0;size_t pos=l.start+(size_t)col;if(pos>l.end)pos=l.end;word_move(pos,!press&&word_drag);word_drag=held;pending=0;return 1;}if(press)word_drag=0;return 0;
}
