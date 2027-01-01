/* Shared Word / DTP story font picker. Catalog names are fetched on demand. */
#ifdef ARD_LINUX_TYPOGRAPHY
static ArFontList font_catalog;
static size_t *font_hits,font_count,font_first,font_selected;
static char font_search[256];
static void font_picker_close(void){ar_font_list_free(&font_catalog);free(font_hits);font_hits=NULL;font_count=font_first=font_selected=0;if(tool_dialog==3)tool_dialog=0;}
static void font_filter(void){
 font_count=font_first=font_selected=0;
 for(size_t i=0;i<font_catalog.count;i++)if(ar_font_match(font_catalog.names[i],font_search))font_hits[font_count++]=i;
}
static void font_picker_open(void){
 font_picker_close();if(!ar_font_list(&font_catalog)||!font_catalog.count){font_picker_close();message("System fonts unavailable.");return;}
 font_hits=malloc(font_catalog.count*sizeof *font_hits);if(!font_hits){font_picker_close();message("Not enough memory.");return;}
 font_search[0]=0;font_filter();const char *current=word_current_font();
 for(size_t i=0;i<font_count;i++)if(!strcmp(font_catalog.names[font_hits[i]],current)){font_selected=i;break;}
 font_first=font_selected>7?font_selected-7:0;tool_dialog=3;menu.open=menu.hover=-1;
}
static const char *font_choice(void){return font_count?font_catalog.names[font_hits[font_selected]]:NULL;}
static ArRect font_box(void){return (ArRect){(win_w-620)/2,(win_h-420)/2,620,420};}
static void font_name_draw(const char *s,int x,int y,int w,int h){ArTextStyle t={.scale=1,.color=INK};void *cr=ar_linux_cairo_context();if(!cr||!ar_type_cell(cr,s,x,y,w,h,t))cliptext(x,y,INK,s,(size_t)w/8);}
static void font_preview(const char *name,int x,int y,int w){
 if(!name)return;const char *sample="Aa Bb Cc 0123 - Café";ArRich r={0};ArFormat q={.mask=AR_R_FONT|AR_R_SIZE,.size=20};ArTypeLayout layout={0};ArTextStyle t={.scale=1,.color=INK};
 if(ar_rich_font_intern(&r,name,&q.font)&&ar_rich_apply(&r,0,strlen(sample),q,0)&&ar_type_build_rich(&layout,sample,0,w,t,0,&r,1.0))ar_type_paint(ar_linux_cairo_context(),&layout,0,x,y,1.);
 ar_type_free(&layout);ar_rich_free(&r);
}
static void font_draw(void){
 ArRect r=font_box();int x=r.x+12,y=r.y;rect(r.x-2,y-2,r.w+4,r.h+4,INK);rect(r.x,y,r.w,r.h,PAPER);rect(r.x,y,r.w,30,HEADER);label(x,y+7,INK,"Find Font");
 label(x,y+40,INK,"Search");rect(x+72,y+35,365,25,SELECT);cliptext(x+77,y+41,INK,font_search,44);char b[80];snprintf(b,sizeof b,"%lu / %lu",(unsigned long)font_count,(unsigned long)font_catalog.count);label(x+456,y+41,MUTED,b);
 rect(x,y+70,596,181,BG);
 for(size_t j=0;j<8&&font_first+j<font_count;j++){size_t i=font_first+j;int yy=y+72+(int)j*22;if(i==font_selected)rect(x+2,yy,592,21,SELECT);font_name_draw(font_catalog.names[font_hits[i]],x+8,yy+2,580,20);}
 if(!font_count)label(x+8,y+85,MUTED,"No matching fonts.");
 side_button(x,y+257,95,"Page Up",0);side_button(x+100,y+257,95,"Page Down",0);const char *name=font_choice();if(name){font_name_draw(name,x+206,y+258,388,22);font_preview(name,x+6,y+290,580);}
 side_button(x,y+335,140,"Import font...",0);side_button(x+146,y+335,155,"Import folder...",0);side_button(x+307,y+335,100,"Refresh",0);
 side_button(x+413,y+335,87,"Apply",font_count!=0);side_button(x+505,y+335,91,"Cancel",0);
 label(x,y+376,MUTED,"Type to search | Arrows / PgUp / PgDn | Enter applies | Esc closes");
}
static void font_scroll(int dir,size_t step){if(!font_count)return;if(dir<0)font_selected=font_selected>step?font_selected-step:0;else font_selected+=step<font_count-font_selected?step:font_count-font_selected-1;if(font_selected<font_first)font_first=font_selected;if(font_selected-font_first>=8)font_first=font_selected-7;}
static void font_apply_choice(void){const char *name=font_choice();if(name){word_apply_font(name);font_picker_close();}}
static void font_refresh_ui(void){if(!ar_font_library_refresh()){message(ar_io_error());return;}font_picker_open();message("Font library refreshed.");}
static void font_key(unsigned long k){if(k&255)return;unsigned scan=(k>>16)&255,ch=(k>>8)&255;size_t n=strlen(font_search);if(scan==1){font_picker_close();return;}if(scan==28||ch==13){font_apply_choice();return;}if(scan==72||scan==80||scan==73||scan==81||scan==71||scan==79){font_scroll(scan==72||scan==73||scan==71?-1:1,scan==73||scan==81?8:scan==71||scan==79?font_count:1);return;}if(scan==60)font_search[0]=0;else if(scan==14||ch==8){if(n)font_search[n-1]=0;}else if(ch>=32&&ch<=126&&n+1<sizeof font_search){font_search[n]=(char)ch;font_search[n+1]=0;}else return;font_filter();}
static int font_mouse(int x,int y,int press){if(!press)return 0;ArRect r=font_box();x-=r.x+12;y-=r.y;
 if(x>=0&&x<596&&y>=72&&y<248){size_t i=font_first+(size_t)(y-72)/22;if(i<font_count){font_selected=i;if(ui_event&(1UL<<24))font_apply_choice();}return 1;}
 if(y>=257&&y<280){if(x>=0&&x<95)font_scroll(-1,8);else if(x>=100&&x<195)font_scroll(1,8);return 1;}
 if(y>=335&&y<358){if(x>=0&&x<301){int which=x<146?10:11;if(!ar_font_library_available()){message("Font import requires Fontconfig and Pango FT2.");return 1;}font_picker_close();picker_open(which);}else if(x>=307&&x<407)font_refresh_ui();else if(x>=413&&x<500)font_apply_choice();else if(x>=505&&x<596)font_picker_close();}return 1;
}
/* Numeric point size picker: presets plus exact 4–144 pt input. */
static char size_input[4];
static const unsigned size_presets[]={8,9,10,11,12,14,16,18,20,22,24,28,32,36,48,72};
static void word_size_open(void){snprintf(size_input,sizeof size_input,"%u",word_current_size());tool_dialog=4;menu.open=menu.hover=-1;}
static ArRect size_box(void){return (ArRect){(win_w-380)/2,(win_h-282)/2,380,282};}
static void size_draw(void){ArRect r=size_box();int x=r.x+12,y=r.y;rect(r.x-2,y-2,r.w+4,r.h+4,INK);rect(r.x,y,r.w,r.h,PAPER);rect(r.x,y,r.w,30,HEADER);label(x,y+8,INK,"Font point size");
 label(x,y+42,INK,model.mode==AR_MODE_SHEET?"Size (6-24 pt)":"Size (4-144 pt)");rect(x+152,y+35,90,26,SELECT);label(x+160,y+42,INK,size_input);
 for(size_t i=0;i<sizeof size_presets/sizeof *size_presets;i++){if(model.mode==AR_MODE_SHEET&&size_presets[i]>24)break;char b[8];snprintf(b,sizeof b,"%u",size_presets[i]);side_button(x+(int)(i%4)*89,y+74+(int)(i/4)*30,83,b,atoi(size_input)==(int)size_presets[i]);}
 side_button(x,y+202,120,"Apply",1);side_button(x+128,y+202,120,"Cancel",0);label(x,y+242,MUTED,"F2 clears | Enter applies | Esc closes");}
