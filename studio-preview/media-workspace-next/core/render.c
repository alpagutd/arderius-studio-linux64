#include "render.h"
int ar_style_valid(ArTextStyle s){return s.color<=0xffffff&&s.scale>=1&&s.scale<=AR_STYLE_MAX_SCALE&&s.bold<=1&&s.align<=AR_TEXT_RIGHT;}
void ar_border(ArPainter *p,ArRect r,unsigned c){if(r.w<1||r.h<1)return;p->fill(p->ctx,(ArRect){r.x,r.y,r.w,1},c);p->fill(p->ctx,(ArRect){r.x,r.y+r.h-1,r.w,1},c);p->fill(p->ctx,(ArRect){r.x,r.y,1,r.h},c);p->fill(p->ctx,(ArRect){r.x+r.w-1,r.y,1,r.h},c);}
void ar_text_fit(ArPainter *p,int x,int y,int width,const char *s,size_t n,ArTextStyle style){if(!ar_style_valid(style)||width<=0||!s)return; 
#ifdef ARD_LINUX_TYPOGRAPHY
 if(p->fit&&p->fit(p->ctx,x,y,width,s,n,style))return;
#endif
 size_t max=(size_t)width/(AR_GLYPH_W*style.scale);if(n>max)n=max;if(!n)return;int used=(int)(n*AR_GLYPH_W*style.scale);if(style.align==AR_TEXT_CENTER)x+=(width-used)/2;else if(style.align==AR_TEXT_RIGHT)x+=width-used;p->text(p->ctx,x,y,s,n,style);}
