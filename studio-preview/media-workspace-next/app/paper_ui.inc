/* Paper settings are staged until Apply; zoom never mutates the document. */
static ArOfficeLayout paper_pending;
static char paper_mm[40],zoom_input[5];
static ArRect paper_box(void){return (ArRect){(win_w-540)/2,(win_h-320)/2,540,320};}
static void paper_open(void){
 if(model.mode==AR_MODE_SHEET)return;
 paper_pending=model.layout;ArPaperGeometry g;
 if(page_paper_geometry(model.mode,paper_pending,&g)){
  unsigned a=g.mm_w10,b=g.mm_h10;
  snprintf(paper_mm,sizeof paper_mm,"%.1f %.1f",(a<b?a:b)/10.,(a<b?b:a)/10.);
 }else strcpy(paper_mm,"210 297");
 tool_dialog=5;tool_note[0]=0;menu.open=menu.hover=-1;
}
static int paper_landscape(void){return ar_graphics_mode(model.mode)?!paper_pending.dtp_portrait:paper_pending.word_landscape;}
static void paper_orientation(int landscape){if(ar_graphics_mode(model.mode))paper_pending.dtp_portrait=!landscape;else paper_pending.word_landscape=landscape;}
static void paper_apply(void){
 ArOfficeLayout l=paper_pending;
 if(l.paper==AR_PAPER_CUSTOM){
  if(!page_paper_custom(&l,paper_mm)){snprintf(tool_note,sizeof tool_note,"Enter two dimensions in mm (100-1000).");return;}
 }else l.custom_w10=l.custom_h10=0;
 if(!layout_apply(l)){snprintf(tool_note,sizeof tool_note,"Existing objects or margins do not fit this paper.");return;}
 word_pan_x=dtp_pan_x=dtp_pan_y=0;tool_dialog=0;
}
static void paper_draw(void){
 ArRect r=paper_box();int x=r.x+16,y=r.y;
 rect(r.x-2,y-2,r.w+4,r.h+4,INK);rect(r.x,y,r.w,r.h,PAPER);rect(r.x,y,r.w,32,HEADER);label(x,y+9,INK,"Page setup");
 for(unsigned i=0;i<AR_PAPER_COUNT;i++)side_button(x+(i%4)*126,y+48+(i/4)*30,118,page_paper_name(i),paper_pending.paper==i);
 label(x,y+112,INK,"Orientation");side_button(x+110,y+106,130,"Portrait",!paper_landscape());side_button(x+248,y+106,130,"Landscape",paper_landscape());
 label(x,y+147,INK,"Custom width height (mm, 100-1000)");
 rect(x,y+166,500,25,paper_pending.paper==AR_PAPER_CUSTOM?SELECT:BG);label(x+6,y+173,INK,paper_mm);
 ArOfficeLayout l=paper_pending;ArPaperGeometry g;char m[80];
 if((l.paper!=AR_PAPER_CUSTOM||page_paper_custom(&l,paper_mm))&&page_paper_geometry(model.mode,l,&g)){
  snprintf(m,sizeof m,"Physical page: %.1f x %.1f mm",g.mm_w10/10.,g.mm_h10/10.);label(x,y+202,INK,m);
 }
 cliptext(x,y+231,MUTED,tool_note,64);side_button(x+260,y+270,118,"Apply",1);side_button(x+386,y+270,118,"Cancel",0);
}
static void paper_key(unsigned long k){
 if(k&255)return;unsigned scan=(k>>16)&255,ch=(k>>8)&255;size_t n=strlen(paper_mm);
 if(scan==1){tool_dialog=0;return;}if(scan==28||ch==13){paper_apply();return;}
 if(scan==15||scan==77||scan==75){paper_pending.paper=(paper_pending.paper+AR_PAPER_COUNT+(scan==75?-1:1))%AR_PAPER_COUNT;}
 else if(ch=='p'||ch=='P')paper_orientation(0);else if(ch=='l'||ch=='L')paper_orientation(1);
 else if(paper_pending.paper==AR_PAPER_CUSTOM){if(scan==60)paper_mm[0]=0;else if(scan==14||ch==8){if(n)paper_mm[n-1]=0;}else if(n+1<sizeof paper_mm&&((ch>='0'&&ch<='9')||ch==' '||ch=='.')){paper_mm[n]=(char)ch;paper_mm[n+1]=0;}}
 tool_note[0]=0;
}
static int paper_mouse(int x,int y,int press){
 if(!press)return 1;ArRect r=paper_box();x-=r.x+16;y-=r.y;
 if(x>=0&&x<504&&y>=48&&y<101){unsigned p=(unsigned)((y-48)/30*4+x/126);if(p<AR_PAPER_COUNT&&x%126<118&&(y-48)%30<23)paper_pending.paper=p;}
 else if(y>=106&&y<129){if(x>=110&&x<240)paper_orientation(0);else if(x>=248&&x<378)paper_orientation(1);}
 else if(y>=166&&y<191&&x>=0&&x<500)paper_pending.paper=AR_PAPER_CUSTOM;
 else if(y>=270&&y<293){if(x>=260&&x<378)paper_apply();else if(x>=386&&x<504)tool_dialog=0;return 1;}
 tool_note[0]=0;return 1;
}
static ArRect zoom_box(void){return (ArRect){(win_w-460)/2,(win_h-280)/2,460,280};}
static const int zoom_values[]={25,50,75,100,125,150,200,300,400};
static void zoom_open(void){snprintf(zoom_input,sizeof zoom_input,"%d",view_percent>400?400:view_percent<25?25:view_percent);tool_dialog=6;tool_note[0]=0;menu.open=menu.hover=-1;}
static void zoom_apply(void){char *end;long z=strtol(zoom_input,&end,10);if(*end||z<25||z>400){strcpy(tool_note,"Enter a zoom from 25 to 400.");return;}zoom_set((int)z);tool_dialog=0;}
static void zoom_draw(void){
 ArRect r=zoom_box();int x=r.x+16,y=r.y;rect(r.x-2,y-2,r.w+4,r.h+4,INK);rect(r.x,y,r.w,r.h,PAPER);rect(r.x,y,r.w,32,HEADER);label(x,y+9,INK,"Zoom");
 for(int i=0;i<9;i++){char b[12];snprintf(b,sizeof b,"%d%%",zoom_values[i]);side_button(x+(i%3)*142,y+44+(i/3)*28,134,b,current_zoom()==zoom_values[i]);}
 side_button(x,y+136,134,"Fit Page",current_zoom()==0);side_button(x+142,y+136,134,"Fit Width",current_zoom()==-1);
 label(x,y+178,INK,"Custom (%)");rect(x+104,y+171,90,25,SELECT);label(x+110,y+178,INK,zoom_input);
 cliptext(x,y+209,MUTED,tool_note,53);side_button(x+208,y+238,98,"Apply",1);side_button(x+320,y+238,98,"Cancel",0);
}
static void zoom_key(unsigned long k){
 if(k&255)return;unsigned scan=(k>>16)&255,ch=(k>>8)&255;size_t n=strlen(zoom_input);
 if(scan==1){tool_dialog=0;return;}if(scan==28||ch==13){zoom_apply();return;}
 if(scan==60)zoom_input[0]=0;else if(scan==14||ch==8){if(n)zoom_input[n-1]=0;}else if(n<3&&ch>='0'&&ch<='9'){zoom_input[n]=(char)ch;zoom_input[n+1]=0;}tool_note[0]=0;
}
static int zoom_mouse(int x,int y,int press){
 if(!press)return 1;ArRect r=zoom_box();x-=r.x+16;y-=r.y;
 if(x>=0&&x<426&&y>=44&&y<123&&x%142<134&&(y-44)%28<23){zoom_set(zoom_values[(y-44)/28*3+x/142]);tool_dialog=0;}
 else if(y>=136&&y<159){if(x>=0&&x<134){zoom_set(0);tool_dialog=0;}else if(x>=142&&x<276){zoom_set(-1);tool_dialog=0;}}
 else if(y>=238&&y<261){if(x>=208&&x<306)zoom_apply();else if(x>=320&&x<418)tool_dialog=0;}
 return 1;
}
