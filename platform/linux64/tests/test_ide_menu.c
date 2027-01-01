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
static void debugger_menu(const char *label){top("Build");item("Debugger");item(label);}
static int row_is(const ArDebugList *l,const char *name,const char *value){
 for(size_t i=0;i<l->count;i++)if(!strcmp(l->rows[i].name,name)&&!strcmp(l->rows[i].value,value))return 1;
 return 0;
}
static void wait_pause(size_t line,size_t after,const char *watch,const char *value){
 struct timespec delay={0,5000000};
 for(int i=0;i<3000;i++){
  ard_ide_poll();debug_sync();const ArDebugModel *d=ard_ide_debug_model();
  if(d->state==ARD_DBG_PAUSED&&d->line==line&&d->stop_revision>after&&d->stack.count&&(!watch||row_is(&d->watches,watch,value)))return;
  nanosleep(&delay,NULL);
 }
 const ArDebugModel *d=ard_ide_debug_model();
 fprintf(stderr,"Pause expected at %zu; actual %zu state %d: %s\n",line,d->line,d->state,ard_ide_build_message());
 for(size_t j=0;j<d->watches.count;j++)fprintf(stderr,"%s = %s\n",d->watches.rows[j].name,d->watches.rows[j].value);
 assert(0);
}
static void wait_local(const char *name,const char *value){
 struct timespec delay={0,5000000};
 for(int i=0;i<2000;i++){
  ard_ide_poll();if(row_is(&ard_ide_debug_model()->locals,name,value))return;
  nanosleep(&delay,NULL);
 }
 fprintf(stderr,"Missing local %s=%s\n",name,value);assert(0);
}
static void test_debug_model(void){
 ArDebugModel m={0};
 assert(ar_debug_row_add(&m.watches,"x","Not evaluated","",1002));
 assert(ar_debug_model_record(&m,"*stopped,reason=\"breakpoint-hit\",frame={func=\"main\",fullname=\"/tmp/test.c\",line=\"5\"}"));
 assert(m.state==ARD_DBG_PAUSED&&m.line==5&&!strcmp(m.path,"/tmp/test.c"));
 assert(ar_debug_model_record(&m,"^done,variables=[{name=\"x\",value=\"a,b{}[]\"},{name=\"y\",value=\"42\"}]"));
 assert(row_is(&m.locals,"x","a,b{}[]")&&row_is(&m.locals,"y","42"));
 assert(ar_debug_model_record(&m,"^done,stack=[frame={level=\"0\",func=\"main\",file=\"test.c\",line=\"5\"}]"));
 assert(m.stack.count==1&&!strcmp(m.stack.rows[0].path,"test.c"));
 assert(!ar_debug_model_record(&m,"1001^done,value=\"stale\""));
 assert(ar_debug_model_record(&m,"1002^done,value=\"42\"")&&row_is(&m.watches,"x","42"));
 assert(ar_debug_model_record(&m,"^done,variables=[]")&&!m.locals.count);
 assert(ar_debug_model_record(&m,"^done,register-names=[\"rax\",\"rbx\"]"));
 assert(ar_debug_model_record(&m,"^done,register-values=[{number=\"0\",value=\"0x2a\"}]"));
 assert(row_is(&m.registers,"rax","0x2a"));
 assert(ar_debug_model_record(&m,"10^done,memory=[{begin=\"0x1000\",contents=\"01020304\"}]"));
 assert(row_is(&m.memory,"0x1000","01 02 03 04"));
 assert(ar_debug_model_record(&m,"^done,threads=[{id=\"1\",state=\"stopped\",frame={func=\"main\"}}]")&&m.threads.count==1);
 assert(ar_debug_model_record(&m,"*running,thread-id=\"all\""));
 assert(m.state==ARD_DBG_RUNNING);ar_debug_model_clear(&m);
 puts("PASS: debugger MI model, nested/comma values, empty variables and late watch token isolation.");
}
static void wait_inspection(const ArDebugList *list){
 struct timespec t={0,5000000};for(int i=0;i<2000&&!list->count;i++){ard_ide_poll();nanosleep(&t,NULL);}assert(list->count);
}
static void test_native_debugger(void){
 if(!ard_ide_debug_available())return;
 FILE *f=fopen("conditional.c","wb");assert(f);
 fputs("#include <stdio.h>\nint main(void){\n for(int i=0;i<4;i++){\n  printf(\"NATIVE_I=%d\\n\",i);\n }\n return 0;\n}\n",f);assert(!fclose(f));
 assert(ard_ide_breakpoint_condition("conditional.c",4,"i == 2"));
 assert(ard_ide_watch_add("i"));size_t stop=ard_ide_debug_model()->stop_revision;
 assert(ard_ide_debug_file(1,"conditional.c",0));wait_pause(4,stop,"i","2");
 wait_local("i","2");
 const ArDebugModel *d=ard_ide_debug_model();
 assert(ard_ide_debug_memory("&i"));wait_inspection(&d->memory);assert(d->memory.count==4&&strstr(d->memory.rows[0].value,"02 00 00 00"));
 assert(ard_ide_debug_inspect(ARD_INSPECT_REGISTERS));wait_inspection(&d->registers);assert(d->registers.count>8);
 assert(ard_ide_debug_inspect(ARD_INSPECT_THREADS));wait_inspection(&d->threads);assert(d->trace.count>=1);
 assert(ard_ide_debug_report("native-debug-report.txt"));
 assert(ard_ide_debug_command(ARD_DEBUG_CONTINUE));
 debug_wait("reason=\"exited-normally\"");assert(ard_ide_debug_command(ARD_DEBUG_EXIT));until_done();
 assert(ard_ide_breakpoint_toggle("conditional.c",4));ard_ide_watch_clear();
 puts("PASS: native C conditional breakpoint skips earlier loop iterations and populates live watch/local model.");
 if(ard_ide_tool_available(0)){
  f=fopen("native-debug.pas","wb");assert(f);
  fputs("program native_debug;\nvar n: Integer;\nbegin\n n:=41;\n n:=n+1;\n writeln('PASCAL_DEBUG_OK=',n);\nend.\n",f);assert(!fclose(f));
  stop=ard_ide_debug_model()->stop_revision;assert(ard_ide_debug_file(0,"native-debug.pas",5));
  wait_pause(5,stop,NULL,NULL);assert(ard_ide_debug_command(ARD_DEBUG_CONTINUE));
  debug_wait("PASCAL_DEBUG_OK=42");debug_wait("reason=\"exited-normally\"");assert(ard_ide_debug_command(ARD_DEBUG_EXIT));until_done();
  puts("PASS: native Free Pascal DWARF source breakpoint and actual execution.");
 }
}
static void test_lua_debugger(void){
 menu("File","Discard Changes");menu("File","New File");
 assert(editor_init(&editor,"local total=10\nlocal function calc(x)\n  local doubled=x*2\n  local info={value=doubled}\n  return info.value\nend\nlocal result=calc(total)\ntotal=result+1\nprint('LUA_DEBUG_OK',total)\n"));
 menu("File","Save As...");enter_value("trace.lua");assert(active_language==2&&!source_dirty());
 editor.cursor=editor_line_start(&editor,6);
 debugger_menu("Toggle Breakpoint");assert(ard_ide_has_breakpoint("trace.lua",7));
 debugger_menu("Add Watch...");enter_value("total");
 debugger_menu("Add Watch...");enter_value("info.value");
 debugger_menu("Add Watch...");enter_value("x");
 size_t stop=ard_ide_debug_model()->stop_revision;
 debugger_menu("Run with Breakpoints");assert(debug_panel);
 wait_pause(7,stop,"total","10");assert(editor_current_line(&editor)==6);
 stop=ard_ide_debug_model()->stop_revision;debugger_menu("Step Into (F7)");
 wait_pause(3,stop,"x","10");assert(ard_ide_debug_model()->stack.count>=2);
 stop=ard_ide_debug_model()->stop_revision;debugger_menu("Step Over (F8)");
 wait_pause(4,stop,"x","10");
 stop=ard_ide_debug_model()->stop_revision;debugger_menu("Step Over (F8)");
 wait_pause(5,stop,"info.value","20");
 debugger_menu("Call Stack (F10)");assert(debug_tab==DBG_STACK);
 click(250,442);assert(ard_ide_debug_model()->selected_frame==1);wait_local("total","10");
 click(250,425);assert(ard_ide_debug_model()->selected_frame==0);wait_local("doubled","20");
 stop=ard_ide_debug_model()->stop_revision;debugger_menu("Step Out (F6)");
 wait_pause(8,stop,"total","10");
 debugger_menu("Continue (F5)");until_done();assert(strstr(ard_ide_build_message(),"LUA_DEBUG_OK"));
 debugger_menu("Clear Watches");assert(!ard_ide_debug_model()->watches.count);
 debugger_menu("Debugger Panel");assert(!debug_panel);
 menu("File","New File");assert(editor_init(&editor,"local value=17\nerror('test runtime error')\n"));
 menu("File","Save As...");enter_value("error.lua");
 editor.cursor=0;stop=ard_ide_debug_model()->stop_revision;
 debugger_menu("Run to Cursor");wait_pause(1,stop,NULL,NULL);
 stop=ard_ide_debug_model()->stop_revision;debugger_menu("Continue (F5)");wait_pause(2,stop,NULL,NULL);wait_local("value","17");assert(!strcmp(ard_ide_debug_model()->reason,"lua-error"));
 debugger_menu("Continue (F5)");until_done();
 char log[4096];ard_ide_read_log(log,sizeof log);assert(strstr(log,"test runtime error"));
 debugger_menu("Debugger Panel");
 menu("File","New File");assert(editor_init(&editor,"local n=0\nwhile true do n=n+1 end\n"));
 menu("File","Save As...");enter_value("pause.lua");editor.cursor=0;
 stop=ard_ide_debug_model()->stop_revision;debugger_menu("Run to Cursor");wait_pause(1,stop,NULL,NULL);
 debugger_menu("Continue (F5)");
 struct timespec delay={0,5000000};for(int i=0;i<1000&&ard_ide_debug_model()->state!=ARD_DBG_RUNNING;i++){ard_ide_poll();nanosleep(&delay,NULL);}
 stop=ard_ide_debug_model()->stop_revision;debugger_menu("Pause");wait_pause(2,stop,NULL,NULL);assert(!strcmp(ard_ide_debug_model()->reason,"interrupt"));
 debugger_menu("End Session");until_done();debugger_menu("Debugger Panel");
 puts("PASS: real Lua debugger UI, breakpoints, locals, watches, stack frame selection, step into/over/out and runtime error.");
}
static void verify_menu(const char *label){top("Build");item("Verify");item(label);}
static void fixture(const char *file,const char *data){FILE *f=fopen(file,"wb");assert(f);assert(fputs(data,f)>=0);assert(!fclose(f));}
static void verify_log(const char *needle){char b[65536];ard_ide_read_log(b,sizeof b);if(!strstr(b,needle)){fprintf(stderr,"Missing verification evidence: %s\n%s\n",needle,b);assert(0);}}
static void verify_done(void){until_done();assert(compiler_view);rad_handle_key(1UL<<16);assert(!compiler_view);}
static void test_verification(void){
 fixture("check.c","#include <stdio.h>\nstatic int twice(int a){return a*2;}\nint main(void){int n=twice(21); if(n==42) puts(\"VERIFY_OK\"); else puts(\"UNREACHED\"); return 0;}\n");
 assert(source_open("check.c")&&active_language==1);
 verify_menu("Execution Benchmark");verify_done();verify_log("Peak RSS");verify_log("VERIFY_OK");
 fixture("c-expected.txt","VERIFY_OK\n");fixture("c-suite.tsv","native smoke\t0\t-\tc-expected.txt\t5\n");
 verify_menu("Run Regression Suite...");enter_value("c-suite.tsv");verify_done();verify_log("Regression: 1/1 passed");
 if(ard_ide_verify_available(1,ARD_VERIFY_VALGRIND)){verify_menu("Valgrind Memcheck");verify_done();verify_log("ERROR SUMMARY: 0 errors");}
 if(ard_ide_verify_available(1,ARD_VERIFY_COVERAGE)){verify_menu("Source Coverage");verify_done();verify_log("Source line / branch coverage");verify_log("function main called 1");
  size_t total=ard_ide_log_page(0,0,NULL,0),line=0;char path[4096];int found=0;
  for(size_t i=0;i<total;i++)if(ard_ide_log_source(i,path,sizeof path,&line)&&strstr(path,"check.c")&&line==3){found=1;break;}
  assert(found);
 }
 if(ard_ide_verify_available(1,ARD_VERIFY_PROFILE)){verify_menu("Function Profile");verify_done();verify_log("Flat profile");verify_log("twice");}
 fixture("bad-memory.c","#include <stdlib.h>\nint main(void){volatile int *p=malloc(sizeof(int));p[1]=42;free((void*)p);return 0;}\n");
 assert(source_open("bad-memory.c"));
 /* LeakSanitizer cannot inspect this local sandbox under ptrace. ASan/UBSan
    still run here; real CI uses default LSAN behavior. */
 if(!getenv("CI"))setenv("ASAN_OPTIONS","detect_leaks=0",1);
 verify_menu("Runtime Memory Checks");verify_done();verify_log("heap-buffer-overflow");verify_log("FAILED");
 fixture("check.lua","local n=tonumber(io.read())\nprint(n*2)\n");
 fixture("input1.txt","21\n");fixture("input2.txt","7\n");fixture("expected1.txt","42\n");fixture("expected2.txt","14\n");
 fixture("suite.tsv","double 21\t0\tinput1.txt\texpected1.txt\t5\ndouble 7\t0\tinput2.txt\texpected2.txt\t5\n");
 assert(source_open("check.lua")&&active_language==2);
 verify_menu("Run Regression Suite...");enter_value("suite.tsv");verify_done();verify_log("Regression: 2/2 passed");
 fixture("expected2.txt","WRONG\n");
 verify_menu("Run Regression Suite...");enter_value("suite.tsv");verify_done();verify_log("Regression: 1/2 passed");verify_log("First output difference");
 verify_menu("Export LLM Debug Report...");enter_value("evidence.txt");
 char *report=sourcefile_read("evidence.txt",1024*1024);assert(report&&strstr(report,"Regression: 1/2 passed")&&strstr(report,"Review"));free(report);
 assert(!ard_ide_debug_report("evidence.txt"));
 verify_menu("Create Suite Template...");enter_value("new-suite.tsv");assert(access("new-suite.tsv",F_OK)==0);
 fixture("coverage.lua","local function twice(x)\n return x*2\nend\nlocal n=twice(21)\nif n~=42 then\n error('unreached')\nend\nprint(n)\n");
 assert(source_open("coverage.lua"));verify_menu("Source Coverage");verify_done();verify_log("Discovered executable lines:");verify_log("hits=0");
 verify_menu("Function Profile");verify_done();verify_log("instruction-samples=");
 verify_menu("Lua Line Trace");verify_done();verify_log("TRACE ");verify_log("Lua line trace: COMPLETE");
 fixture("loop-test.lua","while true do end\n");fixture("timeout-suite.tsv","timeout\t0\t-\t-\t1\n");assert(source_open("loop-test.lua"));
 verify_menu("Run Regression Suite...");enter_value("timeout-suite.tsv");verify_done();verify_log("timeout");verify_log("Regression: 0/1 passed");
 if(ard_ide_tool_available(0)){
  fixture("verify.pas","program verify_pas; begin writeln('PASCAL_VERIFY_OK'); end.\n");
  fixture("pas-expected.txt","PASCAL_VERIFY_OK\n");fixture("pas-suite.tsv","pascal smoke\t0\t-\tpas-expected.txt\t5\n");assert(source_open("verify.pas"));
  verify_menu("Run Regression Suite...");enter_value("pas-suite.tsv");verify_done();verify_log("Regression: 1/1 passed");
  fixture("bad-range.pas","program bad_range; var i:longint; a:array[1..2] of integer; begin i:=3; a[i]:=1; end.\n");assert(source_open("bad-range.pas"));
  verify_menu("Runtime Memory Checks");verify_done();verify_log("Runtime error 201");
 }
 /* A native crash must leave a signal result even without GDB. */
 fixture("crash.c","#include <signal.h>\nint main(void){raise(SIGSEGV);return 0;}\n");
 assert(source_open("crash.c"));menu("Build","Run");until_done();assert(strstr(ard_ide_build_message(),"Signal 11"));
 assert(ard_ide_debug_report("crash-report.txt"));report=sourcefile_read("crash-report.txt",1024*1024);assert(report&&strstr(report,"Signal 11"));free(report);
 puts("PASS: actual IDE verification menus: benchmark, GCC coverage and gprof, ASan error, fixture regression pass/fail, report, Lua analysis, crash evidence.");
}
static void test_team_git(void){
 char previous[4096];assert(getcwd(previous,sizeof previous));
 assert(!mkdir("team-git-test",0700));assert(!chdir("team-git-test"));
 mode_t mask=umask(077);
 assert(system("git init -q --initial-branch=main && git config user.name Test && git config user.email test@example.invalid")==0);
 fixture("source.c","int f(void){return 42;}\n");
 assert(system("git add source.c && git commit -q -m initial")==0);
 fixture("source.c","int f(void){return 43;}\n");
 umask(mask);
 top("Project");item("Team / Git");item("Status");
 assert(compiler_view==2&&team_result.code==0&&strstr(team_result.text,"## main")&&strstr(team_result.text," M source.c"));
 top("Project");item("Team / Git");item("Diff");
 assert(compiler_view==2&&team_result.code==0&&strstr(team_result.text,"+int f(void){return 43;}"));
 draw_interface();assert(compiler_total>0&&strstr(compiler_log,"return 43"));
 assert(rad_handle_key(1UL<<16));assert(!compiler_view&&!team_result.text);
 assert(!chdir(previous));
 puts("PASS: real Git engine, X11 project menu status and diff, scrollable output and close");
}
int main(int argc,char **argv){
 (void)argc;assert(ard_ide_host_init(argv[0]));config_defaults(&ide_config);assert(select_language(1));
 assert(editor_init(&editor,"#include <stdio.h>\nint main(void){puts(\"IDE_C_OK\");return 0;}\n"));source_clean=rad_copy(editor.data);
 click(480,65);assert(ide_display.open==1);click(480,81+22+8);assert(!ide_display.open&&ide_display.family==1&&!strcmp(getenv("ARDERIUS_UI_FONT"),"Sans"));
 click(555,65);assert(ide_display.open==2);click(555,81+3*22+8);assert(!ide_display.open&&ide_display.point==3&&!strcmp(getenv("ARDERIUS_UI_POINT"),"11"));
 unsetenv("ARDERIUS_UI_FONT");unsetenv("ARDERIUS_UI_POINT");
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
 test_debug_model();test_native_debugger();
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
 menu("Project","Set Main File");assert(ard_ide_watch_add("project_value"));assert(ard_ide_breakpoint_toggle("test.c",2));project_dirty=1;menu("Project","Save Project As...");enter_value("demo.db");assert(access("demo.db",F_OK)==0);
 menu("Project","Close Project");assert(!project_active);
 menu("Project","Open Project...");enter_value("demo.db");assert(project_active&&project_files.count==1);assert(ard_ide_has_breakpoint("test.c",2)&&row_is(&ard_ide_debug_model()->watches,"project_value","Not evaluated"));puts("PASS: breakpoint and watch settings round-trip in SQLite project transaction.");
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
 test_lua_debugger();
 test_verification();
 test_team_git();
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
