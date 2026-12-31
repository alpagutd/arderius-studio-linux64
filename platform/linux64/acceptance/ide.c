/* Exercise the committed IDE's actual editor, SQL Wizard, project registry,
 * form document IO and C/Pascal/Lua source generator on Linux64. */
#include "editor.h"
#include "sourcefile.h"
#include "rad/document.h"
#include "wizard/catalog.h"
#include "sql/project.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void prop(RadForm *f,int i,RadProperty p,const char *s){if(!rad_property_set(f,i,p,s)){fprintf(stderr,"Property rejected: %d / %d / %s\n",i,p,s);abort();}}
static void program(const char *name,const char *source){
    EditorBuffer e={0};assert(editor_init(&e,""));
    assert(editor_insert_text(&e,source)&&editor_validate(&e));
    assert(sourcefile_write(name,e.data,e.length,0)==1);
    char *read=sourcefile_read(name,1024*1024);assert(read&&!strcmp(read,source));
    free(read);editor_free(&e);
}
int main(int argc,char **argv){
    assert(argc==4);
    assert(art_sql_ready()&&art_sql_verified());
    printf("SQLite backend: %s; version %s\n",art_sql_backend(),art_sql_version());
    WizardCatalog catalog={0};WizardChoice c={0};int matches=0;
    assert(wizard_catalog_open(&catalog,argv[2],argv[3],1)&&catalog.native);
    assert(wizard_recommend(&catalog,"wide dashboard stock inventory",&c,&matches)&&c.category==2);
    RadForm wiz={0};assert(wizard_build(&catalog,&c,&wiz)&&rad_form_validate(&wiz));
    assert(rad_document_save(&wiz,"inventory-wizard.frm")==RAD_OK);
    rad_form_free(&wiz);wizard_catalog_close(&catalog);
    RadForm f={0},g={0};assert(rad_form_init(&f));
    prop(&f,-1,RAD_PROP_TITLE,"Workshop stock calculator");
    prop(&f,-1,RAD_PROP_WIDTH,"440");prop(&f,-1,RAD_PROP_HEIGHT,"260");
    assert(rad_form_add(&f,RAD_LABEL));prop(&f,0,RAD_PROP_CAPTION,"Bearings: 12 x 35 = 420");assert(rad_form_move(&f,0,20,20));prop(&f,0,RAD_PROP_WIDTH,"320");
    assert(rad_form_add(&f,RAD_LABEL));prop(&f,1,RAD_PROP_CAPTION,"Belts: 8 x 42 = 336");assert(rad_form_move(&f,1,20,54));prop(&f,1,RAD_PROP_WIDTH,"320");
    assert(rad_form_add(&f,RAD_BUTTON));prop(&f,2,RAD_PROP_CAPTION,"Calculate stock");assert(rad_form_move(&f,2,20,95));prop(&f,2,RAD_PROP_WIDTH,"160");
    unsigned id=f.components[2].id;
    assert(rad_form_event_set(&f,0,RAD_EV_CREATE,"OpenStock"));
    assert(rad_form_event_set(&f,id,RAD_EV_CLICK,"CalculateStock"));
    assert(rad_form_event_set(&f,0,RAD_EV_CLOSE,"CloseStock"));
    assert(rad_form_validate(&f)&&rad_document_save(&f,"stock.frm")==RAD_OK);
    assert(rad_document_load(&g,"stock.frm")==RAD_OK&&g.count==3&&g.events.count==3);
    assert(rad_export_new(&g,RAD_C,argv[1],"stock.c")==RAD_OK);
    assert(rad_export_new(&g,RAD_PASCAL,argv[1],"stock-form.pas")==RAD_OK);
    assert(rad_export_new(&g,RAD_LUA,argv[1],"stock-form.lua")==RAD_OK);
    program("stock.pas","program Inventory;\nvar total: longint;\nbegin\n  total := 12*35+8*42+15*18+24*9+50*2+6*25;\n  writeln(total);\nend.\n");
    program("stock.lua","local items={{12,35},{8,42},{15,18},{24,9},{50,2},{6,25}}\nlocal total=0\nfor _,item in ipairs(items) do total=total+item[1]*item[2] end\nprint(total)\n");
    ArtProjectFiles files={0},reopened={0};int has=0,lang=-1;
    assert(art_files_add(&files,"stock.c",1)&&art_files_add(&files,"stock.pas",0)&&art_files_add(&files,"stock.lua",2));
    assert(art_files_set_main(&files,0));
    assert(art_project_save_full("stock.db",&g,1,&files,0));
    assert(art_project_load_full("stock.db",&f,&has,&lang,&reopened)&&has&&lang==1&&reopened.count==3);
    assert(!strcmp(art_files_main(&reopened)->path,"stock.c")&&f.events.count==3);
    art_files_free(&files);art_files_free(&reopened);rad_form_free(&g);rad_form_free(&f);
    puts("PASS: native SQLite Wizard, realistic RAD form, three exported languages, editor source IO, mixed-language project DB roundtrip");
    return 0;
}
