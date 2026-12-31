/* Host-only controller test: native graphics are stubbed, no int 0x40 executed. */
#include <assert.h>
#define main native_ide_main
#include "../src/ide.c"
#undef main
static int compile_calls,lua_calls;
int compiler_compile_file(int language,const char *path)
{
    assert(language==1&&strstr(path,"helper.c"));++compile_calls;return COMPILER_OK;
}
int lua_runtime_run(const char *source,size_t n,char *output,size_t size)
{
    assert(n&&strstr(source,"print"));++lua_calls;snprintf(output,size,"Lua test");return 0;
}
int main(int argc,char **argv)
{
    assert(argc==2);
    char c[512],lua[512],db[512],header[512];
    snprintf(c,sizeof(c),"%s/helper.c",argv[1]);
    snprintf(lua,sizeof(lua),"%s/main.lua",argv[1]);
    snprintf(db,sizeof(db),"%s/project.db",argv[1]);
    snprintf(header,sizeof(header),"%s/include.h",argv[1]);
    assert(sourcefile_write(c,"int main(void){return 0;}\n",strlen("int main(void){return 0;}\n"),0)==1);
    assert(sourcefile_write(lua,"print('hello')\n",strlen("print('hello')\n"),0)==1);
    assert(sourcefile_write(header,"/* header */\n",strlen("/* header */\n"),0)==1);
    config_defaults(&ide_config);ide_config.confirm_unsaved_close=1;
    assert(select_language(1));source_reset();
    execute_menu_action(ACT_PROJECT_NEW);
    assert(project_active&&project_dirty&&!rad_ready);
    project_add_file(c);project_add_file(lua);project_add_file(header);
    assert(project_files.count==3&&art_files_main(&project_files)->language==1);
    project_selected=2;assert(!menu_action_enabled(ACT_PROJECT_MAIN));
    project_selected=1;execute_menu_action(ACT_PROJECT_MAIN);
    assert(art_files_main(&project_files)->language==2);
    project_build_main();assert(lua_calls==1);
    project_selected=0;execute_menu_action(ACT_PROJECT_MAIN);project_build_main();assert(compile_calls==1);
    assert(project_explorer_mouse(35,169+20,1)&&project_selected==1);
    project_open_selected();assert(active_language==2&&source_path&&!strcmp(source_path,lua));
    assert(editor_insert_text(&editor,"-- note"));
    execute_menu_action(ACT_PROJECT_CLOSE);
    assert(project_active&&!rad_confirm_action);
    execute_menu_action(ACT_SOURCE_DISCARD);
    assert(project_save_form(db)&&!project_dirty);
    assert(project_open_form(db)&&project_active&&!rad_ready&&project_files.count==3);
    assert(active_language==1&&source_path&&!strcmp(source_path,c));
    assert(rad_new_document()&&project_active&&project_dirty&&rad_ready);
    assert(project_save_form(db)&&!rad_dirty&&!project_dirty);
    execute_menu_action(ACT_FORM_CLOSE);
    assert(rad_ready&&!rad_visible&&project_active);
    project_selected=2;execute_menu_action(ACT_PROJECT_REMOVE);
    assert(project_files.count==2&&project_dirty);
    FILE *f=fopen(header,"rb");assert(f);fclose(f);
    execute_menu_action(ACT_PROJECT_CLOSE);assert(rad_confirm_action==ACT_PROJECT_CLOSE);
    /* Cancel the confirmation through the actual keyboard controller. */
    assert(rad_handle_key(1UL<<16)&&project_active&&!rad_confirm_action);
    assert(project_save_form(db));
    execute_menu_action(ACT_PROJECT_CLOSE);assert(!project_active&&!rad_ready);
    assert(project_open_form(db)&&rad_ready&&project_files.count==2);
    rad_close_document();project_clear();free(source_path);free(source_clean);editor_free(&editor);
    puts("PASS: project controller, mixed files, main build dispatch, dirty guards, form tab, remove without deleting, reopen");
    return 0;
}
