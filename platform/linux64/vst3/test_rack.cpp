#include "rack.h"
extern "C" {
#include "../audio_playback.h"
}
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <time.h>
#include <chrono>
#include <unistd.h>
using namespace ard_vst3;
int main(int argc,char **argv){
    assert(argc==2);std::string path=argv[1],err;Rack r;
    if(!r.add(1,path,"",err)){std::fprintf(stderr,"VST3 add: %s\n",err.c_str());return 1;}
    assert(r.slots.size()==1&&r.slots[0].name=="Arderius Test Gain"&&r.slots[0].params.size()==3);
    assert(r.set(0,1,.25)&&r.add(1,path,"",err)&&r.set(1,1,.25));
    assert(!r.set(0,1,1.1)&&r.add(AR_MIX_MASTER,path,"",err)&&r.set(2,1,.25));
    // Two serial 0.5 gains, then another independent bus 0.5 gain.
    {Runtime run(r);run.prepare();assert(!run.faults());double pcm[]={1000,-1000,1600,-1600};assert(run.process(1,0,2,pcm)&&pcm[0]==250&&pcm[1]==-250);assert(run.process(AR_MIX_MASTER,0,2,pcm)&&pcm[0]==125&&pcm[2]==200);}
    assert(r.bypass(0)&&r.move(1,-1)&&r.save("effects.avr",false));
    Rack saved;assert(saved.load("effects.avr")&&saved.slots.size()==3&&saved.slots[1].bypass&&!saved.dirty);
    FILE *bad=fopen("bad.avr","w");assert(bad);fputs("ARDVST1 1\n99",bad);fclose(bad);
    assert(!saved.load("bad.avr")&&saved.slots.size()==3);
    {Runtime run(saved);run.prepare();double pcm[]={1000,-1000};assert(run.process(1,0,1,pcm)&&pcm[0]==500&&pcm[1]==-500&&!run.faults());}
    puts("PASS: real VST3 effect instances, metadata, parameter queues, serial chain, route, bypass and rack roundtrip");
    assert(saved.set(0,2,1)); // The original test-only plug-in exits its worker on process.
    {Runtime run(saved);run.prepare();double pcm[]={1000,-1000};assert(run.process(1,0,1,pcm)&&pcm[0]==1000&&run.faults()==1);assert(run.process(1,1,1,pcm)&&pcm[0]==1000&&run.faults()==1);}
    puts("PASS: VST3 worker crash isolated; dry signal preserved and failed insert disabled");
    assert(saved.set(0,2,0)&&saved.set(0,3,1));
    {Runtime run(saved);run.prepare();double pcm[]={1000,-1000};auto a=std::chrono::steady_clock::now();assert(run.process(1,0,1,pcm)&&pcm[0]==1000&&run.faults()==1);assert(std::chrono::steady_clock::now()-a<std::chrono::seconds(2));}
    puts("PASS: hung VST3 worker timed out and dry signal preserved");
    // Real shared rendering, no fake callback. Use the constant non-musical PCM fixture.
    ArTimeline t;ArSong s;ArMedia m{};ArSynth sy;ar_timeline_init(&t);ar_song_init(&s);ar_synth_init(&sy);
    assert(ar_add(&t,AR_AUDIO,0,0,2400,"test.wav"));
    assert(ar_session_media_audio(&m,&sy,&t,&s));int16_t dry[64],wet[64];assert(ar_mix(&m,0,32,dry));
    Runtime run(r);run.prepare();ar_media_insert(&m,&run,Runtime::insert);assert(ar_mix(&m,0,32,wet));
    assert(!run.faults()&&dry[0]!=0&&std::abs(wet[0]-dry[0]*.25)<2); // one bypassed channel gain and master gain
    Runtime strict(saved,true);strict.prepare();ar_media_insert(&m,&strict,Runtime::insert);
    assert(!ar_export_wav(&m,"failed-export.wav")&&!ar_fs_exists("failed-export.wav")&&strict.faults()==1);
    ar_media_close(&m);ar_synth_free(&sy);
    puts("PASS: failed VST3 aborts transactional WAV export without a misleading dry file");
    // Actual ALSA worker path with same VST3 chain attached (real file PCM).
    FILE *cfg=fopen("vst-alsa.conf","w");assert(cfg);fputs("pcm.null { type null }\npcm.capture { type file slave.pcm \"null\" file \"vst-captured.raw\" format \"raw\" }\n",cfg);fclose(cfg);
    char cwd[4096],config[4200];assert(getcwd(cwd,sizeof cwd));std::snprintf(config,sizeof config,"%s/vst-alsa.conf",cwd);assert(!setenv("ALSA_CONFIG_PATH",config,1));
    Runtime play(r);auto *p=ar_play_start_insert(&t,&s,0,"capture",40,&play,Runtime::prep,Runtime::insert);assert(p);
    ArPlaybackStatus st{};for(unsigned i=0;i<800;i++){ar_play_status(p,&st);if(st.state>=AR_PLAY_STOPPED)break;timespec d{0,10000000};nanosleep(&d,nullptr);}
    assert(st.state==AR_PLAY_FINISHED&&!play.faults());ar_play_free(p);
    FILE *out=fopen("vst-captured.raw","rb");assert(out);int16_t data[64];assert(fread(data,1,sizeof data,out)==sizeof data&&!std::memcmp(data,wet,sizeof wet));fclose(out);
    ar_timeline_free(&t);ar_song_free(&s);
    puts("PASS: shared PCM render and real ALSA output carry the VST3 effect chain");
}
