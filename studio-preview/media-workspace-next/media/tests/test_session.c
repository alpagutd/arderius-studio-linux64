#include "../core/session.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
static int half_return(void *ctx,unsigned id,uint64_t at,unsigned n,double *lane){
 (void)ctx;(void)at;if(id==AR_MIX_RETURN)for(unsigned i=0;i<n*2;i++)lane[i]*=.5;return 1;
}
static int test_signal(void *ctx,uint64_t at,unsigned n,double *lane){
 int alternate=*(int*)ctx;
 for(unsigned i=0;i<n;i++){double x=alternate&&((at+i)&1)?-12000:12000;lane[2*i]+=x;lane[2*i+1]+=x/2;}return 1;
}
int main(void){
 ArTimeline t,u;ArSong s,v;ArSynth synth;ar_timeline_init(&t);ar_timeline_init(&u);ar_song_init(&s);ar_song_init(&v);ar_synth_init(&synth);
 assert(ar_add(&t,AR_AUDIO,0,0,AR_RATE,"test.wav"));assert(ar_add(&t,AR_VIDEO,1,0,AR_RATE,"test.arv"));
 uint32_t id=ar_song_add(&s,0,0,1920);assert(id&&ar_song_note(&s,id,(AmNote){0,480,60,100,0}));
 assert(ar_session_save(&t,&s,"combined.arm",0));assert(!ar_session_save(&t,&s,"combined.arm",0));assert(ar_session_load(&u,&v,"combined.arm")&&u.count==2&&v.count==1&&ar_part(&v,id)->pattern->notes.count==1);
 FILE *f=fopen("invalid.arm","wb");assert(f);fputs("ARDMED01",f);fclose(f);assert(!ar_session_load(&u,&v,"invalid.arm")&&u.count==2&&v.count==1);
 uint64_t p;assert(ar_session_sample(&s,480,&p)&&p==24000&&ar_session_tick(&s,p)==480);assert(ar_session_duration(&t,&s)==96000);
 ArLoopSpec loop={AR_LOOP_PART,id,0,0};ArPlayRange range={0};
 assert(ar_session_play_range(&t,&s,96000,&loop,&range)&&range.start==0&&range.begin==0&&range.end==96000&&range.loop);
 assert(ar_song_move(&s,id,0,480)&&ar_session_play_range(&t,&s,25000,&loop,&range)&&range.begin==24000&&range.end==120000&&range.start==25000);
 assert(ar_song_move(&s,id,0,0));
 loop=(ArLoopSpec){AR_LOOP_CLIP,t.clips[0].id,0,0};assert(ar_session_play_range(&t,&s,50000,&loop,&range)&&range.start==0&&range.end==48000);
 loop.kind=AR_LOOP_CUSTOM;loop.begin=6000;loop.end=18000;assert(ar_session_play_range(&t,&s,12000,&loop,&range)&&range.start==12000&&range.begin==6000&&range.end==18000);
 assert(ar_session_play_range(&t,&s,18000,&loop,&range)&&range.start==6000);
 loop.end=6000;assert(!ar_session_play_range(&t,&s,0,&loop,&range));
 loop.end=96001;assert(!ar_session_play_range(&t,&s,0,&loop,&range));
 loop=(ArLoopSpec){AR_LOOP_PART,9999,0,0};assert(!ar_session_play_range(&t,&s,0,&loop,&range));
 assert(ar_session_play_range(&t,&s,96000,NULL,&range)&&!range.loop&&range.start==0&&range.end==96000);
 puts("PASS: shared session/asset/custom loop planning, moved ID, half-open boundaries and stale ID rejection");
 ArMedia m;assert(ar_session_media(&m,&synth,&t,&s));int16_t mix[64];assert(ar_mix(&m,1000,32,mix));int changed=0;for(int i=0;i<64;i++)if(mix[i]!=1000)changed=1;assert(changed);assert(ar_mix(&m,60000,32,mix)&&mix[0]==0);
 assert(ar_export_wav(&m,"combined.wav")&&ar_export_avi(&m,"combined.avi"));ar_media_close(&m);ArSource src;assert(ar_source_open(&src,AR_AUDIO,"combined.wav")&&src.ticks==96000);assert(ar_source_audio(&src,1000,32,mix));ar_source_close(&src);
 s.mute=1;assert(ar_session_media(&m,&synth,&t,&s)&&ar_mix(&m,1000,32,mix));for(int j=0;j<64;j++)assert(mix[j]==1000);ar_media_close(&m);
 assert(ar_session_save(&t,&s,"combined.arm",1));assert(ar_session_load(&u,&v,"combined.arm")&&v.mute==1);
 assert(ar_save(&t,"legacy.atl")&&ar_load(&u,"legacy.atl"));assert(ar_song_save(&s,"legacy.ams",0)&&ar_song_load(&v,"legacy.ams"));
 assert(!ar_session_load(&u,&v,"legacy.atl")&&u.count==2&&v.count==1);
 /* Real routed mix: muted MIDI, audio 50%, right pan, 50% send, master 80%. */
 unsigned audio_id=ar_track_id(AR_LANE_AUDIO,0),midi_id=ar_track_id(AR_LANE_MIDI,0);
 assert(ar_mixer_set(&t.mixer,audio_id,50,100,50)&&ar_mixer_set(&t.mixer,AR_MIX_MASTER,80,0,0));
 assert(!ar_mixer_set(&t.mixer,AR_MIX_MASTER,100,0,10)&&!ar_mixer_set(&t.mixer,audio_id,201,0,0));
 assert(ar_session_media(&m,&synth,&t,&s));ArMixMeters meters;
 assert(ar_mix_levels(&m,1000,32,mix,&meters));
 for(int j=0;j<32;j++)assert(mix[j*2]==0&&mix[j*2+1]==600);
 assert(meters.peak[audio_id-1][1]==500&&meters.peak[AR_MIX_RETURN-1][1]==250&&meters.peak[AR_MIX_MASTER-1][1]==600);
 ar_media_insert(&m,NULL,half_return);assert(ar_mix_levels(&m,1000,32,mix,&meters)&&mix[1]==500&&meters.peak[AR_MIX_RETURN-1][1]==125);
 ar_media_close(&m);
 s.mute=0;s.solo=1;assert(ar_mixer_set(&t.mixer,midi_id,75,-100,0)&&ar_mixer_set(&t.mixer,AR_MIX_MASTER,100,0,0));
 assert(ar_session_media(&m,&synth,&t,&s)&&ar_mix_levels(&m,1000,32,mix,&meters));
 assert(meters.peak[audio_id-1][1]==0&&meters.peak[midi_id-1][0]>0&&meters.peak[midi_id-1][1]==0);
 for(int j=0;j<32;j++)assert(mix[j*2+1]==0);ar_media_close(&m);
 assert(ar_session_save(&t,&s,"mixer.arm",0)&&ar_session_load(&u,&v,"mixer.arm")&&u.mixer.strip[audio_id-1].send==50&&u.mixer.strip[midi_id-1].pan==-100);
 assert(ar_add(&t,AR_VIDEO,2,0,4800,"missing-video.arv"));
 assert(ar_session_media_audio(&m,&synth,&t,&s)&&ar_mix(&m,1000,32,mix));ar_media_close(&m);
 puts("PASS: actual channel gain/pan, auxiliary return and insert, master/strip PCM peaks, mixed solo, v3 mixer roundtrip, missing video placeholder isolation");
 /* Tempo map: sparse, sorted, exact sample conversion, legacy and new
    project formats, MIDI meta-event roundtrip, source-independent undo. */
 ar_timeline_free(&t);ar_song_free(&s);ar_song_free(&v);
 id=ar_song_add(&s,0,0,1920);assert(id&&ar_song_note(&s,id,(AmNote){0,960,60,90,0}));
 assert(ar_song_tempo_set(&s,960,250000)&&ar_song_tempo_set(&s,480,1000000));
 assert(!ar_song_tempo_set(&s,240,0)&&!ar_song_tempo_set(&s,240,0x1000000));
 assert(s.timing.count==2&&ar_song_tempo_at(&s,479)==500000&&ar_song_tempo_at(&s,480)==1000000);
 assert(ar_session_sample(&s,480,&p)&&p==24000);
 assert(ar_session_sample(&s,960,&p)&&p==72000&&ar_session_tick(&s,p)==960);
 assert(ar_session_sample(&s,1440,&p)&&p==84000);
 assert(ar_session_sample(&s,1920,&p)&&p==96000);
 assert(ar_session_prepare_synth(&synth,&s)&&synth.frames==72000);
 assert(ar_session_save(&t,&s,"tempo.arm",0)&&ar_session_load(&u,&v,"tempo.arm"));
 assert(v.timing.count==2&&ar_session_sample(&v,1440,&p)&&p==84000);
 assert(ar_song_save(&s,"tempo.ams",0)&&ar_song_load(&v,"tempo.ams")&&v.timing.count==2);
 AmMidi midi;am_midi_init(&midi);assert(ar_song_flatten(&midi,&s)&&am_midi_save(&midi,"tempo.mid"));
 assert(am_midi_render_wav(&midi,"tempo.wav",AR_RATE)&&ar_source_open(&src,AR_AUDIO,"tempo.wav")&&src.ticks==72000);ar_source_close(&src);
 am_midi_free(&midi);assert(am_midi_load(&midi,"tempo.mid")&&midi.timing.count==2&&am_tick_sample(&midi,960,AR_RATE,&p)&&p==72000);
 assert(am_midi_quantize(&midi,120)&&midi.timing.count==2);am_midi_free(&midi);
 assert(ar_song_import_midi(&v,"tempo.mid")&&v.timing.count==2);
 ArSong before;ar_song_init(&before);ArHistory h;ar_history_init(&h,1024*1024);
 assert(ar_song_clone(&before,&s)&&ar_song_tempo_remove(&s,480)&&ar_song_record(&h,&s,&before));
 assert(ar_session_sample(&s,960,&p)&&p==48000);assert(ar_history_undo(&h,&s)&&ar_session_sample(&s,960,&p)&&p==72000);
 assert(ar_history_redo(&h,&s)&&!am_tempo_has(&s.timing,480));ar_history_clear(&h);ar_song_free(&before);
 puts("PASS: tempo segments, exact sample conversion, ARM/AMS/SMF0 and WAV, atomic undo/redo");
 /* Meter doesn't change sample timing. At a mid-bar change, the next
    measure begins at the exact imported tick and counts the partial bar. */
 AmMeterPos mp;assert(ar_song_meter_at(&s,1919,&mp)&&mp.bar==0&&mp.beat==3&&mp.end==1920);
 assert(ar_song_meter_set(&s,0,3,4)&&ar_song_meter_set(&s,1440,6,8));
 assert(am_meter_set(&s.meter,s.ppqn,(AmMeterPoint){2000,7,3,36,8}));
 assert(!ar_song_meter_set(&s,100,0,4)&&!ar_song_meter_set(&s,100,3,3));
 assert(ar_song_meter_at(&s,1439,&mp)&&mp.bar==0&&mp.beat==2&&mp.end==1440);
 assert(ar_song_meter_at(&s,1440,&mp)&&mp.bar==1&&mp.beat_ticks==240&&mp.end==2000);
 assert(ar_song_meter_at(&s,1999,&mp)&&mp.bar==1&&mp.beat==2);
 assert(ar_song_meter_at(&s,2000,&mp)&&mp.bar==2&&mp.numerator==7&&mp.end==3680);
 assert(ar_song_bar_snap(&s,1900,1)==2000&&ar_song_bar_snap(&s,1900,0)==1440);
 assert(ar_session_sample(&s,960,&p)&&p==48000);
 assert(ar_session_save(&t,&s,"meter.arm",0)&&ar_session_load(&u,&v,"meter.arm")&&v.meter.count==3);
 assert(ar_song_save(&s,"meter.ams",0)&&ar_song_load(&v,"meter.ams")&&v.meter.points[2].clocks==36);
 am_midi_init(&midi);assert(ar_song_flatten(&midi,&s)&&am_midi_save(&midi,"meter.mid"));am_midi_free(&midi);
 assert(am_midi_load(&midi,"meter.mid")&&midi.meter.count==3&&midi.meter.points[2].tick==2000&&midi.meter.points[2].clocks==36);
 assert(am_midi_quantize(&midi,120)&&midi.meter.count==3);am_midi_free(&midi);
 assert(ar_song_import_midi(&v,"meter.mid")&&v.meter.count==3&&v.parts[0].length==1440);
 ar_history_init(&h,1024*1024);ar_song_init(&before);
 assert(ar_song_clone(&before,&s)&&ar_song_meter_remove(&s,0)&&ar_song_record(&h,&s,&before));
 assert(ar_history_undo(&h,&s)&&s.meter.points[0].tick==0&&s.meter.points[0].numerator==3);
 assert(ar_history_redo(&h,&s)&&!am_meter_has(&s.meter,0));ar_history_clear(&h);ar_song_free(&before);
 puts("PASS: variable meter, partial bars, snapping, SMF0 and ARM roundtrip, unchanged sample timing and atomic undo");
 /* SMF1: conductor plus channel tracks, preserve timeline across tracks.
    Two isolated synthetic note events are sufficient for the test. */
 am_midi_init(&midi);assert(ar_song_flatten(&midi,&s));assert(am_midi_add(&midi,(AmNote){0,960,60,75,9}));
 assert(am_midi_save_format(&midi,"tracks.mid",1)&&!am_midi_save_format(&midi,"tracks.mid",1));
 unsigned char hdr[14];f=fopen("tracks.mid","rb");assert(f&&fread(hdr,1,14,f)==14&&hdr[9]==1&&hdr[11]==3);fclose(f);
 assert(am_midi_load(&midi,"tracks.mid")&&midi.count==2&&midi.timing.count==1&&midi.meter.count==2);
 assert(ar_song_import_midi(&v,"tracks.mid")&&v.count==2&&v.parts[0].track==0&&v.parts[1].track==9);
 uint64_t q;assert(ar_session_sample(&v,1440,&p)&&ar_session_sample(&s,1440,&q)&&p==q);
 /* Truncated track and same-channel overlapping pitches must reject without
    replacing the destination. Change the second track channel to zero. */
 f=fopen("tracks.mid","rb");assert(f);unsigned char raw[4096];size_t n=fread(raw,1,sizeof raw,f);assert(feof(f));fclose(f);
 f=fopen("bad-tracks.mid","wb");assert(f&&fwrite(raw,1,n-1,f)==n-1);fclose(f);
 assert(!am_midi_load(&midi,"bad-tracks.mid")&&midi.count==2);
 unsigned edits=0;for(size_t i=14;i<n;i++)if(raw[i]==0x99||raw[i]==0x89){raw[i]&=0xf0;edits++;}
 assert(edits==2);f=fopen("overlap.mid","wb");assert(f&&fwrite(raw,1,n,f)==n);fclose(f);
 assert(!am_midi_load(&midi,"overlap.mid")&&midi.count==2);
 /* Independently crafted format 1 with running status per track and a
    conductor tempo; track two's first delta resets to zero. */
 const unsigned char independent[]={
 'M','T','h','d',0,0,0,6,0,1,0,3,1,0xe0,
 'M','T','r','k',0,0,0,11,0,0xff,0x51,3,7,0xa1,0x20,0,0xff,0x2f,0,
 'M','T','r','k',0,0,0,12,0,0x90,60,64,0x83,0x60,60,0,0,0xff,0x2f,0,
 'M','T','r','k',0,0,0,12,0,0x99,36,64,0x83,0x60,36,0,0,0xff,0x2f,0};
 f=fopen("independent.mid","wb");assert(f&&fwrite(independent,1,sizeof independent,f)==sizeof independent);fclose(f);
 assert(am_midi_load(&midi,"independent.mid")&&midi.count==2&&midi.notes[0].length==480&&midi.notes[1].length==480&&midi.notes[1].channel==9);
 /* An independent malformed Format 1 has conflicting initial tempo. */
 unsigned char conflict[]={ 'M','T','h','d',0,0,0,6,0,1,0,2,1,0xe0,
 'M','T','r','k',0,0,0,11,0,0xff,0x51,3,7,0xa1,0x20,0,0xff,0x2f,0,
 'M','T','r','k',0,0,0,11,0,0xff,0x51,3,0xf,0x42,0x40,0,0xff,0x2f,0};
 f=fopen("conflict.mid","wb");assert(f&&fwrite(conflict,1,sizeof conflict,f)==sizeof conflict);fclose(f);
 assert(!am_midi_load(&midi,"conflict.mid")&&midi.count==2);am_midi_free(&midi);
 puts("PASS: SMF1 conductor/channel tracks, running status, tempo/meter preservation and transactional invalid-file rejection");
 /* Control events: original byte values and same-tick order on both SMF
    formats, project restore, and observable synth behaviour on held note. */
 ar_song_free(&s);ar_song_free(&v);
 id=ar_song_add(&s,0,0,1920);assert(id&&ar_song_note(&s,id,(AmNote){0,960,69,100,0}));
 assert(ar_song_control_text(&s,0,0,"CC 0 3")&&ar_song_control_text(&s,0,0,"PC 12"));
 assert(ar_song_control_text(&s,0,0,"CC 10 0")&&ar_song_control_text(&s,0,240,"CC 11 64"));
 assert(ar_song_control_text(&s,0,480,"BEND 16383")&&ar_song_control_text(&s,0,720,"CC 7 0"));
 assert(ar_song_control_text(&s,9,0,"PC 5")); /* control-only channel */
 assert(!ar_song_control_text(&s,0,0,"PC 128")&&!ar_song_control_text(&s,0,0,"CC 7 100x")&&!ar_song_control_text(&s,0,0,"BEND 16384")&&!ar_song_control_text(&s,0,0,"CC 7 9999999999999999999999"));
 assert(s.controls.count==7&&s.controls.items[0].status==0xb0&&s.controls.items[1].status==0xc0);
 assert(ar_song_save(&s,"controls.ams",0)&&ar_song_load(&v,"controls.ams")&&v.controls.count==7);
 assert(ar_session_save(&t,&s,"controls.arm",0)&&ar_session_load(&u,&v,"controls.arm")&&v.controls.count==7);
 am_midi_init(&midi);assert(ar_song_flatten(&midi,&s)&&am_midi_save_format(&midi,"controls1.mid",1)&&am_midi_save(&midi,"controls0.mid"));
 assert(am_midi_load(&midi,"controls1.mid")&&midi.controls.count==7&&midi.controls.items[0].status==0xb0&&midi.controls.items[1].status==0xc0);
 assert(am_midi_load(&midi,"controls0.mid")&&midi.controls.count==7);
 assert(ar_song_import_midi(&v,"controls1.mid")&&v.controls.count==7&&v.count==1);
 assert(ar_synth_prepare(&synth,&midi,AR_RATE));
 AmMidi plain;am_midi_init(&plain);assert(am_midi_add(&plain,midi.notes[0]));ArSynth clean;ar_synth_init(&clean);assert(ar_synth_prepare(&clean,&plain,AR_RATE));
 double got[128]={0},ref[128]={0};assert(ar_synth_mix(&synth,13000,64,got)&&ar_synth_mix(&clean,13000,64,ref));
 for(int i=0;i<64;i++){assert(fabs(got[i*2]-ref[i*2]*64.0/127.0)<1e-7&&got[i*2+1]==0);}
 memset(got,0,sizeof got);memset(ref,0,sizeof ref);assert(ar_synth_mix(&synth,23980,64,got)&&ar_synth_mix(&synth,23980,20,ref)&&ar_synth_mix(&synth,24000,44,ref+40));
 for(int i=0;i<128;i++)assert(fabs(got[i]-ref[i])<1e-6);
 memset(ref,0,sizeof ref);assert(ar_synth_mix(&clean,23980,64,ref));
 int bent=0;for(int i=20;i<64;i++)if(fabs(got[i*2]-ref[i*2]*64.0/127.0)>1)bent=1;assert(bent);
 memset(got,0,sizeof got);assert(ar_synth_mix(&synth,36000,64,got));for(int i=0;i<128;i++)assert(got[i]==0);
 ar_synth_free(&clean);am_midi_free(&plain);am_midi_free(&midi);
 ar_song_init(&before);ar_history_init(&h,1024*1024);
 assert(ar_song_clone(&before,&s)&&ar_song_control_text(&s,0,480,"DEL BEND")&&ar_song_record(&h,&s,&before));
 assert(s.controls.count==6&&ar_history_undo(&h,&s)&&s.controls.count==7&&ar_history_redo(&h,&s)&&s.controls.count==6);
 ar_history_clear(&h);ar_song_free(&before);
 puts("PASS: ordered CC/PC/bend SMF0/1 and ARM, transactional undo, rendered volume/pan/expression and sample-continuous pitch bend");



 /* Common step editor: proportional integer cells cover the entire part,
  * share native notes and refuse destructive edits of freeform notes. */
 ar_song_free(&s);id=ar_song_add(&s,9,480,1001);assert(id);
 assert(ar_song_step_state(&s,id,36,16,15)==AR_STEP_EMPTY);
 assert(ar_song_step_toggle(&s,id,36,16,15,100));
 assert(ar_part(&s,id)->pattern->notes.notes[0].start==938&&ar_part(&s,id)->pattern->notes.notes[0].length==63);
 assert(ar_song_step_state(&s,id,36,16,15)==AR_STEP_ON);
 assert(ar_song_note(&s,id,(AmNote){10,100,38,80,0}));
 assert(ar_song_step_state(&s,id,38,16,0)==AR_STEP_OCCUPIED&&ar_song_step_state(&s,id,38,16,1)==AR_STEP_OCCUPIED);
 assert(!ar_song_step_toggle(&s,id,38,16,0,90)&&ar_part(&s,id)->pattern->notes.count==2);
 assert(!ar_song_step_toggle(&s,id,36,0,0,90)&&!ar_song_step_toggle(&s,id,36,16,16,90)&&!ar_song_step_toggle(&s,id,128,16,0,90));
 assert(ar_song_step_state(&s,id,36,65,0)==AR_STEP_INVALID);
 ar_history_init(&h,1024*1024);ar_song_init(&before);
 assert(ar_song_clone(&before,&s)&&ar_song_step_toggle(&s,id,36,16,15,90)&&ar_song_record(&h,&s,&before));
 assert(ar_song_step_state(&s,id,36,16,15)==AR_STEP_EMPTY);
 assert(ar_history_undo(&h,&s)&&ar_song_step_state(&s,id,36,16,15)==AR_STEP_ON);
 assert(ar_history_redo(&h,&s)&&ar_song_step_state(&s,id,36,16,15)==AR_STEP_EMPTY);
 ar_history_clear(&h);ar_song_free(&before);
 assert(ar_song_step_toggle(&s,id,42,16,3,111)&&ar_song_valid(&s));
 assert(ar_session_save(&t,&s,"steps.arm",0)&&ar_session_load(&u,&v,"steps.arm")&&ar_song_step_state(&v,id,42,16,3)==AR_STEP_ON);
 puts("PASS: non-destructive step grid, uneven tick division, undo/redo and ARM roundtrip");
 /* Mixer automation: stable IDs, exact sample interpolation and no
    partition-dependent output. Old projects stay valid with empty curves. */
 ar_timeline_free(&t);ar_timeline_free(&u);ar_song_free(&s);ar_song_free(&v);
 assert(ar_add(&t,AR_AUDIO,0,0,1200,"test.wav"));
 assert(ar_auto_edit_text(&t.automation,1,300,"G 100 S")&&ar_auto_edit_text(&t.automation,1,100,"G 0 L"));
 assert(ar_auto_set(&t.automation,1,AR_AUTO_PAN,0,-100,AR_AUTO_STEP)&&ar_auto_set(&t.automation,1,AR_AUTO_PAN,300,0,AR_AUTO_STEP));
 assert(ar_auto_set(&t.automation,1,AR_AUTO_SEND,400,50,AR_AUTO_STEP)&&ar_auto_set(&t.automation,AR_MIX_MASTER,AR_AUTO_GAIN,500,50,AR_AUTO_STEP));
 assert(!ar_auto_set(&t.automation,AR_MIX_MASTER,AR_AUTO_SEND,100,50,AR_AUTO_STEP)&&!ar_auto_edit_text(&t.automation,1,1,"G 999999999 L"));
 assert(ar_auto_valid(&t.automation)&&t.automation.count==6);
 assert(ar_auto_value(&t.automation,1,AR_AUTO_GAIN,0,100)==100&&ar_auto_value(&t.automation,1,AR_AUTO_GAIN,100,100)==0&&ar_auto_value(&t.automation,1,AR_AUTO_GAIN,200,100)==50&&ar_auto_value(&t.automation,1,AR_AUTO_GAIN,301,100)==100);
 assert(ar_session_media_audio(&m,&synth,&t,&s));int16_t full[1024*2],sliced[1024*2];
 assert(ar_mix(&m,0,1024,full)&&ar_mix(&m,0,137,sliced)&&ar_mix(&m,137,401,sliced+274)&&ar_mix(&m,538,486,sliced+1076));
 assert(!memcmp(full,sliced,sizeof full));ar_media_close(&m);
 assert(full[0]==1000&&full[1]==0&&full[200]==0&&full[400]==500&&full[401]==0&&full[600]==1000&&full[601]==1000&&full[800]==1500&&full[1000]==750);
 assert(ar_track_reorder(&t.layout,1,3)&&ar_auto_value(&t.automation,1,AR_AUTO_GAIN,200,100)==50);
 assert(ar_session_save(&t,&s,"auto.arm",0)&&ar_session_load(&u,&v,"auto.arm")&&u.automation.count==6);
 assert(ar_auto_value(&u.automation,AR_MIX_MASTER,AR_AUTO_GAIN,500,100)==50);
 /* Reject corrupted mode in a newer project, retaining loaded data. */
 FILE *src_auto=fopen("auto.arm","rb"),*bad_auto=fopen("bad-auto.arm","wb");assert(src_auto&&bad_auto);
 unsigned char bytes_auto[4096];size_t auto_n=fread(bytes_auto,1,sizeof bytes_auto,src_auto);assert(feof(src_auto)&&auto_n>4&&!fclose(src_auto));
 bytes_auto[auto_n-4]=2;assert(fwrite(bytes_auto,1,auto_n,bad_auto)==auto_n&&!fclose(bad_auto));
 assert(!ar_session_load(&u,&v,"bad-auto.arm")&&u.automation.count==6);
 ArTimeline before_t;ar_timeline_init(&before_t);ar_history_init(&h,1024*1024);
 ArSessionTarget target={&t,&s};assert(ar_timeline_clone(&before_t,&t)&&ar_auto_edit_text(&t.automation,1,100,"DEL G")&&ar_session_record_timeline(&h,&target,&before_t));
 assert(ar_auto_count(&t.automation,1,AR_AUTO_GAIN)==1&&ar_history_undo(&h,&target)&&ar_auto_count(&t.automation,1,AR_AUTO_GAIN)==2);
 assert(ar_history_redo(&h,&target)&&ar_auto_count(&t.automation,1,AR_AUTO_GAIN)==1&&ar_auto_clear(&t.automation,1,AR_AUTO_GAIN));
 ar_history_clear(&h);ar_timeline_free(&before_t);
 assert(!ar_save(&u,"auto-loss.atl"));
 uint64_t sample=0;assert(ar_auto_parse_sample("12000",&sample)&&sample==12000&&!ar_auto_parse_sample("999999999999999999999",&sample));
 puts("PASS: sample-accurate gain/pan/send/master automation, partition parity, stable strip IDs, ARM04, undo/redo and range guards");
 /* DSP on an independent synthetic non-musical signal. */
 ar_timeline_free(&t);ar_timeline_free(&u);ar_song_free(&s);ar_song_free(&v);
 int alternating=0;
 assert(ar_stock_edit(&t.stock,AR_MIX_MASTER,"1000 0 0 0 0 0")&&ar_stock_count(&t.stock)==1);
 assert(!ar_stock_edit(&t.stock,AR_MIX_MASTER,"12000 1000 0 0 0 0")&&!ar_stock_edit(&t.stock,AR_MIX_MASTER,"0 0 20 0 10 100")&&!ar_stock_edit(&t.stock,AR_MIX_MASTER,"0 0 0 0 0 99999999999999999"));
 assert(ar_media_open_audio(&m,&t));ar_media_extra(&m,&alternating,test_signal,2048);
 assert(ar_mix(&m,0,1024,full)&&full[0]>9000&&abs(full[2046])<2);
 assert(ar_mix(&m,0,137,sliced)&&ar_mix(&m,137,401,sliced+274)&&ar_mix(&m,538,486,sliced+1076)&&!memcmp(full,sliced,sizeof full));
 ar_media_close(&m);
 alternating=1;assert(ar_stock_edit(&t.stock,AR_MIX_MASTER,"0 500 0 0 0 0"));
 assert(ar_media_open_audio(&m,&t));ar_media_extra(&m,&alternating,test_signal,2048);
 assert(ar_mix(&m,0,1024,full)&&abs(full[2046])<1000);ar_media_close(&m);
 alternating=0;assert(ar_stock_edit(&t.stock,AR_MIX_MASTER,"0 0 24 4 1 100"));
 assert(ar_media_open_audio(&m,&t));ar_media_extra(&m,&alternating,test_signal,2048);
 assert(ar_mix(&m,0,1024,full)&&full[2046]>2000&&full[2046]<5000&&abs(full[2046]-2*full[2047])<=1);
 assert(ar_mix(&m,0,137,sliced)&&ar_mix(&m,137,401,sliced+274)&&ar_mix(&m,538,486,sliced+1076)&&!memcmp(full,sliced,sizeof full));ar_media_close(&m);
 assert(ar_stock_edit(&t.stock,AR_MIX_MASTER,"BYPASS")&&ar_media_open_audio(&m,&t));ar_media_extra(&m,&alternating,test_signal,2048);
 assert(ar_mix(&m,0,1024,full)&&full[0]==12000&&full[2046]==12000&&full[2047]==6000);ar_media_close(&m);
 assert(ar_session_save(&t,&s,"stock.arm",0)&&ar_session_load(&u,&v,"stock.arm")&&u.stock.strip[AR_MIX_MASTER-1].bypass&&u.stock.strip[AR_MIX_MASTER-1].threshold==24);
 assert(!ar_save(&t,"stock-loss.atl"));
 FILE *sf=fopen("stock.arm","rb"),*bf=fopen("stock-bad.arm","wb");assert(sf&&bf);unsigned char stockbytes[4096];size_t sn=fread(stockbytes,1,sizeof stockbytes,sf);
 assert(feof(sf)&&sn>9&&!fclose(sf));stockbytes[sn-1]=2;assert(fwrite(stockbytes,1,sn,bf)==sn&&!fclose(bf));
 assert(!ar_session_load(&u,&v,"stock-bad.arm")&&u.stock.strip[AR_MIX_MASTER-1].bypass);
 ar_history_init(&h,1024*1024);ar_timeline_init(&before_t);
 assert(ar_timeline_clone(&before_t,&t)&&ar_stock_edit(&t.stock,AR_MIX_MASTER,"ON")&&ar_session_record_timeline(&h,&target,&before_t));
 assert(ar_stock_active(t.stock.strip[AR_MIX_MASTER-1])&&ar_history_undo(&h,&target)&&!ar_stock_active(t.stock.strip[AR_MIX_MASTER-1]));
 assert(ar_history_redo(&h,&target)&&ar_stock_active(t.stock.strip[AR_MIX_MASTER-1]));ar_history_clear(&h);ar_timeline_free(&before_t);
 puts("PASS: stock HP/LP attenuation, linked compressor, split/seek parity, bypass, ARM05 guards and history");
 ar_timeline_free(&t);ar_timeline_free(&u);ar_song_free(&s);ar_song_free(&v);ar_synth_free(&synth);
 puts("PASS: single atomic session file, legacy format compatibility, corrupted-file isolation, sample/tick conversion, direct MIDI+PCM mix in WAV/AVI, no intermediate WAV and MIDI mute");
 return 0;
}
