#define _XOPEN_SOURCE 700
#include "dtp_session.h"
#include "word.h"
#include "../preview/preview.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
static uint32_t add(ArOfficeSession *d,FrameKind k){assert(ar_dtp_add(d,k));return d->dtp_selected;}
int main(int argc,char **argv){
    if(argc==3&&!strcmp(argv[1],"--fixture")){
        PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_DTP));assert(page_save(&d,argv[2]));page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--check")){
        PageDoc d;page_init(&d);assert(page_load(&d,argv[2]));assert(d.mode==AR_MODE_DTP&&d.page_count==2&&d.count==1);
        Frame *f=&d.frames[0];assert(f->kind==F_TEXT&&f->page==0&&f->transform.rect.x==18&&f->transform.rect.y==10);
        assert(!strcmp(frame_text(f),"Hello DTP"));assert(ar_rich_at(&f->rich,0).bold);
        page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--check-group")){
        PageDoc d;page_init(&d);assert(page_load(&d,argv[2])&&d.count==2&&d.group_count==1);
        assert(d.frames[0].parent==d.groups[0].id&&d.frames[1].parent==d.groups[0].id);
        assert(d.frames[0].transform.rect.x==18&&d.frames[1].transform.rect.x==30);
        page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--nodes-fixture")){
        ArOfficeSession v;assert(ar_office_init(&v,AR_MODE_VECTOR));
        assert(ar_dtp_path(&v,"stroke M 1000 1000 C 2000 4000 3500 3000 4500 4500 C 5500 6000 7000 8000 9000 9000"));
        assert(page_save(&v.doc,argv[2]));ar_office_free(&v);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--check-nodes")){
        PageDoc d;page_init(&d);assert(page_load(&d,argv[2])&&d.count==1&&d.frames[0].kind==F_PATH&&d.frames[0].path.count==4&&d.frames[0].path.items[1].node==AR_NODE_SYMMETRIC);
        page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--check-precision")){
        PageDoc d;page_init(&d);assert(page_load(&d,argv[2])&&d.mode==AR_MODE_VECTOR&&d.count==1);
        assert(d.frames[0].kind==F_PATH&&d.frames[0].path.style==AR_PATH_FILL&&d.frames[0].path.count>=4);
        page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--check-vector")){
        PageDoc d;page_init(&d);assert(page_load(&d,argv[2])&&d.mode==AR_MODE_VECTOR&&d.count==2&&d.frames[0].kind==F_RECT&&d.frames[1].kind==F_ELLIPSE);page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--check-vector-edit")){
        PageDoc d;page_init(&d);assert(page_load(&d,argv[2])&&d.mode==AR_MODE_VECTOR&&d.count==3);
        Frame *f=&d.frames[2];assert(f->kind==F_PATH&&f->path.count==3&&f->path.items[1].op==AR_PATH_CUBIC&&f->path.items[0].x==100);
        page_free(&d);return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--vector-fixture")){
        ArOfficeSession v;assert(ar_office_init(&v,AR_MODE_VECTOR));
        assert(!ar_dtp_add(&v,F_TEXT)&&!ar_dtp_append_page(&v)&&!ar_dtp_cell(&v,0,0,"1"));
        assert(ar_dtp_add(&v,F_RECT)&&ar_dtp_add(&v,F_ELLIPSE)&&ar_dtp_color(&v,0xCC7711));
        assert(ar_office_undo(&v,0)&&ar_office_undo(&v,1));
        assert(page_save(&v.doc,argv[2]));ar_office_free(&v);return 0;
    }
    ArOfficeSession grouped;assert(ar_office_init(&grouped,AR_MODE_VECTOR));uint32_t ga=add(&grouped,F_RECT),gb=add(&grouped,F_ELLIPSE);
    assert(ar_dtp_selection_all(&grouped.doc,&grouped.dtp_selection));
    assert(ar_dtp_group(&grouped.doc,&grouped.history,&grouped.dtp_selection)==AR_DTP_CHANGED);
    uint32_t gid=grouped.dtp_selection.ids[0];assert(ar_dtp_select(&grouped,ga)&&grouped.dtp_selected==gid&&!ar_dtp_selected(&grouped));
    assert(ar_dtp_step(&grouped,8,0,0)&&page_find(&grouped.doc,ga)->transform.rect.x==18&&page_find(&grouped.doc,gb)->transform.rect.x==30);
    assert(ar_office_undo(&grouped,0)&&ar_office_undo(&grouped,1));
    assert(ar_dtp_selection_enter(&grouped.doc,&grouped.dtp_selection,gid)&&ar_dtp_select(&grouped,ga)&&ar_dtp_selected(&grouped)->id==ga);
    assert(ar_dtp_selection_leave(&grouped.doc,&grouped.dtp_selection)&&ar_dtp_select(&grouped,gid)&&!ar_dtp_selected(&grouped));ar_office_free(&grouped);
    char tmp[]="/tmp/ard-dtp-test.XXXXXX";assert(mkdtemp(tmp));assert(!chdir(tmp));
    ArOfficeSession pathdoc;assert(ar_office_init(&pathdoc,AR_MODE_VECTOR));
    assert(!ar_dtp_path(&pathdoc,"fill M 0 0 L 10000 10000"));
    assert(ar_dtp_path(&pathdoc,"stroke M 0 0 C 1000 0 9000 10000 10000 10000")&&ar_dtp_color(&pathdoc,0x0044AA));
    assert(ar_dtp_selected(&pathdoc)->kind==F_PATH&&ar_dtp_selected(&pathdoc)->path.items[1].op==AR_PATH_CUBIC);
    assert(ar_dtp_step(&pathdoc,8,8,0)&&ar_office_undo(&pathdoc,0)&&ar_office_undo(&pathdoc,1));
    assert(ar_dtp_pen(&pathdoc,"open 30 40 30 40 140 80 180 80 220 140 220 140"));
    uint32_t pen_id=pathdoc.dtp_selected;assert(ar_office_undo(&pathdoc,0)&&!page_find(&pathdoc.doc,pen_id)&&ar_office_undo(&pathdoc,1)&&ar_dtp_select(&pathdoc,pen_id));
    assert(ar_dtp_node(&pathdoc,(ArPathHandle){1,1},2000,3000)&&ar_dtp_stroke(&pathdoc,9)&&ar_office_undo(&pathdoc,0)&&ar_path_width(&ar_dtp_selected(&pathdoc)->path)==2&&ar_office_undo(&pathdoc,1));
    assert(ar_dtp_path_edit(&pathdoc,"stroke 9 M 0 0 L 10000 10000")&&ar_office_undo(&pathdoc,0)&&ar_dtp_selected(&pathdoc)->path.items[1].op==AR_PATH_CUBIC);
    assert(page_save(&pathdoc.doc,"tui-path.arp")&&page_pdf(&pathdoc.doc,"tui-path.pdf"));
    assert(ar_dtp_add(&pathdoc,F_ELLIPSE)&&ar_dtp_convert_path(&pathdoc)&&ar_dtp_selected(&pathdoc)->path.count==6);
    Frame *styled=ar_dtp_selected(&pathdoc);ArPaint paint={3,0xD03020,0x174AB0,7,AR_DASH_DASH,AR_CAP_SQUARE,AR_JOIN_BEVEL};
    assert(styled&&change_paint(&pathdoc.doc,&pathdoc.history,styled->id,paint));
    assert(ar_office_undo(&pathdoc,0)&&!styled->paint.flags&&ar_office_undo(&pathdoc,1)&&styled->paint.width==7);
    assert(page_save(&pathdoc.doc,"tui-paint.arp")&&page_pdf(&pathdoc.doc,"tui-paint.pdf"));
    PageDoc painted;page_init(&painted);assert(page_load(&painted,"tui-paint.arp")&&painted.frames[painted.count-1].paint.flags==3&&painted.frames[painted.count-1].paint.stroke==paint.stroke);
    page_free(&painted);unlink("tui-paint.arp");unlink("tui-paint.pdf");
    ar_office_free(&pathdoc);
    ArOfficeSession o;assert(ar_office_init(&o,AR_MODE_DTP));
    uint32_t text=add(&o,F_TEXT);
    assert(ar_word_replace(&o,"A linked document\nHello",strlen("A linked document\nHello")));
    ar_word_select(&o,0,0);ar_word_select(&o,1,1);assert(ar_word_format(&o,(ArFormat){.mask=AR_R_BOLD,.bold=1},0,0));
    assert(ar_word_undo(&o,0));assert(ar_word_undo(&o,1));
    assert(ar_dtp_step(&o,8,8,0));assert(ar_dtp_selected(&o)->transform.rect.x==18);
    assert(ar_office_undo(&o,0));assert(ar_dtp_selected(&o)->transform.rect.x==10);
    assert(ar_office_undo(&o,1));assert(ar_dtp_step(&o,16,8,1));assert(ar_dtp_selected(&o)->transform.rect.w==216);
    uint32_t table=add(&o,F_TABLE);
    assert(ar_dtp_bind(&o,2,3));assert(ar_dtp_cell(&o,2,3,"=6*7"));assert(sheet_value(&o.doc.data.sheet,2,3).number==42);
    assert(ar_office_undo(&o,0));assert(!*sheet_input(&o.doc.data.sheet,2,3));assert(ar_office_undo(&o,1));
    assert(ar_dtp_cell(&o,2,4,"=D3=42"));Sv status=sheet_value(&o.doc.data.sheet,2,4);
    assert(status.type==SV_BOOL&&status.number==1);
    assert(ar_dtp_cell(&o,2,5,"=IF(E3,\"OK\",\"CHECK\")")&&!strcmp(sheet_text_value(&o.doc.data.sheet,2,5),"OK"));
    uint32_t chart=add(&o,F_CHART);assert(ar_dtp_bind(&o,2,3));
    uint32_t rect=add(&o,F_RECT);assert(ar_dtp_color(&o,0x6a7869));assert(ar_dtp_layer(&o,0));
    assert(ar_dtp_selected(&o)->id==rect);assert(ar_dtp_cycle(&o,1));
    char spec[128];int oldx=page_find(&o.doc,table)->transform.rect.x;
    snprintf(spec,sizeof spec,"left %u %u",text,table);assert(ar_dtp_arrange(&o,spec));
    assert(page_find(&o.doc,table)->transform.rect.x==page_find(&o.doc,text)->transform.rect.x);
    assert(ar_office_undo(&o,0)&&page_find(&o.doc,table)->transform.rect.x==oldx);
    assert(ar_office_undo(&o,1)&&page_find(&o.doc,table)->transform.rect.x==page_find(&o.doc,text)->transform.rect.x);
    assert(ar_office_undo(&o,0));
    snprintf(spec,sizeof spec,"top %u %u",table,chart);assert(ar_dtp_arrange(&o,spec));
    assert(ar_office_undo(&o,0));
    assert(ar_dtp_arrange(&o,"left 99999")==0);
    assert(ar_dtp_append_page(&o));assert(!ar_dtp_select(&o,text));
    uint32_t tail=add(&o,F_TEXT);
    assert(ar_dtp_page(&o,0)&&ar_dtp_select(&o,text));assert(ar_dtp_link(&o,tail));
    assert(!ar_dtp_link(&o,tail));assert(ar_dtp_page(&o,1)&&ar_dtp_select(&o,tail));
    assert(ar_word_frame(&o)->id==text&&strstr(ar_word_text(&o),"linked"));
    if(ar_type_available()){ar_word_select(&o,2,0);assert(ar_word_preset(&o,AR_P_HEADING2));assert(ar_rich_at(&ar_word_frame(&o)->rich,3).size==16);assert(ar_word_undo(&o,0));}
    ar_word_select(&o,strlen(ar_word_text(&o)),0);assert(ar_word_replace(&o,"!",1));
    assert(!ar_dtp_image(&o,"absent.png"));
    /* One ordinary BMP, native portable loader, embedded in the file. */
    unsigned char bmp[58]={0x42,0x4d,58,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,1,0,0,0,1,0,0,0,1,0,24};
    bmp[34]=4;bmp[54]=100;bmp[55]=50;bmp[56]=200;
    FILE *img=fopen("image.bmp","wb");assert(img);assert(fwrite(bmp,1,sizeof bmp,img)==sizeof bmp&&!fclose(img));
    assert(ar_dtp_image(&o,"image.bmp"));uint32_t image=o.dtp_selected;assert(ar_dtp_selected(&o)->image.w==1);
    ArTransform t=ar_dtp_selected(&o)->transform;t.angle=90;t.flip=1;assert(ar_dtp_transform(&o,t));
    assert(!ar_office_new(&o,AR_MODE_WORD,0));
    assert(ar_office_save(&o,"layout.arp",0));assert(!ar_office_save(&o,"layout.arp",0));
    assert(ar_office_pdf(&o,"layout.pdf"));unsigned pages=0;assert(ar_preview_pages("layout.pdf",&pages)&&pages==2);
    PageDoc x;page_init(&x);assert(page_load(&x,"layout.arp"));
    assert(x.page_count==2&&x.count==6&&page_find(&x,text)->next==tail&&page_find(&x,tail)->text_root==text);
    assert(page_find(&x,table)->row==2&&page_find(&x,chart)->col==3&&sheet_value(&x.data.sheet,2,3).number==42);assert(sheet_value(&x.data.sheet,2,4).type==SV_BOOL&&!strcmp(sheet_text_value(&x.data.sheet,2,5),"OK"));
    assert(page_find(&x,image)->transform.angle==90&&page_find(&x,image)->image.bgr);
    assert(strstr(page_text(&x,page_find(&x,tail)),"Hello!"));page_free(&x);
    assert(ar_office_new(&o,AR_MODE_SHEET,0));assert(ar_office_open(&o,"layout.arp",0,0));
    assert(o.doc.mode==AR_MODE_DTP&&o.dtp_page==0&&o.dtp_selected==0);
    assert(ar_dtp_select(&o,text)&&ar_dtp_delete(&o));assert(page_find(&o.doc,tail)->text_root==tail&&strstr(page_text(&o.doc,page_find(&o.doc,tail)),"Hello!"));
    assert(!ar_office_open(&o,"layout.arp",0,0));
    ar_office_free(&o);
    unlink("tui-path.arp");unlink("tui-path.pdf");unlink("image.bmp");unlink("layout.arp");unlink("layout.pdf");assert(!chdir("/")&&!rmdir(tmp));
    puts("PASS: DTP page/frame editing, rich linked story, movement/resize history, live table/chart data, raster transform, layers, dirty guards, ARP/PDF roundtrip");
}
