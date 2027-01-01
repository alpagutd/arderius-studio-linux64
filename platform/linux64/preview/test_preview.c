#define _XOPEN_SOURCE 700
#include "preview.h"
#include "../../../studio-preview/media-workspace-next/app/page.h"
#include "../../../studio-preview/media-workspace-next/app/export.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(int argc,char **argv){
    char tmp[]="/tmp/ard-preview-test.XXXXXX";assert(mkdtemp(tmp)&&!chdir(tmp));
    PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_DTP));d.page_count=2;
    Frame *f=page_add(&d,0,F_RECT,(ArRect){50,50,400,300});assert(f);f->color=0xff0000;
    f=page_add(&d,1,F_RECT,(ArRect){50,50,400,300});assert(f);f->color=0x0000ff;
    f=page_add(&d,0,F_TEXT,(ArRect){80,90,300,80});assert(f);assert(page_set_text(&d,f->id,"Actual shared print preview"));
    assert(page_pdf(&d,"preview.pdf"));unsigned pages=0;assert(ar_preview_pages("preview.pdf",&pages)&&pages==2);
    ArPreviewImage a={0},b={0};assert(ar_preview_render("preview.pdf",1,640,&a));
    assert(ar_preview_render("preview.pdf",2,640,&b));assert(a.width==b.width&&a.height==b.height&&a.width<=640&&a.height<=640);
    assert(memcmp(a.rgb,b.rgb,(size_t)a.width*a.height*3));
    assert(!ar_preview_render("preview.pdf",3,640,&b));assert(b.rgb);
    uint32_t screen[320*240];assert(ar_preview_blit(&a,screen,sizeof screen,320,240,320*4));
    assert(!ar_preview_blit(&a,screen,4,320,240,320*4));
    unsigned red=0;for(size_t i=0;i<320*240;i++)if(screen[i]==0xff0000)red++;assert(red>100);
    uint32_t copy[320*240];memcpy(copy,screen,sizeof copy);int x=0,y=0;
    assert(ar_preview_blit_zoom(&a,screen,sizeof screen,320,240,320*4,400,&x,&y)&&memcmp(copy,screen,sizeof copy));
    memcpy(copy,screen,sizeof copy);x=y=100000;assert(ar_preview_blit_zoom(&a,screen,sizeof screen,320,240,320*4,400,&x,&y)&&x<100000&&y<100000&&memcmp(copy,screen,sizeof copy));
    assert(ar_preview_blit_zoom(&a,screen,sizeof screen,320,240,320*4,25,&x,&y)&&x==0&&y==0);
    assert(ar_preview_blit_zoom(&a,screen,sizeof screen,320,240,320*4,-1,&x,&y));
    assert(!ar_preview_blit_zoom(&a,screen,sizeof screen,320,240,320*4,401,&x,&y));
    assert(!ar_preview_pages("missing.pdf",&pages));
    if(argc==2)assert(page_pdf(&d,argv[1]));
    page_free(&d);ar_preview_free(&a);ar_preview_free(&b);unlink("preview.pdf");assert(!chdir("/")&&!rmdir(tmp));
    puts("PASS: real shared DTP PDF through Poppler, separate colored pages, XRGB8888 aspect-fit, zoom, pan, fit width and invalid page isolation");
}
