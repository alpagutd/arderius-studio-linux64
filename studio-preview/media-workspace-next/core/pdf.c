#include "fileio.h"
#include "pdf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <limits.h>
typedef struct {ArFile *f;long *offset;size_t objects,image_first,image_count;const ArImage *const *images;unsigned width,height;int ok;} Pdf;
static void emit(Pdf *p,const char *fmt,...){if(!p->ok)return;va_list ap;va_start(ap,fmt);if(ar_vfprintf(p->f,fmt,ap)<0)p->ok=0;va_end(ap);}
static void bytes(Pdf *p,const void *s,size_t n){if(p->ok&&ar_fwrite(s,1,n,p->f)!=n)p->ok=0;}
static long pos(Pdf *p){long n=ar_ftell(p->f);if(n<0)p->ok=0;return n;}
static int xref_valid(long n){
 if(n<=0)return 0;
#if LONG_MAX > 9999999999LL
 return n<=9999999999LL;
#else
 return 1;
#endif
}
static void obj(Pdf *p,size_t id){if(!id||id>p->objects){p->ok=0;return;}p->offset[id]=pos(p);emit(p,"%lu 0 obj\n",(unsigned long)id);}
static void end(Pdf *p){emit(p,"endobj\n");}
static void color(Pdf *p,unsigned c){emit(p,"%.5f %.5f %.5f rg\n",((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.);}
static void pdf_fill(void *ctx,ArRect r,unsigned c){Pdf *p=ctx;ArRect clip={0,0,(int)p->width,(int)p->height},b;if(!ar_intersect(r,clip,&b))return;color(p,c);emit(p,"%d %d %d %d re f\n",b.x,(int)p->height-b.y-b.h,b.w,b.h);}
static void pdf_text(void *ctx,int x,int y,const char *s,size_t n,ArTextStyle style){Pdf *p=ctx;if(!n||!ar_style_valid(style))return;color(p,style.color);double size=AR_GLYPH_W*style.scale/0.6;emit(p,"BT /F%u %.5f Tf 1 0 0 1 %d %d Tm (",style.bold?2:1,size,x,(int)p->height-y-(int)(13*style.scale));for(size_t i=0;i<n;i++){unsigned char c=(unsigned char)s[i];if(c=='('||c==')'||c=='\\')bytes(p,"\\",1);if(c<32||c>126)c='?';bytes(p,&c,1);}emit(p,") Tj ET\n");}
static void matrix(Pdf *p,ArTransform t){double a=ar_angle(t.angle)*0.01745329251994329577,c=cos(a),s=sin(a);emit(p,"q %.8f %.8f %.8f %.8f %.5f %.5f cm\n",c,-s,s,c,t.rect.x+t.rect.w*.5,p->height-t.rect.y-t.rect.h*.5);}
static void pdf_shape(void *ctx,int ellipse,ArTransform t,unsigned c){Pdf *p=ctx;color(p,c);matrix(p,t);double w=t.rect.w*.5,h=t.rect.h*.5;if(!ellipse)emit(p,"%.5f %.5f %d %d re f\n",-w,-h,t.rect.w,t.rect.h);else{double a=w*.5522847498307936,b=h*.5522847498307936;emit(p,"%.5f 0 m %.5f %.5f %.5f %.5f 0 %.5f c %.5f %.5f %.5f %.5f %.5f 0 c %.5f %.5f %.5f %.5f 0 %.5f c %.5f %.5f %.5f %.5f %.5f 0 c h f\n",w,w,b,a,h,h,-a,h,-w,b,-w,-w,-b,-a,-h,-h,a,-h,w,-b,w);}emit(p,"Q\n");}
static void pdf_path_geometry(Pdf *p,const ArPath *path,ArTransform t){
 for(size_t i=0;i<path->count;i++){ArPathSegment s=path->items[i];ArPathPoint a=ar_path_point(t,s.x,s.y);
  if(s.op==AR_PATH_MOVE||s.op==AR_PATH_LINE)emit(p,"%.5f %.5f %c\n",a.x,p->height-a.y,s.op==AR_PATH_MOVE?'m':'l');
  else if(s.op==AR_PATH_CUBIC){ArPathPoint b=ar_path_point(t,s.x1,s.y1),c=ar_path_point(t,s.x2,s.y2);emit(p,"%.5f %.5f %.5f %.5f %.5f %.5f c\n",b.x,p->height-b.y,c.x,p->height-c.y,a.x,p->height-a.y);}
  else emit(p,"h\n");
 }
}
static int pdf_path(void *ctx,const ArPath *path,ArTransform t,unsigned c){
 Pdf *p=ctx;if(!ar_path_valid(path))return 0;emit(p,"q\n");color(p,c);
 if(path->style==AR_PATH_STROKE)emit(p,"%.5f %.5f %.5f RG %u w 1 J 1 j\n",((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.,ar_path_width(path));
 pdf_path_geometry(p,path,t);emit(p,path->style==AR_PATH_FILL?"f* Q\n":"S Q\n");return p->ok;
}
static int pdf_paint(void *ctx,const ArPath *path,ArTransform t,ArPaint s){
 Pdf *p=ctx;if(!ar_path_paint_valid(path,s))return 0;emit(p,"q\n");
 if(s.flags&AR_PAINT_FILL)color(p,s.fill);
 if(s.flags&AR_PAINT_STROKE){unsigned c=s.stroke;emit(p,"%.5f %.5f %.5f RG %u w %u J %u j 4 M\n",((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.,s.width,s.cap,s.join);
  double ds[2];if(ar_paint_dashes(s,ds))emit(p,"[%.5f %.5f] 0 d\n",ds[0],ds[1]);else emit(p,"[] 0 d\n");}
 pdf_path_geometry(p,path,t);emit(p,s.flags==3?"B* Q\n":s.flags==AR_PAINT_FILL?"f* Q\n":"S Q\n");return p->ok;
}
static void pdf_image(void *ctx,const ArImage *im,ArTransform t){Pdf *p=ctx;size_t i=0;while(i<p->image_count&&p->images[i]!=im)i++;if(i==p->image_count){p->ok=0;return;}matrix(p,t);double w=t.rect.w,h=t.rect.h;emit(p,"%.5f 0 0 %.5f %.5f %.5f cm /Im%lu Do Q\n",t.flip&1?-w:w,t.flip&2?-h:h,t.flip&1?w/2:-w/2,t.flip&2?h/2:-h/2,(unsigned long)i+1);}
int ar_pdf_write(const char *path,unsigned w,unsigned h,unsigned pages,double pw,double ph,const ArImage *const *images,size_t count,ArPdfPage draw,void *ctx){
 if(!path||!pages||!w||!h||w>INT_MAX||h>INT_MAX||pw<=0||ph<=0||!isfinite(pw)||!isfinite(ph)||!draw||(count&&!images)||count>SIZE_MAX-5||(size_t)pages>(SIZE_MAX-5-count)/3)return 0;
 size_t objects=4+(size_t)pages*3+count;if(objects>=SIZE_MAX/sizeof(long))return 0;for(size_t i=0;i<count;i++)if(!images[i]||!images[i]->bgr||!ar_image_bytes(images[i]->w,images[i]->h))return 0;
 Pdf p={0};p.offset=calloc(objects+1,sizeof *p.offset);p.f=p.offset?ar_stage_open(path,0):NULL;if(!p.f){free(p.offset);return 0;}p.ok=1;p.objects=objects;p.image_first=5+(size_t)pages*3;p.image_count=count;p.images=images;p.width=w;p.height=h;
 emit(&p,"%%PDF-1.4\n%%\xE2\xE3\xCF\xD3\n");obj(&p,1);emit(&p,"<< /Type /Catalog /Pages 2 0 R >>\n");end(&p);obj(&p,2);emit(&p,"<< /Type /Pages /Count %u /Kids [",pages);for(size_t i=0;i<pages;i++)emit(&p," %lu 0 R",(unsigned long)(5+3*i));emit(&p," ] >>\n");end(&p);
 obj(&p,3);emit(&p,"<< /Type /Font /Subtype /Type1 /BaseFont /Courier /Encoding /WinAnsiEncoding >>\n");end(&p);obj(&p,4);emit(&p,"<< /Type /Font /Subtype /Type1 /BaseFont /Courier-Bold /Encoding /WinAnsiEncoding >>\n");end(&p);
 double scale=fmin(pw/w,ph/h),tx=(pw-w*scale)/2,ty=(ph-h*scale)/2;ArPainter painter={&p,pdf_fill,pdf_text,pdf_image,pdf_shape
#ifdef ARD_LINUX_TYPOGRAPHY
,NULL,NULL
#endif
,pdf_path,pdf_paint
};
 for(size_t i=0;i<pages&&p.ok;i++){size_t id=5+3*i;obj(&p,id);emit(&p,"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.4f %.4f] /Resources << /Font << /F1 3 0 R /F2 4 0 R >> /XObject <<",pw,ph);for(size_t j=0;j<count;j++)emit(&p," /Im%lu %lu 0 R",(unsigned long)j+1,(unsigned long)(p.image_first+j));emit(&p," >> >> /Contents %lu 0 R >>\n",(unsigned long)id+1);end(&p);obj(&p,id+1);emit(&p,"<< /Length %lu 0 R >>\nstream\n",(unsigned long)id+2);long start=pos(&p);emit(&p,"q %.8f 0 0 %.8f %.4f %.4f cm 0 0 %u %u re W n\n",scale,scale,tx,ty,w,h);if(!draw(ctx,(uint32_t)i,&painter))p.ok=0;emit(&p,"Q\n");long stop=pos(&p);emit(&p,"endstream\n");end(&p);obj(&p,id+2);emit(&p,"%ld\n",stop-start);end(&p);}
 /* Image data streams directly in RGB chunks; no second full-sized image copy. */
 for(size_t i=0;i<count&&p.ok;i++){const ArImage *im=images[i];size_t len=ar_image_bytes(im->w,im->h);obj(&p,p.image_first+i);emit(&p,"<< /Type /XObject /Subtype /Image /Width %u /Height %u /ColorSpace /DeviceRGB /BitsPerComponent 8 /Length %lu >>\nstream\n",im->w,im->h,(unsigned long)len);unsigned char chunk[3072];for(size_t j=0;j<len&&p.ok;){size_t k=len-j<sizeof chunk?len-j:sizeof chunk;for(size_t a=0;a<k;a+=3){chunk[a]=im->bgr[j+a+2];chunk[a+1]=im->bgr[j+a+1];chunk[a+2]=im->bgr[j+a];}bytes(&p,chunk,k);j+=k;}emit(&p,"\nendstream\n");end(&p);}
 long xref=pos(&p);emit(&p,"xref\n0 %lu\n0000000000 65535 f \n",(unsigned long)(objects+1));for(size_t i=1;i<=objects;i++){if(!xref_valid(p.offset[i])){p.ok=0;break;}emit(&p,"%010ld 00000 n \n",p.offset[i]);}emit(&p,"trailer\n<< /Size %lu /Root 1 0 R >>\nstartxref\n%ld\n%%%%EOF\n",(unsigned long)(objects+1),xref);int ok=ar_stage_finish(p.f,path,p.ok,0);free(p.offset);return ok;
}
