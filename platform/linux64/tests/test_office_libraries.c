#include "office_libraries.h"
#include "fileio.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc,char **argv) {
    assert(argc==2);
    int require=getenv("CI")&&!strcmp(getenv("CI"),"true");
    char path[1024];
    ArImage im={0};
    snprintf(path,sizeof path,"%s/red.bmp",argv[1]);
    assert(ar_image_load(path,&im)&&im.w==2&&im.h==2);
    assert(im.bgr[0]==0&&im.bgr[1]==0&&im.bgr[2]==255);
    void *gdk=dlopen("libgdk_pixbuf-2.0.so.0",RTLD_NOW|RTLD_LOCAL);
    if (gdk) {
        dlclose(gdk);
        snprintf(path,sizeof path,"%s/alpha.png",argv[1]);
        assert(ar_image_load(path,&im)&&im.w==2&&im.h==2);
        assert(im.bgr[0]==0&&im.bgr[1]==0&&im.bgr[2]==255);
        assert(im.bgr[3]==255&&im.bgr[4]==255&&im.bgr[5]==255);
        assert(im.bgr[6]==127&&im.bgr[7]==255&&im.bgr[8]==127);
        snprintf(path,sizeof path,"%s/red.jpg",argv[1]);
        assert(ar_image_load(path,&im)&&im.w==2&&im.h==2);
        assert(im.bgr[0]<20&&im.bgr[1]<20&&im.bgr[2]>230);
        /* Repeated loads exercise ownership and the retained loader handle. */
        snprintf(path,sizeof path,"%s/alpha.png",argv[1]);
        assert(ar_image_load(path,&im)&&im.bgr[2]==255);
        puts("PASS: actual system PNG/JPEG decode, row/alpha conversion and repeated import");
    } else {
        assert(!require);
        puts("SKIP: GdkPixbuf not installed (portable BMP retained)");
    }
    unsigned char *old=im.bgr;
    snprintf(path,sizeof path,"%s/bad.png",argv[1]);
    assert(!ar_image_load(path,&im)&&im.bgr==old&&im.w==2);
    snprintf(path,sizeof path,"%s/not-present.jpg",argv[1]);
    assert(!ar_image_load(path,&im)&&im.bgr==old);
    ar_image_free(&im);
    puts("PASS: BMP fallback and invalid-file isolation");

    ArSpellMatch m;
    int rc=ar_spell_next("the and hello",0,"en_US",&m);
    if (rc<0) {
        assert(!require);
        puts("SKIP: system Enchant/en_US dictionary unavailable");
    } else {
        assert(rc==0);
        const char *s="the speling and hello";
        assert(ar_spell_next(s,0,"en_US",&m)==1);
        assert(m.start==4&&m.end==11&&m.suggestion[0]);
        assert(ar_spell_next(s,6,"en_US",&m)==1&&m.start==4);
        assert(ar_spell_next(s,11,"en_US",&m)==0);
        assert(ar_spell_next("caf\303\251 abc123 the",0,"en_US",&m)==0);
        assert(ar_spell_next("the",0,"zz_ZZ_nonexistent",&m)==-1);
        puts("PASS: actual system spelling, suggestion, byte ranges, missing dictionary");
    }
    return 0;
}
