#define _XOPEN_SOURCE 700
#include "preview.h"
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int wait_child(pid_t child){
    int status;pid_t p;
    do p=waitpid(child,&status,0);while(p<0&&errno==EINTR);
    return p==child&&WIFEXITED(status)&&WEXITSTATUS(status)==0;
}
static char *regular(const char *path){
    struct stat st;if(!path||stat(path,&st)||!S_ISREG(st.st_mode))return NULL;
    return realpath(path,NULL);
}
static FILE *read_child(char *const argv[],pid_t *child){
    int pipefd[2];if(pipe(pipefd))return NULL;
    pid_t id=fork();
    if(id<0){close(pipefd[0]);close(pipefd[1]);return NULL;}
    if(!id){
        close(pipefd[0]);if(dup2(pipefd[1],STDOUT_FILENO)<0)_exit(126);close(pipefd[1]);
        int null=open("/dev/null",O_WRONLY);if(null>=0){dup2(null,STDERR_FILENO);close(null);}
        setenv("LC_ALL","C",1);
        execvp(argv[0],argv);_exit(127);
    }
    close(pipefd[1]);FILE *f=fdopen(pipefd[0],"rb");
    if(!f){close(pipefd[0]);wait_child(id);return NULL;}*child=id;return f;
}
int ar_preview_pages(const char *pdf,unsigned *count){
    if(!count)return 0;char *path=regular(pdf);if(!path)return 0;
    char *argv[]={"pdfinfo",path,NULL};pid_t child;
    FILE *f=read_child(argv,&child);free(path);if(!f)return 0;
    char line[256];unsigned pages=0;
    while(fgets(line,sizeof line,f)){
        if(!strncmp(line,"Pages:",6)){
            char *end;errno=0;unsigned long n=strtoul(line+6,&end,10);
            while(isspace((unsigned char)*end))end++;
            if(!errno&&n&&n<=UINT_MAX&&!*end)pages=(unsigned)n;
        }
    }
    int ok=!ferror(f);fclose(f);if(!wait_child(child)||!ok||!pages)return 0;
    *count=pages;return 1;
}
static int token(FILE *f,char *buf,size_t cap){
    int ch;
    do{ch=fgetc(f);if(ch=='#'){while(ch!='\n'&&ch!=EOF)ch=fgetc(f);}}while(ch!=EOF&&isspace((unsigned char)ch));
    size_t n=0;
    while(ch!=EOF&&!isspace((unsigned char)ch)){
        if(n+1>=cap)return 0;buf[n++]=(char)ch;ch=fgetc(f);
    }
    if(!n||ch==EOF)return 0;buf[n]=0;return 1;
}
static int decimal(FILE *f,unsigned *value){
    char buf[32],*end;if(!token(f,buf,sizeof buf))return 0;errno=0;
    unsigned long n=strtoul(buf,&end,10);if(errno||*end||!n||n>UINT_MAX)return 0;
    *value=(unsigned)n;return 1;
}
void ar_preview_free(ArPreviewImage *im){if(im){free(im->rgb);memset(im,0,sizeof *im);}}
int ar_preview_render(const char *pdf,unsigned page,unsigned scale,ArPreviewImage *out){
    if(!out||!page||!scale||scale>INT_MAX)return 0;
    char *path=regular(pdf);if(!path)return 0;
    char p[16],s[16];snprintf(p,sizeof p,"%u",page);snprintf(s,sizeof s,"%u",scale);
    char *argv[]={"pdftoppm","-f",p,"-l",p,"-singlefile","-scale-to",s,path,NULL};
    pid_t child;FILE *f=read_child(argv,&child);free(path);if(!f)return 0;
    ArPreviewImage im={0};char magic[8];unsigned max;
    int ok=token(f,magic,sizeof magic)&&!strcmp(magic,"P6")&&decimal(f,&im.width)&&decimal(f,&im.height)&&decimal(f,&max)&&max==255
        &&im.width<=scale&&im.height<=scale&&im.width<=SIZE_MAX/3/im.height;
    if(ok){
        size_t bytes=(size_t)im.width*im.height*3;
        im.rgb=malloc(bytes);ok=im.rgb&&fread(im.rgb,1,bytes,f)==bytes&&fgetc(f)==EOF&&!ferror(f);
    }
    fclose(f);if(!wait_child(child)||!ok){ar_preview_free(&im);return 0;}
    ar_preview_free(out);*out=im;return 1;
}
int ar_preview_blit_zoom(const ArPreviewImage *im,void *dst,size_t bytes,uint32_t width,uint32_t height,size_t pitch,int zoom,int *pan_x,int *pan_y){
    if(!im||!im->rgb||!im->width||!im->height||!dst||!width||!height||
       width>INT_MAX/4||height>INT_MAX/4||(uint64_t)width*4>pitch||pitch%4||height>bytes/pitch||
       (uint64_t)im->width*im->height>SIZE_MAX/3||(zoom!=-1&&zoom!=0&&(zoom<25||zoom>400)))return 0;
    int64_t w=width,h=(int64_t)((uint64_t)width*im->height/im->width);
    if(zoom!=-1&&(uint64_t)width*im->height>(uint64_t)height*im->width){h=height;w=(int64_t)((uint64_t)height*im->width/im->height);}
    if(zoom>0){w=w*zoom/100;h=h*zoom/100;}
    if(w<1)w=1;if(h<1)h=1;
    if(w>INT_MAX||h>INT_MAX)return 0;
    int64_t x=pan_x?*pan_x:0,y=pan_y?*pan_y:0;
    int64_t mx=w>width?w-width:0,my=h>height?h-height:0;
    if(x<0)x=0;if(x>mx)x=mx;if(y<0)y=0;if(y>my)y=my;
    if(pan_x)*pan_x=(int)x;if(pan_y)*pan_y=(int)y;
    int64_t left=w<=width?((int64_t)width-w)/2:-x,top=h<=height?((int64_t)height-h)/2:-y;
    for(uint32_t dy=0;dy<height;dy++){
        uint32_t *line=(uint32_t *)((unsigned char *)dst+(size_t)dy*pitch);
        for(uint32_t dx=0;dx<width;dx++)line[dx]=0x0020252b;
        int64_t sy0=(int64_t)dy-top;if(sy0<0||sy0>=h)continue;
        uint32_t sy=(uint32_t)((uint64_t)sy0*im->height/h);
        const unsigned char *row=im->rgb+(size_t)sy*im->width*3;
        int64_t begin=left>0?left:0,end=left+w<width?left+w:width;
        for(int64_t dx=begin;dx<end;dx++){
            const unsigned char *p=row+(size_t)((uint64_t)(dx-left)*im->width/w)*3;
            line[dx]=(uint32_t)p[0]<<16|(uint32_t)p[1]<<8|p[2];
        }
    }return 1;
}
int ar_preview_blit(const ArPreviewImage *im,void *dst,size_t bytes,uint32_t width,uint32_t height,size_t pitch){
    return ar_preview_blit_zoom(im,dst,bytes,width,height,pitch,0,NULL,NULL);
}
int ar_preview_console(void){
    int mode;struct vt_stat state;char path[128],*end;
    if(!isatty(STDIN_FILENO)||ttyname_r(STDIN_FILENO,path,sizeof path)||strncmp(path,"/dev/tty",8))return 0;
    errno=0;unsigned long vt=strtoul(path+8,&end,10);
    if(errno||*end||!vt||vt>USHRT_MAX)return 0;
    return !ioctl(STDIN_FILENO,KDGETMODE,&mode)&&mode==KD_TEXT&&!ioctl(STDIN_FILENO,VT_GETSTATE,&state)&&state.v_active==vt;
}
