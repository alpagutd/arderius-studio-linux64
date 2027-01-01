#define _DEFAULT_SOURCE
#include "preview.h"
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <termios.h>
#include <unistd.h>
#ifdef ARD_PREVIEW_DRM
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm_mode.h>

typedef struct {
    int fd;drmModeCrtc *old;uint32_t connector,fb,handle,pitch;
    size_t bytes;void *map;int programmed;
} Screen;
static volatile sig_atomic_t stop,release_vt,acquire_vt;
static void on_signal(int sig){
    if(sig==SIGUSR1)release_vt=1;
    else if(sig==SIGUSR2)acquire_vt=1;
    stop=1;
}
static int restore(Screen *s){
    if(!s->programmed)return 1;
    s->programmed=0;
    return !drmModeSetCrtc(s->fd,s->old->crtc_id,s->old->buffer_id,s->old->x,s->old->y,
                           &s->connector,1,&s->old->mode);
}
static void close_screen(Screen *s){
    if(s->fd<0)return;
    if(s->map&&s->map!=MAP_FAILED)munmap(s->map,s->bytes);
    if(s->fb)drmModeRmFB(s->fd,s->fb);
    if(s->handle){struct drm_mode_destroy_dumb d={.handle=s->handle};drmIoctl(s->fd,DRM_IOCTL_MODE_DESTROY_DUMB,&d);}
    if(s->old)drmModeFreeCrtc(s->old);
    close(s->fd);memset(s,0,sizeof *s);s->fd=-1;
}
/* Use an already active connector and its current mode. Do not configure
   disconnected outputs or take over a display shared by cloned connectors. */
