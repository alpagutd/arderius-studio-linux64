#include "../core/song.h"
#include "../core/synth.h"
#include "../core/media.h"
#include "../../core/timeview.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    ArTimeView v;assert(ar_timeview_init(&v,100,400,6,120));assert(ar_timeview_pixel(v,120)==100&&ar_timeview_time(v,120)==240);
    assert(ar_timeview_pixel(v,119)==99&&ar_timeview_pixel(v,UINT64_MAX)==500);
    assert(ar_timeview_snap(179,120,1)==120&&ar_timeview_snap(180,120,1)==240);
    assert(ar_timeview_snap(UINT64_MAX,2,1)==UINT64_MAX-1);
    assert(ar_timeview_snap(1,3,1)==0&&ar_timeview_snap(2,3,1)==3);
    assert(ar_timeview_init(&v,100,400,480,UINT64_MAX)&&ar_timeview_time(v,500)==UINT64_MAX);
    ArSong s,b,t;ar_song_init(&s);ar_song_init(&b);ar_song_init(&t);ArHistory h;ar_history_init(&h,128*1024);
    uint32_t a=ar_song_add(&s,0,0,1920),c=ar_song_add(&s,1,1920,1920);assert(a&&c&&a!=c);
    assert(!ar_song_add(&s,0,50,100));assert(!ar_song_move(&s,c,0,0));assert(ar_song_note(&s,a,(AmNote){13,120,60,80,0}));
    assert(!ar_song_note(&s,a,(AmNote){1910,20,65,80,0}));assert(ar_song_note(&s,c,(AmNote){0,120,72,90,0}));
    assert(ar_song_clone(&b,&s)&&ar_song_quantize(&s,a,120)&&ar_part(&s,a)->notes.notes[0].start==0);
    assert(ar_song_record(&h,&s,&b));assert(ar_history_undo(&h,&s)&&ar_part(&s,a)->notes.notes[0].start==13);assert(ar_history_redo(&h,&s)&&ar_part(&s,a)->notes.notes[0].start==0);
    /* Batch edits are atomic, including collisions with unselected notes. */
    assert(ar_song_note(&s,a,(AmNote){0,120,61,95,0}));
    size_t one=0,bad=7,duplicate[]={0,0};
    assert(!ar_song_transform_notes(&s,a,&one,1,0,1,0,0));
    assert(!ar_song_transform_notes(&s,a,&bad,1,0,1,0,0));
    assert(!ar_song_transform_notes(&s,a,duplicate,2,0,1,0,0));
    assert(ar_part(&s,a)->notes.notes[0].key==60);
    assert(ar_song_clone(&b,&s));
    assert(ar_song_transform_notes(&s,a,NULL,0,0,1,0,200));
    assert(ar_part(&s,a)->notes.notes[0].key==61&&ar_part(&s,a)->notes.notes[0].velocity==127);
    assert(ar_song_record(&h,&s,&b)&&ar_history_undo(&h,&s));
    assert(ar_part(&s,a)->notes.notes[0].key==60&&ar_part(&s,a)->notes.notes[0].velocity==80);
    assert(ar_history_redo(&h,&s)&&ar_part(&s,a)->notes.notes[1].key==62);
    assert(ar_history_undo(&h,&s)&&ar_song_note_remove(&s,a,1));
    uint32_t dup=ar_song_duplicate(&s,a,0,1920);assert(dup&&ar_part(&s,dup)->notes.count==1);assert(ar_song_resize(&s,dup,960));
    assert(ar_song_save(&s,"test.ams",0)&&!ar_song_save(&s,"test.ams",0));assert(ar_song_load(&t,"test.ams")&&t.count==3&&t.ppqn==480);
    FILE *f=fopen("bad.ams","wb");assert(f);fputs("ARDMID01",f);fclose(f);assert(!ar_song_load(&t,"bad.ams")&&t.count==3);
    AmMidi m;am_midi_init(&m);assert(ar_song_flatten(&m,&t)&&m.count==3);t.mute=2;assert(ar_song_flatten(&m,&t)&&m.count==2);t.mute=0;assert(ar_song_flatten(&m,&t)&&m.count==3);
    assert(am_midi_save(&m,"test.mid"));assert(ar_song_import_midi(&t,"test.mid")&&t.count==2);assert(ar_song_flatten(&m,&t)&&m.count==3);
    assert(am_midi_render_wav(&m,"test-midi.wav",AR_RATE));ArSource src;assert(ar_source_open(&src,AR_AUDIO,"test-midi.wav")&&src.ticks>0);ar_source_close(&src);
    ar_history_clear(&h);am_midi_free(&m);ar_song_free(&t);ar_song_free(&b);ar_song_free(&s);
    puts("PASS: shared time viewport, stable part IDs, 16 MIDI channels, part copy/resize, note quantize/undo, guarded project save/load, MIDI/WAV interchange");
    return 0;
}
