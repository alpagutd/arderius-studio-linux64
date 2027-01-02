#include "font_ui.inc"
#include "paper_ui.inc"
/* Action dialogs use the shared painter and input event loop. */
static void pro_open(int which){tool_dialog=which;tool_field=0;if(which==2)tool_field=0;menu.open=menu.hover=-1;tool_note[0]=0;}
static void pro_note(const char *s){snprintf(tool_note,sizeof tool_note,"%s",s);}
static void pro_word_action(int op){
 tool_note[0]=0;Frame *f=word_target();if(!f||!tool_find[0]){pro_note("Enter text to find.");return;}
 const char *s=page_text(&model,f);size_t a=word_lo(),b=word_hi(),k=strlen(tool_find),at;
 if(op==3){size_t count=0;char *r=ar_word_replace_all(s,tool_find,tool_replace,tool_case,tool_whole,&count);if(!r){pro_note("Replacement failed.");return;}
  int good=0;if(count){
   if(!f->rich.count)good=word_replace(0,strlen(s),r,strlen(r));
   else {ArRich rich={0};size_t src=0,dst=0,hit,z=strlen(tool_replace);good=ar_rich_clone(&rich,&f->rich);
    while(good&&ar_word_find(s,tool_find,src,tool_case,tool_whole,&hit)){dst+=hit-src;good=ar_rich_splice(&rich,dst,k,z);dst+=z;src=hit+k;}
    if(good)good=change_text_with_rich(&model,&history,f->id,0,strlen(s),r,strlen(r),&rich);
    ar_rich_free(&rich);if(good){word_cursor=strlen(r);word_selecting=0;dirty=1;}
   }
  }if(good){char m[96];snprintf(m,sizeof m,"%lu occurrences replaced. Undo restores entire edit.",(unsigned long)count);message(m);tool_dialog=0;}
  else pro_note(count?"Replacement failed.":"No matches.");free(r);return;}
 size_t start=word_cursor;
 if(op==2&&a<b&&ar_word_find(s,tool_find,a,tool_case,tool_whole,&at)&&at==a&&b-a==k){if(word_replace(a,b,tool_replace,strlen(tool_replace))){tool_dialog=0;message("Occurrence replaced.");}return;}
 if(!ar_word_find(s,tool_find,start,tool_case,tool_whole,&at)&&!ar_word_find(s,tool_find,0,tool_case,tool_whole,&at)){pro_note("No matches found.");return;}
 if(op==2){if(word_replace(at,at+k,tool_replace,strlen(tool_replace))){tool_dialog=0;message("Occurrence replaced.");}return;}
 word_anchor=at;word_cursor=at+k;word_selecting=1;tool_dialog=0;message("Match selected. F3 finds the next occurrence.");
}
static void pro_find_next(void){if(!tool_find[0]){pro_open(1);return;}pro_word_action(1);if(tool_dialog==0&&tool_note[0])message(tool_note);}
static void pro_go(void){uint32_t r,c;if(!ar_cell_address(tool_address,&r,&c)){pro_note("Enter a valid cell address, for example B25.");return;}row=r;col=c;sheet_anchor_row=r;sheet_anchor_col=c;sheet_multi=0;visible();tool_dialog=0;message("Cell selected.");}
static void pro_arrange(void){
 ArDtpActionResult result=ar_dtp_action_text(&model,&history,current_page,AR_DTP_ARRANGE,tool_address);
 if(result==AR_DTP_REJECTED){pro_note("Invalid IDs, operation or geometry. No objects moved.");return;}
 if(result==AR_DTP_CHANGED)dirty=1;tool_dialog=0;message(result==AR_DTP_CHANGED?"Objects arranged. Undo restores the whole operation.":"Objects already arranged.");
}
static void pro_layers(void){
 if(ar_dtp_action_text(&model,&history,current_page,AR_DTP_NAMED_LAYERS,tool_address)==AR_DTP_REJECTED){pro_note("Invalid layer command, IDs, name or flags.");return;}
 if(!page_frame_editable(&model,page_find(&model,selected)))selected=table_focus=inline_edit=link_from=0;
 dirty=1;tool_address[0]=0;pro_note("Layer updated. Undo/Redo available.");
}
static ArRect pro_box(void){return (ArRect){(win_w-540)/2,(win_h-282)/2,540,282};}
static void pro_draw(void){
 if(tool_dialog==5){paper_draw();return;}if(tool_dialog==6){zoom_draw();return;}

#ifdef ARD_LINUX_TYPOGRAPHY
 if(tool_dialog==3){font_draw();return;}if(tool_dialog==4){size_draw();return;}
#endif
ArRect r=pro_box();int x=r.x+15,y=r.y;
 if(tool_dialog==8){
 rect(r.x-2,y-2,r.w+4,r.h+4,INK);rect(r.x,y,r.w,r.h,PAPER);rect(r.x,y,r.w,32,HEADER);label(x,y+8,INK,"Named layers | back to front");
 size_t n=page_layers_count(&model),first=(size_t)tool_field*3;if(first>=n){tool_field=(int)((n-1)/3);first=(size_t)tool_field*3;}
 for(size_t i=0;i<3&&first+i<n;i++){const ArLayer *q=page_layer_at(&model,first+i);char b[128];snprintf(b,sizeof b,"#%u %.33s  %s %s %s",q->id,q->name,q->flags&1?"Show":"Hide",q->flags&2?"Lock":"Edit",q->flags&4?"Print":"NoPrint");cliptext(x,y+38+(int)i*19,INK,b,62);}
 side_button(x,y+98,100,"Previous",0);side_button(x+110,y+98,100,"Next",0);
 rect(x,y+125,506,26,SELECT);cliptext(x+7,y+130,INK,tool_address,61);
 label(x,y+159,MUTED,"add Name | assign layerID objectIDs | rename ID Name");
 label(x,y+180,MUTED,"flags ID visible lock print (0/1) | up ID | down ID");
 side_button(x,y+208,120,"Apply",1);side_button(x+130,y+208,120,"Close",0);cliptext(x,y+253,WARN,tool_note,62);return;
 }
 if(tool_dialog==7){rect(r.x-2,y-2,r.w+4,r.h+4,INK);rect(r.x,y,r.w,r.h,PAPER);rect(r.x,y,r.w,32,HEADER);label(x,y+8,INK,"Arrange objects on this page");
 label(x,y+45,MUTED,"Operation followed by object IDs (e.g. left 1 2 3)");
 rect(x,y+70,506,28,SELECT);cliptext(x+7,y+76,INK,tool_address,61);
 label(x,y+112,INK,"left / hcenter / right / top / vcenter / bottom");
 label(x,y+134,INK,"distribute-x / distribute-y (3+ IDs), snap (10 units)");
 label(x,y+158,MUTED,"One ID: align to page. Multiple: align to selection.");
 side_button(x,y+192,120,"Apply",1);side_button(x+130,y+192,120,"Cancel",0);cliptext(x,y+248,WARN,tool_note,62);return;}
 rect(r.x-2,y-2,r.w+4,r.h+4,INK);rect(r.x,y,r.w,r.h,PAPER);rect(r.x,y,r.w,32,HEADER);label(x,y+8,INK,tool_dialog==2?"Go to cell":"Find and replace");
 label(x,y+50,INK,tool_dialog==2?"Cell":"Find");rect(x+108,y+44,398,27,tool_field==0?SELECT:BG);cliptext(x+115,y+51,INK,tool_dialog==2?tool_address:tool_find,47);
 if(tool_dialog==2){side_button(x,y+112,110,"Go",1);side_button(x+120,y+112,110,"Cancel",0);label(x,y+88,MUTED,"Enter an address such as B25 or AA1000.");}
 else {label(x,y+88,INK,"Replace");rect(x+108,y+82,398,27,tool_field==1?SELECT:BG);cliptext(x+115,y+89,INK,tool_replace,47);side_button(x,y+123,150,tool_case?"Match case: ON":"Match case: OFF",tool_case);side_button(x+160,y+123,175,tool_whole?"Whole words: ON":"Whole words: OFF",tool_whole);
 side_button(x,y+168,118,"Find next",1);side_button(x+124,y+168,118,"Replace",0);side_button(x+248,y+168,118,"Replace all",0);side_button(x+372,y+168,110,"Close",0);label(x,y+208,MUTED,"Tab switches fields. Enter finds next. Esc closes.");}
 cliptext(x,y+248,WARN,tool_note,62);
}
static void pro_key(unsigned long k){
 if(tool_dialog==5){paper_key(k);return;}if(tool_dialog==6){zoom_key(k);return;}

#ifdef ARD_LINUX_TYPOGRAPHY
 if(tool_dialog==3){font_key(k);return;}if(tool_dialog==4){size_key(k);return;}
#endif
if(k&255)return;unsigned scan=(k>>16)&255,ch=(k>>8)&255;if(scan==1){tool_dialog=0;return;}if(scan==15&&tool_dialog==1){tool_field^=1;return;}if(scan==28||ch==13){if(tool_dialog==2)pro_go();else if(tool_dialog==7)pro_arrange();else if(tool_dialog==8)pro_layers();else pro_word_action(1);return;}char *s=(tool_dialog==2||tool_dialog==7||tool_dialog==8)?tool_address:tool_field?tool_replace:tool_find;size_t n=strlen(s);if(scan==60){*s=0;}else if(scan==14||ch==8){if(n)s[n-1]=0;}else if(ch>=32&&ch<=126&&n+1<sizeof tool_find){s[n]=(char)ch;s[n+1]=0;}tool_note[0]=0;}
static int pro_mouse(int x,int y,int press){
 if(tool_dialog==5)return paper_mouse(x,y,press);if(tool_dialog==6)return zoom_mouse(x,y,press);

#ifdef ARD_LINUX_TYPOGRAPHY
 if(tool_dialog==3)return font_mouse(x,y,press);if(tool_dialog==4)return size_mouse(x,y,press);
#endif
if(!press)return 0;ArRect r=pro_box();x-=r.x+15;y-=r.y;
 if(tool_dialog==8){if(y>=98&&y<121){if(x>=0&&x<100&&tool_field>0)tool_field--;else if(x>=110&&x<210&&(size_t)(tool_field+1)*3<page_layers_count(&model))tool_field++;}else if(y>=208&&y<231){if(x>=0&&x<120)pro_layers();else if(x>=130&&x<250)tool_dialog=0;}return 1;}
 if(tool_dialog==7){if(y>=192&&y<215){if(x>=0&&x<120)pro_arrange();else if(x>=130&&x<250)tool_dialog=0;}return 1;}
 if(x>=108&&x<506&&y>=44&&y<71){tool_field=0;return 1;}
 if(tool_dialog==2){if(y>=112&&y<135){if(x>=0&&x<110)pro_go();else if(x>=120&&x<230)tool_dialog=0;}return 1;}
 if(x>=108&&x<506&&y>=82&&y<109){tool_field=1;return 1;}
 if(y>=123&&y<146){if(x>=0&&x<150)tool_case^=1;else if(x>=160&&x<335)tool_whole^=1;}
 if(y>=168&&y<191){if(x>=0&&x<118)pro_word_action(1);else if(x>=124&&x<242)pro_word_action(2);else if(x>=248&&x<366)pro_word_action(3);else if(x>=372&&x<482)tool_dialog=0;}return 1;
}
