#define _POSIX_C_SOURCE 200809L
#include "preview.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int ar_preview_kms(const char *);
static int number(const char *s,unsigned *n){char *end;errno=0;unsigned long v=strtoul(s,&end,10);if(errno||!*s||*end||!v||v>INT_MAX)return 0;*n=(unsigned)v;return 1;}
/* Explicit raster mode for native headless integration and other Studio consumers.
   Never overwrites an existing destination. */
static int raster(const char *pdf,const char *p,const char *scale,const char *out){
    unsigned page,res;if(!number(p,&page)||!number(scale,&res))return 2;
    ArPreviewImage im={0};if(!ar_preview_render(pdf,page,res,&im)){fprintf(stderr,"Cannot rasterize PDF page.\n");return 4;}
    int fd=open(out,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0){ar_preview_free(&im);return 4;}
    FILE *f=fdopen(fd,"wb");if(!f){close(fd);unlink(out);ar_preview_free(&im);return 4;}
    size_t bytes=(size_t)im.width*im.height*3;
    int ok=fprintf(f,"P6\n%u %u\n255\n",im.width,im.height)>0&&fwrite(im.rgb,1,bytes,f)==bytes;
    if(fclose(f))ok=0;ar_preview_free(&im);if(!ok)unlink(out);return ok?0:4;
}
int main(int argc,char **argv){
    if(argc==6&&!strcmp(argv[1],"--raster"))return raster(argv[2],argv[3],argv[4],argv[5]);
    if(argc==3&&!strcmp(argv[1],"--pages")){unsigned n;if(!ar_preview_pages(argv[2],&n))return 4;printf("%u\n",n);return 0;}
    if(argc==3&&!strcmp(argv[1],"--kms"))return ar_preview_kms(argv[2]);
    fprintf(stderr,"Usage: %s --kms document.pdf | --pages document.pdf | --raster document.pdf PAGE SCALE output.ppm\n",argv[0]);return 2;
}
