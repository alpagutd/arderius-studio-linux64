#include "media/core/session.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    ArTimeline t;ArSong song;ar_timeline_init(&t);ar_song_init(&song);
    assert(ar_session_load(&t,&song,"workflow.arm"));
    unsigned audio=0,video=0,adjusted=0;
    for(size_t i=0;i<t.count;i++){
        const ArClip *c=t.clips+i;
        if(c->kind==AR_AUDIO){audio++;assert(strstr(c->path,"narration.wav"));adjusted+=c->gain!=100;}
        if(c->kind==AR_VIDEO){video++;assert(strstr(c->path,"workflow.arv"));}
    }
    assert(audio==2&&video==1&&adjusted);
    ArSource src;assert(ar_source_open(&src,AR_AUDIO,"workflow-mix.wav")&&src.ticks>5*AR_RATE);
    int16_t samples[2*AR_BLOCK];int nonzero=0;
    for(uint64_t at=0;at+AR_BLOCK<=src.ticks&&!nonzero;at+=AR_BLOCK){
        assert(ar_source_audio(&src,at,AR_BLOCK,samples));
        for(unsigned i=0;i<AR_BLOCK*2;i++)if(samples[i])nonzero=1;
    }
    assert(nonzero);ar_source_close(&src);
    ar_song_free(&song);ar_timeline_free(&t);
    puts("PASS: independently reopened actual AV session; split narration, adjusted gain, real video asset and non-silent WAV export");
    return 0;
}
