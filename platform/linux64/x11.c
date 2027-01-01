#define _POSIX_C_SOURCE 200809L
#include <kolibrios/syscall.h>
#include "input.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    Display *display;
    Window window;
    Atom close_atom, protocols;
    int screen,width,height;
    cairo_surface_t *front,*back;
    cairo_t *cr;
    uint32_t *image;
    unsigned image_capacity;
    unsigned long event_mask,key,controls,button;
    ArLinuxPointer pointer;
} ArX11;
static ArX11 ui;

static void release(void){
    if(ui.cr)cairo_destroy(ui.cr);
    if(ui.back)cairo_surface_destroy(ui.back);
    if(ui.front)cairo_surface_destroy(ui.front);
    free(ui.image);
    if(ui.display)XCloseDisplay(ui.display);
    memset(&ui,0,sizeof ui);
}
static void fatal(const char *message){
    fprintf(stderr,"Arderius Linux64: %s\n",message);
    exit(EXIT_FAILURE);
}
static uint64_t now_ms(void){
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))fatal("monotonic clock unavailable");
    return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;
}
static void color(cairo_t *cr,unsigned long rgb){
    cairo_set_source_rgb(cr,((rgb>>16)&255)/255.0,((rgb>>8)&255)/255.0,(rgb&255)/255.0);
}
static void check_surface(cairo_surface_t *surface){
    if(cairo_surface_status(surface)!=CAIRO_STATUS_SUCCESS)fatal(cairo_status_to_string(cairo_surface_status(surface)));
}
static void set_font(cairo_t *cr,unsigned scale){
    const char *family=getenv("ARDERIUS_UI_FONT");if(!family||!*family)family="monospace";
    const char *point=getenv("ARDERIUS_UI_POINT");int pt=point?atoi(point):0;
    /* The native UI uses fixed cells. Use actual points at 96 dpi, preserving
       eight-pixel character advances and the existing hit-test grid. */
    double size=pt>=8&&pt<=11?pt*96.0/72.0:13.0;
    cairo_select_font_face(cr,family,CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr,size*scale);
    cairo_text_extents_t ext;
    cairo_text_extents(cr,"M",&ext);
    if(ext.x_advance>0){
        cairo_matrix_t font;
        cairo_matrix_init_scale(&font,size*scale*(8.0*scale/ext.x_advance),size*scale);
        cairo_set_font_matrix(cr,&font);
    }
}
static void resize_back(int width,int height){
    if(width==ui.width&&height==ui.height&&ui.back)return;
    if(width<=0||height<=0||width>32767||height>32767)fatal("invalid window dimensions");
    cairo_surface_t *s=cairo_image_surface_create(CAIRO_FORMAT_RGB24,width,height);
    check_surface(s);
    cairo_t *cr=cairo_create(s);
    if(cairo_status(cr)!=CAIRO_STATUS_SUCCESS)fatal("cannot create drawing context");
    set_font(cr,1);
    if(ui.cr)cairo_destroy(ui.cr);
    if(ui.back)cairo_surface_destroy(ui.back);
    ui.cr=cr;ui.back=s;ui.width=width;ui.height=height;
    cairo_xlib_surface_set_size(ui.front,width,height);
}
static void window_create(int x,int y,int width,int height,const char *title,unsigned long bg){
    if(!ui.display){
        ui.display=XOpenDisplay(NULL);
        if(!ui.display)fatal("cannot open X11 display; run in an X11/XWayland session");
        if(atexit(release))fatal("cannot register cleanup");
        ui.screen=DefaultScreen(ui.display);
        ui.window=XCreateSimpleWindow(ui.display,RootWindow(ui.display,ui.screen),x,y,(unsigned)width,(unsigned)height,0,0,WhitePixel(ui.display,ui.screen));
        ui.close_atom=XInternAtom(ui.display,"WM_DELETE_WINDOW",False);
        ui.protocols=XInternAtom(ui.display,"WM_PROTOCOLS",False);
        XSetWMProtocols(ui.display,ui.window,&ui.close_atom,1);
        XSelectInput(ui.display,ui.window,ExposureMask|StructureNotifyMask|KeyPressMask|ButtonPressMask|ButtonReleaseMask|PointerMotionMask|FocusChangeMask);
        XSizeHints hints={0};
        hints.flags=PMinSize;
        hints.min_width=width;hints.min_height=height;
#ifdef AR_LINUX_FIXED_SIZE
        hints.flags|=PMaxSize;hints.max_width=width;hints.max_height=height;
#endif
        XSetWMNormalHints(ui.display,ui.window,&hints);
        ui.front=cairo_xlib_surface_create(ui.display,ui.window,DefaultVisual(ui.display,ui.screen),width,height);
        check_surface(ui.front);
        resize_back(width,height);
        XMapWindow(ui.display,ui.window);
    }
    if(title)XStoreName(ui.display,ui.window,title);
    color(ui.cr,bg);cairo_paint(ui.cr);
}
static void present(void){
    if(!ui.cr)return;
    cairo_t *cr=cairo_create(ui.front);
    cairo_set_source_surface(cr,ui.back,0,0);cairo_paint(cr);
    if(cairo_status(cr)!=CAIRO_STATUS_SUCCESS)fatal("window presentation failed");
    cairo_destroy(cr);cairo_surface_flush(ui.front);XFlush(ui.display);
}
static unsigned long control_mask(unsigned state){
    return (state&ShiftMask?1u:0u)|(state&ControlMask?4u:0u)|(state&Mod1Mask?16u:0u);
}
static unsigned long wait_event(int timeout_ms){
    if(!ui.display)fatal("event wait before window creation");
    const uint64_t deadline=timeout_ms<0?0:now_ms()+(unsigned)timeout_ms;
    for(;;){
        while(!XPending(ui.display)){
            int left=-1;
            if(timeout_ms>=0){
                uint64_t now=now_ms();
                if(now>=deadline)return 0;
                left=(int)(deadline-now);
            }
            struct pollfd fd={ConnectionNumber(ui.display),POLLIN,0};
            int rc=poll(&fd,1,left);
            if(rc<0&&errno==EINTR)continue;
            if(rc<0||fd.revents&(POLLERR|POLLHUP|POLLNVAL))fatal("X11 connection lost");
            if(!rc)return 0;
        }
        XEvent e;
        XNextEvent(ui.display,&e);
        unsigned long out=0;
        if(e.type==Expose){
            if(!e.xexpose.count)out=1;
        }else if(e.type==ConfigureNotify){
            if(e.xconfigure.width!=ui.width||e.xconfigure.height!=ui.height){
                resize_back(e.xconfigure.width,e.xconfigure.height);out=1;
            }
        }else if(e.type==ClientMessage&&e.xclient.message_type==ui.protocols&&e.xclient.format==32&&
                 (Atom)e.xclient.data.l[0]==ui.close_atom){ui.button=1UL<<8;out=3;
        }else if(e.type==DestroyNotify){fatal("window destroyed by X server");
        }else if(e.type==KeyPress){
            KeySym ks=NoSymbol;char data[16];
            int n=XLookupString(&e.xkey,data,sizeof data,&ks,NULL);
            KeySym base=XLookupKeysym(&e.xkey,0);
            unsigned long k=ar_linux_scan(base)?base:ks;
            ui.controls=control_mask(e.xkey.state);
            ui.key=ar_linux_key(k,n==1?(unsigned char)data[0]:0);
            if(ui.key)out=2;
        }else if(e.type==MotionNotify){
            /* Coalesce motion only, never jump past button/key transitions. */
            while(XPending(ui.display)){
                XEvent next;XPeekEvent(ui.display,&next);
                if(next.type!=MotionNotify||next.xmotion.window!=e.xmotion.window)break;
                XNextEvent(ui.display,&e);
            }
            ui.controls=control_mask(e.xmotion.state);
            ar_linux_pointer(&ui.pointer,AR_LINUX_MOVE,0,e.xmotion.x,e.xmotion.y,(uint32_t)e.xmotion.time);out=6;
        }else if(e.type==ButtonPress||e.type==ButtonRelease){
            if(e.xbutton.button<=3){
                ui.controls=control_mask(e.xbutton.state);
                ar_linux_pointer(&ui.pointer,e.type==ButtonPress?AR_LINUX_DOWN:AR_LINUX_UP,e.xbutton.button,
                                 e.xbutton.x,e.xbutton.y,(uint32_t)e.xbutton.time);out=6;
            }
        }else if(e.type==FocusOut&&ui.pointer.buttons){
            ar_linux_pointer(&ui.pointer,AR_LINUX_CANCEL,0,ui.pointer.x,ui.pointer.y,0);out=6;
        }
        unsigned long mask=out==1?1:out==2?2:out==3?4:out==6?32:0;
        if(mask&&(ui.event_mask&mask))return out;
        if(timeout_ms>=0&&now_ms()>=deadline)return 0;
    }
}
static void rectangle(unsigned long bx,unsigned long cy,unsigned long rgb){
    if(!ui.cr)return;
    color(ui.cr,rgb);
    cairo_rectangle(ui.cr,(int16_t)(bx>>16),(int16_t)(cy>>16),(bx&65535)+1,(cy&65535)+1);
    cairo_fill(ui.cr);
}
/* The current editor uses byte-based cell positions and an 8x14 font.
 * Render exactly n bytes (or a bounded NUL string), never read past spans.
 * Full Unicode input and shaping belong to the later shared text module. */
