#define main office_entry
#include "../../../studio-preview/media-workspace-next/app/main.c"
#undef main
#include <assert.h>
unsigned long _ksys0(unsigned long a){(void)a;return 0;}
unsigned long _ksys1(unsigned long a,unsigned long b){(void)a;(void)b;return 0;}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
void *ar_linux_cairo_context(void){return NULL;}
int main(void){
 ar_history_init(&history,4u*1024u*1024u);page_init(&model);assert(page_new(&model,AR_MODE_WORD));has_doc=1;mode_refresh();
 Frame *f=page_word(&model);assert(page_set_text(&model,f->id,"WWW iii Caf\xc3\xa9"));
 assert(word_layout());assert(word_shaped==ar_type_available());
 if(word_shaped){
  size_t count=word_lines.count;int before=word_type.width;
  win_w=1280;assert(word_layout());assert(word_lines.count==count&&word_type.width==before);
  word_cursor=strlen(page_text(&model,f));word_key(14UL<<16);assert(!strcmp(page_text(&model,f),"WWW iii Caf"));
  word_undo(0);assert(!strcmp(page_text(&model,f),"WWW iii Caf\xc3\xa9"));
  word_cursor=4;word_layout();int x=word_x+(int)lround(ar_type_x(&word_type,0,4)*word_zoom);
  ui_pos=((unsigned long)x<<16)|(unsigned)word_y;ui_event=257;assert(word_mouse());assert(word_cursor==4);
 }
 word_reset();barrier();page_free(&model);puts("PASS: Word workspace proportional layout, zoom, UTF-8 deletion and undo, mouse hit selection; portable fallback");return 0;
}
