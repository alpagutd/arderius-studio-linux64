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
    if(argc==3&&!strcmp(argv[1],"--fixture")){
        assert(chdir(argv[2])==0);assert(ard_ide_host_init(argv[0]));
        ArtProjectFiles files={0};RadForm form={0};
        assert(rad_form_init(&form));assert(rad_form_add(&form,RAD_BUTTON));
        assert(art_files_add(&files,"main.lua",2));assert(art_files_add(&files,"helper.c",1));
        assert(art_files_set_main(&files,0));assert(ard_ide_breakpoint_toggle("main.lua",1));
        assert(ard_ide_watch_add("a"));
        assert(art_project_save_extended("project.db",&form,2,&files,0,ard_ide_debug_project_save,NULL));
        rad_form_free(&form);art_files_free(&files);ard_ide_shutdown();return 0;
    }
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
    // A project made by the same SQLite API as X11, including a real RAD form.
    ArtProjectFiles files={0};
    RadForm form={0};assert(rad_form_init(&form));assert(rad_form_add(&form,RAD_BUTTON));
    assert(art_files_add(&files,"main.lua",2));assert(art_files_add(&files,"main.c",1));
    assert(art_files_set_main(&files,0));assert(art_project_save_full("x11.db",&form,2,&files,0));
    rad_form_free(&form);art_files_free(&files);
    assert(ar_tui_project_open(&s,"x11.db",0));assert(s.has_form&&s.form.count==1&&s.files.count==2);
    assert(ar_tui_breakpoint(&s,3));assert(ar_tui_watch(&s,"a"));assert(s.project_dirty);
    assert(!ar_tui_project_close(&s,0));
    // Main is Lua, while the active editor displays C.
    assert(ar_tui_project_select(&s,1,0));assert(s.language==1);
    assert(ar_tui_start(&s,AR_TUI_DEBUG,NULL));wait_for(&s,1);
    assert(s.language==2&&s.project_selected==0&&editor_current_line(&s.editor)==2);
    assert(ard_ide_debug_command(ARD_DEBUG_CONTINUE));wait_for(&s,0);
    assert(ar_tui_project_save(&s,"project.db"));assert(!s.project_dirty);
    assert(!ar_tui_project_save(&s,"x11.db")); // unrelated existing DB protected
    assert(ar_tui_project_close(&s,0));
    assert(ar_tui_project_open(&s,"project.db",0));assert(s.has_form&&s.form.count==1);
    assert(ard_ide_has_breakpoint(s.path,3));assert(ard_ide_debug_model()->watches.count==1);
    assert(!ar_tui_project_open(&s,"main.c",1));assert(s.files.count==2&&s.has_form);
    assert(ar_tui_project_remove(&s,1));assert(access("main.c",F_OK)==0);
    assert(ar_tui_project_add(&s,"main.c"));assert(ar_tui_project_main(&s,1));
    assert(ar_tui_project_select(&s,0,0));assert(ar_tui_start(&s,AR_TUI_RUN,NULL));wait_for(&s,0);
    ard_ide_read_log(log,sizeof log);assert(strstr(log,"native-ok"));
    assert(ar_tui_project_save(&s,"project.db"));
    assert(ar_tui_project_close(&s,0));
    // X11 can read the TUI-saved file without conversion.
    int present=0,lang=0;assert(art_project_load_full("project.db",&form,&present,&lang,&files));
    assert(present&&form.count==1&&files.count==2&&art_files_main(&files)->language==1);
    rad_form_free(&form);art_files_free(&files);
    puts("PASS: SQLite X11/Tvision project interoperability, retained RAD form, mixed sources, main dispatch, cross-file debug navigation, persistent settings and non-destructive removal");
    ar_tui_free(&s);ard_ide_shutdown();
    // Only our files inside the private test directory.
    unlink("main.lua");unlink("main.lua.bak.1");unlink("main.lua.bak");unlink("main.c");unlink("report.txt");unlink("x11.db");unlink("project.db");
    assert(chdir("/")==0);rmdir(temp);
    puts("PASS: Tvision session shared file guards, undo/redo, Lua breakpoint/locals/watch, benchmark, report and C compiler/run");
}
