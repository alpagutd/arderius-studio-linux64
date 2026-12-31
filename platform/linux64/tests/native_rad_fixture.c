#include "rad/form.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);RadForm f={0};assert(rad_form_init(&f));
 free(f.title);f.title=malloc(sizeof "Native RAD test");assert(f.title);strcpy(f.title,"Native RAD test");
 assert(rad_form_add(&f,RAD_EDIT));assert(rad_form_add(&f,RAD_BUTTON));
 RadComponent *e=f.components,*b=e+1;e->x=10;e->y=10;e->width=160;e->height=24;
 free(e->caption);e->caption=calloc(1,1);assert(e->caption);
 b->x=10;b->y=60;b->width=100;b->height=24;
 assert(rad_form_event_set(&f,b->id,RAD_EV_CLICK,"CheckInput"));
 assert(rad_form_event_set(&f,e->id,RAD_EV_CHANGE,"ChangedInput"));
 assert(rad_export_native(&f,RAD_C,argv[1],"native-rad.c")==RAD_OK);
 assert(rad_export_native(&f,RAD_PASCAL,argv[1],"native-rad.pas")==RAD_OK);
 rad_form_free(&f);return 0;
}
