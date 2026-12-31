#include "catalog.h"
#include "../rad/document.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
typedef int (*Visit)(char **,int,void *);
static char *copy(const char *s){size_t n=strlen(s)+1;char *p=malloc(n);if(p)memcpy(p,s,n);return p;}
static int integer(const char *s,int *out){int v=0;if(!s||!*s)return 0;for(;*s;++s){if(*s<'0'||*s>'9'||v>(2147483647-(*s-'0'))/10)return 0;v=v*10+(*s-'0');}*out=v;return 1;}
static int visit(WizardCatalog *c,char tag,int filter,Visit fn,void *ctx)
{
    if(c->db){
        const char *q=tag=='C'?"SELECT * FROM category ORDER BY id":
            tag=='P'?"SELECT * FROM palette ORDER BY id":
            tag=='L'?"SELECT * FROM layout ORDER BY id":
            tag=='R'?"SELECT * FROM recipe WHERE category=? ORDER BY ordinal":
            tag=='T'?"SELECT locale,kind,target,display_label,display_hint FROM translation WHERE locale=? ORDER BY kind,target":
            "SELECT * FROM intent ORDER BY kind,target,phrase";
        int n=tag=='C'?5:tag=='P'?6:tag=='L'?3:tag=='R'?10:tag=='T'?5:4;
        ArtStmt *s=NULL;if(!art_sql_prepare(c->db,q,&s))return 0;
        if((tag=='R'&&!art_sql_int(s,1,filter))||(tag=='T'&&!art_sql_text(s,1,c->locale))){art_sql_finish(s);return 0;}
        int rc,ok=1;
        while((rc=art_sql_step(s))==ARTSQL_ROW){
            char *fields[10];for(int i=0;i<n;++i)fields[i]=(char*)art_sql_col_text(s,i);
            for(int i=0;i<n;++i)if(!fields[i])ok=0;
            if(!ok||!fn(fields,n,ctx)){ok=0;break;}
        }
        art_sql_finish(s);return ok&&rc==ARTSQL_DONE;
    }
    FILE *f=fopen(c->pack,"rb");if(!f)return 0;
    char line[1024];int ok=fgets(line,sizeof(line),f)&&!strcmp(line,"ACW1\n");
    while(ok&&fgets(line,sizeof(line),f)){
        size_t n=strlen(line);
        if(!n||line[n-1]!='\n'){ok=0;break;}
        line[--n]=0;if(n<2||line[1]!='|'){ok=0;break;}
        if(line[0]!=tag)continue;
        char *fields[10];int count=0;char *p=line+2;
        for(;;){if(count==10){ok=0;break;}fields[count++]=p;
            char *sep=strchr(p,'|');if(!sep)break;*sep=0;p=sep+1;}
        int v=0;if(tag=='R'&&(!integer(fields[0],&v)||v!=filter))continue;
        if(ok&&!fn(fields,count,ctx))ok=0;
    }
    if(ferror(f))ok=0;
    fclose(f);return ok;
}
int wizard_catalog_open(WizardCatalog *c,const char *db,const char *pack,int use_sql)
{
    memset(c,0,sizeof(*c));c->pack=pack;wizard_catalog_locale(c,"en_US");
    if(use_sql&&art_sql_open(db,0,&c->db)){
        ArtStmt *s=NULL;int ok=art_sql_prepare(c->db,"PRAGMA user_version",&s)&&art_sql_step(s)==ARTSQL_ROW&&art_sql_col_int(s,0)==1;
        art_sql_finish(s);if(ok){c->native=1;return 1;}
        art_sql_close(c->db);c->db=NULL;
    }
    FILE *f=pack?fopen(pack,"rb"):NULL;if(!f)return 0;
    char b[8];int ok=fgets(b,sizeof(b),f)&&!strcmp(b,"ACW1\n");fclose(f);return ok;
}
void wizard_catalog_locale(WizardCatalog *c,const char *locale){
    snprintf(c->locale,sizeof(c->locale),"%s",locale&&*locale?locale:"en_US");
    if(!strcmp(c->locale,"tr"))strcpy(c->locale,"tr_TR");
}
void wizard_catalog_close(WizardCatalog *c){art_sql_close(c->db);memset(c,0,sizeof(*c));}
void wizard_list_free(WizardList *ls){for(size_t i=0;i<ls->count;++i){free(ls->items[i].name);free(ls->items[i].hint);}free(ls->items);memset(ls,0,sizeof(*ls));}
typedef struct { WizardList *ls; char tag; } ListCtx;
static int add_option(char **f,int n,void *ctx)
{
    ListCtx *x=ctx;WizardOption o={0};int expect=x->tag=='C'?5:x->tag=='P'?6:3;
    if(n!=expect||!integer(f[0],&o.id)||o.id<1)return 0;
    if(x->tag=='C'){if(!integer(f[3],&o.extra[0])||!integer(f[4],&o.extra[1]))return 0;}
    if(x->tag=='P')for(int i=0;i<4;++i)if(!integer(f[i+2],&o.extra[i])||o.extra[i]>0xFFFFFF)return 0;
    o.name=copy(f[1]);o.hint=copy(x->tag=='P'?"":f[2]);
    if(!o.name||!o.hint||x->ls->count>=SIZE_MAX/sizeof(o)){free(o.name);free(o.hint);return 0;}
    void *p=realloc(x->ls->items,(x->ls->count+1)*sizeof(o));
    if(!p){free(o.name);free(o.hint);return 0;}x->ls->items=p;x->ls->items[x->ls->count++]=o;return 1;
}
typedef struct { WizardList *ls; char tag; const char *locale; } TranslateCtx;
static int translate_option(char **f,int n,void *ctx)
{
    TranslateCtx *x=ctx;int id;
    if(n!=5||!integer(f[2],&id))return 0;
    if(strcmp(x->locale,f[0])||f[1][0]!=x->tag)return 1;
    for(size_t i=0;i<x->ls->count;++i)if(x->ls->items[i].id==id){
        char *name=copy(f[3]),*hint=copy(f[4]);
        if(!name||!hint){free(name);free(hint);return 0;}
        free(x->ls->items[i].name);free(x->ls->items[i].hint);
        x->ls->items[i].name=name;x->ls->items[i].hint=hint;break;
    }
    return 1;
}
int wizard_list(WizardCatalog *c,char type,WizardList *out)
{
    WizardList tmp={0};ListCtx x={&tmp,type};
    if((type!='C'&&type!='P'&&type!='L')||!visit(c,type,0,add_option,&x)||!tmp.count){wizard_list_free(&tmp);return 0;}
    TranslateCtx tr={&tmp,type,c->locale};
    if(strcmp(c->locale,"en_US")&&!visit(c,'T',0,translate_option,&tr)){wizard_list_free(&tmp);return 0;}
    wizard_list_free(out);*out=tmp;return 1;
}
const WizardOption *wizard_find(const WizardList *l,int id){for(size_t i=0;i<l->count;++i)if(l->items[i].id==id)return &l->items[i];return NULL;}
/* Normalize ASCII and Turkish UTF-8 to a token sequence. Rules are
   catalog data, not an AI model and never execute instructions. */
