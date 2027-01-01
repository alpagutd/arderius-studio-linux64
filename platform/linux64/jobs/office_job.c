#include "page.h"
#include "export.h"
#include <stdio.h>
int main(int argc,char **argv){
    if(argc!=3){fputs("Usage: arderius-office-job INPUT.arp OUTPUT.pdf\n",stderr);return 2;}
    PageDoc doc;page_init(&doc);
    if(!page_load(&doc,argv[1])){fputs("Cannot read Office document\n",stderr);page_free(&doc);return 1;}
    int ok=page_pdf(&doc,argv[2]);page_free(&doc);
    if(!ok){fputs("PDF export failed (existing output is preserved)\n",stderr);return 1;}
    puts("Office PDF exported");return 0;
}
