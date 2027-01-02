/* MIDI workspace lives in the same DAW binary as the latest audio montage.
   The shared file picker is rendered by the caller, and all disk operations
   use the canonical Studio FileIO module. */
#include "../core/session.h"
#include "../core/synth.h"
#include "../core/daw_palette.h"
#include "../../core/workspace.h"
static ArSong song;
static ArHistory mh;
static int midi_mode,midi_dirty,midi_confirm,piano,midi_playing,midi_loop,mproject_bound;
static uint32_t mpart,mcursor,mscroll,mstep=6,mroll_scroll,mclock,mplay_cursor;
static uint64_t mplay_sample;
static unsigned mtrack,track_top,pitch_top=83,mvelocity=90,mlength=1,mexport_format=1;
static size_t mnote=SIZE_MAX;
static ArNoteSelection mselection;
static unsigned step_row,step_column;
static int mdrag,mdrag_x,mdrag_y,mdrag_resize;
static char midiproject[AR_PATH]="song.ams";
#define MX 122
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
static ArWorkspace daw_midi_ws=AR_WORKSPACE_INIT(AR_WS_RIGHT,0,170,0);
static void session_cursor(int next);
#else
static ArWorkspace daw_midi_ws=AR_WORKSPACE_INIT(0,0,170,0);
#endif
static int midi_dock_width(void){return ar_ws_extent(&daw_midi_ws,AR_WS_RIGHT,660,320,148);}
#define MW (660-midi_dock_width())
static int midi_dock_start(void){return MX+MW;}
#define MTY 158
#define MTH 34
#define MROWS 9
#define PY 135
#define PRH 13
#define PROWS 24
static void prompt(int which,const char *def);
static void mcontrol_open(void);
static void mexport_prompt(unsigned format){mexport_format=format;prompt(10,format?"song.mid":"song-smf0.mid");}
static void midi_reset(void){pcm_stop();pcm_loop_reset();ar_note_selection_free(&mselection);session_synth_stale=1;ar_song_free(&song);session_synth_stale=1;ar_history_clear(&mh);mpart=mcursor=mscroll=mroll_scroll=0;mtrack=track_top=0;piano=midi_dirty=midi_playing=midi_confirm=mproject_bound=0;mnote=SIZE_MAX;mplay_sample=mplay_cursor=0;mdrag=0;}
static ArTimeView mview(int roll){ArTimeView v={0};uint32_t scale=roll?(song.ppqn/80?song.ppqn/80:1):mstep;ar_timeview_init(&v,MX,MW,scale,roll?mroll_scroll:mscroll);return v;}
static uint32_t mtime(int x,int roll){uint64_t t=ar_timeview_time(mview(roll),x);return t>UINT32_MAX?UINT32_MAX:(uint32_t)t;}
static uint32_t mgrid(void){return song.ppqn/4?song.ppqn/4:1;}
static AmMeterPos mposition(uint32_t tick){AmMeterPos p={0};ar_song_meter_at(&song,tick,&p);return p;}
static uint32_t mbar_at(uint32_t tick){AmMeterPos p=mposition(tick);return p.end>p.start?(uint32_t)(p.end-p.start):(uint32_t)song.ppqn*4;}
static uint32_t mbar_step(uint32_t tick,int dir){
    AmMeterPos p=mposition(tick);if(dir<0){if(tick==p.start&&p.start)return (uint32_t)mposition((uint32_t)p.start-1).start;return (uint32_t)p.start;}
    return p.end<=UINT32_MAX?(uint32_t)p.end:tick;
}
static uint32_t snap(uint32_t x,uint32_t g){return (uint32_t)ar_timeview_snap(x,g,0);}
static int mshot(ArSong *before){ar_song_init(before);if(!ar_song_clone(before,&song)){msg("Not enough memory.");return 0;}return 1;}
static void mdone(ArSong *before,int ok,const char *s){
    if(!ok){ar_song_free(&song);song=*before;ar_song_init(before);msg("Edit rejected (range, overlap or memory).");}
    else if(!ar_song_record(&mh,&song,before))msg("Edit rolled back: history allocation failed.");
    else{session_synth_stale=1;midi_dirty=1;midi_confirm=0;msg(s);}
    ar_song_free(before);if(!ar_part(&song,mpart)){mpart=0;piano=0;ar_note_selection_clear(&mselection);}mnote=SIZE_MAX;
}
static void mnew(void){if(midi_dirty&&midi_confirm!=1){midi_confirm=1;msg("Unsaved MIDI project. Click New again to discard, or Save.");return;}midi_reset();snprintf(midiproject,sizeof midiproject,"song.ams");msg("New MIDI arrangement.");}
static void mopen(int import){int k=import?9:7;if((midi_dirty||(import&&(song.count||song.meter.count||song.timing.count||song.controls.count)))&&midi_confirm!=k){midi_confirm=k;msg(import?"Replace MIDI arrangement? Repeat Import (Undo available). Audio retained.":"Unsaved MIDI project. Repeat action to discard, or Save.");return;}midi_confirm=0;prompt(k,import?"":"");}
static void mpart_op(int op){
    ArPart *active=ar_part(&song,mpart);
    if((op==6||op==7)&&active&&active->pattern->refs>1){msg("Make pattern independent before resizing.");return;}
    ArSong b;if(!mshot(&b))return;ArPart *p=ar_part(&song,mpart);int ok=0;
    if(op==1){uint32_t id=ar_song_add(&song,mtrack,ar_song_bar_snap(&song,mcursor,0),mbar_at(mcursor));ok=id!=0;if(ok)mpart=id;}
    else if(p){
        if(op==2||op==8){uint32_t t=p->start+p->length,id=op==8?ar_song_link_duplicate(&song,mpart,p->track,t):ar_song_duplicate(&song,mpart,p->track,t);ok=id!=0;if(ok){mpart=id;mcursor=t;}}
        else if(op==9)ok=ar_song_unlink(&song,mpart);
        else if(op==3){ok=ar_song_remove(&song,mpart);mpart=0;piano=0;}
        else if(op==4){ok=ar_song_move(&song,mpart,p->track,mbar_step(p->start,-1));}
        else if(op==5){ok=ar_song_move(&song,mpart,p->track,mbar_step(p->start,1));}
        else if(op==6){ok=p->length<=UINT32_MAX-mbar_at(p->start)&&ar_song_resize(&song,mpart,p->length+mbar_at(p->start));}
        else if(op==7){ok=p->length>mbar_at(p->start)&&ar_song_resize(&song,mpart,p->length-mbar_at(p->start));}
    }
    mdone(&b,ok,op==1?"MIDI part inserted. Double-click or choose Piano.":op==2?"Independent copy created.":op==8?"Linked copy created.":op==9?"Pattern made independent.":op==3?"Part removed.":"Part edited.");
}
static void mhistory(int redo){if(pcm_active())pcm_stop();if(redo?ar_history_redo(&mh,&song):ar_history_undo(&mh,&song)){session_synth_stale=1;midi_dirty=1;mnote=SIZE_MAX;ar_note_selection_clear(&mselection);if(!ar_part(&song,mpart)){mpart=0;piano=0;}msg(redo?"MIDI redo.":"MIDI undo.");}else msg("No history entry.");}
static void mtransport(void){if(pcm_toggle(1))return;if(midi_playing){midi_playing=0;msg("MIDI preview stopped.");return;}uint32_t end=ar_song_duration(&song);if(!end){msg("Add a MIDI part first.");return;}if(mcursor>=end)mcursor=0;mclock=(uint32_t)_ksys1(26,9);if(!ar_session_sample(&song,mcursor,&mplay_sample))return;mplay_cursor=mcursor;midi_playing=1;msg("Silent MIDI transport. Use MIDI or WAV output for audio.");}
static int madvance(void){
    if(!midi_playing)return 0;
    uint32_t now=(uint32_t)_ksys1(26,9),delta=now-mclock;if(delta<5)return 0;mclock=now;
    uint32_t end=ar_song_duration(&song),lo=0;ArPart *p=ar_part(&song,mpart);if(midi_loop&&p){lo=p->start;end=p->start+p->length;}
    uint64_t a,z;if(!end||end<=lo||!ar_session_sample(&song,lo,&a)||!ar_session_sample(&song,end,&z)||z<=a){midi_playing=0;return 1;}
    if(mcursor!=mplay_cursor&&!ar_session_sample(&song,mcursor,&mplay_sample)){midi_playing=0;return 1;}
    if(midi_loop&&mplay_sample<a)mplay_sample=a;
    uint64_t t=mplay_sample+(uint64_t)delta*480u;
    if(midi_loop&&t>=z)t=a+(t-a)%(z-a);
    else if(!midi_loop&&t>=z){t=z;midi_playing=0;}
    mplay_sample=t;mcursor=mplay_cursor=ar_session_tick(&song,t);
    if(!piano){uint64_t v=ar_timeview_reveal(mview(0),mcursor);mscroll=v>UINT32_MAX?UINT32_MAX:(uint32_t)v;}
    return 1;
}
static void mpiano(void){if(!ar_part(&song,mpart)){msg("Select a MIDI part first.");return;}piano=1;ar_note_selection_clear(&mselection);mroll_scroll=0;mnote=SIZE_MAX;midi_playing=0;msg("Piano Roll: click to add/select; Delete removes. J/L moves, +/- velocity.");}
static void msteps(void){
    if(!ar_part(&song,mpart)){msg("Select a MIDI part first.");return;}
    if(piano==2){mpiano();return;}
    piano=2;ar_note_selection_clear(&mselection);step_row=step_column=0;mnote=SIZE_MAX;midi_playing=0;
    msg("Step editor: click cells or arrows + Enter. X protects freeform notes.");
}
static void mselect_toggle(void){
    if(piano!=1&&piano!=3)return;
    ArPart *p=ar_part(&song,mpart);if(!p)return;
    if(piano==1&&!p->pattern->notes.count){msg("Insert notes first.");return;}
    ar_note_selection_clear(&mselection);mnote=SIZE_MAX;midi_playing=0;
    piano=piano==3?1:3;msg(piano==3?"Select notes: click existing notes to mark/unmark.":"Piano Roll.");
}
static void mselect_mark(size_t i){
    ArPart *p=ar_part(&song,mpart);if(!p||i==SIZE_MAX)return;
    char b[100];if(ar_note_selection_toggle(&mselection,i,p->pattern->notes.count)){
        snprintf(b,sizeof b,"%zu notes marked.",mselection.count);msg(b);
    }else msg("Cannot mark note.");
}
static void mselect_edit(int rhythm,unsigned swing,int pitch,int velocity){
    if(piano!=3||!mselection.count){msg("Mark notes first.");return;}
    ArSong b;if(!mshot(&b))return;midi_playing=0;
    int ok=rhythm?ar_song_quantize_selected(&song,mpart,mselection.items,mselection.count,mgrid(),swing):ar_song_transform_notes(&song,mpart,mselection.items,mselection.count,0,pitch,0,velocity);
    mdone(&b,ok,rhythm?(swing?"Marked notes swung (one Undo).":"Marked notes quantized (one Undo)."):"Marked notes updated (one Undo).");
}
static void mstep_toggle(void){
    ArSong b;if(!mshot(&b))return;midi_playing=0;
    int ok=ar_song_step_toggle(&song,mpart,ar_daw_drums()[step_row].key,AR_DAW_STEP_COLUMNS,step_column,mvelocity);
    mdone(&b,ok,"Step toggled (Undo available).");
}
static void mstep_draw(void){
    char b[100];ArPart *p=ar_part(&song,mpart);if(!p)return;
    button(12,101,72,"Arrange",0);button(88,101,74,"Piano",0);button(166,101,64,"Vel-",0);button(234,101,64,"Vel+",0);
    txt(12,136,INK,"STEP EDITOR | 16 cells across selected part");
    int cw=MW/AR_DAW_STEP_COLUMNS;
    for(unsigned x=0;x<AR_DAW_STEP_COLUMNS;x++){
        snprintf(b,sizeof b,"%u",x+1);text(MX+(int)x*cw+3,154,MUTED,b,2);
    }
    for(unsigned r=0;r<AR_DAW_STEP_ROWS;r++){
        int y=174+(int)r*29;snprintf(b,sizeof b,"%s %u",ar_daw_drums()[r].label,ar_daw_drums()[r].key);
        rect(12,y,106,26,r==step_row?0xD5E6E4:PANEL);txt(16,y+6,INK,b);
        for(unsigned c=0;c<AR_DAW_STEP_COLUMNS;c++){
            int state=ar_song_step_state(&song,mpart,ar_daw_drums()[r].key,AR_DAW_STEP_COLUMNS,c);
            int x=MX+(int)c*cw;unsigned color=state==AR_STEP_ON?ACCENT:state==AR_STEP_OCCUPIED?WARNING:state==AR_STEP_INVALID?EDGE:(c/4%2?0xE4EBED:WHITE);
            rect(x+1,y,cw-2,26,color);
            if(state==AR_STEP_OCCUPIED)txt(x+4,y+5,INK,"X");
            if(r==step_row&&c==step_column){rect(x,y,cw,2,0xE8A94A);rect(x,y+24,cw,2,0xE8A94A);}
        }
    }
    snprintf(b,sizeof b,"Part %u | CH%u | row %u, step %u | velocity %u",p->id,p->track+1,step_row+1,step_column+1,mvelocity);txt(12,425,INK,b);
    txt(12,447,MUTED,"GM drum note labels; MIDI output, not a sampled drum kit.");
    txt(12,467,MUTED,"Colored = step; X = freeform note (protected). Enter toggles.");
}
static unsigned midi_tools_flags(void){
    const ArPart *p=ar_part(&song,mpart);
    unsigned flags=AR_DAW_MIDI_LANE;
    if(p){flags|=AR_DAW_HAS_PART|AR_DAW_CAN_EDIT;if(p->pattern->refs>1)flags|=AR_DAW_LINKED;}
    if(p&&p->pattern->notes.count)flags|=AR_DAW_HAS_NOTES;
    if(piano==3&&mselection.count)flags|=AR_DAW_HAS_SELECTION;
    if(mh.cursor)flags|=AR_DAW_CAN_UNDO;
    if(mh.cursor<mh.count)flags|=AR_DAW_CAN_REDO;
    if(ar_song_duration(&song)||midi_playing||(pcm_supported()&&ar_duration(&tl)))flags|=AR_DAW_CAN_PLAY;
    if(am_tempo_has(&song.timing,mcursor))flags|=AR_DAW_TEMPO_POINT;
    if(am_meter_has(&song.meter,(uint32_t)mposition(mcursor).start))flags|=AR_DAW_METER_POINT;
    return flags;
}
static int midi_tool_visible(ArDawAction id){
    if(id==AR_DAW_IMPORT)return 0;
#if !defined(AR_MEDIA_MENUS) || !AR_UNIFIED
    if(id==AR_DAW_MIXER)return 0;
#endif
    return 1;
}
static void midi_tools_draw(void){
    int w=midi_dock_width(),x=midi_dock_start();
    button(628,69,43,"CC",0);button(675,69,112,w?"Hide tools":"DAW tools",w!=0);
    if(!w)return;
    rect(x,133,w+5,391,PANEL);rect(x,133,1,391,EDGE);
    txt(x+7,137,INK,piano==3?"MARKED NOTES":piano==2?"STEP TOOLS":piano?"NOTE TOOLS":"PART TOOLS");
    size_t n;const ArDawTool *tools=ar_daw_tools(piano,&n);
    unsigned flags=midi_tools_flags();int y=157;
    for(size_t i=0;i<n;i++){
        const ArDawTool *t=tools+i;if(!midi_tool_visible(t->id))continue;
        int h=piano?23:(t->id==AR_DAW_LINK_COPY||t->id==AR_DAW_UNLINK?16:20);
        if(ar_daw_tool_enabled(t,flags))ar_tool_button(rect,text,x+7,y,w-12,h,t->label,ar_tool_name(t->label),0);
        else{rect(x+7,y,w-12,h,0xE4EBED);text(x+13,y+3,0x929EA4,t->label,20);}
        y+=h+(piano?5:2);
    }
}
static void mdraw(void){
    char b[140];button(12,37,54,"Audio",0);button(70,37,43,"New",0);button(117,37,48,"Open",0);button(169,37,48,"Save",0);button(221,37,64,"MIDI in",0);button(289,37,70,"MIDI out",1);button(363,37,68,"WAV out",1);button(435,37,52,"Undo",0);button(491,37,52,"Redo",0);button(547,37,62,midi_playing?"Stop":"Play",midi_playing);button(613,37,54,"Loop",midi_loop);button(671,37,56,"BPM-",0);button(731,37,56,"BPM+",0);
    rect(12,67,775,27,PANEL);AmMeterPos mp=mposition(mcursor);snprintf(b,sizeof b,"MIDI | %u BPM | %u/%u | bar %llu beat %u | %zu parts | %s",60000000u/ar_song_tempo_at(&song,mcursor),mp.numerator,1u<<mp.denominator_power,(unsigned long long)mp.bar+1,mp.beat+1,song.count,midi_playing?(pcm_supported()?"ALSA PCM":"Silent preview"):"Stopped");txt(19,74,INK,b);
    if(!piano){
        button(12,101,72,"Add part",1);button(88,101,70,"Piano",1);button(162,101,70,"Copy",0);button(236,101,65,"Delete",0);button(305,101,52,"Left",0);button(361,101,52,"Right",0);button(417,101,55,"Len-",0);button(476,101,55,"Len+",0);button(535,101,67,"Track-",0);button(606,101,67,"Track+",0);button(677,101,52,"Zoom-",0);button(733,101,54,"Zoom+",0);
        rect(12,133,775,24,PANEL);txt(19,138,MUTED,"CHANNELS");
        ArTimeView v=mview(0);AmMeterPos pos=mposition((uint32_t)v.origin);uint64_t start=pos.start<v.origin?pos.end:pos.start;
        for(uint64_t t=start;t<=UINT32_MAX&&t<v.origin+ar_timeview_span(v);){pos=mposition((uint32_t)t);int x=ar_timeview_pixel(v,t);rect(x,148,1,8,EDGE);snprintf(b,sizeof b,"%llu",(unsigned long long)(pos.bar+1));if(x<MX+MW-32)txt(x+2,137,MUTED,b);if(pos.end<=t)break;t=pos.end;}
        uint64_t la,lz;if(pcm_loop_range(&la,&lz)){
            uint64_t tick[2]={ar_session_tick(&song,la),ar_session_tick(&song,lz)};
            for(unsigned i=0;i<2;i++)if(tick[i]>=v.origin&&tick[i]<v.origin+ar_timeview_span(v)){int x=ar_timeview_pixel(v,tick[i]);rect(x,133,2,24,WARNING);txt(x+3,138,WARNING,i?"B":"A");}
        }
        for(size_t i=0;i<song.timing.count;i++){uint32_t t=song.timing.points[i].tick;if(t>=v.origin&&t<v.origin+ar_timeview_span(v)){int x=ar_timeview_pixel(v,t);rect(x,133,2,15,WARNING);}}
        for(unsigned rr=0;rr<MROWS;rr++){unsigned tr=track_top+rr;if(tr>=AR_MIDI_TRACKS)break;int y=MTY+(int)rr*MTH;rect(12,y,775,MTH-1,tr==mtrack?0xD5E6E4:(rr&1?0xE4EBED:WHITE));snprintf(b,sizeof b,"CH%02u",tr+1);txt(19,y+9,INK,b);button(54,y+5,30,"M",!!(song.mute&(1u<<tr)));button(88,y+5,30,"S",!!(song.solo&(1u<<tr)));}
        for(size_t i=0;i<song.count;i++){ArPart *p=song.parts+i;if(p->track<track_top||p->track>=track_top+MROWS||(uint64_t)p->start+p->length<=v.origin||p->start>=v.origin+ar_timeview_span(v))continue;
            int x=ar_timeview_pixel(v,p->start),z=ar_timeview_pixel(v,(uint64_t)p->start+p->length),y=MTY+(int)(p->track-track_top)*MTH+3;if(x<MX)x=MX;if(z<=x)z=x+1;unsigned color=(p->track%2)?0x3B629A:AUDIO;rect(x,y,z-x,MTH-7,color);
            if(p->id==mpart){rect(x,y,z-x,2,0xF1C974);rect(x,y+MTH-9,z-x,2,0xF1C974);}snprintf(b,sizeof b,"%s %u (%zu)",p->pattern->refs>1?"Link":"Part",p->id,p->pattern->notes.count);if(z-x>12)text(x+3,y+5,WHITE,b,(size_t)(z-x-4)/8);
        }
        int x=ar_timeview_pixel(v,mcursor);if(x>=MX&&x<MX+MW)rect(x,133,2,MROWS*MTH+25,WARNING);
        ArPart *p=ar_part(&song,mpart);if(p){snprintf(b,sizeof b,"Part %u | Pattern %u x%zu | CH%u | %u ticks | %zu notes",p->id,p->pattern->id,p->pattern->refs,p->track+1,p->length,p->pattern->notes.count);txt(12,481,INK,b);}
        txt(12,503,MUTED,"Click timeline, Add part, double-click part -> Piano Roll; arrows move cursor/track.");
    }else if(piano==2){
        if(!ar_part(&song,mpart)){piano=0;return;}mstep_draw();
    }else{
        ArPart *p=ar_part(&song,mpart);if(!p){piano=0;return;}
        if(piano==3){
            button(12,101,72,"Arrange",0);button(88,101,74,"Done",1);button(166,101,73,"Quantize",0);button(243,101,61,"Swing",0);button(308,101,61,"Vel-",0);button(373,101,59,"Vel+",0);button(436,101,66,"View-",0);button(506,101,66,"View+",0);button(576,101,64,"Earlier",0);button(644,101,64,"Later",0);button(712,101,75,"Clear",0);
        }else{
        button(12,101,72,"Arrange",0);button(88,101,74,"Quantize",1);button(166,101,73,"Length",0);button(243,101,61,"Vel-",0);button(308,101,61,"Vel+",0);button(373,101,59,"Delete",0);button(436,101,66,"Pitch-",0);button(506,101,66,"Pitch+",0);button(576,101,64,"Earlier",0);button(644,101,64,"Later",0);button(712,101,75,"Steps",0);}
        ArTimeView v=mview(1);uint32_t grid=mgrid();
        for(unsigned r=0;r<PROWS;r++){unsigned key=pitch_top-r;int y=PY+(int)r*PRH;unsigned k=key%12;int black=k==1||k==3||k==6||k==8||k==10;rect(12,y,106,PRH-1,black?INK:PANEL);snprintf(b,sizeof b,"%u",key);txt(21,y,black?WHITE:INK,b);rect(MX,y,MW,PRH-1,black?0xE4EBED:WHITE);}
        uint64_t start=v.origin/grid*grid;if(start<v.origin)start+=grid;
        for(uint64_t t=start;t<v.origin+ar_timeview_span(v);t+=grid){int x=ar_timeview_pixel(v,t);rect(x,PY,1,PROWS*PRH,t%song.ppqn?EDGE:MUTED);if(t>=p->length){rect(x,PY,MX+MW-x,PROWS*PRH,0xAAB7BD);break;}}
        for(size_t i=0;i<p->pattern->notes.count;i++){AmNote n=p->pattern->notes.notes[i];if(n.key>pitch_top||n.key<pitch_top-PROWS+1||n.start+n.length<=v.origin||n.start>=v.origin+ar_timeview_span(v))continue;int x=ar_timeview_pixel(v,n.start),z=ar_timeview_pixel(v,(uint64_t)n.start+n.length);if(x<MX)x=MX;if(z<=x)z=x+2;int y=PY+(int)(pitch_top-n.key)*PRH+1;rect(x,y,z-x,PRH-2,(piano==3?ar_note_selection_has(&mselection,i):i==mnote)?0xE8A94A:ACCENT);}
        rect(12,454,770,43,PANEL);txt(18,459,MUTED,"VELOCITY");
        for(size_t i=0;i<p->pattern->notes.count;i++){AmNote n=p->pattern->notes.notes[i];if(n.start<v.origin||n.start>=v.origin+ar_timeview_span(v))continue;int x=ar_timeview_pixel(v,n.start),h=n.velocity*30/127;rect(x,493-h,3,h,(piano==3?ar_note_selection_has(&mselection,i):i==mnote)?0xE8A94A:ACCENT);}
        if(piano==3)snprintf(b,sizeof b,"Part %u | %zu notes marked | Swing +25%% of odd subdivisions",p->id,mselection.count);else snprintf(b,sizeof b,"Part %u | CH%u | note length %u grid | new velocity %u",p->id,p->track+1,mlength,mvelocity);txt(12,503,INK,b);
    }
    midi_tools_draw();
    rect(12,526,775,1,EDGE);text(14,534,midi_confirm?WARNING:MUTED,status,86);if(midi_dirty)txt(713,534,WARNING,"Modified");
}
static int mnote_edit(int op){
    if(piano==3){if(op==1)mselect_edit(1,0,0,0);else if(op==3||op==4)mselect_edit(0,0,0,op==3?5:-5);return 1;}
    ArPart *p=ar_part(&song,mpart);if(!p)return 0;ArSong b;if(!mshot(&b))return 0;int ok=0;size_t selected=mnote;
    if(op==1)ok=ar_song_quantize(&song,mpart,mgrid());
    else if(mnote<p->pattern->notes.count){
        AmNote n=p->pattern->notes.notes[mnote];uint32_t grid=mgrid();
        if(op==2)ok=am_midi_remove(&p->pattern->notes,mnote);
        else{
            if(op==3){if(n.velocity<122)n.velocity+=5;else n.velocity=127;}
            if(op==4){if(n.velocity>5)n.velocity-=5;else n.velocity=1;}
            if(op==5&&n.start>=grid)n.start-=grid;
            if(op==6&&n.start<=UINT32_MAX-grid)n.start+=grid;
            if(op==7&&n.key<127)n.key++;
            if(op==8&&n.key>0)n.key--;
            if(op==9&&n.length<=UINT32_MAX-grid)n.length+=grid;
            if(op==10&&n.length>grid)n.length-=grid;
            if(n.start<p->length&&n.length<=p->length-n.start){am_midi_remove(&p->pattern->notes,mnote);ok=ar_song_note(&song,mpart,n);if(ok)selected=p->pattern->notes.count-1;}
        }
    }
    mdone(&b,ok,op==1?"Part quantized.":op==2?"Note removed.":"Note edited.");
    if(ok&&op!=1&&op!=2)mnote=selected;
    return 1;
}
static void midi_transform_part(int pitch,int velocity){
    ArSong b;if(!mshot(&b))return;
    int ok=ar_song_transform_notes(&song,mpart,NULL,0,0,pitch,0,velocity);
    mdone(&b,ok,"All notes in part updated (one Undo).");
}
static void midi_tempo_edit(int delta,int remove){
    if(pcm_active())pcm_stop();ArSong b;if(!mshot(&b))return;midi_playing=0;
    int ok=remove?ar_song_tempo_remove(&song,mcursor):ar_song_tempo_adjust(&song,mcursor,delta);
    mdone(&b,ok,remove?"Tempo point removed.":"Tempo at playhead updated (Undo available).");
}
static void midi_meter_edit(int remove){
    if(pcm_active())pcm_stop();ArSong b;if(!mshot(&b))return;midi_playing=0;uint32_t at=(uint32_t)mposition(mcursor).start;
    int ok=remove?ar_song_meter_remove(&song,at):ar_song_meter_cycle(&song,mcursor);
    mdone(&b,ok,remove?"Meter point removed.":"Time signature changed at bar start (Undo available).");
}
static void midi_tool_action(ArDawAction id){
    switch(id){
    case AR_DAW_ADD:mpart_op(1);break;
    case AR_DAW_EDIT:mpiano();break;
    case AR_DAW_DUP:mpart_op(2);break;
    case AR_DAW_LINK_COPY:mpart_op(8);break;
    case AR_DAW_UNLINK:mpart_op(9);break;
    case AR_DAW_DELETE:mpart_op(3);break;
    case AR_DAW_ARRANGE:piano=0;ar_note_selection_clear(&mselection);break;
    case AR_DAW_MULTI_SELECT:mselect_toggle();break;
    case AR_DAW_CLEAR_SELECTION:ar_note_selection_clear(&mselection);msg("Selection cleared.");break;
    case AR_DAW_SEL_QUANTIZE:mselect_edit(1,0,0,0);break;
    case AR_DAW_SEL_SWING:mselect_edit(1,25,0,0);break;
    case AR_DAW_SEL_VEL_UP:mselect_edit(0,0,0,5);break;
    case AR_DAW_SEL_VEL_DOWN:mselect_edit(0,0,0,-5);break;
    case AR_DAW_SEL_PITCH_UP:mselect_edit(0,0,1,0);break;
    case AR_DAW_SEL_PITCH_DOWN:mselect_edit(0,0,-1,0);break;
    case AR_DAW_STEPS:msteps();break;
    case AR_DAW_QUANTIZE:mnote_edit(1);break;
    case AR_DAW_PITCH_UP:midi_transform_part(1,0);break;
    case AR_DAW_PITCH_DOWN:midi_transform_part(-1,0);break;
    case AR_DAW_VEL_UP:midi_transform_part(0,5);break;
    case AR_DAW_VEL_DOWN:midi_transform_part(0,-5);break;
    case AR_DAW_UNDO:mhistory(0);break;
    case AR_DAW_REDO:mhistory(1);break;
    case AR_DAW_PLAY:mtransport();break;
    case AR_DAW_TEMPO_UP:midi_tempo_edit(1,0);break;
    case AR_DAW_TEMPO_DOWN:midi_tempo_edit(-1,0);break;
    case AR_DAW_TEMPO_REMOVE:midi_tempo_edit(0,1);break;
    case AR_DAW_METER_CYCLE:midi_meter_edit(0);break;
    case AR_DAW_METER_REMOVE:midi_meter_edit(1);break;
    case AR_DAW_ZOOM_IN:if(mstep>1)mstep/=2;break;
    case AR_DAW_ZOOM_OUT:if(mstep<96)mstep*=2;break;
#if defined(AR_MEDIA_MENUS) && AR_UNIFIED
    case AR_DAW_MIXER:session_cursor(4);break;
#endif
    default:break;
    }
}
static int midi_tools_click(int x,int y){
    if(x>=628&&x<671&&y>=69&&y<92){mcontrol_open();return 1;}
    if(x>=675&&x<787&&y>=69&&y<92){ar_ws_toggle(&daw_midi_ws,AR_WS_RIGHT);return 1;}
    int w=midi_dock_width(),left=midi_dock_start();
    if(!w||x<left||x>=787||y<133||y>=524)return 0;
    size_t n;const ArDawTool *tools=ar_daw_tools(piano,&n);
    int top=157;unsigned flags=midi_tools_flags();
    for(size_t i=0;i<n;i++){
        const ArDawTool *t=tools+i;if(!midi_tool_visible(t->id))continue;
        int h=piano?23:(t->id==AR_DAW_LINK_COPY||t->id==AR_DAW_UNLINK?16:20);
        if(x>=left+7&&x<left+w-5&&y>=top&&y<top+h&&ar_daw_tool_enabled(t,flags)){
            midi_tool_action(t->id);break;
        }
        top+=h+(piano?5:2);
    }
    return 1;
}
static int mmouse(int x,int y,int press,int release,int left,int dbl){
    if(mdrag&&release){
        int kind=mdrag;mdrag=0;ArPart *p=ar_part(&song,mpart);
        if(!p||((x-mdrag_x<3&&mdrag_x-x<3)&&(y-mdrag_y<3&&mdrag_y-y<3)))return 1;
        ArSong b;if(!mshot(&b))return 1;int ok=0;
        if(kind==1&&x>=MX&&x<MX+MW&&y>=MTY&&y<MTY+MROWS*MTH){
            unsigned tr=track_top+(unsigned)(y-MTY)/MTH;
            int64_t delta=(int64_t)(x-mdrag_x)*mstep;
            if(mdrag_resize){int64_t length=(int64_t)p->length+delta;if(length>0&&length<=UINT32_MAX){uint64_t len=ar_timeview_snap((uint64_t)length,mbar_at(p->start),1);if(len&&len<=UINT32_MAX)ok=ar_song_resize(&song,mpart,(uint32_t)len);}}
            else {int64_t t=(int64_t)p->start+delta;if(t<0)t=0;if(t<=UINT32_MAX){uint64_t z=ar_song_bar_snap(&song,(uint32_t)t,1);if(z<=UINT32_MAX)ok=ar_song_move(&song,mpart,tr,(uint32_t)z);}}
        }else if(kind==2&&mnote<p->pattern->notes.count&&x>=MX&&x<MX+MW&&y>=PY&&y<PY+PROWS*PRH){
            AmNote n=p->pattern->notes.notes[mnote];int64_t delta=(int64_t)(x-mdrag_x)*mview(1).units_per_pixel;
            if(mdrag_resize){int64_t len=(int64_t)n.length+delta;if(len>0&&len<=UINT32_MAX){uint64_t z=ar_timeview_snap((uint64_t)len,mgrid(),1);n.length=(z&&z<=UINT32_MAX)?(uint32_t)z:0;}else n.length=0;}
            else{int64_t t=(int64_t)n.start+delta;if(t<0)t=0;uint64_t z=ar_timeview_snap((uint64_t)t,mgrid(),1);n.start=z<=UINT32_MAX?(uint32_t)z:UINT32_MAX;n.key=(uint8_t)(pitch_top-(unsigned)(y-PY)/PRH);}
            if(n.length&&n.start<p->length&&n.length<=p->length-n.start){am_midi_remove(&p->pattern->notes,mnote);ok=ar_song_note(&song,mpart,n);}
        }
        mdone(&b,ok,kind==1?"Part adjusted.":"Note adjusted.");return 1;
    }
    if(!press)return 0;
    if(midi_tools_click(x,y))return 1;
    confirm=0;
    if(y>=37&&y<60){
        if(x>=12&&x<66){midi_playing=0;midi_mode=0;msg("Audio montage. MIDI arrangement remains in memory.");}
        else if(x>=70&&x<113)mnew();
        else if(x>=117&&x<165)mopen(0);else if(x>=169&&x<217)prompt(8,midiproject);
        else if(x>=221&&x<285)mopen(1);else if(x>=289&&x<359)mexport_prompt(1);else if(x>=363&&x<431)prompt(11,"song.wav");
        else if(x>=435&&x<487)mhistory(0);else if(x>=491&&x<543)mhistory(1);else if(x>=547&&x<609)mtransport();else if(x>=613&&x<667)pcm_loop_command(PCM_LOOP_MIDI_TOGGLE);
        else if(x>=671&&x<787)midi_tempo_edit(x<727?-1:1,0);
        return 1;
    }
    midi_confirm=0;
    if(!piano){
        if(y>=101&&y<124){if(x<84)mpart_op(1);else if(x<158)mpiano();else if(x<232)mpart_op(2);else if(x<301)mpart_op(3);else if(x<357)mpart_op(4);else if(x<413)mpart_op(5);else if(x<472)mpart_op(7);else if(x<531)mpart_op(6);else if(x<602&&track_top)track_top--;else if(x<673&&track_top+MROWS<AR_MIDI_TRACKS)track_top++;else if(x<729&&mstep<96)mstep*=2;else if(x<787&&mstep>1)mstep/=2;return 1;}
        if(y>=133&&y<158&&x>=MX&&x<MX+MW){if(pcm_active())pcm_stop();mcursor=mtime(x,0);return 1;}
        if(y>=MTY&&y<MTY+MROWS*MTH){unsigned tr=track_top+(unsigned)(y-MTY)/MTH;if(tr>=AR_MIDI_TRACKS)return 1;mtrack=tr;
            if(x>=54&&x<118){ArSong b;if(mshot(&b)){if(x<87)song.mute^=1u<<tr;else song.solo^=1u<<tr;mdone(&b,1,"Track routing updated.");}return 1;}
            if(x>=MX&&x<MX+MW){if(pcm_active())pcm_stop();mcursor=mtime(x,0);mpart=0;for(size_t i=0;i<song.count;i++){ArPart *p=song.parts+i;if(p->track==tr&&mcursor>=p->start&&mcursor-p->start<p->length){mpart=p->id;if(dbl)mpiano();else if(left){mdrag=1;mdrag_x=x;mdrag_y=y;int edge=ar_timeview_pixel(mview(0),(uint64_t)p->start+p->length);mdrag_resize=edge-x>=0&&edge-x<=6;}break;}}return 1;}
        }
    }else if(piano==2){
        if(y>=101&&y<124){
            if(x>=12&&x<84)piano=0;else if(x>=88&&x<162)mpiano();
            else if(x>=166&&x<230&&mvelocity>5)mvelocity-=5;
            else if(x>=234&&x<298&&mvelocity<122)mvelocity+=5;
            return 1;
        }
        int cw=MW/AR_DAW_STEP_COLUMNS;
        if(left&&x>=MX&&x<MX+cw*AR_DAW_STEP_COLUMNS&&y>=174&&y<174+AR_DAW_STEP_ROWS*29){
            step_column=(unsigned)(x-MX)/cw;step_row=(unsigned)(y-174)/29;mstep_toggle();return 1;
        }
    }else if(piano==3){
        if(y>=101&&y<124){
            if(x<84){piano=0;ar_note_selection_clear(&mselection);}else if(x<162)mselect_toggle();
            else if(x<239)mselect_edit(1,0,0,0);else if(x<304)mselect_edit(1,25,0,0);
            else if(x<369)mselect_edit(0,0,0,-5);else if(x<432)mselect_edit(0,0,0,5);
            else if(x<502&&pitch_top>=35)pitch_top-=12;else if(x<572&&pitch_top<=115)pitch_top+=12;
            else if(x<640&&mroll_scroll>=song.ppqn)mroll_scroll-=song.ppqn;
            else if(x<708&&mroll_scroll<=UINT32_MAX-song.ppqn)mroll_scroll+=song.ppqn;
            else if(x>=712){ar_note_selection_clear(&mselection);msg("Selection cleared.");}return 1;
        }
        if(left&&x>=MX&&x<MX+MW&&y>=PY&&y<PY+PROWS*PRH){
            size_t i=ar_song_note_at(&song,mpart,mtime(x,1),pitch_top-(unsigned)(y-PY)/PRH);if(i!=SIZE_MAX)mselect_mark(i);return 1;
        }
    }else {
        if(y>=101&&y<124){if(x>=712&&x<787){msteps();return 1;}if(x<84)piano=0;else if(x<162)mnote_edit(1);else if(x<239)mlength=mlength%4+1;else if(x<304){if(mnote!=SIZE_MAX)mnote_edit(4);else if(mvelocity>5)mvelocity-=5;}else if(x<369){if(mnote!=SIZE_MAX)mnote_edit(3);else if(mvelocity<122)mvelocity+=5;}else if(x<432)mnote_edit(2);else if(x<502&&pitch_top>=35)pitch_top-=12;else if(x<572&&pitch_top<=115)pitch_top+=12;else if(x<640){if(mnote!=SIZE_MAX)mnote_edit(5);else if(mroll_scroll>=song.ppqn)mroll_scroll-=song.ppqn;}else if(x<708){if(mnote!=SIZE_MAX)mnote_edit(6);else if(mroll_scroll<=UINT32_MAX-song.ppqn)mroll_scroll+=song.ppqn;}return 1;}
        if(x>=MX&&x<MX+MW&&y>=PY&&y<PY+PROWS*PRH){ArPart *p=ar_part(&song,mpart);if(!p)return 1;uint32_t raw=mtime(x,1),t=snap(raw,mgrid());unsigned key=pitch_top-(unsigned)(y-PY)/PRH;mnote=SIZE_MAX;
            for(size_t i=0;i<p->pattern->notes.count;i++){AmNote n=p->pattern->notes.notes[i];if(n.key==key&&raw>=n.start&&raw-n.start<n.length){mnote=i;if(dbl)mnote_edit(2);else{msg("Note selected. Drag body or right edge to edit.");if(left){mdrag=2;mdrag_x=x;mdrag_y=y;int edge=ar_timeview_pixel(mview(1),(uint64_t)n.start+n.length);mdrag_resize=edge-x>=0&&edge-x<=4;}}return 1;}}
            if(t>=p->length){msg("Outside part. Enlarge part in arrangement.");return 1;}uint32_t len=mlength*mgrid();if(len>p->length-t)len=p->length-t;
            ArSong b;if(mshot(&b)){size_t i=p->pattern->notes.count;int ok=ar_song_note(&song,mpart,(AmNote){t,len,(uint8_t)key,(uint8_t)mvelocity,0});mdone(&b,ok,"Note inserted.");if(ok)mnote=i;}return 1;
        }
    }
    return 0;
}
static int mkey(unsigned long k){
    if(k&255)return 0;confirm=0;unsigned ch=(k>>8)&255,scan=(k>>16)&255;
    if(scan==1){midi_confirm=0;pcm_stop();if(piano==3){mselect_toggle();return 1;}if(piano)piano=0;return 1;}
    if(piano==2&&scan==28){mstep_toggle();return 1;}
    if(ch==' '){mtransport();return 1;}if(scan==65){mhistory(0);return 1;}if(scan==66){mhistory(1);return 1;}
    if(piano==2){
        if(scan==75&&step_column)step_column--;else if(scan==77&&step_column+1<AR_DAW_STEP_COLUMNS)step_column++;
        else if(scan==72&&step_row)step_row--;else if(scan==80&&step_row+1<AR_DAW_STEP_ROWS)step_row++;
        else if(ch=='d')mpiano();else return 0;return 1;
    }
    if(piano==3){
        if(ch=='s')mselect_toggle();else if(ch=='q')mselect_edit(1,0,0,0);else if(ch=='w')mselect_edit(1,25,0,0);
        else if(ch=='+')mselect_edit(0,0,0,5);else if(ch=='-')mselect_edit(0,0,0,-5);
        else return 0;return 1;
    }
    if(piano){if(ch=='s'){mselect_toggle();return 1;}if(ch=='d'){msteps();return 1;}if(scan==83)return mnote_edit(2);if(scan==75)return mnote_edit(5);if(scan==77)return mnote_edit(6);if(scan==72)return mnote_edit(7);if(scan==80)return mnote_edit(8);if(ch=='+')return mnote_edit(9);if(ch=='-')return mnote_edit(10);}
    else{if(scan==28){mpiano();return 1;}if(scan==83){mpart_op(3);return 1;}if(ch=='c'){mpart_op(2);return 1;}if(ch=='l'){mpart_op(8);return 1;}if(ch=='u'){mpart_op(9);return 1;}if(ch=='n'){mpart_op(1);return 1;}
        if(scan==75)mcursor=mbar_step(mcursor,-1);else if(scan==77)mcursor=mbar_step(mcursor,1);else if(scan==72&&mtrack)mtrack--;else if(scan==80&&mtrack+1<AR_MIDI_TRACKS)mtrack++;else return 0;
        if(mtrack<track_top)track_top=mtrack;if(mtrack>=track_top+MROWS)track_top=mtrack-MROWS+1;mscroll=(uint32_t)ar_timeview_reveal(mview(0),mcursor);return 1;}
    return 0;
}
static void mcontrol_open(void){
    pcm_stop();mdrag=0;modal=16;snprintf(input,sizeof input,"CC 7 100");msg("Enter a MIDI control event at playhead; F2 clears.");
}
static void mcontrol_draw(void){
    rect(50,90,700,410,INK);rect(52,92,696,406,WHITE);rect(52,92,696,25,PANEL);
    char b[150];snprintf(b,sizeof b,"MIDI CONTROL EVENTS | CH%02u | Tick %u",mtrack+1,mcursor);txt(63,96,INK,b);
    txt(62,127,MUTED,"CC 7 100 = volume | CC 10 64 = pan | CC 11 127 = expression");
    txt(62,149,MUTED,"PC 5 = program (MIDI export) | BEND 8192 = centre");
    txt(62,171,MUTED,"DEL CC 7 | DEL PC | DEL BEND = remove at playhead");
    txt(62,198,INK,"Events at selected channel/playhead:");
    int y=218;size_t total=0;for(size_t i=0;i<song.controls.count;i++){
        AmControl e=song.controls.items[i];if(e.tick!=mcursor||(e.status&15)!=mtrack)continue;total++;
        if(y>=350)continue;unsigned k=e.status&0xf0;
        if(k==0xb0)snprintf(b,sizeof b,"CC %u %u",e.data1,e.data2);
        else if(k==0xc0)snprintf(b,sizeof b,"PC %u",e.data1);
        else snprintf(b,sizeof b,"BEND %u",(unsigned)e.data1+(unsigned)e.data2*128);
        txt(65,y,INK,b);y+=20;
    }
    snprintf(b,sizeof b,"%zu events here | %zu in song",total,song.controls.count);txt(62,359,MUTED,b);
    rect(62,383,676,30,PANEL);text(70,389,INK,input,82);
    button(62,442,110,"Apply",1);button(178,442,100,"Cancel",0);
    text(66,476,WARNING,status,83);
}
static void mcontrol_apply(void){
    ArSong b;if(!mshot(&b))return;
    if(!ar_song_control_text(&song,mtrack,mcursor,input)){ar_song_free(&b);msg("Invalid event or nothing to delete.");return;}
    if(!ar_song_record(&mh,&song,&b)){ar_song_free(&b);msg("Control edit rolled back.");return;}
    ar_song_free(&b);midi_dirty=1;session_synth_stale=1;modal=0;msg("MIDI control updated (Undo available).");
}
static int mfile(int action,const char *path){
    if(action==7||action==9){
        if(action==7){if(!ar_song_load(&song,path)){msg(ar_io_error());return 0;}ar_history_clear(&mh);}
        else {ArSong before;if(!mshot(&before))return 0;if(!ar_song_import_midi(&song,path)){ar_song_free(&before);msg("Unsupported MIDI: SMF0/1 notes, tempo, meter, CC/PC/bend; no ambiguous overlaps.");return 0;}if(!ar_song_record(&mh,&song,&before)){ar_song_free(&before);msg("Import rolled back: history allocation failed.");return 0;}ar_song_free(&before);}
        session_synth_stale=1;pcm_loop_reset();ar_note_selection_clear(&mselection);mpart=mcursor=mscroll=mroll_scroll=0;mtrack=track_top=0;piano=midi_playing=midi_confirm=0;mnote=SIZE_MAX;midi_dirty=action==9;
        mproject_bound=action==7;if(action==7)snprintf(midiproject,sizeof midiproject,"%s",path);else snprintf(midiproject,sizeof midiproject,"song.ams");msg("MIDI arrangement loaded.");return 1;
    }
    if(action==8){int exists=ar_fs_exists(path);if(exists&&(!mproject_bound||strcmp(path,midiproject))&&strcmp(path,approved)){snprintf(approved,sizeof approved,"%s",path);msg("File exists. Click Save again to replace with backup.");return 0;}
        if(!ar_song_save(&song,path,exists)){msg(ar_io_error());return 0;}snprintf(midiproject,sizeof midiproject,"%s",path);midi_dirty=0;midi_confirm=0;mproject_bound=1;msg("MIDI project saved.");return 1;}
    AmMidi m;am_midi_init(&m);int ok=ar_song_flatten(&m,&song);
    if(ok&&action==10)ok=am_midi_save_format(&m,path,mexport_format);
    else if(ok&&action==11)ok=m.count&&am_midi_render_wav(&m,path,AR_RATE);
    am_midi_free(&m);msg(ok?"MIDI export complete.": "MIDI export failed; choose unused filename and nonempty song.");return ok;
}
