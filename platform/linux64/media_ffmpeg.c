/* Linux media I/O: use the installed FFmpeg, not a second container writer.
 * The shared timeline still determines frames and samples. No shell involved. */
#define _POSIX_C_SOURCE 200809L
#include "media.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int run_ffmpeg(char *const args[])
{
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (!pid) {
        execvp(args[0], args);
        _exit(127);
    }
    int status;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR) return 0;
    if (WIFEXITED(status) && WEXITSTATUS(status) == 127)
        ar_io_fail("FFmpeg not found; install the system ffmpeg package");
    else if (!WIFEXITED(status) || WEXITSTATUS(status))
        ar_io_fail("FFmpeg export failed; see terminal diagnostics");
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static char *inside(const char *dir, const char *name)
{
    size_t n = strlen(dir) + strlen(name) + 2;
    char *p = malloc(n);
    if (p) snprintf(p, n, "%s/%s", dir, name);
    return p;
}

static char *private_dir(const char *output)
{
    const char *slash = strrchr(output, '/');
    size_t prefix = slash ? (size_t)(slash - output + 1) : 0;
    /* Relative names must not become FFmpeg command-line switches. */
    const char tail[] = ".arderius-media.XXXXXX";
    size_t n = prefix + sizeof tail + (output[0] == '/' ? 0 : 2);
    char *p = malloc(n);
    if (!p) return NULL;
    size_t start = output[0] == '/' ? 0 : 2;
    if (start) memcpy(p, "./", 2);
    memcpy(p + start, output, prefix);
    memcpy(p + start + prefix, tail, sizeof tail);
    if (!mkdtemp(p)) { free(p); return NULL; }
    return p;
}

static int pcm(ArMedia *m, FILE *out, uint64_t duration)
{
    int16_t samples[AR_BLOCK*2];
    unsigned char bytes[AR_BLOCK*4];
    for (uint64_t at=0; at<duration;) {
        unsigned n = duration-at>AR_BLOCK ? AR_BLOCK : (unsigned)(duration-at);
        if (!ar_mix(m,at,n,samples)) return 0;
        for (unsigned i=0;i<n*2;i++) {
            unsigned v=(uint16_t)samples[i];
            bytes[2*i]=v; bytes[2*i+1]=v>>8;
        }
        if (fwrite(bytes,4,n,out)!=n) return 0;
        at+=n;
    }
    return 1;
}

static int frames(ArMedia *m, FILE *out, uint64_t count, const ArFrameFx *fx)
{
    unsigned char *buf=malloc(AR_VBYTES);
    if (!buf) return 0;
    int ok=1;
    for (uint64_t i=0;ok&&i<count;i++)
        ok=ar_frame_filtered(m,i*AR_VSTEP,buf,fx)
            &&fwrite(buf,1,AR_VBYTES,out)==AR_VBYTES;
    free(buf);
    return ok;
}

/* Output is published only after successful FFmpeg exit, by a no-replace
 * same-filesystem link. Private staging files are cleaned on normal exits.
 * Keeping streams on disk avoids allocating a whole project or deadlocking
 * two FFmpeg input pipes; direct streamed input is a future optimization. */
int ar_linux_ffmpeg_export(ArMedia *m,const char *path,int video,const ArFrameFx *fx)
{
    ar_io_clear();
    if (!m || !path || !*path || !ar_fx_valid(fx)) return 0;
    uint64_t duration=ar_media_duration(m);
    if (!duration) { ar_io_fail("Empty timeline"); return 0; }
    uint64_t count=duration/AR_VSTEP+(duration%AR_VSTEP!=0);
    if (video && count>UINT64_MAX/AR_VSTEP) return 0;
    if (video) duration=count*AR_VSTEP;
    struct stat st;
    if (lstat(path,&st)==0 || errno!=ENOENT) {
        ar_io_fail("Cannot create output; choose a new file"); return 0;
    }
    char *dir=private_dir(path);
    if (!dir) { ar_io_fail("Cannot create FFmpeg staging directory"); return 0; }
    char *audio=inside(dir,"audio.raw"),*picture=inside(dir,"video.raw"),*result=inside(dir,"output");
    int ok=audio&&picture&&result;
    FILE *f=ok?fopen(audio,"wb"):NULL;
    if (f) { ok=pcm(m,f,duration); if(fclose(f))ok=0; } else ok=0;
    if (ok&&video) {
        f=fopen(picture,"wb");
        if(f){ok=frames(m,f,count,fx);if(fclose(f))ok=0;}else ok=0;
    }
    if (!ok) ar_io_fail("Cannot render temporary PCM or frame stream");
    if (ok) {
        char size[48],rate[24],fps[24];
        snprintf(size,sizeof size,"%ux%u",(unsigned)AR_VW,(unsigned)AR_VH);
        snprintf(rate,sizeof rate,"%u",AR_RATE);
        snprintf(fps,sizeof fps,"%u/%u",AR_RATE,AR_VSTEP);
        char *wav[]={"ffmpeg","-nostdin","-hide_banner","-loglevel","error","-n",
          "-f","s16le","-ar",rate,"-ac","2","-i",audio,
          "-c:a","pcm_s16le","-f","wav",result,NULL};
        char *avi[]={"ffmpeg","-nostdin","-hide_banner","-loglevel","error","-n",
          "-f","rawvideo","-pixel_format","bgr24","-video_size",size,"-framerate",fps,"-i",picture,
          "-f","s16le","-ar",rate,"-ac","2","-i",audio,
          "-c:v","rawvideo","-pix_fmt","bgr24","-c:a","pcm_s16le","-f","avi",result,NULL};
        ok=run_ffmpeg(video?avi:wav);
        if(ok&&(stat(result,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||link(result,path))) {
            ar_io_fail("Cannot publish FFmpeg output; destination unchanged");ok=0;
        }
    }
    if(audio)unlink(audio);
    if(picture)unlink(picture);
    if(result)unlink(result);
    rmdir(dir);
    free(audio);free(picture);free(result);free(dir);
    if(ok)ar_io_clear();
    return ok;
}
