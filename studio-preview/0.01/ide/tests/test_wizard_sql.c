#include "wizard/catalog.h"
#include "sql/project.h"
#include "rad/document.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv)
{
 assert(argc==3);
 char db[512],pack[512],project[512],formfile[512];
 snprintf(db,sizeof(db),"%s/catalog.db",argv[1]);
 snprintf(pack,sizeof(pack),"%s/catalog.pack",argv[1]);
 snprintf(project,sizeof(project),"%s/project.db",argv[2]);
 snprintf(formfile,sizeof(formfile),"%s/wizard.frm",argv[2]);
 WizardCatalog c={0};WizardList cats={0};RadForm f={0},g={0};WizardChoice ch={1,1,1,0};int count=0,lang=-1;
 assert(wizard_catalog_open(&c,db,pack,1));assert(c.native);
 assert(wizard_list(&c,'C',&cats)&&cats.count==18);
 wizard_catalog_locale(&c,"tr_TR");
 assert(wizard_list(&c,'C',&cats)&&!strcmp(cats.items[0].name,"Muhasebe"));
 wizard_catalog_locale(&c,"en_US");
 assert(wizard_list(&c,'C',&cats)&&cats.count==18);
 for(size_t i=0;i<cats.count;++i)for(int l=1;l<=4;++l){WizardChoice q={cats.items[i].id,cats.items[i].extra[0],l,0};assert(wizard_build(&c,&q,&f));assert(rad_form_validate(&f));}
 assert(wizard_recommend(&c,"kırmızı mavi ağırlıklı bir muhasebe programı",&ch,&count)&&ch.category==1&&ch.palette==1&&count==2);
 assert(wizard_recommend(&c,"wide dashboard stock inventory",&ch,&count)&&ch.category==2&&ch.layout==3);
 assert(wizard_build(&c,&ch,&f));
 assert(art_project_save(project,&f,1,0));assert(!art_project_save(project,&f,1,0));
 assert(art_project_load(project,&g,&lang)&&lang==1&&g.count==f.count&&g.background==f.background&&g.events.count==f.events.count);
 assert(rad_document_save(&g,formfile)==RAD_OK);
 assert(rad_document_load(&f,formfile)==RAD_OK&&f.accent==g.accent);
 assert(art_project_save(project,&g,0,1));assert(art_project_load(project,&f,&lang)&&lang==0);
 assert(!art_project_save(db,&g,0,1)); /* unrelated catalog protected */
 wizard_list_free(&cats);wizard_catalog_close(&c);
 assert(wizard_catalog_open(&c,db,pack,0)&&!c.native);
 wizard_catalog_locale(&c,"tr_TR");
 assert(wizard_list(&c,'C',&cats)&&cats.count==18);
 assert(!strcmp(cats.items[0].name,"Muhasebe"));
 assert(wizard_recommend(&c,"kirmizi mavi fatura",&ch,&count)&&ch.category==4&&ch.palette==1);
 assert(wizard_build(&c,&ch,&g));
 for(size_t i=0;i<cats.count;++i)for(int l=1;l<=4;++l){WizardChoice q={cats.items[i].id,cats.items[i].extra[0],l,0};assert(wizard_build(&c,&q,&g));}
 wizard_list_free(&cats);wizard_catalog_close(&c);rad_form_free(&f);rad_form_free(&g);
 puts("PASS: SQLite 18 categories x 4 layouts, Turkish intent, project transaction, style roundtrip, catalog protection, offline pack");
 return 0;
}
