#include "../../../studio-preview/media-workspace-next/media/core/session.h"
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
    assert(s->parts[0].notes.count==1&&t->mute==1&&s->solo==1);
}
int main(int argc,char **argv){
    ArTimeline t,u,b;ArSong s,v;ArHistory h;
    ar_timeline_init(&t);ar_timeline_init(&u);ar_timeline_init(&b);
    ar_song_init(&s);ar_song_init(&v);ar_history_init(&h,2*1024*1024);
    if(argc==3&&!strcmp(argv[1],"--fixture")){
        fixture(&t,&s);assert(ar_session_save(&t,&s,argv[2],0));
    }else if(argc==3&&!strcmp(argv[1],"--check")){
        assert(ar_session_load(&t,&s,argv[2]));verify(&t,&s);
        assert(t.layout.order[0]==ar_track_id(AR_LANE_MIDI,0)&&t.layout.order[1]==ar_track_id(AR_LANE_AUDIO,0));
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
        puts("PASS: mixed stable track IDs, rename/reorder, undo/redo, routing and clip positions, v1 migration, v2 roundtrip, corrupt order isolation");
    }
    ar_history_clear(&h);ar_timeline_free(&b);ar_timeline_free(&u);ar_timeline_free(&t);ar_song_free(&s);ar_song_free(&v);return 0;
}
