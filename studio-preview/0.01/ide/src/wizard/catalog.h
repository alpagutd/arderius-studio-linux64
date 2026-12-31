#ifndef ARTCRAFT_WIZARD_CATALOG_H
#define ARTCRAFT_WIZARD_CATALOG_H
#include "../rad/form.h"
#include "../sql/engine.h"
typedef struct { ArtDb *db; const char *pack; int native; char locale[32]; } WizardCatalog;
typedef struct { int id, extra[4]; char *name,*hint; } WizardOption;
typedef struct { WizardOption *items; size_t count; } WizardList;
typedef struct { int category, palette, layout, language; } WizardChoice;
int wizard_catalog_open(WizardCatalog *,const char *db,const char *pack,int use_sql);
void wizard_catalog_close(WizardCatalog *);
void wizard_catalog_locale(WizardCatalog *,const char *locale);
int wizard_list(WizardCatalog *,char type,WizardList *);
void wizard_list_free(WizardList *);
const WizardOption *wizard_find(const WizardList *,int id);
int wizard_recommend(WizardCatalog *,const char *,WizardChoice *,int *matches);
int wizard_build(WizardCatalog *,const WizardChoice *,RadForm *);
#endif
