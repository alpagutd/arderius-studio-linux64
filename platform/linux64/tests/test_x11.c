#define _POSIX_C_SOURCE 200809L
#include <kolibrios/syscall.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

static Window locate(Display *d,const char *wanted){
    Window root=DefaultRootWindow(d),parent,actual,*children=NULL,found=0;
    unsigned n=0;
    if(!XQueryTree(d,root,&actual,&parent,&children,&n))return 0;
    for(unsigned i=0;i<n&&!found;i++){
        char *title=NULL;
        if(XFetchName(d,children[i],&title)&&title){
            if(strstr(title,wanted))found=children[i];
            XFree(title);
        }
    }
    if(children)XFree(children);
    return found;
}
static Window await_window(Display *d,const char *title){
    struct timespec delay={0,50000000};
    for(int i=0;i<100;i++){
        Window w=locate(d,title);if(w)return w;
        nanosleep(&delay,NULL);
    }
    fprintf(stderr,"Window not found: %s\n",title);return 0;
}
static void close_window(Display *d,Window w){
    XEvent e={0};
    e.xclient.type=ClientMessage;e.xclient.window=w;e.xclient.display=d;
    e.xclient.message_type=XInternAtom(d,"WM_PROTOCOLS",False);
    e.xclient.format=32;e.xclient.data.l[0]=(long)XInternAtom(d,"WM_DELETE_WINDOW",False);
    e.xclient.data.l[1]=CurrentTime;
    assert(XSendEvent(d,w,False,NoEventMask,&e));XSync(d,False);
}
static void await_event(unsigned long expected){
    for(int i=0;i<20;i++)if(_ksys1(23,10)==expected)return;
    fprintf(stderr,"Expected event %lu\n",expected);assert(0);
}
static void click(Display *d,Window w,int type,unsigned state,unsigned time){
    XEvent e={0};e.xbutton.type=type;e.xbutton.display=d;e.xbutton.window=w;
    e.xbutton.root=DefaultRootWindow(d);e.xbutton.same_screen=True;
    e.xbutton.x=17;e.xbutton.y=33;e.xbutton.button=1;e.xbutton.time=time;e.xbutton.state=state;
    assert(XSendEvent(d,w,False,type==ButtonPress?ButtonPressMask:ButtonReleaseMask,&e));XSync(d,False);
}
int main(int argc,char **argv){
    if(argc==3&&!strcmp(argv[1],"--close")){
        Display *d=XOpenDisplay(NULL);assert(d);
        Window w=await_window(d,argv[2]);assert(w);
        close_window(d,w);XCloseDisplay(d);return 0;
    }
    _ksys1(SF_SET_EVENTS_MASK,0xc0000027UL);
    _ksys1(SF_REDRAW,SSF_BEGIN_DRAW);
    _ksys5(SF_CREATE_WINDOW,399,299,0xffffff,(unsigned long)"Arderius X11 contract",0);
    _ksys4(SF_DRAW_RECT,(10UL<<16)|15,(10UL<<16)|15,0x112233,0);
    unsigned char pixel[]={0x33,0x22,0x11};
    _ksys3(SF_PUT_IMAGE,(unsigned long)pixel,(1UL<<16)|1,(35UL<<16)|35);
    _ksys5(SF_DRAW_TEXT,(45UL<<16)|45,0x10000000,(unsigned long)"abc",0,3);
    uint32_t buffer[2+80*30];buffer[0]=80;buffer[1]=30;
    for(size_t i=2;i<sizeof buffer/sizeof *buffer;i++)buffer[i]=0xffffff;
    _ksys5(SF_DRAW_TEXT,0,0x18000000,(unsigned long)"X",(unsigned long)buffer,1);
    int ink=0;for(size_t i=2;i<sizeof buffer/sizeof *buffer;i++)if((buffer[i]&0xffffff)!=0xffffff)ink=1;
    assert(ink);
    _ksys1(SF_REDRAW,SSF_END_DRAW);
    Display *d=XOpenDisplay(NULL);assert(d);
    Window w=await_window(d,"Arderius X11 contract");assert(w);
    await_event(1);
    XImage *screen=XGetImage(d,w,0,0,100,100,AllPlanes,ZPixmap);assert(screen);
    unsigned long a=XGetPixel(screen,12,12),b=XGetPixel(screen,35,35),c=XGetPixel(screen,1,1);
    assert(a==b&&a!=c);
    int text_ink=0;for(int y=45;y<60;y++)for(int x=45;x<69;x++)if(XGetPixel(screen,x,y)!=c)text_ink=1;
    assert(text_ink);XDestroyImage(screen);
    click(d,w,ButtonPress,0,10);await_event(6);
    assert(_ksys1(SF_MOUSE_GET,SSF_WINDOW_POSITION)==((17UL<<16)|33));
    assert(_ksys1(SF_MOUSE_GET,SSF_BUTTON_EXT)==0x101);
    click(d,w,ButtonRelease,Button1Mask,15);await_event(6);
    assert(_ksys1(SF_MOUSE_GET,SSF_BUTTON_EXT)==0x10000);
    click(d,w,ButtonPress,0,100);await_event(6);
    assert(_ksys1(SF_MOUSE_GET,SSF_BUTTON_EXT)==0x1000101);
    click(d,w,ButtonRelease,Button1Mask,130);await_event(6);
    XEvent key={0};key.xkey.type=KeyPress;key.xkey.display=d;key.xkey.window=w;
    key.xkey.root=DefaultRootWindow(d);key.xkey.same_screen=True;
    key.xkey.keycode=XKeysymToKeycode(d,XK_a);key.xkey.state=ShiftMask;
    assert(XSendEvent(d,w,False,KeyPressMask,&key));XSync(d,False);await_event(2);
    assert(_ksys0(SF_GET_KEY)==0x1e4100&&(_ksys1(66,3)&1));
    XResizeWindow(d,w,500,350);XSync(d,False);
    uint32_t width=0,height=0;
    for(int i=0;i<20&&(width!=499||height!=349);i++){
        (void)_ksys1(23,10);unsigned char info[1024]={0};
        _ksys2(9,(unsigned long)info,(unsigned long)-1);
        memcpy(&width,info+42,4);memcpy(&height,info+46,4);
    }
    assert(width==499&&height==349);
    uint32_t before=(uint32_t)_ksys1(26,9);
    (void)_ksys1(23,5);
    assert((uint32_t)_ksys1(26,9)-before<100);
    close_window(d,w);await_event(3);assert(_ksys0(SF_GET_BUTTON)==256);
    XCloseDisplay(d);
    puts("PASS: real X11 Cairo draw, BGR image, offscreen text, mouse, key, resize, close");
    return 0;
}
