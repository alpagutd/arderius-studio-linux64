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
static void debug_wait(const char *needle){
 struct timespec delay={0,10000000};char log[32768];
 for(int i=0;i<1500;i++){ard_ide_poll();ard_ide_read_log(log,sizeof log);if(strstr(log,needle))return;nanosleep(&delay,NULL);}
 fprintf(stderr,"Missing GDB output: %s\n%s\n",needle,log);assert(0);
}
int main(int argc,char **argv){
 (void)argc;assert(ard_ide_host_init(argv[0]));config_defaults(&ide_config);assert(select_language(1));
 assert(editor_init(&editor,"#include <stdio.h>\nint main(void){puts(\"IDE_C_OK\");return 0;}\n"));source_clean=rad_copy(editor.data);
 /* Edit popup uses real lexer, supports typed prefix and one undo record. */
 assert(editor_init(&editor,"int calculate_total(void){return 5;}\n// calculate_comment\nint main(void){return calcul;}\n"));
 editor.cursor=(size_t)(strstr(editor.data,"calcul;")-editor.data)+6;
 menu("Edit","Code Completion");assert(assist_count==1&&!strcmp(assist_entries[0].name,"calculate_total"));
 handle_key(28UL<<16);assert(strstr(editor.data,"return calculate_total;"));menu("Edit","Undo");assert(strstr(editor.data,"return calcul;"));
 menu("Edit","Document Symbols");assert(assist_count>=2);size_t symbol=assist_entries[0].offset;handle_key(28UL<<16);assert(editor.cursor==symbol);
 assert(editor_init(&editor,"#include <stdio.h>\nint main(void){puts(\"IDE_C_OK\");return 0;}\n")); 
 puts("PASS: lexical completion, comment exclusion, one-step undo and document outline.");
 menu("File","Save As...");enter_value("test.c");assert(source_path&&sourcefile_read("test.c",EDITOR_CAPACITY));
 menu("Edit","Go to Line...");enter_value("2");assert(editor_current_line(&editor)==1);
 menu("Edit","Indent Current Line");assert(!strncmp(editor.data+editor_line_start(&editor,1),"    int",7));
 menu("Edit","Unindent Current Line");assert(!strncmp(editor.data+editor_line_start(&editor,1),"int",3));
 menu("Edit","Replace All...");enter_value("IDE_C_OK");enter_value("IDE_C_UPDATED");assert(strstr(editor.data,"IDE_C_UPDATED"));
 menu("Edit","Undo");assert(strstr(editor.data,"IDE_C_OK"));menu("Edit","Redo");assert(strstr(editor.data,"IDE_C_UPDATED"));
 menu("File","Save");assert(!source_dirty());assert(access("test.c.bak.1",F_OK)==0);
 menu("Build","Run");until_done();assert(strstr(ard_ide_build_message(),"IDE_C_UPDATED"));
 top("Build");item("Build Profile");item("Debug (symbols)");assert(ard_ide_debug_profile());
 menu("Build","Run");until_done();assert(strstr(ard_ide_build_message(),"IDE_C_UPDATED"));
 top("Build");item("Build Profile");item("Release (-O2)");assert(!ard_ide_debug_profile());
 if(ard_ide_debug_available()){
  FILE *f=fopen("debug.c","wb");assert(f);
  fputs("#include <stdio.h>\nint main(void){\n int total=41;\n total++;\n printf(\"DEBUG_TOTAL=%d\\n\",total);\n return 0;\n}\n",f);assert(!fclose(f));
  assert(ard_ide_debug_file(1,"debug.c",4));debug_wait("reason=\"breakpoint-hit\"");assert(ard_ide_debugging());
  assert(ard_ide_debug_command(ARD_DEBUG_LOCALS));debug_wait("name=\"total\",value=\"41\"");
  assert(ard_ide_debug_command(ARD_DEBUG_NEXT));debug_wait("reason=\"end-stepping-range\"");
  assert(ard_ide_debug_command(ARD_DEBUG_LOCALS));debug_wait("name=\"total\",value=\"42\"");
  assert(ard_ide_debug_command(ARD_DEBUG_STACK));debug_wait("stack=[");
  assert(ard_ide_debug_command(ARD_DEBUG_CONTINUE));debug_wait("reason=\"exited-normally\"");
  assert(ard_ide_debug_command(ARD_DEBUG_EXIT));until_done();
  puts("PASS: actual GDB breakpoint, inspect variable, step, stack, continue and exit.");
 }else puts("SKIP local GDB: debugger unavailable (required by CI)");
 menu("View","Compiler Messages");assert(compiler_view);rad_handle_key(1UL<<16);assert(!compiler_view);
 menu("Tools","Toggle Line Numbers");assert(!ide_config.line_numbers);menu("Tools","Toggle Syntax Colors");assert(!ide_config.syntax_highlight);
 menu("File","New File");menu("File","Open File...");click(280,292);assert(ide_browse);
 size_t fi=0;for(;fi<ide_browser.count;fi++)if(!strcmp(ide_browser.items[fi].name,"test.c"))break;assert(fi<ide_browser.count);ide_browser.first=fi;
 click(300,236);assert(strstr(rad_input,"test.c"));click(560,474);assert(!ide_browse&&!rad_input_mode&&strstr(editor.data,"UPDATED"));
 menu("File","Save As...");click(690,292);assert(rad_input_mode==RAD_INPUT_NONE);
 puts("PASS: shared file browser opened real C source via mouse; dialog Cancel works.");
 menu("Edit","Select All");menu("Edit","Copy");menu("Edit","Cut");assert(!editor.length);menu("Edit","Paste");assert(strstr(editor.data,"UPDATED"));
 menu("File","Discard Changes");assert(!source_dirty());
 menu("Form","New Form");assert(rad_ready);top("Components");item("Standard");item("Button");assert(rad_form.count==1);
 /* Geometry changes use the same UI dispatch as the real form. */
 RadComponent *w=&rad_form.components[0];unsigned id=w->id;
 int initial_x=w->x,initial_y=w->y,initial_w=w->width;
 MenuRect canvas=rad_preview_bounds();
 int mx=canvas.x+(w->x+2)*canvas.w/rad_form.width,my=canvas.y+(w->y+2)*canvas.h/rad_form.height;
 rad_preview_mouse(mx,my,257);assert(rad_dragging);
 rad_preview_mouse(mx+16,my+16,1);rad_preview_mouse(mx+16,my+16,0);
 assert(rad_form.components[0].x!=initial_x&&rad_form.components[0].y!=initial_y);
 menu("Edit","Undo");assert(rad_form.components[0].x==initial_x);
 menu("Edit","Redo");assert(rad_form.components[0].x!=initial_x);
 w=&rad_form.components[0];mx=canvas.x+(w->x+w->width)*canvas.w/rad_form.width-2;my=canvas.y+(w->y+w->height)*canvas.h/rad_form.height-2;
 rad_preview_mouse(mx,my,257);assert(rad_dragging&&design_resize);
 rad_preview_mouse(mx+16,my+8,1);rad_preview_mouse(mx+16,my+8,0);
 assert(rad_form.components[0].width>initial_w);
 menu("Form","Duplicate Component");assert(rad_form.count==2&&rad_form.components[1].id!=id);
 menu("Edit","Undo");assert(rad_form.count==1);menu("Edit","Redo");assert(rad_form.count==2);
 top("Form");item("Align Components");item("Right of Form");
 w=&rad_form.components[rad_selected];assert(w->x+w->width==rad_form.width);
 menu("Form","Delete Component");assert(rad_form.count==1);menu("Edit","Undo");assert(rad_form.count==2);
 puts("PASS: drag, resize, align, duplicate, delete and form undo/redo.");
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
 assert(editor_init(&editor,"print('IDE_LUA_OK')"));menu("Build","Compile");until_done();assert(strstr(ard_ide_build_message(),"Lua syntax OK"));menu("Build","Run");until_done();assert(strstr(ard_ide_build_message(),"IDE_LUA_OK"));
 assert(editor_init(&editor,"while true do end"));menu("Build","Run");assert(ard_ide_running());assert(ard_ide_stop());until_done();
#else
 puts("SKIP local embedded Lua: headers unavailable (required by CI)");
#endif
 /* User-facing DB palette: create, type a DDL/DML/SELECT via actual menu
       dialogs, execute, and verify the data result; then use SQL catalog
       Wizard recipes to generate an independent data-bound C application. */
 menu("File","Discard Changes");menu("Database","New Database...");enter_value("user.db");assert(user_sql.db&&sql_visible);
 menu("Database","Edit SQL...");enter_value("CREATE TABLE records(id INTEGER PRIMARY KEY,name TEXT,qty INTEGER)");menu("Database","Execute SQL");assert(!user_sql.grid.error[0]);
 menu("Database","Edit SQL...");enter_value("INSERT INTO records VALUES(1,'Item A',7)");menu("Database","Execute SQL");assert(user_sql.grid.changes==1);
 menu("Database","Edit SQL...");enter_value("SELECT name,qty FROM records");menu("Database","Execute SQL");assert(user_sql.grid.rows==1&&!strcmp(user_sql.grid.cells[0][0],"Item A")&&!strcmp(user_sql.grid.cells[0][1],"7"));
 menu("Database","Close Database");assert(!user_sql.db);
 menu("Tools","Application Wizard");assert(wizard_visible);
 click(650,WIZ_TOP+30);assert(wiz_data&&wiz_db_profile.count==4&&wiz_choice.language==1);
 click(650,WIZ_TOP+80);enter_value("wizard_accounting.c");assert(source_path&&!strcmp(source_path,"wizard_accounting.c")&&!wizard_visible);
 char *generated=sourcefile_read("wizard_accounting.c",EDITOR_CAPACITY);assert(generated&&strstr(generated,"db_app.h")&&strstr(generated,"amount_cents"));free(generated);
 puts("PASS: actual Database palette SQL create/insert/select and catalog-driven C data-app generation.");
 free(source_path);free(source_clean);free(linux_clipboard);free(replace_find);editor_free(&editor);rad_close_document();project_clear();ard_ide_shutdown();
 puts("PASS: actual IDE menu dispatch, source I/O, editor transforms/history, C compile/run, form, SQL project and Wizard.");
 return 0;
}
