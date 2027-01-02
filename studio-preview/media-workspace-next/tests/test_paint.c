#include "../app/changes.h"
#include "../app/export.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned pixels[240][300];
static void span(void *ctx,ArRect r,unsigned c){
 (void)ctx;assert(r.x>=0&&r.y>=0&&r.x+r.w<=300&&r.y+r.h<=240);
 for(int y=r.y;y<r.y+r.h;y++)for(int x=r.x;x<r.x+r.w;x++)pixels[y][x]=c;
}
static void draw(const ArPath *p,ArTransform t,ArPaint s){
 memset(pixels,0,sizeof pixels);assert(ar_path_paint_raster(p,t,s,(ArRect){0,0,300,240},span,NULL));
}
static int contains(const char *file,const char *word){
 char b[65536];FILE *f=fopen(file,"rb");assert(f);size_t n=fread(b,1,sizeof b-1,f);fclose(f);b[n]=0;return strstr(b,word)!=NULL;
}
int main(void){
 ArPaint p={3,0xD03020,0x174AB0,10,AR_DASH_SOLID,AR_CAP_BUTT,AR_JOIN_BEVEL},q={0};char spec[128];
 assert(ar_paint_format(p,spec,sizeof spec)&&ar_paint_parse(&q,spec)&&!memcmp(&p,&q,sizeof p));
 assert(!ar_paint_parse(&q,"both D03020 174AB0 41 solid butt bevel")&&!ar_paint_parse(&q,"both #D03020 174AB0 4 solid butt bevel"));
 ArPathSegment items[6];ArPath rect={0},line={0};ar_shape_path(0,items,&rect);
 ArTransform t={{40,40,160,100},0,0};draw(&rect,t,p);
 assert(pixels[70][100]==p.fill&&pixels[40][100]==p.stroke&&!pixels[20][100]&&!pixels[35][35]);
 q=p;q.join=AR_JOIN_MITER;draw(&rect,t,q);assert(pixels[35][35]==q.stroke);
 q.join=AR_JOIN_ROUND;draw(&rect,t,q);assert(!pixels[35][35]&&pixels[36][36]==q.stroke);
 assert(ar_path_parse(&line,"stroke M 0 5000 L 10000 5000"));
 assert(!ar_path_paint_valid(&line,p));q=p;q.flags=AR_PAINT_STROKE;q.width=4;q.dash=AR_DASH_DASH;
 t=(ArTransform){{100,100,100,40},0,0};draw(&line,t,q);
 assert(pixels[120][105]==q.stroke&&!pixels[120][114]&&pixels[120][123]==q.stroke&&!pixels[120][98]);
 q.cap=AR_CAP_SQUARE;draw(&line,t,q);assert(pixels[120][98]==q.stroke);
 assert(ar_path_paint_hit(&line,t,q,105,120)&&!ar_path_paint_hit(&line,t,q,116,120));
 PageDoc d,l;page_init(&d);page_init(&l);assert(page_new(&d,AR_MODE_VECTOR));ArHistory h;ar_history_init(&h,1<<20);
 Frame *f=page_add(&d,0,F_RECT,(ArRect){40,40,160,100});assert(f);uint32_t id=f->id;
 assert(change_paint(&d,&h,id,p)&&page_hit(&d,0,100,70)==id&&page_hit(&d,0,100,37)==id);
 assert(ar_history_undo(&h,&d)&&!f->paint.flags&&ar_history_redo(&h,&d)&&!memcmp(&f->paint,&p,sizeof p));
 q=p;q.flags=AR_PAINT_STROKE;q.dash=AR_DASH_DASH;assert(change_paint(&d,&h,id,q)&&!page_hit(&d,0,100,70));
 assert(ar_history_undo(&h,&d)&&change_shape_color(&d,&h,id,0xFF0000)&&f->paint.fill==0xFF0000&&f->paint.stroke==p.stroke);
 q=f->paint;q.dash=AR_DASH_DASH;assert(change_paint(&d,&h,id,q));
 assert(page_save(&d,"paint.arp")&&page_svg(&d,"paint.svg")&&page_pdf(&d,"paint.pdf")&&page_load(&l,"paint.arp"));
 assert(l.count==1&&!memcmp(&l.frames[0].paint,&q,sizeof q));
 assert(contains("paint.arp","ARDPG15\n")&&contains("paint.svg","fill=\"#FF0000\"")&&contains("paint.svg","stroke=\"#174AB0\"")&&contains("paint.svg","stroke-dasharray=\"30.00000 20.00000\""));
 assert(contains("paint.pdf","10 w 0 J 2 j 4 M")&&contains("paint.pdf","[30.00000 20.00000] 0 d")&&contains("paint.pdf","B* Q"));
 ar_path_free(&line);ar_history_clear(&h);page_free(&d);page_free(&l);
 puts("PASS: independent paint, visible hit, stroke corner/cap/dash, history, ARDPG15 and vector SVG/PDF");return 0;
}
