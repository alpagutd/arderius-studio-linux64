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
    assert(ar_song_clone(&b,&s)&&ar_song_quantize(&s,a,120)&&ar_part(&s,a)->pattern->notes.notes[0].start==0);
    assert(ar_song_record(&h,&s,&b));assert(ar_history_undo(&h,&s)&&ar_part(&s,a)->pattern->notes.notes[0].start==13);assert(ar_history_redo(&h,&s)&&ar_part(&s,a)->pattern->notes.notes[0].start==0);
    /* Batch edits are atomic, including collisions with unselected notes. */
    assert(ar_song_note(&s,a,(AmNote){0,120,61,95,0}));
    size_t one=0,bad=7,duplicate[]={0,0};
    assert(!ar_song_transform_notes(&s,a,&one,1,0,1,0,0));
    assert(!ar_song_transform_notes(&s,a,&bad,1,0,1,0,0));
    assert(!ar_song_transform_notes(&s,a,duplicate,2,0,1,0,0));
    assert(ar_part(&s,a)->pattern->notes.notes[0].key==60);
    assert(ar_song_clone(&b,&s));
    assert(ar_song_transform_notes(&s,a,NULL,0,0,1,0,200));
    assert(ar_part(&s,a)->pattern->notes.notes[0].key==61&&ar_part(&s,a)->pattern->notes.notes[0].velocity==127);
    assert(ar_song_record(&h,&s,&b)&&ar_history_undo(&h,&s));
    assert(ar_part(&s,a)->pattern->notes.notes[0].key==60&&ar_part(&s,a)->pattern->notes.notes[0].velocity==80);
    assert(ar_history_redo(&h,&s)&&ar_part(&s,a)->pattern->notes.notes[1].key==62);
    assert(ar_history_undo(&h,&s)&&ar_song_note_remove(&s,a,1));
    uint32_t dup=ar_song_duplicate(&s,a,0,1920);assert(dup&&ar_part(&s,dup)->pattern->notes.count==1);assert(ar_song_resize(&s,dup,960));
    assert(ar_song_save(&s,"test.ams",0)&&!ar_song_save(&s,"test.ams",0));assert(ar_song_load(&t,"test.ams")&&t.count==3&&t.ppqn==480);
    FILE *f=fopen("bad.ams","wb");assert(f);fputs("ARDMID01",f);fclose(f);assert(!ar_song_load(&t,"bad.ams")&&t.count==3);
    AmMidi m;am_midi_init(&m);assert(ar_song_flatten(&m,&t)&&m.count==3);t.mute=2;assert(ar_song_flatten(&m,&t)&&m.count==2);t.mute=0;assert(ar_song_flatten(&m,&t)&&m.count==3);
    assert(am_midi_save(&m,"test.mid"));assert(ar_song_import_midi(&t,"test.mid")&&t.count==2);assert(ar_song_flatten(&m,&t)&&m.count==3);
    assert(am_midi_render_wav(&m,"test-midi.wav",AR_RATE));ArSource src;assert(ar_source_open(&src,AR_AUDIO,"test-midi.wav")&&src.ticks>0);ar_source_close(&src);
    /* Linked instances share a single mutable pattern, even across lanes;
       undo and saved projects preserve the link, not merely identical notes. */
    ar_history_clear(&h);ar_song_free(&s);ar_song_free(&t);
    uint32_t src_id=ar_song_add(&s,0,0,960);assert(src_id&&ar_song_note(&s,src_id,(AmNote){0,120,60,80,0}));
    uint32_t linked=ar_song_link_duplicate(&s,src_id,9,960), independent=ar_song_duplicate(&s,src_id,0,1920);
    assert(linked&&independent&&ar_song_valid(&s)&&!ar_song_link_duplicate(&s,src_id,0,0));
    assert(ar_part(&s,src_id)->pattern==ar_part(&s,linked)->pattern&&ar_part(&s,src_id)->pattern->refs==2);
    assert(ar_part(&s,independent)->pattern!=ar_part(&s,src_id)->pattern);
    assert(!ar_song_resize(&s,linked,1200)&&ar_song_resize(&s,independent,1200));
    assert(ar_song_clone(&b,&s)&&ar_song_step_toggle(&s,linked,36,16,3,100)&&ar_song_record(&h,&s,&b));
    assert(ar_song_step_state(&s,src_id,36,16,3)==AR_STEP_ON&&ar_part(&s,independent)->pattern->notes.count==1);
    assert(ar_history_undo(&h,&s)&&ar_song_step_state(&s,linked,36,16,3)==AR_STEP_EMPTY);
    assert(ar_history_redo(&h,&s)&&ar_song_step_state(&s,src_id,36,16,3)==AR_STEP_ON);
    assert(ar_song_clone(&t,&s)&&ar_part(&t,linked)->pattern==ar_part(&t,src_id)->pattern&&ar_part(&t,linked)->pattern!=ar_part(&s,linked)->pattern);
    assert(ar_song_transform_notes(&t,linked,NULL,0,0,1,0,0)&&ar_part(&s,src_id)->pattern->notes.notes[0].key==60);
    assert(ar_song_save(&s,"linked.ams",0)&&ar_song_load(&t,"linked.ams"));
    assert(ar_part(&t,linked)->pattern==ar_part(&t,src_id)->pattern&&ar_song_flatten(&m,&t)&&m.count==5);
    /* ARDMID05 alias records must contain zero note payload, and equal length. */
    unsigned char wire[512];f=fopen("linked.ams","rb");assert(f);size_t wire_n=fread(wire,1,sizeof wire,f);assert(feof(f));fclose(f);
    size_t link_offset=8+6*4+3*4+6*4+2*16;assert(wire_n>link_offset+24&&!memcmp(wire,"ARDMID05",8));
    wire[link_offset+12]^=1;f=fopen("bad-linked.ams","wb");assert(f&&fwrite(wire,1,wire_n,f)==wire_n);fclose(f);
    assert(!ar_song_load(&t,"bad-linked.ams")&&ar_part(&t,linked)->pattern==ar_part(&t,src_id)->pattern);

    int found_link=0;for(size_t i=0;i<m.count;i++)if(m.notes[i].channel==9&&m.notes[i].start==1140&&m.notes[i].key==36)found_link=1;assert(found_link);
    assert(ar_song_remove(&t,src_id)&&ar_part(&t,linked)->pattern->refs==1);
    assert(ar_song_save(&t,"deleted-origin.ams",0)&&ar_song_load(&t,"deleted-origin.ams")&&ar_part(&t,linked)->pattern->id==src_id);
    assert(ar_song_clone(&b,&s)&&ar_song_unlink(&s,linked)&&ar_song_record(&h,&s,&b));
    assert(ar_part(&s,linked)->pattern!=ar_part(&s,src_id)->pattern&&ar_song_resize(&s,linked,1200));
    assert(ar_song_note_update(&s,linked,0,(AmNote){0,120,61,80,0})&&ar_part(&s,src_id)->pattern->notes.notes[0].key==60);
    assert(ar_history_undo(&h,&s)&&ar_part(&s,linked)->pattern==ar_part(&s,src_id)->pattern);
    assert(ar_history_redo(&h,&s)&&ar_part(&s,linked)->pattern!=ar_part(&s,src_id)->pattern);
    assert(ar_song_valid(&s));
    puts("PASS: linked instance edits, independent copies, shared allocation, undo/redo, project and MIDI roundtrip, original deletion");
    ar_history_clear(&h);ar_song_free(&s);
    uint32_t notes_id=ar_song_add(&s,0,0,960);assert(notes_id);
    assert(ar_song_note(&s,notes_id,(AmNote){113,60,79,80,0}));
    assert(ar_song_note(&s,notes_id,(AmNote){247,60,81,90,0}));
    assert(ar_song_note(&s,notes_id,(AmNote){367,60,83,70,0}));
    uint32_t alias=ar_song_link_duplicate(&s,notes_id,1,0);assert(alias);
    ArNoteSelection marks={0};assert(ar_note_selection_toggle(&marks,1,3)&&ar_note_selection_toggle(&marks,0,3));
    assert(marks.count==2&&marks.items[0]==0&&marks.items[1]==1&&!ar_note_selection_toggle(&marks,3,3));
    assert(ar_note_selection_has(&marks,1)&&ar_note_selection_toggle(&marks,1,3)&&!ar_note_selection_has(&marks,1));
    assert(ar_note_selection_toggle(&marks,1,3)&&ar_song_clone(&b,&s));
    assert(ar_song_quantize_selected(&s,alias,marks.items,marks.count,120,0)&&ar_song_quantize_selected(&s,alias,marks.items,marks.count,120,25));
    assert(ar_song_transform_notes(&s,alias,marks.items,marks.count,0,0,0,5)&&ar_song_record(&h,&s,&b));
    AmMidi *nm=&ar_part(&s,notes_id)->pattern->notes;
    assert(nm->notes[0].start==150&&nm->notes[1].start==240&&nm->notes[2].start==367);
    assert(nm->notes[0].velocity==85&&nm->notes[1].velocity==95&&nm->notes[2].velocity==70);
    assert(ar_song_quantize_selected(&s,alias,marks.items,marks.count,120,25)&&ar_part(&s,alias)->pattern->notes.notes[0].start==150);
    assert(ar_history_undo(&h,&s)&&ar_part(&s,alias)->pattern->notes.notes[0].start==113);
    assert(ar_history_redo(&h,&s)&&ar_part(&s,notes_id)->pattern->notes.notes[0].start==150);
    ar_note_selection_clear(&marks);assert(!marks.count);ar_note_selection_free(&marks);
    uint32_t clash=ar_song_add(&s,2,0,960);assert(clash);
    assert(ar_song_note(&s,clash,(AmNote){113,60,60,80,0})&&ar_song_note(&s,clash,(AmNote){190,50,60,90,0}));
    size_t mark=0;assert(!ar_song_quantize_selected(&s,clash,&mark,1,120,25));
    assert(ar_part(&s,clash)->pattern->notes.notes[0].start==113&&ar_part(&s,clash)->pattern->notes.notes[1].start==190);
    assert(!ar_song_quantize_selected(&s,clash,&mark,1,120,50));
    puts("PASS: sorted marked notes, linked selective quantize/swing/velocity, unchanged unmarked notes, undo/redo and collision rejection");
    ar_history_clear(&h);am_midi_free(&m);ar_song_free(&t);ar_song_free(&b);ar_song_free(&s);
    puts("PASS: shared time viewport, stable part IDs, 16 MIDI channels, part copy/resize, note quantize/undo, guarded project save/load, MIDI/WAV interchange");
    return 0;
}
