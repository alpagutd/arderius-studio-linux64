#include "framefx.h"
static int valid(ArFx f){
 switch(f.kind){case AR_FX_BRIGHTNESS:return f.value>=-255&&f.value<=255;
 case AR_FX_CONTRAST:return f.value>=0&&f.value<=300;
 case AR_FX_GRAY:case AR_FX_INVERT:case AR_FX_FLIP_X:return f.value==0;default:return 0;}
}
int ar_fx_valid(const ArFrameFx *fx){if(!fx)return 1;if(fx->count>AR_FX_LIMIT)return 0;for(unsigned i=0;i<fx->count;i++)if(!valid(fx->items[i]))return 0;return 1;}
int ar_fx_add(ArFrameFx *fx,unsigned kind,int value){ArFx f={kind,value};if(!fx||!ar_fx_valid(fx)||fx->count==AR_FX_LIMIT||!valid(f))return 0;fx->items[fx->count++]=f;return 1;}
static unsigned char clip(int v){return (unsigned char)(v<0?0:v>255?255:v);}
int ar_fx_apply(const ArFrameFx *fx,unsigned char *bgr,uint32_t w,uint32_t h,size_t bytes){
 if(!ar_fx_valid(fx)||!w||!h||!bgr||(size_t)w>SIZE_MAX/3/h)return 0;
 size_t stride=(size_t)w*3,total=stride*h;if(total>bytes)return 0;if(!fx)return 1;
 for(unsigned k=0;k<fx->count;k++){ArFx f=fx->items[k];
  if(f.kind==AR_FX_FLIP_X){for(uint32_t y=0;y<h;y++)for(uint32_t x=0;x<w/2;x++){unsigned char *a=bgr+y*stride+(size_t)x*3,*b=bgr+y*stride+(size_t)(w-1-x)*3;for(unsigned c=0;c<3;c++){unsigned char t=a[c];a[c]=b[c];b[c]=t;}}}
  else for(size_t i=0;i<total;i+=3){unsigned char *p=bgr+i;
   if(f.kind==AR_FX_GRAY){unsigned char g=(unsigned char)((29u*p[0]+150u*p[1]+77u*p[2]+128u)>>8);p[0]=p[1]=p[2]=g;}
   else for(unsigned c=0;c<3;c++){int v=p[c];if(f.kind==AR_FX_BRIGHTNESS)v+=f.value;else if(f.kind==AR_FX_CONTRAST)v=(v-128)*f.value/100+128;else v=255-v;p[c]=clip(v);}
  }
 }return 1;
}