static void size_apply(void){unsigned size=(unsigned)atoi(size_input);if(model.mode==AR_MODE_SHEET&&(size<6||size>24)){message("Spreadsheet supports 6 to 24 pt.");return;}if(size<4||size>144){message("Enter a point size from 4 to 144.");return;}word_apply_size(size);tool_dialog=0;}
static void size_key(unsigned long k){if(k&255)return;unsigned sc=(k>>16)&255,ch=(k>>8)&255;size_t n=strlen(size_input);if(sc==1)tool_dialog=0;else if(sc==28||ch==13)size_apply();else if(sc==60)size_input[0]=0;else if((sc==14||ch==8)&&n)size_input[n-1]=0;else if(ch>='0'&&ch<='9'&&n<3){size_input[n]=(char)ch;size_input[n+1]=0;}}
static int size_mouse(int x,int y,int press){if(!press)return 0;ArRect r=size_box();x-=r.x+12;y-=r.y;if(x>=0&&x<356&&y>=74&&y<194){int col=x/89,row=(y-74)/30;if(col<4&&row<4&&x%89<83&&(y-74)%30<23&&(model.mode!=AR_MODE_SHEET||size_presets[row*4+col]<=24)){snprintf(size_input,sizeof size_input,"%u",size_presets[row*4+col]);size_apply();}}else if(y>=202&&y<225){if(x>=0&&x<120)size_apply();else if(x>=128&&x<248)tool_dialog=0;}return 1;}
#endif