static void draw_text(unsigned long xy,unsigned long flags,const char *s,
                      unsigned long destination,size_t n){
    if(!s||!ui.cr)return;
    int x=(int16_t)(xy>>16),y=(int16_t)xy;
    unsigned scale=(unsigned)((flags>>24)&7)+1;
    cairo_t *cr=ui.cr;
    cairo_surface_t *surface=NULL;
    int width=ui.width;
    if(flags&0x08000000UL){
        if(!destination)return;
        uint32_t *buffer=(uint32_t *)(uintptr_t)destination;
        if(!buffer[0]||!buffer[1]||buffer[0]>32767||buffer[1]>32767)return;
        width=(int)buffer[0];
        surface=cairo_image_surface_create_for_data((unsigned char *)(buffer+2),CAIRO_FORMAT_RGB24,width,(int)buffer[1],width*4);
        check_surface(surface);cr=cairo_create(surface);
    }
    if(x>=width)goto done;
    size_t max=(size_t)((width-(int64_t)x)/(8*scale)+1);
    if(flags&0x80000000UL)n=strnlen(s,max);
    if(n>max)n=max;
    color(cr,flags);set_font(cr,scale);
    for(size_t i=0;i<n;i++){
        unsigned ch=(unsigned char)s[i];
        if(ch<32||ch==127)continue;
        char utf[3]={0,0,0};
        if(ch<128)utf[0]=(char)ch;
        else{utf[0]=(char)(0xc0|(ch>>6));utf[1]=(char)(0x80|(ch&63));}
        if(getenv("ARDERIUS_UI_FONT")||getenv("ARDERIUS_UI_POINT")){
            cairo_save(cr);cairo_rectangle(cr,x+(double)i*8*scale,y,8*scale,14*scale);cairo_clip(cr);
            cairo_move_to(cr,x+(double)i*8*scale,y+11*scale);cairo_show_text(cr,utf);cairo_restore(cr);
        }else{cairo_move_to(cr,x+(double)i*8*scale,y+11*scale);cairo_show_text(cr,utf);}
    }
    done:
    if(surface){cairo_destroy(cr);cairo_surface_flush(surface);cairo_surface_destroy(surface);}
}
static void put_image(const unsigned char *src,unsigned long wh,unsigned long xy){
    unsigned width=(unsigned)(wh>>16)&65535,height=(unsigned)wh&65535;
    if(!ui.cr||!src||!width||!height||width>32767||height>32767)return;
    int x=(int16_t)(xy>>16),y=(int16_t)xy;
    /* Reuse one scratch scanline; raster and media both supply BGR24. */
    if(width>ui.image_capacity){
        uint32_t *p=realloc(ui.image,(size_t)width*sizeof *p);
        if(!p)fatal("scanline allocation failed");
        ui.image=p;ui.image_capacity=width;
    }
    cairo_surface_t *line=cairo_image_surface_create_for_data((unsigned char *)ui.image,CAIRO_FORMAT_RGB24,(int)width,1,(int)width*4);
    check_surface(line);
    for(unsigned j=0;j<height;j++){
        if((int64_t)y+j<0||(int64_t)y+j>=ui.height)continue;
        cairo_surface_flush(line);
        for(unsigned i=0;i<width;i++){
            const unsigned char *p=src+((size_t)j*width+i)*3;
            ui.image[i]=(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16;
        }
        cairo_surface_mark_dirty(line);
        cairo_save(ui.cr);
        cairo_set_source_surface(ui.cr,line,x,y+(int)j);
        cairo_rectangle(ui.cr,x,y+(int)j,width,1);cairo_fill(ui.cr);cairo_restore(ui.cr);
    }
    cairo_surface_destroy(line);
}
static void unsupported(unsigned long number,unsigned long sub){
    fprintf(stderr,"Arderius Linux64: unsupported syscall %lu/%lu\n",number,sub);
    exit(EXIT_FAILURE);
}
unsigned long _ksys0(unsigned long a){
    switch(a){
    case SF_WAIT_EVENT:return wait_event(-1);
    case SF_GET_KEY:return ui.key;
    case SF_GET_BUTTON:return ui.button;
    default:unsupported(a,0);return 0;
    }
}
unsigned long _ksys1(unsigned long a,unsigned long b){
    if(a==SF_REDRAW){
        if(b==SSF_END_DRAW)present();
        else if(b!=SSF_BEGIN_DRAW)unsupported(a,b);
        return 0;
    }
    if(a==SF_SET_EVENTS_MASK){unsigned long old=ui.event_mask;ui.event_mask=b;return old;}
    if(a==SF_MOUSE_GET){
        if(b==SSF_WINDOW_POSITION)return ar_linux_pack_xy(ui.pointer.x,ui.pointer.y);
        if(b==2)return ui.pointer.buttons;
        if(b==SSF_BUTTON_EXT)return ui.pointer.event;
    }
    if(a==23)return wait_event(b>INT_MAX/10?INT_MAX:(int)b*10);
    if(a==26&&b==9)return (uint32_t)(now_ms()/10);
    if(a==66&&b==3)return ui.controls;
    if(a==48&&b==4)return 24; /* virtual skin offset used by generated RAD forms */
    unsupported(a,b);return 0;
}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){
    if(a==66&&b==1&&c==0)return 0; /* ASCII keyboard mode */
    if(a==9&&b&&c==(unsigned long)-1){
        unsigned char *p=(unsigned char *)(uintptr_t)b;
        uint32_t w=ui.width?(uint32_t)ui.width-1:0,h=ui.height?(uint32_t)ui.height-1:0;
        memcpy(p+42,&w,4);memcpy(p+46,&h,4);return 0;
    }
    unsupported(a,b);return 0;
}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){
    if(a==SF_PUT_IMAGE){put_image((const unsigned char *)(uintptr_t)b,c,d);return 0;}
    unsupported(a,b);return 0;
}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){
    (void)e;
    if(a==SF_DRAW_RECT){rectangle(b,c,d);return 0;}
    unsupported(a,b);return 0;
}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){
    if(a==SF_CREATE_WINDOW){window_create((int16_t)(b>>16),(int16_t)(c>>16),(int)(b&65535)+1,(int)(c&65535)+1,(const char *)(uintptr_t)e,d);return 0;}
    if(a==SF_DRAW_TEXT){draw_text(b,c,(const char *)(uintptr_t)d,e,f);return 0;}
    unsupported(a,b);return 0;
}

/* Native Office typography target, valid inside a redraw. */
void *ar_linux_cairo_context(void){return ui.cr;}
