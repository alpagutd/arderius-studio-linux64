/* Optional distribution-installed libraries, not bundled with Studio.
   Linux64 uses stable C ABI entry points and loads each service on demand. */
#include "office_libraries.h"
#include "fileio.h"
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define LOAD(dst, handle, name) do { \
    void *sym = dlsym((handle), (name)); \
    _Static_assert(sizeof(dst) == sizeof(sym), "Linux64 function pointer ABI"); \
    if (!sym) goto unavailable; \
    memcpy(&(dst), &sym, sizeof(dst)); \
} while (0)

/* Keeping a successfully loaded handle for the process avoids unloading
   registered GLib types/provider code; each image and dictionary is released. */
typedef struct GdkPixbuf GdkPixbuf;
typedef struct GError GError;
typedef struct {
    void *handle;
    GdkPixbuf *(*load)(const char *, GError **);
    GdkPixbuf *(*orient)(GdkPixbuf *);
    const char *(*option)(GdkPixbuf *, const char *);
    int (*width)(const GdkPixbuf *), (*height)(const GdkPixbuf *);
    int (*channels)(const GdkPixbuf *), (*stride)(const GdkPixbuf *);
    int (*bits)(const GdkPixbuf *);
    size_t (*length)(const GdkPixbuf *);
    unsigned char *(*pixels)(const GdkPixbuf *);
    void (*unref)(void *);
} ImageAPI;
static ImageAPI image;
static int image_open(void) {
    if (image.handle) return 1;
    ImageAPI a = {0};
    a.handle = dlopen("libgdk_pixbuf-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!a.handle) return 0;
    LOAD(a.load,a.handle,"gdk_pixbuf_new_from_file");
    LOAD(a.orient,a.handle,"gdk_pixbuf_apply_embedded_orientation");
    LOAD(a.option,a.handle,"gdk_pixbuf_get_option");
    LOAD(a.width,a.handle,"gdk_pixbuf_get_width");
    LOAD(a.height,a.handle,"gdk_pixbuf_get_height");
    LOAD(a.channels,a.handle,"gdk_pixbuf_get_n_channels");
    LOAD(a.stride,a.handle,"gdk_pixbuf_get_rowstride");
    LOAD(a.bits,a.handle,"gdk_pixbuf_get_bits_per_sample");
    LOAD(a.length,a.handle,"gdk_pixbuf_get_byte_length");
    LOAD(a.pixels,a.handle,"gdk_pixbuf_get_pixels");
    LOAD(a.unref,a.handle,"g_object_unref");
    image=a;
    return 1;
unavailable:
    dlclose(a.handle);
    return 0;
}

/* Keep the portable BMP decoder authoritative. Only PNG and JPEG are
   admitted here, based on their signatures, not an untrusted suffix. */
int ar_linux_image_load(const char *path, ArImage *out) {
    if (!path || !out) return 0;
    unsigned char sig[8];
    FILE *f=fopen(path,"rb");
    if (!f) {ar_io_fail("Cannot open picture.");return 0;}
    size_t n=fread(sig,1,sizeof sig,f);
    fclose(f);
    if (!((n==8&&!memcmp(sig,"\211PNG\r\n\032\n",8)) ||
          (n>=3&&sig[0]==255&&sig[1]==216&&sig[2]==255))) {
        ar_io_fail("Unsupported or damaged BMP, PNG or JPEG picture.");
        return 0;
    }
    if (!image_open()) {ar_io_fail("PNG/JPEG support: install gdk-pixbuf2.");return 0;}
    GdkPixbuf *p=image.load(path,NULL);
    if (!p) {ar_io_fail("System image decoder could not read this picture.");return 0;}
    ArImage t={0};
    int ok=0;
    if (image.option(p,"orientation")) {
        GdkPixbuf *q=image.orient(p);
        if (!q) goto done;
        image.unref(p);
        p=q;
    }
    int w=image.width(p),h=image.height(p),c=image.channels(p),stride=image.stride(p);
    size_t bytes=ar_image_bytes(w>0?(uint32_t)w:0,h>0?(uint32_t)h:0);
    if (!bytes || (c!=3&&c!=4) || image.bits(p)!=8 || stride<=0 ||
        (size_t)w>SIZE_MAX/(size_t)c) goto done;
    size_t row=(size_t)w*(size_t)c;
    if (row>(size_t)stride || (size_t)(h-1)>(SIZE_MAX-row)/(size_t)stride ||
        image.length(p)<(size_t)(h-1)*(size_t)stride+row) goto done;
    const unsigned char *pixels=image.pixels(p);
    if (!pixels) goto done;
    t.bgr=malloc(bytes);
    if (!t.bgr) goto done;
    t.w=(uint32_t)w;t.h=(uint32_t)h;
    for (int y=0;y<h;y++) {
        const unsigned char *src=pixels+(size_t)y*(size_t)stride;
        unsigned char *dst=t.bgr+(size_t)y*(size_t)w*3;
        for (int x=0;x<w;x++,src+=c,dst+=3) {
            unsigned a=c==4?src[3]:255;
            /* The existing document format stores opaque BGR; composite
               transparency on paper white without introducing a second format. */
            for (int k=0;k<3;k++)
                dst[k]=(unsigned char)((src[2-k]*a+255u*(255-a)+127u)/255u);
        }
    }
    ar_image_free(out);
    *out=t;
    ok=1;
done:
    image.unref(p);
    if (!ok) {ar_image_free(&t);ar_io_fail("Picture dimensions, pixels or memory are invalid.");}
    else ar_io_clear();
    return ok;
}

typedef struct EnchantBroker EnchantBroker;
typedef struct EnchantDict EnchantDict;
typedef struct {
    void *handle;
    EnchantBroker *(*init)(void);
    void (*free_broker)(EnchantBroker *);
    EnchantDict *(*request)(EnchantBroker *,const char *);
    void (*free_dict)(EnchantBroker *,EnchantDict *);
    int (*check)(EnchantDict *,const char *,ssize_t);
    char **(*suggest)(EnchantDict *,const char *,ssize_t,size_t *);
    void (*free_list)(EnchantDict *,char **);
} SpellAPI;
static SpellAPI spell;
static int spell_open(void) {
    if (spell.handle) return 1;
    SpellAPI a={0};
    a.handle=dlopen("libenchant-2.so.2",RTLD_NOW|RTLD_LOCAL);
    if (!a.handle) return 0;
    LOAD(a.init,a.handle,"enchant_broker_init");
    LOAD(a.free_broker,a.handle,"enchant_broker_free");
    LOAD(a.request,a.handle,"enchant_broker_request_dict");
    LOAD(a.free_dict,a.handle,"enchant_broker_free_dict");
    LOAD(a.check,a.handle,"enchant_dict_check");
    LOAD(a.suggest,a.handle,"enchant_dict_suggest");
    LOAD(a.free_list,a.handle,"enchant_dict_free_string_list");
    spell=a;
    return 1;
unavailable:
    dlclose(a.handle);
    return 0;
}
static int letter(unsigned char c) {return (c>='A'&&c<='Z')||(c>='a'&&c<='z');}
static int token(unsigned char c) {return letter(c)||(c>='0'&&c<='9')||c>=128||c=='_'||c=='\'';}
static int ascii_suggestion(const char *s,size_t cap) {
    size_t n=strlen(s);
    if (!n||n>=cap) return 0;
    for (size_t i=0;i<n;i++) if ((unsigned char)s[i]<32||(unsigned char)s[i]>126) return 0;
    return 1;
}
int ar_spell_next(const char *text,size_t from,const char *lang,ArSpellMatch *match) {
    if (!text||!match||!spell_open()) return -1;
    memset(match,0,sizeof *match);
    EnchantBroker *b=spell.init();
    if (!b) return -1;
    EnchantDict *d=spell.request(b,lang&&*lang?lang:"en_US");
    if (!d) {spell.free_broker(b);return -1;}
    size_t n=strlen(text),i=from<n?from:n;
    /* Include the whole word if the caret is inside it. */
    while (i&&i<n&&token((unsigned char)text[i])&&token((unsigned char)text[i-1])) i--;
    int result=0;
    while (i<n) {
        if (!token((unsigned char)text[i])) {i++;continue;}
        size_t a=i;int valid=1;
        while (i<n&&token((unsigned char)text[i])) {
            unsigned char c=(unsigned char)text[i++];
            if (!letter(c)&&c!='\'') valid=0;
        }
        size_t end=i;
        while (a<end&&text[a]=='\'') a++;
        while (end>a&&text[end-1]=='\'') end--;
        if (!valid||a==end) continue;
        int r=spell.check(d,text+a,(ssize_t)(end-a));
        if (r<0) {result=-1;break;}
        if (!r) continue;
        match->start=a;match->end=end;
        size_t count=0;
        char **list=spell.suggest(d,text+a,(ssize_t)(end-a),&count);
        if (list) {
            for (size_t j=0;j<count;j++) if (list[j]&&ascii_suggestion(list[j],sizeof match->suggestion)) {
                strcpy(match->suggestion,list[j]);break;
            }
            spell.free_list(d,list);
        }
        result=1;break;
    }
    spell.free_dict(b,d);
    spell.free_broker(b);
    return result;
}
