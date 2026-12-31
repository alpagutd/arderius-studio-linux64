#include "fileio.h"
#include "raster.h"
#ifdef ARD_LINUX_OFFICE_LIBS
#include "office_libraries.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static uint32_t le32(const unsigned char *b){return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static uint32_t le16(const unsigned char *b){return (uint32_t)b[0]|(uint32_t)b[1]<<8;}
void ar_image_free(ArImage *im){free(im->bgr);memset(im,0,sizeof *im);}
size_t ar_image_bytes(uint32_t w,uint32_t h){if(!w||!h||(size_t)w>SIZE_MAX/3u/(size_t)h)return 0;return (size_t)w*h*3;}
int ar_image_bmp(const char *path,ArImage *out){
 ar_io_clear();
 ArFile *f=ar_fopen(path,"rb");if(!f)return 0;unsigned char hdr[54];int ok=0;ArImage t={0};unsigned char *row=NULL;
 if(ar_fseek(f,0,SEEK_END))goto done;long len=ar_ftell(f);if(len<54||ar_fseek(f,0,SEEK_SET)||ar_fread(hdr,1,54,f)!=54||hdr[0]!='B'||hdr[1]!='M')goto done;
 uint32_t off=le32(hdr+10),dib=le32(hdr+14);int32_t w=(int32_t)le32(hdr+18),h=(int32_t)le32(hdr+22);unsigned bpp=le16(hdr+28);
 if(dib<40||off<54||dib>off-14||off>(unsigned long)len||w<=0||!h||h==INT32_MIN||le16(hdr+26)!=1||(bpp!=24&&bpp!=32)||le32(hdr+30)!=0)goto done;
 t.w=(uint32_t)w;t.h=(uint32_t)(h<0?-h:h);size_t bytes=ar_image_bytes(t.w,t.h);uint64_t stride=((uint64_t)t.w*(bpp/8)+3)&~UINT64_C(3);
 if(!bytes||stride>SIZE_MAX||stride*t.h>(uint64_t)len-off)goto done;
 t.bgr=malloc(bytes);row=malloc((size_t)stride);if(!t.bgr||!row||ar_fseek(f,(long)off,SEEK_SET))goto done;
 for(uint32_t y=0;y<t.h;y++){if(ar_fread(row,1,(size_t)stride,f)!=(size_t)stride)goto done;unsigned char *d=t.bgr+(size_t)(h<0?y:t.h-1-y)*t.w*3;if(bpp==24)memcpy(d,row,(size_t)t.w*3);else for(uint32_t x=0;x<t.w;x++)memcpy(d+(size_t)x*3,row+(size_t)x*4,3);}
 ok=1;
 done:free(row);ar_fclose(f);if(ok){ar_image_free(out);*out=t;}else ar_image_free(&t);return ok;
}
int ar_image_load(const char *path,ArImage *out){
 if(!path||!out)return 0;
 if(ar_image_bmp(path,out))return 1;
#ifdef ARD_LINUX_OFFICE_LIBS
 return ar_linux_image_load(path,out);
#else
 ar_io_fail("Unsupported or damaged BMP picture.");return 0;
#endif
}
static int draw_raster(const ArImage *im,int ellipse,unsigned color,ArTransform t,ArRect clip,ArRun draw,void *ctx){
 if(!draw||t.rect.w<=0||t.rect.h<=0)return 0;ArRect b;if(!ar_intersect(ar_bounds(t),clip,&b))return 1;
 if((size_t)b.w>SIZE_MAX/3)return 0;unsigned char *line=malloc((size_t)b.w*3);if(!line)return 0;
 /* Precompute inverse matrix, one incremental sample per destination pixel. */
 double a=ar_angle(t.angle)*0.01745329251994329577,c=cos(a),s=sin(a),cx=t.rect.x+t.rect.w*.5,cy=t.rect.y+t.rect.h*.5;
 for(int y=b.y;y<b.y+b.h;y++){int first=-1,n=0;double dx=b.x+.5-cx,dy=y+.5-cy,u=(c*dx+s*dy)/t.rect.w+.5,v=(-s*dx+c*dy)/t.rect.h+.5;
 for(int x=b.x;x<b.x+b.w;x++,u+=c/t.rect.w,v-=s/t.rect.h){int inside=u>=0&&u<1&&v>=0&&v<1;if(inside&&ellipse){double px=u-.5,py=v-.5;inside=px*px+py*py<=.25;}if(!inside){if(n)draw(ctx,first,y,n,line);n=0;first=-1;continue;}if(first<0)first=x;unsigned char *dst=line+3*(size_t)n++;
 if(im){double fu=(t.flip&1)?1-u:u,fv=(t.flip&2)?1-v:v;uint32_t ix=(uint32_t)(fu*im->w),iy=(uint32_t)(fv*im->h);if(ix>=im->w)ix=im->w-1;if(iy>=im->h)iy=im->h-1;memcpy(dst,im->bgr+3*((size_t)iy*im->w+ix),3);}else {dst[0]=(unsigned char)color;dst[1]=(unsigned char)(color>>8);dst[2]=(unsigned char)(color>>16);}}
 if(n)draw(ctx,first,y,n,line);}
 free(line);return 1;
}
int ar_raster_image(const ArImage *im,ArTransform t,ArRect clip,ArRun draw,void *ctx){return im&&im->bgr&&ar_image_bytes(im->w,im->h)?draw_raster(im,0,0,t,clip,draw,ctx):0;}
int ar_raster_shape(int ellipse,unsigned color,ArTransform t,ArRect clip,ArRun draw,void *ctx){return draw_raster(NULL,ellipse,color,t,clip,draw,ctx);}