static int find_output(Screen *s,const char *card){
    s->fd=open(card,O_RDWR|O_CLOEXEC);if(s->fd<0)return 0;
    uint64_t dumb=0;
    if(drmGetCap(s->fd,DRM_CAP_DUMB_BUFFER,&dumb)||!dumb||
       (!drmIsMaster(s->fd)&&drmSetMaster(s->fd)))return 0;
    drmModeRes *r=drmModeGetResources(s->fd);if(!r)return 0;
    for(int i=0;i<r->count_connectors&&!s->old;i++){
        drmModeConnector *c=drmModeGetConnector(s->fd,r->connectors[i]);
        if(!c)continue;
        drmModeEncoder *e=c->encoder_id?drmModeGetEncoder(s->fd,c->encoder_id):NULL;
        if(c->connection==DRM_MODE_CONNECTED&&e&&e->crtc_id){
            drmModeCrtc *crtc=drmModeGetCrtc(s->fd,e->crtc_id);
            if(crtc&&crtc->mode_valid&&crtc->buffer_id&&crtc->mode.hdisplay&&crtc->mode.vdisplay){
                unsigned attached=0;
                for(int j=0;j<r->count_connectors;j++){
                    drmModeConnector *other=drmModeGetConnectorCurrent(s->fd,r->connectors[j]);
                    drmModeEncoder *enc=other&&other->encoder_id?drmModeGetEncoder(s->fd,other->encoder_id):NULL;
                    if(enc&&enc->crtc_id==crtc->crtc_id)attached++;
                    if(enc)drmModeFreeEncoder(enc);if(other)drmModeFreeConnector(other);
                }
                if(attached==1){s->old=crtc;s->connector=c->connector_id;crtc=NULL;}
            }
            if(crtc)drmModeFreeCrtc(crtc);
        }
        if(e)drmModeFreeEncoder(e);drmModeFreeConnector(c);
    }
    drmModeFreeResources(r);if(!s->old)return 0;
    struct drm_mode_create_dumb d={.width=s->old->mode.hdisplay,.height=s->old->mode.vdisplay,.bpp=32};
    if(drmIoctl(s->fd,DRM_IOCTL_MODE_CREATE_DUMB,&d))return 0;
    s->handle=d.handle;s->pitch=d.pitch;
    if(d.size>SIZE_MAX)return 0;s->bytes=(size_t)d.size;
    if(drmModeAddFB(s->fd,d.width,d.height,24,32,d.pitch,d.handle,&s->fb))return 0;
    struct drm_mode_map_dumb m={.handle=d.handle};
    if(drmIoctl(s->fd,DRM_IOCTL_MODE_MAP_DUMB,&m))return 0;
    s->map=mmap(NULL,s->bytes,PROT_READ|PROT_WRITE,MAP_SHARED,s->fd,(off_t)m.offset);
    return s->map!=MAP_FAILED;
}
static int open_screen(Screen *s){
    glob_t cards={0};int ok=0;
    if(!glob("/dev/dri/card[0-9]*",0,NULL,&cards))for(size_t i=0;i<cards.gl_pathc;i++){
        const char *p=strrchr(cards.gl_pathv[i],'/')+5;
        if(!*p||strspn(p,"0123456789")!=strlen(p))continue;
        if(find_output(s,cards.gl_pathv[i])){ok=1;break;}close_screen(s);
    }
    globfree(&cards);return ok;
}
static int display(Screen *s,const ArPreviewImage *im,int zoom,int *x,int *y){
    return ar_preview_blit_zoom(im,s->map,s->bytes,s->old->mode.hdisplay,s->old->mode.vdisplay,s->pitch,zoom,x,y);
}
static int key(void){
    unsigned char b;ssize_t n=read(STDIN_FILENO,&b,1);
    if(n<1)return 0;if(b==27){
        struct pollfd p={STDIN_FILENO,POLLIN,0};char seq[4]={0};size_t i=0;
        while(i<sizeof seq-1&&poll(&p,1,40)>0&&read(STDIN_FILENO,seq+i,1)==1){if(seq[i++]=='~')break;}
        if(!strcmp(seq,"[5~"))return 'p';if(!strcmp(seq,"[6~"))return 'n';if(!strcmp(seq,"[A"))return 'U';if(!strcmp(seq,"[B"))return 'D';if(!strcmp(seq,"[C"))return 'R';if(!strcmp(seq,"[D"))return 'L';return 27;
    }return b;
}
int ar_preview_kms(const char *pdf){
    if(!ar_preview_console()){fprintf(stderr,"Preview requires an active physical Linux TTY.\n");return 3;}
    unsigned pages=0;if(!ar_preview_pages(pdf,&pages)){fprintf(stderr,"PDF unavailable or install poppler-utils.\n");return 4;}
    Screen s={.fd=-1};if(!open_screen(&s)){fprintf(stderr,"No accessible active DRM/KMS output with dumb buffers.\n");return 3;}
    unsigned scale=s.old->mode.hdisplay>s.old->mode.vdisplay?s.old->mode.hdisplay:s.old->mode.vdisplay;
    scale=scale>1024?4096:scale*4;
    ArPreviewImage im={0};int zoom=0,pan_x=0,pan_y=0;
    if(!ar_preview_render(pdf,1,scale,&im)||!display(&s,&im,zoom,&pan_x,&pan_y)){ar_preview_free(&im);close_screen(&s);return 4;}
    struct termios old_term,raw;struct vt_mode old_vt,vt;
    int vt_set=0,term_set=0,graphics=0,rc=3;
    if(tcgetattr(STDIN_FILENO,&old_term)||ioctl(STDIN_FILENO,VT_GETMODE,&old_vt)||old_vt.mode!=VT_AUTO)goto done;
    int sigs[]={SIGINT,SIGTERM,SIGHUP,SIGQUIT,SIGUSR1,SIGUSR2};
    struct sigaction prev[sizeof sigs/sizeof *sigs],sa={0};sa.sa_handler=on_signal;sigemptyset(&sa.sa_mask);
    size_t count=0;stop=release_vt=acquire_vt=0;
    for(;count<sizeof sigs/sizeof *sigs;count++)if(sigaction(sigs[count],&sa,&prev[count]))break;
    if(count!=sizeof sigs/sizeof *sigs)goto signals;
    vt=old_vt;vt.mode=VT_PROCESS;vt.relsig=SIGUSR1;vt.acqsig=SIGUSR2;vt.frsig=0;
    if(stop||ioctl(STDIN_FILENO,VT_SETMODE,&vt))goto signals;vt_set=1;
    raw=old_term;cfmakeraw(&raw);
    if(stop||tcsetattr(STDIN_FILENO,TCSAFLUSH,&raw))goto signals;term_set=1;
    if(stop||ioctl(STDIN_FILENO,KDSETMODE,KD_GRAPHICS))goto signals;graphics=1;
    if(stop||drmModeSetCrtc(s.fd,s.old->crtc_id,s.fb,0,0,&s.connector,1,&s.old->mode))goto signals;
    s.programmed=1;rc=0;unsigned page=1;
    while(!stop){
        struct pollfd p={STDIN_FILENO,POLLIN,0};int ready=poll(&p,1,250);
        if(ready<0){if(errno==EINTR)continue;rc=3;break;}
        if(!ready)continue;
        if(!(p.revents&POLLIN)){rc=3;break;}int k=key();
        if(!k||k==27||k=='q'||k==3)break;
        unsigned next=page;
        if((k=='n'||k==' ')&&page<pages)next++;
        if((k=='p'||k==127)&&page>1)next--;
        int redraw=0;
        if(next!=page&&!stop){
            if(!ar_preview_render(pdf,next,scale,&im)){rc=4;break;}
            page=next;pan_x=pan_y=0;redraw=1;
        }
        if(k=='+'||k=='='||k=='-'){
            int z=zoom>0?zoom:100;
            zoom=k=='-'?(z>25?z-25:25):(z<400?z+25:400);
            pan_x=pan_y=0;redraw=1;
        }else if(k=='f'||k=='w'){zoom=k=='f'?0:-1;pan_x=pan_y=0;redraw=1;}
        else if(k=='U'||k=='D'||k=='L'||k=='R'){
            if(k=='U')pan_y-=100;if(k=='D')pan_y+=100;if(k=='L')pan_x-=100;if(k=='R')pan_x+=100;redraw=1;
        }
        if(redraw&&!stop&&!display(&s,&im,zoom,&pan_x,&pan_y)){rc=4;break;}

    }
signals:
    if(!restore(&s))rc=3;
    if(graphics&&ioctl(STDIN_FILENO,KDSETMODE,KD_TEXT))rc=3;
    if(term_set&&tcsetattr(STDIN_FILENO,TCSAFLUSH,&old_term))rc=3;
    if(vt_set){
        if(acquire_vt)ioctl(STDIN_FILENO,VT_RELDISP,VT_ACKACQ);
        if(release_vt)ioctl(STDIN_FILENO,VT_RELDISP,1);
        if(ioctl(STDIN_FILENO,VT_SETMODE,&old_vt))rc=3;
    }
    while(count){--count;sigaction(sigs[count],&prev[count],NULL);}
done:
    ar_preview_free(&im);close_screen(&s);if(rc)fprintf(stderr,"Preview could not complete; console restoration attempted.\n");return rc;
}
#else
int ar_preview_kms(const char *pdf){(void)pdf;fprintf(stderr,"DRM backend not built; install libdrm development headers and rebuild.\n");return 3;}
#endif
