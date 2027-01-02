#include "../../../studio-preview/media-workspace-next/media/core/session.h"
#include "../../../studio-preview/media-workspace-next/media/core/analysis.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static void fixture(ArTimeline *t,ArSong *s){
    assert(ar_add(t,AR_AUDIO,0,12000,48000,"source.wav"));
    assert(ar_add(t,AR_VIDEO,1,0,96000,"video.arv"));
    uint32_t id=ar_song_add(s,0,480,960);
    assert(id&&ar_song_note(s,id,(AmNote){0,240,60,90,0}));
    t->mute=1;s->solo=1;
}
static void verify(ArTimeline *t,ArSong *s){
    assert(t->count==2&&t->clips[0].track==0&&t->clips[0].start==12000&&t->clips[0].len==48000);
    assert(t->clips[1].track==1&&t->clips[1].kind==AR_VIDEO);
    assert(s->count==1&&s->parts[0].track==0&&s->parts[0].start==480&&s->parts[0].length==960);
    assert(s->parts[0].pattern->notes.count==1&&t->mute==1&&s->solo==1);
}
int main(int argc,char **argv){
    ArTimeline t,u,b;ArSong s,v;ArHistory h;
    ar_timeline_init(&t);ar_timeline_init(&u);ar_timeline_init(&b);
    ar_song_init(&s);ar_song_init(&v);ar_history_init(&h,2*1024*1024);
    if(argc==3&&!strcmp(argv[1],"--fixture")){
        fixture(&t,&s);assert(ar_session_save(&t,&s,argv[2],0));
    }else if(argc==3&&!strcmp(argv[1],"--fixture-pcm")){
        assert(ar_add(&t,AR_AUDIO,0,0,24000,"source.wav"));
        uint32_t id=ar_song_add(&s,0,0,480);assert(id&&ar_song_note(&s,id,(AmNote){0,240,69,80,0}));
        assert(ar_session_save(&t,&s,argv[2],0));
        ArMedia m={0};ArSynth synth;ar_synth_init(&synth);
        assert(ar_session_media_audio(&m,&synth,&t,&s));
        FILE *f=fopen("expected.raw","wb");assert(f);
        for(uint64_t pos=0;pos<24000;){
            unsigned n=24000-pos<AR_BLOCK?(unsigned)(24000-pos):AR_BLOCK;int16_t pcm[AR_BLOCK*2];
            assert(ar_mix(&m,pos,n,pcm)&&fwrite(pcm,4,n,f)==n);pos+=n;
        }
        assert(!fclose(f));ar_media_close(&m);ar_synth_free(&synth);
    }else if(argc==3&&!strcmp(argv[1],"--fixture-marks")){
        uint32_t id=ar_song_add(&s,0,0,960);assert(id);
        assert(ar_song_note(&s,id,(AmNote){113,60,79,80,0})&&ar_song_note(&s,id,(AmNote){247,60,81,90,0})&&ar_song_note(&s,id,(AmNote){367,60,83,70,0}));
        assert(ar_session_save(&t,&s,argv[2],0));
    }else if(argc==3&&!strcmp(argv[1],"--check-auto")){
        assert(ar_session_load(&t,&s,argv[2])&&t.automation.count==2);
        assert(ar_auto_count(&t.automation,AR_MIX_MASTER,AR_AUTO_GAIN)==2);
        assert(ar_auto_value(&t.automation,AR_MIX_MASTER,AR_AUTO_GAIN,0,100)==0);
        assert(ar_auto_value(&t.automation,AR_MIX_MASTER,AR_AUTO_GAIN,6000,100)==50);
        assert(ar_auto_value(&t.automation,AR_MIX_MASTER,AR_AUTO_GAIN,12000,100)==100);
        puts("PASS: native master automation points, interpolation and ARM04 readback");
    }else if(argc==3&&!strcmp(argv[1],"--check-stock")){
        assert(ar_session_load(&t,&s,argv[2])&&t.automation.count==2);
        ArStockFx c=t.stock.strip[AR_MIX_MASTER-1];
        assert(c.hp==80&&c.lp==12000&&c.threshold==18&&c.ratio==4&&c.attack==10&&c.release==100&&!c.bypass);
        puts("PASS: native master stock DSP ARM05 readback");
    }else if(argc==3&&!strcmp(argv[1],"--check-marks")){
        assert(ar_session_load(&t,&s,argv[2])&&t.count==0&&s.count==1);
        AmMidi *m=&s.parts[0].pattern->notes;assert(m->count==3);
        assert(m->notes[0].start==150&&m->notes[0].velocity==85&&m->notes[0].key==79);
        assert(m->notes[1].start==240&&m->notes[1].velocity==95&&m->notes[1].key==81);
        assert(m->notes[2].start==367&&m->notes[2].velocity==70&&m->notes[2].key==83);
        puts("PASS: selected quantize, swing, velocity; unmarked note preserved");
    }else if(argc==3&&!strcmp(argv[1],"--check")){
        assert(ar_session_load(&t,&s,argv[2]));verify(&t,&s);
        assert(t.layout.order[0]==ar_track_id(AR_LANE_MIDI,0)&&t.layout.order[1]==ar_track_id(AR_LANE_AUDIO,0));
    }else if(argc==3&&!strcmp(argv[1],"--fixture-empty")){
        assert(ar_session_save(&t,&s,argv[2],0));
    }else if(argc==3&&!strcmp(argv[1],"--check-smf1-file")){
        unsigned char hdr[14];FILE *f=fopen(argv[2],"rb");assert(f&&fread(hdr,1,14,f)==14&&hdr[9]==1&&hdr[11]==2);fclose(f);
        AmMidi m;am_midi_init(&m);assert(am_midi_load(&m,argv[2])&&m.count==1&&m.notes[0].channel==0);am_midi_free(&m);
        puts("PASS: exported SMF1 conductor and MIDI channel");
    }else if(argc==3&&!strcmp(argv[1],"--check-smf1-import")){
        assert(ar_session_load(&t,&s,argv[2])&&t.count==0&&s.count==1&&s.parts[0].track==0&&s.parts[0].pattern->notes.count==1&&s.parts[0].pattern->notes.notes[0].start==480);
        puts("PASS: imported SMF1 channel persisted");
    }else if(argc==3&&!strcmp(argv[1],"--check-x11-tools")){
        assert(ar_session_load(&t,&s,argv[2])&&t.count==0&&s.count==1);
        ArPart *part=s.parts;
        assert(part->track==0&&part->start==0&&part->length==1440&&part->pattern->notes.count==1);
        assert(s.meter.count==1&&s.meter.points[0].tick==0&&s.meter.points[0].numerator==3);
        assert(part->pattern->notes.notes[0].key==83&&part->pattern->notes.notes[0].velocity==95);
        assert(am_tempo_has(&s.timing,480)&&ar_song_tempo_at(&s,480)==60000000u/119u);
        assert(s.controls.count==1&&s.controls.items[0].status==0xb0&&s.controls.items[0].data1==7&&s.controls.items[0].data2==80);
        puts("PASS: X11 palette pitch/velocity changes and undo/redo persisted");
    }else if(argc==3&&(!strcmp(argv[1],"--check-step-tui")||!strcmp(argv[1],"--check-step-x11"))){
        int x11=!strcmp(argv[1],"--check-step-x11");
        assert(ar_session_load(&t,&s,argv[2])&&s.count==1&&t.count==(x11?0:2));
        ArPart *p=s.parts;assert(p->pattern->notes.count==2&&p->length==(x11?1440:960));
        assert(ar_song_step_state(&s,p->id,36,16,0)==AR_STEP_ON);
        assert(p->pattern->notes.notes[0].key==(x11?83:60)&&p->pattern->notes.notes[1].velocity==(x11?90:96));
        puts("PASS: Step Editor native note readback, existing Piano Roll data retained");
    }else if(argc==3&&(!strcmp(argv[1],"--check-link-tui")||!strcmp(argv[1],"--check-link-x11")||!strcmp(argv[1],"--check-unlink-tui")||!strcmp(argv[1],"--check-unlink-x11"))){
        int x11=strstr(argv[1],"x11")!=NULL,separate=strstr(argv[1],"unlink")!=NULL;
        assert(ar_session_load(&t,&s,argv[2])&&s.count==2&&t.count==(x11?0:2));
        ArPart *a=s.parts,*b=s.parts+1;
        assert(a->length==b->length&&b->start==a->start+a->length);
        assert((a->pattern==b->pattern)==!separate);
        unsigned k=x11?38:36;
        assert(ar_song_step_state(&s,a->id,k,16,0)==AR_STEP_ON);
        assert(ar_song_step_state(&s,b->id,k,16,0)==(separate?AR_STEP_EMPTY:AR_STEP_ON));
        puts("PASS: linked/independent native pattern readback");
    }else if(argc==3&&!strcmp(argv[1],"--check-cc")){
        assert(ar_session_load(&t,&s,argv[2]));verify(&t,&s);
        assert(s.controls.count==1&&s.controls.items[0].status==0xb0&&s.controls.items[0].tick==0&&s.controls.items[0].data1==7&&s.controls.items[0].data2==100);
        puts("PASS: terminal channel CC event persisted");
    }else if(argc==3&&!strcmp(argv[1],"--check-meter")){
        assert(ar_session_load(&t,&s,argv[2]));verify(&t,&s);
        assert(s.meter.count==1&&s.meter.points[0].tick==0&&s.meter.points[0].numerator==3);
        puts("PASS: terminal meter map persisted");
    }else if(argc==3&&!strcmp(argv[1],"--check-tempo")){
        assert(ar_session_load(&t,&s,argv[2]));verify(&t,&s);
        assert(am_tempo_has(&s.timing,480)&&ar_song_tempo_at(&s,480)==60000000u/121u);
        puts("PASS: terminal tempo map persisted");
    }else if(argc==3&&!strcmp(argv[1],"--check-tools")){
        assert(ar_session_load(&t,&s,argv[2]));verify(&t,&s);
        assert(s.parts[0].pattern->notes.notes[0].key==61);
        puts("PASS: palette batch transform persisted");
    }else if(argc==3&&!strcmp(argv[1],"--check-mixer")){
        assert(ar_session_load(&t,&s,argv[2])&&t.count==2&&s.count==1);
        unsigned a=ar_track_id(AR_LANE_AUDIO,0),m=ar_track_id(AR_LANE_MIDI,0);
        assert(t.mixer.strip[a-1].gain==95&&t.mixer.strip[a-1].pan==10&&t.mixer.strip[a-1].send==5);
        assert(t.mixer.strip[m-1].gain==105&&t.mixer.strip[AR_MIX_MASTER-1].gain==95&&!t.mute&&!s.solo);
        assert(t.clips[0].len==48000&&s.parts[0].pattern->notes.count==1);
        puts("PASS: saved mixed channel gain/pan/send/mute/solo/master and original content");
    }else if(argc==3&&!strcmp(argv[1],"--check-audio")){
        assert(ar_session_load(&t,&s,argv[2])&&t.count==3&&s.count==1);
        ArClip *left=ar_clip(&t,1),*right=ar_clip(&t,3);
        assert(left&&right&&left->len==24000&&right->len==24000&&left->in==0&&right->in==24000);
        assert(left->gain==110&&left->fadein==2400&&left->start==16800&&right->start==36000);
        assert(!strcmp(left->path,right->path)&&s.parts[0].pattern->notes.count==1);
        puts("PASS: Audio Editor non-destructive split, gain, fade and move saved");
    }else if(argc==3&&!strcmp(argv[1],"--check-piano")){
        assert(ar_session_load(&t,&s,argv[2]));
        assert(t.count==2&&t.clips[0].start==12000&&s.count==2&&s.parts[0].pattern->notes.count==1);
        ArPart *p=s.parts+1;
        assert(p->track==1&&p->start==120&&p->length==1920&&p->pattern->notes.count==2);
        assert(p->pattern->notes.notes[0].start==0&&p->pattern->notes.notes[0].key==60&&p->pattern->notes.notes[0].velocity==96);
        assert(p->pattern->notes.notes[1].start==120&&p->pattern->notes.notes[1].key==62&&p->pattern->notes.notes[1].velocity==104);
        puts("PASS: saved Piano Roll notes, pitch/velocity and moved part, original audio preserved");
    }else{
        fixture(&t,&s);assert(ar_tracks_valid(&t.layout));
        unsigned a=ar_track_id(AR_LANE_AUDIO,0),m=ar_track_id(AR_LANE_MIDI,0);
        assert(a==1&&m==AR_TRACKS+1&&t.layout.order[0]==a&&t.layout.order[1]==m);
        for(unsigned i=0;i<AR_LANES;i++){ArLaneKind kind;unsigned slot;assert(ar_track_route(i+1,&kind,&slot)&&ar_track_id(kind,slot)==i+1);}
        assert(!ar_track_id(AR_LANE_AUDIO,AR_TRACKS)&&!ar_track_route(0,NULL,NULL));
        assert(ar_timeline_clone(&b,&t));
        assert(ar_track_reorder(&t.layout,m,0)&&ar_track_rename(&t.layout,m,"Lead track"));
        assert(!ar_track_reorder(&t.layout,0,1)&&!ar_track_reorder(&t.layout,m,AR_LANES)&&!ar_track_rename(&t.layout,m,"bad\nname"));
        assert(ar_record(&h,&t,&b));verify(&t,&s);
        assert(ar_history_undo(&h,&t)&&t.layout.order[0]==a&&!strcmp(t.layout.names[m-1],"MIDI 01"));
        assert(ar_history_redo(&h,&t)&&t.layout.order[0]==m&&!strcmp(t.layout.names[m-1],"Lead track"));
        assert(ar_session_save(&t,&s,"mixed.arm",0)&&ar_session_load(&u,&v,"mixed.arm"));verify(&u,&v);
        assert(!memcmp(&u.layout,&t.layout,sizeof u.layout));
        // Existing v1 sessions are read without an order block.
        ArFile *f=ar_fopen("legacy.arm","wb");assert(f&&ar_fwrite("ARDMED01",1,8,f)==8&&ar_timeline_write(&t,f)&&ar_song_write(f,&s)&&!ar_fclose(f));
        assert(ar_session_load(&u,&v,"legacy.arm")&&u.layout.order[0]==a);verify(&u,&v);
        // A malformed order block must not replace a working project.
        f=ar_fopen("bad.arm","wb");assert(f&&ar_fwrite("ARDMED02",1,8,f)==8&&ar_timeline_write(&t,f)&&ar_song_write(f,&s));
        ArTrackLayout bad=t.layout;bad.order[1]=bad.order[0];
        assert(ar_fwrite(bad.order,1,sizeof bad.order,f)==sizeof bad.order&&ar_fwrite(bad.names,1,sizeof bad.names,f)==sizeof bad.names&&!ar_fclose(f));
        assert(!ar_session_load(&u,&v,"bad.arm")&&u.layout.order[0]==a);verify(&u,&v);
        ar_history_clear(&h);
        ArSessionTarget target={&t,&s};ArSong prior;ar_song_init(&prior);
        assert(ar_timeline_clone(&b,&t));
        assert(ar_track_rename(&t.layout,a,"Audio take")&&ar_session_record_timeline(&h,&target,&b));
        assert(ar_song_clone(&prior,&s));
        uint32_t id=ar_song_add(&s,1,0,1920);
        assert(id&&ar_song_note(&s,id,(AmNote){0,120,60,96,0})&&ar_song_note(&s,id,(AmNote){120,120,60,96,0}));
        assert(ar_session_record_song(&h,&target,&prior));
        assert(ar_song_note_at(&s,id,119,60)==0&&ar_song_note_at(&s,id,120,60)==1&&ar_song_note_at(&s,id,240,60)==SIZE_MAX);
        assert(ar_song_clone(&prior,&s));
        assert(!ar_song_note_update(&s,id,1,(AmNote){60,120,60,100,0}));
        assert(!ar_song_note_update(&s,id,1,(AmNote){1800,240,60,100,0}));
        assert(ar_song_note_update(&s,id,1,(AmNote){120,240,62,104,0}));
        assert(ar_session_record_song(&h,&target,&prior));
        assert(ar_history_undo(&h,&target)&&ar_part(&s,id)->pattern->notes.notes[1].key==60);
        assert(ar_history_undo(&h,&target)&&!ar_part(&s,id));
        assert(ar_history_undo(&h,&target)&&strcmp(t.layout.names[a-1],"Audio take")!=0);
        assert(ar_history_redo(&h,&target)&&!strcmp(t.layout.names[a-1],"Audio take"));
        assert(ar_history_redo(&h,&target)&&ar_part(&s,id));
        assert(ar_history_redo(&h,&target)&&ar_part(&s,id)->pattern->notes.notes[1].key==62);
        assert(ar_song_clone(&prior,&s));
        assert(ar_song_note_remove(&s,id,0)&&ar_song_move(&s,id,1,120)&&ar_song_resize(&s,id,1440));
        assert(ar_session_record_song(&h,&target,&prior));
        assert(ar_history_undo(&h,&target)&&ar_part(&s,id)->start==0&&ar_part(&s,id)->pattern->notes.count==2);
        assert(ar_history_redo(&h,&target)&&ar_part(&s,id)->start==120&&ar_part(&s,id)->pattern->notes.count==1);
        assert(ar_song_valid(&s)&&ar_timeline_valid(&t)&&ar_session_save(&t,&s,"notes.arm",0)&&ar_session_load(&u,&v,"notes.arm"));
        assert(v.count==2&&ar_part(&v,id)->pattern->notes.notes[0].key==62&&u.count==2);
        ar_song_free(&prior);
        ar_history_clear(&h);
        assert(ar_timeline_clone(&b,&t));
        assert(!ar_clip_audio(&t,1,201,0,0,0)&&!ar_clip_audio(&t,1,100,0,48001,0)&&!ar_clip_audio(&t,2,100,0,0,0));
        assert(ar_clip_audio(&t,1,120,-20,2400,4800));
        uint32_t right=ar_split(&t,1,36000);assert(right&&ar_clip(&t,right)->in==24000&&ar_clip(&t,1)->len==24000);
        assert(ar_trim(&t,right,1200,24000)&&ar_clip(&t,right)->in==25200);
        assert(ar_session_record_timeline(&h,&target,&b));
        assert(ar_history_undo(&h,&target)&&t.count==2&&ar_clip(&t,1)->len==48000);
        assert(ar_history_redo(&h,&target)&&t.count==3&&ar_clip(&t,right)->in==25200);
        ar_history_clear(&h);
        assert(ar_timeline_clone(&b,&t)&&ar_mixer_set(&t.mixer,a,90,20,30)&&ar_session_record_timeline(&h,&target,&b));
        assert(ar_history_undo(&h,&target)&&t.mixer.strip[a-1].gain==100);
        assert(ar_history_redo(&h,&target)&&t.mixer.strip[a-1].gain==90);
        assert(ar_session_save(&t,&s,"mix-v3.arm",0)&&ar_session_load(&u,&v,"mix-v3.arm")&&u.mixer.strip[a-1].send==30);
        f=ar_fopen("old-v2.arm","wb");assert(f&&ar_fwrite("ARDMED02",1,8,f)==8&&ar_timeline_write(&t,f)&&ar_song_write(f,&s)&&ar_fwrite(t.layout.order,1,sizeof t.layout.order,f)==sizeof t.layout.order&&ar_fwrite(t.layout.names,1,sizeof t.layout.names,f)==sizeof t.layout.names&&!ar_fclose(f));
        assert(ar_session_load(&u,&v,"old-v2.arm")&&u.mixer.strip[a-1].gain==100&&u.mixer.strip[a-1].send==0);
        puts("PASS: mixer controls undo/redo, v3 persistence and v2 default migration");
        puts("PASS: audio control bounds, split/trim source alignment and unified undo");
        puts("PASS: part-local note hit, overlap and bounds guards, edit/resize/delete, chronological shared history and ARM roundtrip");
        puts("PASS: mixed stable track IDs, rename/reorder, undo/redo, routing and clip positions, v1 migration, v2 roundtrip, corrupt order isolation");
    }
    ar_history_clear(&h);ar_timeline_free(&b);ar_timeline_free(&u);ar_timeline_free(&t);ar_song_free(&s);ar_song_free(&v);return 0;
}
