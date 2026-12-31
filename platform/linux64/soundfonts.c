#define _XOPEN_SOURCE 700
#include "soundfonts.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <stdint.h>
#include <unistd.h>

void ar_soundfonts_free(ArSoundFonts *s){
    if(!s)return;
    for(size_t i=0;i<s->count;i++)free(s->paths[i]);
    free(s->paths);*s=(ArSoundFonts){0};
}
static char *join(const char *dir,const char *name){
    size_t a=strlen(dir),b=strlen(name);
    if(a>SIZE_MAX-b-2)return NULL;
    char *p=malloc(a+b+2);
    if(p){memcpy(p,dir,a);p[a]='/';memcpy(p+a+1,name,b+1);}return p;
}
static int add(ArSoundFonts *s,const char *path){
    size_t n=strlen(path);
    if(n<4||(strcasecmp(path+n-4,".sf2")&&strcasecmp(path+n-4,".sf3")))return 1;
    struct stat st;
    if(stat(path,&st)||!S_ISREG(st.st_mode)||access(path,R_OK))return 1;
    FILE *f=fopen(path,"rb");if(!f)return 1;
    unsigned char h[12];int valid=fread(h,1,12,f)==12&&!memcmp(h,"RIFF",4)&&!memcmp(h+8,"sfbk",4);fclose(f);
    if(!valid)return 1;
    char *p=realpath(path,NULL);if(!p)return 1;
    for(size_t i=0;i<s->count;i++)if(!strcmp(s->paths[i],p)){free(p);return 1;}
    if(s->count==s->capacity){
        size_t cap=s->capacity?s->capacity*2:16;
        if(cap<s->capacity||cap>SIZE_MAX/sizeof *s->paths){free(p);return 0;}
        char **v=realloc(s->paths,cap*sizeof *v);if(!v){free(p);return 0;}s->paths=v;s->capacity=cap;
    }
    s->paths[s->count++]=p;return 1;
}
static int directory(ArSoundFonts *s,const char *dir,unsigned depth){
    if(!dir||!*dir)return 1;
    DIR *d=opendir(dir);if(!d)return 1;
    int ok=1;struct dirent *e;
    while(ok&&(e=readdir(d))){
        if(e->d_name[0]=='.')continue;
        char *p=join(dir,e->d_name);if(!p){ok=0;break;}
        struct stat st;
        /* Follow symlinked files through add(), but never recurse into a
           symlinked subdirectory. Bounded depth in designated folders only. */
        if(!lstat(p,&st)&&S_ISDIR(st.st_mode)&&depth)ok=directory(s,p,depth-1);
        else ok=add(s,p);
        free(p);
    }
    closedir(d);return ok;
}
static int data_root(ArSoundFonts *s,const char *root){
    const char *sub[]={"soundfonts","sounds/sf2","sounds/sf3","sounds/soundfonts"};
    for(size_t i=0;i<sizeof sub/sizeof sub[0];i++){
        char *p=join(root,sub[i]);if(!p)return 0;
        int ok=directory(s,p,1);free(p);if(!ok)return 0;
    }
    return 1;
}
static int list(ArSoundFonts *s,const char *paths,int roots){
    if(!paths||!*paths)return 1;
    char *copy=strdup(paths);if(!copy)return 0;
    char *save=NULL;int ok=1;
    for(char *p=strtok_r(copy,":",&save);p&&ok;p=strtok_r(NULL,":",&save))
        if(*p=='/')ok=roots?data_root(s,p):directory(s,p,1);
    free(copy);return ok;
}
static int cmp_path(const void *a,const void *b){
    return strcmp(*(const char *const *)a,*(const char *const *)b);
}
int ar_soundfonts_scan(ArSoundFonts *out){
    if(!out)return 0;
    ArSoundFonts s={0};const char *home=getenv("HOME"),*data=getenv("XDG_DATA_HOME");
    const char *dirs=getenv("XDG_DATA_DIRS"),*extra=getenv("ARDERIUS_SOUNDFONT_PATH"),*font=getenv("ARDERIUS_SOUNDFONT");
    int ok=1;
    if(data&&*data=='/')ok=data_root(&s,data);
    else if(home&&*home=='/'){
        char *p=join(home,".local/share");ok=p&&data_root(&s,p);free(p);
    }
    if(ok&&home&&*home=='/'){
        char *p=join(home,".soundfonts");ok=p&&directory(&s,p,1);free(p);
    }
    if(ok)ok=list(&s,dirs&&*dirs?dirs:"/usr/local/share:/usr/share",1);
    if(ok)ok=list(&s,extra,0);
    if(ok&&font&&*font)ok=add(&s,font);
    if(!ok){ar_soundfonts_free(&s);return 0;}
    if(s.count>1)qsort(s.paths,s.count,sizeof *s.paths,cmp_path);
    ar_soundfonts_free(out);*out=s;return 1;
}
