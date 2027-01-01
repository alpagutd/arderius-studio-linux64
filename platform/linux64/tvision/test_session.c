/* Tests the actual shared runtime, not a pretend debugger or GUI stub. */
#define _XOPEN_SOURCE 700
#include "session.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
static void delay(void){struct timespec ts={0,20000000};nanosleep(&ts,NULL);}
static void wait_for(ArTuiSession *s,int paused){
    for(int i=0;i<1000;i++){
        ar_tui_poll(s);
        if(paused?(ard_ide_debug_model()->state==ARD_DBG_PAUSED):!ard_ide_running())return;
        delay();
    }
    fprintf(stderr,"Timeout: %s\n",ard_ide_build_message());abort();
}
int main(int argc,char **argv){
    (void)argc;
    char temp[]="/tmp/ard-tui-test.XXXXXX";assert(mkdtemp(temp));
    assert(chdir(temp)==0);assert(ard_ide_host_init(argv[0]));
    ArTuiSession s;assert(ar_tui_init(&s));assert(ar_tui_new(&s,2,0));
    assert(ar_tui_insert(&s,"local a=20\nlocal b=22\nprint(a+b)\n"));
    assert(!ar_tui_new(&s,1,0));assert(!ar_tui_start(&s,AR_TUI_RUN,NULL));
    assert(ar_tui_save(&s,"main.lua",0)==1);
    assert(ar_tui_insert(&s,"--changed"));assert(ar_tui_history(&s,0));
    assert(ar_tui_history(&s,1));assert(ar_tui_history(&s,0));
    assert(ar_tui_save(&s,"main.lua",0)==-1);assert(ar_tui_save(&s,"main.lua",1)==1);
    assert(ar_tui_open(&s,"main.lua",0));assert(!ar_tui_open(&s,"no-file.lua",0));
    assert(strstr(s.editor.data,"print(a+b)"));
    assert(ard_ide_breakpoint_toggle(s.path,3));
    assert(ard_ide_watch_add("a"));
    assert(ar_tui_start(&s,AR_TUI_DEBUG,NULL));
    assert(!ar_tui_insert(&s,"cannot edit during debug"));assert(!ar_tui_save(&s,"bad.lua",0));assert(!ar_tui_open(&s,"main.lua",1));
    wait_for(&s,1);assert(ard_ide_debug_model()->line==3);assert(editor_current_line(&s.editor)==2);
    for(int i=0;i<100&&ard_ide_debug_model()->locals.count==0;i++){ar_tui_poll(&s);delay();}
    assert(ard_ide_debug_model()->locals.count>0);
    assert(ard_ide_debug_command(ARD_DEBUG_CONTINUE));wait_for(&s,0);
    assert(ar_tui_start(&s,ARD_VERIFY_MEASURE,NULL));wait_for(&s,0);
    char log[8192];ard_ide_read_log(log,sizeof log);assert(strstr(log,"42"));
    assert(ard_ide_debug_report("report.txt"));assert(!ard_ide_debug_report("report.txt"));
    assert(ar_tui_new(&s,1,0));assert(ar_tui_insert(&s,"#include <stdio.h>\nint main(void){puts(\"native-ok\");return 0;}\n"));
    assert(ar_tui_save(&s,"main.c",0)==1);assert(ar_tui_start(&s,AR_TUI_RUN,NULL));wait_for(&s,0);
    ard_ide_read_log(log,sizeof log);assert(strstr(log,"native-ok"));
    ar_tui_free(&s);ard_ide_shutdown();
    // Only our files inside the private test directory.
    unlink("main.lua");unlink("main.lua.bak.1");unlink("main.lua.bak");unlink("main.c");unlink("report.txt");
    assert(chdir("/")==0);rmdir(temp);
    puts("PASS: Tvision session shared file guards, undo/redo, Lua breakpoint/locals/watch, benchmark, report and C compiler/run");
}
