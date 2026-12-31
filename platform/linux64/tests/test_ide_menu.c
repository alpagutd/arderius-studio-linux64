#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <time.h>
#include <unistd.h>
#define main ide_application_main
#include "../../../studio-preview/0.01/ide/src/ide.c"
#undef main
static unsigned long mouse_xy,mouse_event;
unsigned long _ksys0(unsigned long a){(void)a;return 0;}
unsigned long _ksys1(unsigned long a,unsigned long b){if(a==SF_MOUSE_GET)return b==SSF_WINDOW_POSITION?mouse_xy:mouse_event;return 0;}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
#ifdef ARD_TEST_NO_LUA
/* Host-only UI test when Lua development headers are absent. Native/CI
   always links the real embedded runtime and tests the Lua menu too. */
int lua_runtime_run(const char *source,size_t n,char *out,size_t cap){(void)source;(void)n;snprintf(out,cap,"Host test: Lua SDK unavailable");return -1;}
#endif
static void click(int x,int y){mouse_xy=((unsigned long)(unsigned short)x<<16)|(unsigned short)y;mouse_event=1UL<<8;handle_mouse();}
static void top(const char *label){
 for(size_t i=0;i<menu_group_count();++i)if(!strcmp(menu_group(i)->label,label)){MenuRect r=menu_header_rect(i);click(r.x+5,r.y+5);return;}
 assert(0);
}
static void item(const char *label){
 assert(menu_state.depth>0);MenuLevel *l=&menu_state.levels[menu_state.depth-1];
 for(size_t i=0;i<l->count;++i)if(l->items[i].label&&!strcmp(l->items[i].label,label)){
     assert(menu_item_enabled(&l->items[i],menu_action_enabled));
     MenuRect r=menu_row_rect(l,i);click(r.x+5,r.y+5);return;}
 assert(0);
}
static void menu(const char *a,const char *b){top(a);item(b);}
static void enter_value(const char *s){assert(rad_input_mode!=RAD_INPUT_NONE);for(;*s;++s)assert(rad_handle_key((unsigned long)(unsigned char)*s<<8));assert(rad_handle_key(28UL<<16));}
static void until_done(void){
 struct timespec delay={0,10000000};
 for(int i=0;i<2000&&ard_ide_running();++i){ard_ide_poll();nanosleep(&delay,NULL);}
 assert(!ard_ide_running());char log[4096];ard_ide_read_log(log,sizeof log);printf("%s\n%s\n",ard_ide_build_message(),log);
}
int main(int argc,char **argv){
 (void)argc;assert(ard_ide_host_init(argv[0]));config_defaults(&ide_config);assert(select_language(1));
 assert(editor_init(&editor,"#include <stdio.h>\nint main(void){puts(\"IDE_C_OK\");return 0;}\n"));source_clean=rad_copy(editor.data);
 menu("File","Save As...");enter_value("test.c");assert(source_path&&sourcefile_read("test.c",EDITOR_CAPACITY));
 menu("Edit","Go to Line...");enter_value("2");assert(editor_current_line(&editor)==1);
 menu("Edit","Indent Current Line");assert(!strncmp(editor.data+editor_line_start(&editor,1),"    int",7));
 menu("Edit","Unindent Current Line");assert(!strncmp(editor.data+editor_line_start(&editor,1),"int",3));
 menu("Edit","Replace All...");enter_value("IDE_C_OK");enter_value("IDE_C_UPDATED");assert(strstr(editor.data,"IDE_C_UPDATED"));
 menu("Edit","Undo");assert(strstr(editor.data,"IDE_C_OK"));menu("Edit","Redo");assert(strstr(editor.data,"IDE_C_UPDATED"));
 menu("File","Save");assert(!source_dirty());assert(access("test.c.bak.1",F_OK)==0);
 menu("Build","Run");until_done();assert(strstr(ard_ide_build_message(),"IDE_C_UPDATED"));
 menu("View","Compiler Messages");assert(compiler_view);rad_handle_key(1UL<<16);assert(!compiler_view);
 menu("Tools","Toggle Line Numbers");assert(!ide_config.line_numbers);menu("Tools","Toggle Syntax Colors");assert(!ide_config.syntax_highlight);
 menu("File","New File");menu("File","Open File...");enter_value("test.c");assert(strstr(editor.data,"UPDATED"));
 menu("Edit","Select All");menu("Edit","Copy");menu("Edit","Cut");assert(!editor.length);menu("Edit","Paste");assert(strstr(editor.data,"UPDATED"));
 menu("File","Discard Changes");assert(!source_dirty());
 menu("Form","New Form");assert(rad_ready);top("Components");item("Standard");item("Button");assert(rad_form.count==1);
 menu("Form","Save Form As...");enter_value("button.frm");assert(access("button.frm",F_OK)==0);
 menu("Form","Generate Source...");enter_value("button.c");assert(access("button.c",F_OK)==0);
 menu("Form","Close Form");assert(!rad_ready);
 menu("Project","New Empty Project");assert(project_active);menu("Project","Add File...");enter_value("test.c");assert(project_files.count==1);
 menu("Project","Set Main File");menu("Project","Save Project As...");enter_value("demo.db");assert(access("demo.db",F_OK)==0);
 menu("Project","Close Project");assert(!project_active);
 menu("Project","Open Project...");enter_value("demo.db");assert(project_active&&project_files.count==1);
 menu("Project","Close Project");assert(!project_active);
 menu("Tools","Application Wizard");assert(wizard_visible&&wiz_preview.count>0);wizard_close();
 if(ard_ide_tool_available(0)){
     menu("File","New File");top("Project");item("Language");item("Pascal");
     assert(editor_init(&editor,"program demo; begin writeln('IDE_PASCAL_OK'); end.\n"));
     menu("File","Save As...");enter_value("test.pas");menu("Build","Run");until_done();assert(strstr(ard_ide_build_message(),"IDE_PASCAL_OK"));
 }else puts("SKIP local Free Pascal: compiler not installed (required by CI)");
#ifndef ARD_TEST_NO_LUA
 menu("File","New File");top("Project");item("Language");item("Lua");
 assert(editor_init(&editor,"print('IDE_LUA_OK')"));menu("Build","Run");assert(strstr(status_message,"IDE_LUA_OK"));
#else
 puts("SKIP local embedded Lua: headers unavailable (required by CI)");
#endif
 free(source_path);free(source_clean);free(linux_clipboard);free(replace_find);editor_free(&editor);rad_close_document();project_clear();ard_ide_shutdown();
 puts("PASS: actual IDE menu dispatch, source I/O, editor transforms/history, C compile/run, form, SQL project and Wizard.");
 return 0;
}