static char *normalize(const char *s)
{
    size_t n=strlen(s);if(n>SIZE_MAX-3)return NULL;char *p=malloc(n+3);if(!p)return NULL;size_t j=0;p[j++]=' ';
    const unsigned char *q=(const unsigned char*)s;
    while(*q){unsigned a=*q++;int c=0;
        if(a<128)c=tolower(a);
        else if(*q&&a==0xC3){unsigned b=*q++;if(b==0x87||b==0xA7)c='c';else if(b==0x96||b==0xB6)c='o';else if(b==0x9C||b==0xBC)c='u';}
        else if(*q&&a==0xC4){unsigned b=*q++;if(b==0x9E||b==0x9F)c='g';else if(b==0xB0||b==0xB1)c='i';}
        else if(*q&&a==0xC5){unsigned b=*q++;if(b==0x9E||b==0x9F)c='s';}
        else if(a>=0xC0){while((*q&0xC0)==0x80)++q;}
        if((c>='a'&&c<='z')||(c>='0'&&c<='9'))p[j++]=(char)c;
        else if(p[j-1]!=' ')p[j++]=' ';
    }
    if(p[j-1]!=' ')p[j++]=' ';
    p[j]=0;return p;
}
typedef struct { const char *phrase;int id[3],score[3]; } Intent;
static int match_rule(char **f,int n,void *ctx)
{
    Intent *m=ctx;int k=n==4&&f[0][0]=='C'?0:n==4&&f[0][0]=='P'?1:n==4&&f[0][0]=='L'?2:-1, id,w;
    if(k<0||!integer(f[1],&id)||!integer(f[3],&w))return 0;
    char *p=normalize(f[2]);if(!p)return 0;
    if(w>m->score[k]&&strlen(p)>1&&strstr(m->phrase,p)){m->score[k]=w;m->id[k]=id;}
    free(p);return 1;
}
int wizard_recommend(WizardCatalog *c,const char *phrase,WizardChoice *choice,int *matches)
{
    char *p=normalize(phrase);if(!p)return 0;Intent m={.phrase=p};
    int ok=visit(c,'A',0,match_rule,&m);free(p);if(!ok)return 0;
    WizardChoice next=*choice;*matches=0;
    if(m.id[0]){
        WizardList ls={0};if(!wizard_list(c,'C',&ls))return 0;
        const WizardOption *o=wizard_find(&ls,m.id[0]);if(!o){wizard_list_free(&ls);return 0;}
        next.category=o->id;next.palette=o->extra[0];next.layout=o->extra[1];++*matches;wizard_list_free(&ls);
    }
    if(m.id[1]){next.palette=m.id[1];++*matches;}
    if(m.id[2]){next.layout=m.id[2];++*matches;}
    *choice=next;return 1;
}
typedef struct {RadForm *form;int layout,max_y;} Recipe;
static int add_recipe(char **f,int n,void *ctx)
{
    Recipe *r=ctx;int kind,x,y,w,h,opt;
    if(n!=10||!integer(f[2],&kind)||kind>=RAD_KIND_COUNT||!integer(f[5],&x)||!integer(f[6],&y)||!integer(f[7],&w)||!integer(f[8],&h)||!integer(f[9],&opt)||x>420||w<1||w>420-x||y>320||h<1||h>320-y)return 0;
    if(r->layout==2&&opt)return 1;
    if(!rad_form_add(r->form,(RadKind)kind))return 0;
    int i=(int)r->form->count-1;RadComponent *c=&r->form->components[i];
    if(r->layout==3){int right=(x+w)*620/420;x=x*620/420;w=right-x;}
    c->x=x;c->y=y;c->width=w;c->height=h;
    if(!rad_property_set(r->form,i,RAD_PROP_NAME,f[3])||!rad_property_set(r->form,i,RAD_PROP_CAPTION,f[4]))return 0;
    if(kind==RAD_BUTTON){
        size_t len=strlen(c->name)+6;char *name=malloc(len);if(!name)return 0;
        snprintf(name,len,"%sClick",c->name);int ok=rad_form_event_set(r->form,c->id,RAD_EV_CLICK,name);free(name);if(!ok)return 0;
    }
    if(y+h>r->max_y)r->max_y=y+h;
    return 1;
}
int wizard_build(WizardCatalog *c,const WizardChoice *choice,RadForm *out)
{
    WizardList cats={0},pal={0},layouts={0};RadForm f={0};int ok=0;
    if(!wizard_list(c,'C',&cats)||!wizard_list(c,'P',&pal)||!wizard_list(c,'L',&layouts))goto end;
    const WizardOption *cat=wizard_find(&cats,choice->category),*p=wizard_find(&pal,choice->palette);
    if(!cat||!p||!wizard_find(&layouts,choice->layout)||choice->language<0||choice->language>2||!rad_form_init(&f))goto end;
    f.width=choice->layout==3?620:420;f.height=320;
    f.background=p->extra[0];f.accent=p->extra[1];f.button=p->extra[2];f.text=p->extra[3];
    if(!rad_property_set(&f,-1,RAD_PROP_TITLE,cat->name))goto end;
    Recipe r={&f,choice->layout,0};
    if(choice->layout!=4&&(!visit(c,'R',cat->id,add_recipe,&r)||!f.count))goto end;
    if(choice->layout==2)f.height=r.max_y+12<100?100:r.max_y+12;
    if(!rad_form_event_set(&f,0,RAD_EV_CREATE,"FormCreate")||!rad_form_event_set(&f,0,RAD_EV_CLOSE,"FormClose")||!rad_form_validate(&f))goto end;
    rad_form_free(out);*out=f;memset(&f,0,sizeof(f));ok=1;
end:
    rad_form_free(&f);wizard_list_free(&cats);wizard_list_free(&pal);wizard_list_free(&layouts);return ok;
}
