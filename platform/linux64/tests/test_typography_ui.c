#define main office_entry
#include "../../../studio-preview/media-workspace-next/app/main.c"
#undef main
#include <assert.h>
#include <unistd.h>
unsigned long _ksys0(unsigned long a){(void)a;return 0;}
unsigned long _ksys1(unsigned long a,unsigned long b){(void)a;(void)b;return 0;}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
void *ar_linux_cairo_context(void){return NULL;}
static void toolbar_click(int x,int y){ui_pos=((unsigned long)x<<16)|(unsigned)y;ui_event=257;assert(word_mouse());}
int main(void){
 ar_history_init(&history,4u*1024u*1024u);page_init(&model);assert(page_new(&model,AR_MODE_WORD));has_doc=1;mode_refresh();
 Frame *f=page_word(&model);assert(page_set_text(&model,f->id,"WWW iii Caf\xc3\xa9"));
 assert(word_layout());assert(word_shaped==ar_type_available());
 if(word_shaped){
  size_t count=word_lines.count;int before=word_type.width;
  win_w=1280;assert(word_layout());assert(word_lines.count==count&&word_type.width==before);
  word_cursor=strlen(page_text(&model,f));word_key(14UL<<16);assert(!strcmp(page_text(&model,f),"WWW iii Caf"));
  word_undo(0);assert(!strcmp(page_text(&model,f),"WWW iii Caf\xc3\xa9"));
  word_cursor=4;word_layout();int x=word_x+(int)lround(ar_type_x(&word_type,0,4)*word_zoom);
  ui_pos=((unsigned long)x<<16)|(unsigned)word_y;ui_event=257;assert(word_mouse());assert(word_cursor==4);
  word_anchor=0;word_cursor=3;word_selecting=1;run_menu(M_WORD_BOLD);run_menu(M_WORD_FONT1);run_menu(M_WORD_ITALIC);run_menu(M_WORD_LARGER);
  assert(ar_rich_at(&f->rich,0).bold&&ar_rich_at(&f->rich,0).italic&&ar_rich_at(&f->rich,0).font==1);
  assert(!ar_rich_at(&f->rich,3).mask);assert(word_layout());
  run_menu(M_STYLE_TITLE);assert(ar_rich_at(&f->rich,0).size==28&&ar_rich_at(&f->rich,3).align==1);
  run_menu(M_UNDO);assert(!ar_rich_at(&f->rich,3).mask&&ar_rich_at(&f->rich,0).font==1);word_anchor=0;word_cursor=3;word_selecting=1;
  word_clip_action(2);word_move(strlen(frame_text(f)),0);word_clip_action(3);assert(ar_rich_at(&f->rich,strlen(frame_text(f))-1).italic);
  word_undo(0);assert(!strcmp(frame_text(f),"WWW iii Caf\xc3\xa9"));
  strcpy(tool_find,"WWW");strcpy(tool_replace,"Heading");word_cursor=0;word_selecting=0;pro_word_action(3);assert(!strncmp(frame_text(f),"Heading",7)&&ar_rich_at(&f->rich,6).italic);word_undo(0);
  word_anchor=0;word_cursor=3;word_selecting=1;toolbar_click(400,64);assert(tool_dialog==3&&font_count);
  font_key((unsigned long)'s'<<8);for(size_t i=0;i<font_count;i++)assert(ar_font_match(font_catalog.names[font_hits[i]],"s"));
  font_key(60UL<<16);assert(font_count==font_catalog.count);font_scroll(1,font_count);assert(font_selected==font_count-1);
  char *chosen=malloc(strlen(font_choice())+1);assert(chosen);strcpy(chosen,font_choice());font_key(28UL<<16);assert(!tool_dialog&&!strcmp(ar_rich_font_name(&f->rich,ar_rich_at(&f->rich,0).font),chosen));free(chosen);
  toolbar_click(536,64);assert(tool_dialog==4);ArRect sizes=size_box();assert(size_mouse(sizes.x+12+2*89+20,sizes.y+74+3*30+10,1));assert(!tool_dialog&&ar_rich_at(&f->rich,0).size==48);word_undo(0);
  word_anchor=0;word_cursor=3;word_selecting=1;
  toolbar_click(660,64);assert(ar_rich_at(&f->rich,0).under);word_undo(0);word_anchor=0;word_cursor=3;word_selecting=1;
  word_clip_action(2);word_move(strlen(frame_text(f)),0);word_clip_action(3);assert(!strcmp(ar_rich_font_name(&f->rich,ar_rich_at(&f->rich,0).font),ar_rich_font_name(&f->rich,ar_rich_at(&f->rich,strlen(frame_text(f))-1).font)));
  word_reset();barrier();assert(page_new(&model,AR_MODE_WORD));f=page_word(&model);word_apply_font("Arbitrary Empty Font");word_apply_size(22);assert(word_replace(0,0,"abc",3));assert(ar_rich_at(&f->rich,0).size==22);assert(!strcmp(ar_rich_font_name(&f->rich,ar_rich_at(&f->rich,0).font),"Arbitrary Empty Font"));
  word_reset();barrier();assert(page_new(&model,AR_MODE_SHEET));model.mode=AR_MODE_SHEET;page_mode=0;win_w=800;dirty=0;mode_refresh();sheet_select(0,0,0);sheet_select(2,1,1);assert(sheet_set(&model.data.sheet,0,0,"=2+3"));
  ui_pos=((unsigned long)(CHART_X-130)<<16)|89;ui_event=257;assert(mouse()&&tool_dialog==3&&font_count);font_key(28UL<<16);assert(!tool_dialog&&page_sheet_font(&model,0,0).font&&page_sheet_font(&model,2,1).font&&!page_sheet_font(&model,3,1).font);
  ui_pos=((unsigned long)(CHART_X-35)<<16)|89;ui_event=257;assert(mouse()&&tool_dialog==4);strcpy(size_input,"16");size_apply();assert(page_sheet_font(&model,0,0).point==16&&page_sheet_font(&model,2,1).point==16&&!page_sheet_font(&model,3,1).point&&!tool_dialog&&dirty);
  assert(ar_history_undo(&history,&model)&&!page_sheet_font(&model,0,0).point);assert(ar_history_redo(&history,&model)&&page_sheet_font(&model,0,0).point==16);assert(sheet_value(&model.data.sheet,0,0).number==5);
  char style_path[256];snprintf(style_path,sizeof style_path,"/tmp/ard-toolbar-sheet-%ld.arp",(long)getpid());assert(page_save(&model,style_path));PageDoc reopened;page_init(&reopened);assert(page_load(&reopened,style_path)&&page_sheet_font(&reopened,1,1).point==16&&sheet_value(&reopened.data.sheet,0,0).number==5);page_free(&reopened);remove(style_path);
  word_reset();barrier();assert(page_new(&model,AR_MODE_DTP));Frame *frame=page_add(&model,0,F_TEXT,(ArRect){10,10,300,180});assert(frame);selected=frame->id;assert(page_set_text(&model,selected,"Linked story"));page_mode=1;mode_refresh();edit_text();assert(story_edit_id==selected&&word_target()==frame);
  word_anchor=0;word_cursor=6;word_selecting=1;run_menu(M_WORD_UNDER);assert(ar_rich_at(&frame->rich,0).under&&!ar_rich_at(&frame->rich,6).mask);run_menu(M_STYLE_H2);assert(ar_rich_at(&frame->rich,0).size==16&&ar_rich_at(&frame->rich,6).bold);
  word_key(1UL<<16);assert(!story_edit_id&&model.mode==AR_MODE_DTP);
  Frame *graphic=page_add(&model,0,F_ELLIPSE,(ArRect){330,30,100,80});assert(graphic);uint32_t gid=graphic->id;
  assert(enabled(M_ARRANGE));run_menu(M_ARRANGE);assert(tool_dialog==7);
  snprintf(tool_address,sizeof tool_address,"top %u %u",selected,gid);pro_key(28UL<<16);
  assert(!tool_dialog&&page_find(&model,gid)->transform.rect.y==10);
  run_menu(M_UNDO);assert(page_find(&model,gid)->transform.rect.y==30);
  run_menu(M_REDO);assert(page_find(&model,gid)->transform.rect.y==10);
 }
 word_reset();word_clip_free();ui_cleanup();barrier();page_free(&model);puts("PASS: Word workspace proportional layout, zoom, UTF-8 deletion and undo, mouse hit selection; portable fallback");return 0;
}
