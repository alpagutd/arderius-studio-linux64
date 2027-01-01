#include "page.h"
#include <assert.h>
#include <stdio.h>
int main(int argc,char **argv){
    assert(argc==4);PageDoc doc;page_init(&doc);
    assert(page_new(&doc,AR_MODE_WORD));Frame *f=page_word(&doc);assert(f&&page_set_text(&doc,f->id,"Word queue verification"));assert(page_save(&doc,argv[1]));
    assert(page_new(&doc,AR_MODE_SHEET));assert(sheet_set(&doc.data.sheet,0,0,"Sheets")&&sheet_set(&doc.data.sheet,1,0,"=21*2"));assert(page_save(&doc,argv[2]));
    assert(page_new(&doc,AR_MODE_DTP));f=page_add(&doc,0,F_TEXT,(ArRect){20,20,300,120});assert(f&&page_set_text(&doc,f->id,"DTP queue verification"));assert(page_save(&doc,argv[3]));
    page_free(&doc);return 0;
}
