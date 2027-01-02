// Mixed audio/MIDI arrangement frontend. The shared project remains the source of truth.
#define Uses_TApplication
#define Uses_TDeskTop
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TView
#define Uses_TDrawBuffer
#define Uses_TColorAttr
#define Uses_TMenuBar
#define Uses_TSubMenu
#define Uses_TMenuItem
#define Uses_TStatusLine
#define Uses_TStatusDef
#define Uses_TStatusItem
#define Uses_TDialog
#define Uses_TInputLine
#define Uses_TStaticText
#define Uses_TButton
#define Uses_MsgBox
#include <tvision/tv.h>
extern "C" {
#include "../../../studio-preview/media-workspace-next/media/core/session.h"
#include "../../../studio-preview/media-workspace-next/media/core/analysis.h"
#include "../../../studio-preview/media-workspace-next/core/resources.h"
}
#include "ui.h"
#include "../../../studio-preview/media-workspace-next/media/core/daw_palette.h"
#include "../vst3/catalog.h"
#include "../vst3/rack.h"
#include "../audio_playback.h"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <cstdlib>
#include <cmath>
#include <chrono>
#include <unistd.h>
namespace {
using namespace ard_tv;
enum : ushort { cOpen=160,cSave,cSaveAs,cRename,cMoveUp,cMoveDown,cUndo,cRedo,cZoomIn,cZoomOut,cHelp,cNew,cQuit,cPiano,cPartAdd,cPartDelete,cPartDuplicate,cPartLeft,cPartRight,cPartShorter,cPartLonger,cNoteAdd,cNoteDelete,cQuantize,cGrid4,cGrid8,cGrid16,cGrid32,cAudioImport,cAudioSplit,cAudioTrim,cAudioControls,cVstList,cMixer,cMixMeasure,cMixExport,cMixControls,cMixMute,cMixSolo,cTransport,cStop,cAudioSetup,cFxAdd,cFxList,cFxParam,cFxBypass,cFxRemove,cFxUp,cFxDown,cFxSave,cFxLoad,cTrackPanel,cTrackFocus,cTrackGrow,cTrackShrink,cTrackReset,cToolPanel,cAllPitchUp,cAllPitchDown,cAllVelocityUp,cAllVelocityDown,cTempoUp,cTempoDown,cTempoRemove,cTempoSet,cMeterCycle,cMeterRemove,cMeterSet,cMidiImport,cMidiExport1,cMidiExport0,cMidiControl,cStepGrid,cLinkCopy,cUnlink,cSelectNotes,cClearMarks,cQuantizeMarks,cSwingMarks,cMarkVelUp,cMarkVelDown,cMarkPitchUp,cMarkPitchDown,cLoopAsset,cLoopWhole,cLoopA,cLoopB,cLoopOff,cMixAuto,cMixAutoCursor,cMixStock };
struct Session {
    ArTimeline timeline;ArSong song;ard_vst3::Rack rack;ArHistory history;ArSessionTarget target{&timeline,&song};
    std::string path,transport;bool dirty=false,transportActive=false;uint64_t transportSample=0;ArLoopSpec loop{};
    std::string loopText()const{
        if(loop.kind==AR_LOOP_NONE)return "";
        ArPlayRange r{};if(!ar_session_play_range(&timeline,&song,0,&loop,&r))return " | LOOP invalid";
        char text[80];std::snprintf(text,sizeof text," | LOOP %.2f-%.2fs",double(r.begin)/AR_RATE,double(r.end)/AR_RATE);return text;
    }
    Session(){ar_timeline_init(&timeline);ar_song_init(&song);ar_history_init(&history,ar_resource_history_budget(ar_resource_profile(std::getenv("ARDERIUS_RESOURCE_PROFILE")),2*1024*1024));}
    ~Session(){ar_history_clear(&history);ar_timeline_free(&timeline);ar_song_free(&song);}
    void reset(){ar_history_clear(&history);ar_timeline_free(&timeline);ar_song_free(&song);rack.clear();path.clear();dirty=false;}
    bool open(const char *p){
        if(!ar_session_load(&timeline,&song,p))return false;
        ar_history_clear(&history);rack.clear();path=p;dirty=false;return true;
    }
    template<class F> bool editSong(F change){
        ArSong before;ar_song_init(&before);
        if(!ar_song_clone(&before,&song))return false;
        bool ok=change()&&ar_session_record_song(&history,&target,&before);
        ar_song_free(&before);if(ok)dirty=true;
        return ok;
    }
    template<class F> bool editTimeline(F change){
        ArTimeline before;ar_timeline_init(&before);
        if(!ar_timeline_clone(&before,&timeline))return false;
        bool ok=change()&&ar_session_record_timeline(&history,&target,&before);
        ar_timeline_free(&before);if(ok)dirty=true;
        return ok;
    }
    bool historyStep(bool redo){
        bool ok=redo?ar_history_redo(&history,&target):ar_history_undo(&history,&target);
        if(ok)dirty=true;
        return ok;
    }
    bool save(const char *p,bool replace){
        // Same shared checked/backup transaction as the X11 media workspace.
        if(!ar_session_save(&timeline,&song,p,replace))return false;
        path=p;dirty=false;return true;
    }
};
const TColorAttr bar=0x1F, field=0x07, audio=0x09, midi=0x0A, selected=0x6F, muted=0x08;
static ushort daw_tool_command(ArDawAction action){
    switch(action){
    case AR_DAW_STEPS:return cStepGrid;
    case AR_DAW_MULTI_SELECT:return cSelectNotes;case AR_DAW_CLEAR_SELECTION:return cClearMarks;
    case AR_DAW_SEL_QUANTIZE:return cQuantizeMarks;case AR_DAW_SEL_SWING:return cSwingMarks;
    case AR_DAW_SEL_VEL_UP:return cMarkVelUp;case AR_DAW_SEL_VEL_DOWN:return cMarkVelDown;
    case AR_DAW_SEL_PITCH_UP:return cMarkPitchUp;case AR_DAW_SEL_PITCH_DOWN:return cMarkPitchDown;
    case AR_DAW_LINK_COPY:return cLinkCopy;case AR_DAW_UNLINK:return cUnlink;
    case AR_DAW_ADD:return cPartAdd;case AR_DAW_EDIT:case AR_DAW_ARRANGE:return cPiano;
    case AR_DAW_DUP:return cPartDuplicate;case AR_DAW_DELETE:return cPartDelete;
    case AR_DAW_MIXER:return cMixer;case AR_DAW_UNDO:return cUndo;case AR_DAW_REDO:return cRedo;
    case AR_DAW_QUANTIZE:return cQuantize;case AR_DAW_PITCH_UP:return cAllPitchUp;
    case AR_DAW_PITCH_DOWN:return cAllPitchDown;case AR_DAW_VEL_UP:return cAllVelocityUp;
    case AR_DAW_VEL_DOWN:return cAllVelocityDown;case AR_DAW_IMPORT:return cAudioImport;
    case AR_DAW_TEMPO_UP:return cTempoUp;case AR_DAW_TEMPO_DOWN:return cTempoDown;case AR_DAW_TEMPO_REMOVE:return cTempoRemove;case AR_DAW_METER_CYCLE:return cMeterCycle;case AR_DAW_METER_REMOVE:return cMeterRemove;
    case AR_DAW_PLAY:return cTransport;case AR_DAW_ZOOM_IN:return cZoomIn;case AR_DAW_ZOOM_OUT:return cZoomOut;
    }
    return 0;
}
static unsigned daw_session_flags(const Session &s){
    return (s.history.cursor?AR_DAW_CAN_UNDO:0)|(s.history.cursor<s.history.count?AR_DAW_CAN_REDO:0)|
           (s.transportActive||ar_session_duration(&s.timeline,&s.song)?AR_DAW_CAN_PLAY:0);
}
static ushort daw_palette_hit(int row,int piano,unsigned flags){
    size_t n;const ArDawTool *tools=ar_daw_tools(piano,&n);
    return row>=0&&static_cast<size_t>(row)<n&&ar_daw_tool_enabled(tools+row,flags)?daw_tool_command(tools[row].id):0;
}
#include "daw_piano.h"
#include "daw_audio.h"
#include "daw_vst3.h"
#include "daw_effects.h"
#include "daw_mixer.h"
class Arrangement : public TView {
    Session &s;
    unsigned first=0;uint64_t origin=0;uint32_t cursor=0;
    unsigned scale=4;
    ArWorkspace trackWorkspace=AR_WORKSPACE_INIT(AR_WS_LEFT|AR_WS_RIGHT,0,20,0);
    int dockWidth()const{return size.x>=84?ar_ws_extent(&trackWorkspace,AR_WS_RIGHT,size.x,64,16):0;}
    int canvasWidth()const{return size.x-dockWidth();}
    unsigned toolsFlags(){
        unsigned f=daw_session_flags(s);ArLaneKind kind;
        if(ar_track_route(id,&kind,nullptr))f|=kind==AR_LANE_MIDI?AR_DAW_MIDI_LANE:AR_DAW_AUDIO_LANE;
        ArPart *p=part();if(p){f|=AR_DAW_HAS_PART|AR_DAW_CAN_EDIT;if(p->pattern->refs>1)f|=AR_DAW_LINKED;if(p->pattern->notes.count)f|=AR_DAW_HAS_NOTES;}
        if(audioClip())f|=AR_DAW_CAN_EDIT;if(am_tempo_has(&s.song.timing,cursor))f|=AR_DAW_TEMPO_POINT;AmMeterPos pbar{};if(ar_song_meter_at(&s.song,cursor,&pbar)&&am_meter_has(&s.song.meter,(uint32_t)pbar.start))f|=AR_DAW_METER_POINT;return f;
    }
    void drawTools(){
        int w=dockWidth();if(!w)return;int x=canvasWidth();size_t n;const ArDawTool *tools=ar_daw_tools(0,&n);unsigned flags=toolsFlags();
        for(int y=2;y<size.y-2;y++){TDrawBuffer b;b.moveChar(0,' ',field,w);const char *label=y==2?"PART TOOLS":y-3<(int)n?tools[y-3].label:"";
            TColorAttr c=y==2?bar:(y-3<(int)n&&ar_daw_tool_enabled(tools+y-3,flags)?selected:muted);
            b.moveChar(0,' ',c,w);b.moveStr(1,tv(label),c,w-1);writeLine(x,y,w,1,b);}
    }
    int gutter()const{
        ArWorkspace layout=trackWorkspace;
        if(!layout.preferred[0])layout.preferred[0]=std::min(28,std::max(15,size.x/3));
        int w=ar_ws_extent(&layout,AR_WS_LEFT,canvasWidth(),16,8);
        return w?w:std::min(6,std::max(1,size.x));
    }
    int rows()const{return std::max(1,size.y-4);}
    uint64_t step()const{
        return std::max<uint64_t>(1,s.song.ppqn/scale);
    }
    void line(int y,const std::string &label,TColorAttr a){
        if(y<0||y>=size.y||size.x<=0)return;
        TDrawBuffer b;b.moveChar(0,' ',a,size.x);b.moveStr(0,tv(label),a,size.x);writeLine(0,y,size.x,1,b);
    }
    void ensure(){
        int r=ar_track_position(&s.timeline.layout,id);
        if(r<0){id=s.timeline.layout.order[0];r=0;}
        if((unsigned)r<first)first=(unsigned)r;
        else if(r>=static_cast<int>(first)+rows())first=(unsigned)(r-rows()+1);
        uint64_t span=step()*static_cast<unsigned>(std::max(1,canvasWidth()-gutter()));
        if(cursor<origin)origin=cursor/step()*step();
        else if(cursor>=origin+span)origin=cursor/step()*step()-span+step();
    }
    void drawClip(TDrawBuffer &b,uint64_t a,uint64_t z,char ch,TColorAttr color){
        int w=canvasWidth()-gutter();uint64_t st=step(),end=origin+st*static_cast<unsigned>(std::max(0,w));
        if(w<=0||z<=origin||a>=end||z<=a)return;
        int left=static_cast<int>((std::max(a,origin)-origin)/st);
        int right=static_cast<int>((std::min(z,end)-origin+st-1)/st);
        if(right>left)b.moveChar(gutter()+left,ch,color,right-left);
    }
public:
    unsigned id=1;
    std::string status="Up/Down select | Ctrl+Up/Down or drag track name to reorder";
    Arrangement(const TRect &r,Session &ss):TView(r),s(ss){options|=ofSelectable;growMode=gfGrowHiX|gfGrowHiY;eventMask|=evMouseDown;}
    void windowAction(ushort c){
        if(c==cToolPanel){ar_ws_toggle(&trackWorkspace,AR_WS_RIGHT);status=dockWidth()?"DAW tools visible":"DAW tools hidden (wide terminal required)";ensure();drawView();return;}
        if(c==cTrackPanel)ar_ws_toggle(&trackWorkspace,AR_WS_LEFT);
        else if(c==cTrackFocus)ar_ws_focus(&trackWorkspace);
        else if(c==cTrackReset)ar_ws_reset(&trackWorkspace);
        else {
            ar_ws_show(&trackWorkspace,AR_WS_LEFT);
            if(!trackWorkspace.preferred[0])trackWorkspace.preferred[0]=std::min(28,std::max(15,size.x/3));
            ar_ws_resize(&trackWorkspace,AR_WS_LEFT,c==cTrackGrow?4:-4,8,48);
        }
        status=gutter()<=6?"Compact track pane | Timeline focus":"Track pane visible";
        ensure();drawView();
    }
    uint32_t timeCursor()const{return cursor;}
    void controlEdit(){
        ArLaneKind kind;unsigned slot;if(!ar_track_route(id,&kind,&slot)||kind!=AR_LANE_MIDI){status="Select a MIDI channel first";drawView();return;}
        char value[128]="CC 7 100",title[90],label[72];std::snprintf(title,sizeof title,"MIDI event | CH%02u | Tick %u",slot+1,cursor);
        size_t count=0;for(size_t i=0;i<s.song.controls.count;i++){AmControl e=s.song.controls.items[i];if(e.tick==cursor&&(e.status&15)==slot)count++;}
        std::snprintf(label,sizeof label,"%zu here | CC 7 100 / PC 5 / BEND 8192 / DEL CC 7",count);
        if(!ask(title,label,value,sizeof value))return;
        bool ok=s.editSong([&]{return ar_song_control_text(&s.song,slot,cursor,value)!=0;});
        status=ok?"MIDI control updated (Undo available)":"Invalid control event or nothing to delete";drawView();
    }
    void meterEdit(ushort cmd){
        AmMeterPos pos{};if(!ar_song_meter_at(&s.song,cursor,&pos))return;
        unsigned n=pos.numerator,d=1u<<pos.denominator_power;char value[32];
        if(cmd==cMeterSet){std::snprintf(value,sizeof value,"%u/%u",n,d);if(!ask("Time signature","Numerator/denominator (e.g. 7/8)",value,sizeof value))return;char tail;if(std::sscanf(value,"%u/%u %c",&n,&d,&tail)!=2){status="Invalid time signature";drawView();return;}}
        bool ok=s.editSong([&]{if(cmd==cMeterCycle)return ar_song_meter_cycle(&s.song,cursor)!=0;if(cmd==cMeterRemove)return ar_song_meter_remove(&s.song,(uint32_t)pos.start)!=0;return ar_song_meter_set(&s.song,(uint32_t)pos.start,n,d)!=0;});
        status=ok?"Time signature updated (Undo available)":"Time signature rejected";drawView();
    }
    void tempoEdit(ushort cmd){
        unsigned bpm=60000000u/ar_song_tempo_at(&s.song,cursor);char value[32];
        if(cmd==cTempoSet){std::snprintf(value,sizeof value,"%u",bpm);if(!ask("Tempo at cursor","BPM (20..300)",value,sizeof value))return;char tail;if(std::sscanf(value,"%u %c",&bpm,&tail)!=1||bpm<20||bpm>300){status="Invalid tempo";drawView();return;}}
        bool ok=s.editSong([&]{if(cmd==cTempoRemove)return ar_song_tempo_remove(&s.song,cursor)!=0;if(cmd==cTempoSet)return ar_song_tempo_set(&s.song,cursor,60000000u/bpm)!=0;return ar_song_tempo_adjust(&s.song,cursor,cmd==cTempoUp?1:-1)!=0;});
        status=ok?"Tempo map updated (Undo available)":"Tempo edit rejected";drawView();
    }
    void selectLane(unsigned n){if(ar_track_position(&s.timeline.layout,n)>=0){id=n;ensure();}}
    void reset(){id=s.timeline.layout.order[0];first=0;origin=0;cursor=0;drawView();}
    void moveTo(unsigned p){
        int old=ar_track_position(&s.timeline.layout,id);
        if(old<0||p>=AR_LANES||p==(unsigned)old)return;
        ArTimeline before;ar_timeline_init(&before);
        if(!ar_timeline_clone(&before,&s.timeline)){status="Not enough memory";return;}
        if(ar_track_reorder(&s.timeline.layout,id,p)&&ar_session_record_timeline(&s.history,&s.target,&before)){s.dirty=true;status="Track order changed";}
        else status="Reorder failed";
        ar_timeline_free(&before);ensure();drawView();
    }
    void adjacent(int delta){
        int p=ar_track_position(&s.timeline.layout,id)+delta;
        if(p>=0&&p<AR_LANES)moveTo((unsigned)p);
    }
    void rename(){
        char name[AR_TRACK_NAME];std::memcpy(name,s.timeline.layout.names[id-1],sizeof name);
        if(!ask("Rename track","Track name",name,sizeof name))return;
        if(!std::strcmp(name,s.timeline.layout.names[id-1]))return;
        ArTimeline before;ar_timeline_init(&before);
        if(ar_timeline_clone(&before,&s.timeline)&&ar_track_rename(&s.timeline.layout,id,name)&&ar_session_record_timeline(&s.history,&s.target,&before)){s.dirty=true;status="Track renamed";}
        else status="Rename failed";
        ar_timeline_free(&before);drawView();
    }
    ArPart *part(){
        ArLaneKind kind;unsigned slot;
        if(!ar_track_route(id,&kind,&slot)||kind!=AR_LANE_MIDI)return nullptr;
        for(size_t i=0;i<s.song.count;i++){
            ArPart &p=s.song.parts[i];
            if(p.track==slot&&cursor>=p.start&&cursor-p.start<p.length)return &p;
        }
        return nullptr;
    }
    void selectPart(uint32_t partId){
        ArPart *p=ar_part(&s.song,partId);
        if(p){id=ar_track_id(AR_LANE_MIDI,p->track);cursor=p->start;ensure();}
    }
    ArClip *audioClip(){
        ArLaneKind kind;unsigned slot;
        if(!ar_track_route(id,&kind,&slot)||kind!=AR_LANE_AUDIO)return nullptr;
        ArClip *found=nullptr;
        for(size_t i=0;i<s.timeline.count;i++){ArClip &c=s.timeline.clips[i];if(c.track!=slot||c.kind!=AR_AUDIO)continue;
            uint64_t a=ar_session_tick(&s.song,c.start),b=std::max(a+1,static_cast<uint64_t>(ar_session_tick(&s.song,c.start+c.len)));
            if(cursor>=a&&cursor<b)found=&c;
        }
        return found;
    }
    void selectClip(uint32_t n){
        ArClip *c=ar_clip(&s.timeline,n);
        if(c){id=ar_track_id(AR_LANE_AUDIO,c->track);cursor=ar_session_tick(&s.song,c->start);ensure();}
    }
    void importAudio(){
        ArLaneKind kind;unsigned slot;
        if(!ar_track_route(id,&kind,&slot)||kind!=AR_LANE_AUDIO){status="Select an Audio track";drawView();return;}
        char path[4096]={};if(!ask("Import Audio","PCM WAV 48kHz, mono/stereo, 16-bit",path,sizeof path))return;
        char *full=realpath(path,nullptr);
        if(!full||std::strlen(full)>=AR_PATH){free(full);status="Missing file or source path too long";drawView();return;}
        ArSource src{};uint64_t at=0;uint32_t n=0;
        bool ok=ar_source_open(&src,AR_AUDIO,full)&&ar_session_sample(&s.song,cursor,&at)&&s.editTimeline([&]{n=ar_add(&s.timeline,AR_AUDIO,slot,at,src.ticks,full);return n!=0;});
        ar_source_close(&src);free(full);if(ok)selectClip(n);
        status=ok?"Audio clip imported":"Import failed: require 48kHz 16-bit WAV";drawView();
    }
    void nextPart(){
        ArLaneKind kind;unsigned slot;
        if(!ar_track_route(id,&kind,&slot))return;
        if(kind==AR_LANE_AUDIO){
            ArClip *next=nullptr,*firstClip=nullptr;
            for(size_t i=0;i<s.timeline.count;i++){ArClip &c=s.timeline.clips[i];if(c.track!=slot||c.kind!=AR_AUDIO)continue;
                if(!firstClip||c.start<firstClip->start)firstClip=&c;
                if(ar_session_tick(&s.song,c.start)>cursor&&(!next||c.start<next->start))next=&c;
            }
            if(!next)next=firstClip;if(next){selectClip(next->id);drawView();}return;
        }
        ArPart *next=nullptr,*firstPart=nullptr;
        for(size_t i=0;i<s.song.count;i++){ArPart &p=s.song.parts[i];if(p.track!=slot)continue;
            if(!firstPart||p.start<firstPart->start)firstPart=&p;
            if(p.start>cursor&&(!next||p.start<next->start))next=&p;
        }
        if(!next)next=firstPart;
        if(next){cursor=next->start;ensure();drawView();}
    }
    void addPart(){
        ArLaneKind kind;unsigned slot;
        if(!ar_track_route(id,&kind,&slot)||kind!=AR_LANE_MIDI){status="Select a MIDI track";drawView();return;}
        AmMeterPos barPos{};ar_song_meter_at(&s.song,cursor,&barPos);uint32_t start=static_cast<uint32_t>(cursor/step()*step()),length=static_cast<uint32_t>(barPos.end-barPos.start),newId=0;
        bool ok=s.editSong([&]{newId=ar_song_add(&s.song,slot,start,length);return newId!=0;});
        if(ok)selectPart(newId);
        status=ok?"MIDI part created (F4 opens Piano Roll)":"Part would overlap or exceed timeline";drawView();
    }
    void removePart(){
        ArPart *p=part();if(!p){status="Select a MIDI part";drawView();return;}
        uint32_t n=p->id;
        if(messageBox("Delete selected MIDI part?",mfConfirmation|mfYesNoCancel)!=cmYes)return;
        status=s.editSong([&]{return ar_song_remove(&s.song,n)!=0;})?"Part removed":"Part removal failed";drawView();
    }
    void duplicatePart(bool linked=false){
        ArPart *p=part();if(!p){status="Select a MIDI part";drawView();return;}
        uint32_t n=p->id,start=p->start+p->length,newId=0;unsigned slot=p->track;
        bool ok=s.editSong([&]{newId=linked?ar_song_link_duplicate(&s.song,n,slot,start):ar_song_duplicate(&s.song,n,slot,start);return newId!=0;});
        if(ok)selectPart(newId);
        status=ok?(linked?"Linked pattern copy created":"Independent copy created"):"Cannot duplicate: destination overlaps or exceeds timeline";drawView();
    }
    void unlinkPart(){
        ArPart *p=part();if(!p){status="Select a MIDI part";drawView();return;}
        uint32_t n=p->id;bool ok=s.editSong([&]{return ar_song_unlink(&s.song,n)!=0;});
        status=ok?"Pattern made independent":"Part is not linked or allocation failed";drawView();
    }
    void movePart(int direction,bool resize){
        ArPart *p=part();if(!p){status="Select a MIDI part";drawView();return;}
        uint32_t n=p->id;unsigned slot=p->track;
        int64_t value=static_cast<int64_t>(resize?p->length:p->start)+direction*static_cast<int64_t>(step());
        if(value<(resize?1:0)||value>UINT32_MAX){status="Part boundary reached";drawView();return;}
        bool ok=s.editSong([&]{return resize?ar_song_resize(&s.song,n,static_cast<uint32_t>(value))!=0:ar_song_move(&s.song,n,slot,static_cast<uint32_t>(value))!=0;});
        if(ok)selectPart(n);
        status=ok?"Part updated":"Part overlaps, would truncate notes, or linked (make independent to resize)";drawView();
    }
    void zoom(bool in){scale=in?std::min(32u,scale*2):std::max(1u,scale/2);drawView();}
    void draw()override{
        if(size.x<32||size.y<6){line(0,"Enlarge terminal",bar);return;}
        ensure();
        line(0,"Arderius DAW | Arrangement"+s.loopText()+" | "+(s.path.empty()?std::string("Untitled"):safe(s.path.c_str()))+(s.dirty?" *":""),bar);
        char info[128];uint64_t sample=0;ar_session_sample(&s.song,cursor,&sample);
        AmMeterPos pos{};ar_song_meter_at(&s.song,cursor,&pos);std::snprintf(info,sizeof info,"Bar %llu Beat %u | %u/%u | Tick %u | %.2fs | %u BPM",(unsigned long long)pos.bar+1,pos.beat+1,pos.numerator,1u<<pos.denominator_power,cursor,static_cast<double>(sample)/AR_RATE,60000000u/ar_song_tempo_at(&s.song,cursor));
        line(1,info,field);
        ArPart *activePart=part();ArClip *activeAudio=audioClip();
        std::vector<char> meterGrid(static_cast<size_t>(std::max(0,canvasWidth()-gutter())),'.');
        for(size_t col=0;col<meterGrid.size();col++){uint64_t t=origin+col*step();AmMeterPos m{};if(t<=UINT32_MAX&&ar_song_meter_at(&s.song,(uint32_t)t,&m))meterGrid[col]=t==m.start?'|':(t-m.start)%m.beat_ticks==0?':':'.';}
        ArPlayRange lr{};bool showLoop=s.loop.kind!=AR_LOOP_NONE&&ar_session_play_range(&s.timeline,&s.song,0,&s.loop,&lr);
        const uint64_t loopMarks[]={showLoop?ar_session_tick(&s.song,lr.begin):0,showLoop?ar_session_tick(&s.song,lr.end):0};
        for(int row=0;row<rows();row++){
            int y=row+2;unsigned pos=first+static_cast<unsigned>(row);
            if(pos>=AR_LANES){line(y,"",field);continue;}
            unsigned lane=s.timeline.layout.order[pos],slot=0;ArLaneKind kind;
            if(!ar_track_route(lane,&kind,&slot))continue;
            bool a=kind==AR_LANE_AUDIO;
            unsigned m=a?s.timeline.mute:s.song.mute,so=a?s.timeline.solo:s.song.solo;
            TColorAttr color=(m&(1u<<slot))?muted:(a?audio:midi);
            TDrawBuffer b;b.moveChar(0,' ',field,size.x);
            b.moveChar(0,' ',lane==id?selected:color,gutter());
            std::snprintf(info,sizeof info,"%02u %c%c %s",pos+1,a?'A':'M',(m&(1u<<slot))?'m':(so&(1u<<slot))?'s':' ',s.timeline.layout.names[lane-1]);
            b.moveStr(0,tv(safe(info)),lane==id?selected:color,gutter()-1);
            for(int x=gutter();x<canvasWidth();x++)b.moveChar(x,meterGrid[static_cast<size_t>(x-gutter())],field,1);
            if(a){
                for(size_t i=0;i<s.timeline.count;i++){const ArClip &c=s.timeline.clips[i];if(c.track==slot){uint64_t start=ar_session_tick(&s.song,c.start),end=ar_session_tick(&s.song,c.start+c.len);drawClip(b,start,std::max(start+1,end),c.kind==AR_VIDEO?'#':'=',activeAudio==&c?selected:color);}}
            }else{
                for(size_t i=0;i<s.song.count;i++){const ArPart &p=s.song.parts[i];if(p.track==slot)drawClip(b,p.start,static_cast<uint64_t>(p.start)+p.length,p.pattern->refs>1?'L':'+',activePart==&p?selected:color);}
            }
            if(showLoop)for(unsigned k=0;k<2;k++)if(loopMarks[k]>=origin){
                uint64_t x=(loopMarks[k]-origin)/step();if(x<static_cast<unsigned>(canvasWidth()-gutter()))b.moveChar(gutter()+static_cast<int>(x),k?']':'[',TColorAttr(0x0E),1);
            }
            if(lane==id&&cursor>=origin){uint64_t x=(cursor-origin)/step();if(x<static_cast<unsigned>(canvasWidth()-gutter()))b.moveChar(gutter()+static_cast<int>(x),'|',selected,1);}
            if(s.transportActive){uint64_t play=ar_session_tick(&s.song,s.transportSample);if(play>=origin){uint64_t x=(play-origin)/step();if(x<static_cast<unsigned>(canvasWidth()-gutter()))b.moveChar(gutter()+static_cast<int>(x),'>',TColorAttr(0x0E),1);}}
            writeLine(0,y,size.x,1,b);
        }
        drawTools();
        line(size.y-2,"A = Audio   M = MIDI   = Audio clip   + MIDI part   L Linked   # Video",field);
        line(size.y-1,s.transportActive?s.transport:status,bar);
    }
    void handleEvent(TEvent &e)override{
        if(e.what==evMouseDown){
            TPoint p=makeLocal(e.mouse.where);
            if(dockWidth()&&p.x>=canvasWidth()&&p.y>=2&&p.y<size.y-2){if(ushort cmd=daw_palette_hit(p.y-3,0,toolsFlags())){TEvent ev{};ev.what=evCommand;ev.message.command=cmd;putEvent(ev);}clearEvent(e);return;}
            if(p.y>=2&&p.y<2+rows()&&first+static_cast<unsigned>(p.y-2)<AR_LANES){
                id=s.timeline.layout.order[first+p.y-2];
                if(p.x>=gutter()){
                    uint64_t t=origin+static_cast<uint64_t>(p.x-gutter())*step();
                    cursor=static_cast<uint32_t>(std::min<uint64_t>(UINT32_MAX,t));
                }
                drawView();
                if(p.x>=gutter()&&(e.mouse.eventFlags&meDoubleClick)&&(part()||audioClip())){
                    TEvent open{};open.what=evCommand;open.message.command=cPiano;putEvent(open);
                }
                if(p.x<gutter()){
                    int target=-1;
                    while(mouseEvent(e,evMouseMove)){
                        TPoint q=makeLocal(e.mouse.where);
                        if(q.y>=2&&q.y<2+rows()&&first+static_cast<unsigned>(q.y-2)<AR_LANES)target=first+q.y-2;
                    }
                    if(target>=0)moveTo(static_cast<unsigned>(target));
                }
            }
            clearEvent(e);return;
        }
        if(e.what==evKeyDown){
            auto k=e.keyDown.keyCode;int p=ar_track_position(&s.timeline.layout,id);
            if(k==kbCtrlUp||k==kbCtrlDown){adjacent(k==kbCtrlUp?-1:1);}
            else if(k==kbUp||k==kbDown){int next=p+(k==kbUp?-1:1);if(next>=0&&next<AR_LANES)id=s.timeline.layout.order[next];}
            else if(k==kbCtrlLeft||k==kbCtrlRight)movePart(k==kbCtrlLeft?-1:1,false);
            else if(k==kbLeft||k==kbRight){
                if(e.keyDown.controlKeyState&kbShift)movePart(k==kbLeft?-1:1,true);
                else {int64_t c=static_cast<int64_t>(cursor)+(k==kbLeft?-1:1)*static_cast<int64_t>(step());cursor=static_cast<uint32_t>(std::max<int64_t>(0,std::min<int64_t>(UINT32_MAX,c)));}
            }
            else if(k==kbTab)nextPart();
            else if(k==kbIns){ArLaneKind kind;if(ar_track_route(id,&kind,nullptr)&&kind==AR_LANE_AUDIO)importAudio();else addPart();}
            else if(k==kbDel)removePart();
            else if(k==kbHome)cursor=0;
            else {TView::handleEvent(e);return;}
            ensure();drawView();clearEvent(e);return;
        }
        TView::handleEvent(e);
    }
};
class DawApp:public TApplication{
    Session &s;Arrangement *view;PianoRoll *piano=nullptr;AudioEditor *wave=nullptr;MixerView *mixer=nullptr;
    ArPlayback *playback=nullptr;
    std::unique_ptr<ard_vst3::Runtime> fxRun;
    std::string device="default";
    unsigned latency=40;
    uint64_t seen=0,loopA=0;bool markedA=false;
    std::chrono::steady_clock::time_point lastPoll{};
    bool editing()const{return piano||wave||mixer;}
    void notice(const std::string &msg){if(piano)piano->status=msg;else if(wave)wave->status=msg;else if(mixer)mixer->status=msg;else view->status=msg;}
    void stopForProject(){if(playback){ar_play_free(playback);playback=nullptr;}fxRun.reset();s.transportActive=false;s.transport.clear();s.loop=ArLoopSpec{};markedA=false;if(mixer)mixer->endTransport();}
    bool currentSample(uint64_t &sample){
        if(wave&&wave->clip()){sample=wave->playCursor();return true;}
        return ar_session_sample(&s.song,piano?piano->playCursor():view->timeCursor(),&sample)!=0;
    }
    void setLoop(ushort command){
        if(playback){notice("Stop playback before changing loop");redraw();return;}
        if(command==cLoopOff){s.loop=ArLoopSpec{};markedA=false;notice("Loop off");redraw();return;}
        ArLoopSpec requested{};ArPlayRange range{};uint64_t pos=0;
        if(!currentSample(pos)){notice("Invalid loop cursor");redraw();return;}
        if(command==cLoopA){loopA=pos;markedA=true;notice("Loop A set; move cursor and set B");redraw();return;}
        if(command==cLoopB){if(!markedA||pos<=loopA){notice("Loop B must be after A");redraw();return;}requested.kind=AR_LOOP_CUSTOM;requested.begin=loopA;requested.end=pos;}
        else if(command==cLoopWhole)requested.kind=AR_LOOP_SESSION;
        else if(command==cLoopAsset){
            if(mixer){notice("Select a part or clip in arrangement/editor");redraw();return;}
            ArPart *part=piano?piano->part():wave?nullptr:view->part();ArClip *clip=wave?wave->clip():piano?nullptr:view->audioClip();
            if(part){requested.kind=AR_LOOP_PART;requested.id=part->id;}
            else if(clip){requested.kind=AR_LOOP_CLIP;requested.id=clip->id;}
            else{notice("Select a MIDI part or audio clip first");redraw();return;}
        }
        if(!ar_session_play_range(&s.timeline,&s.song,pos,&requested,&range)){notice("Loop range invalid or outside session");redraw();return;}
        s.loop=requested;markedA=false;notice("Loop enabled"+s.loopText()+" | F5 plays");redraw();
    }
    void togglePlayback(){
        if(playback){ar_play_stop(playback);s.transport="Stopping PCM...";redraw();return;}
        uint64_t start=0;ArPlayRange range{};
        if(!currentSample(start)){notice("Invalid playback cursor");redraw();return;}
        if(!ar_session_play_range(&s.timeline,&s.song,start,&s.loop,&range)){notice("No playable range; change loop or add media");redraw();return;}
        if(!s.rack.slots.empty()){
            fxRun.reset(new ard_vst3::Runtime(s.rack));
            playback=ar_play_start_range_insert(&s.timeline,&s.song,&range,device.c_str(),latency,fxRun.get(),ard_vst3::Runtime::prep,ard_vst3::Runtime::insert);
        }else playback=ar_play_start_range_insert(&s.timeline,&s.song,&range,device.c_str(),latency,nullptr,nullptr,nullptr);
        if(!playback){fxRun.reset();notice("Cannot prepare project snapshot");redraw();return;}
        seen=0;lastPoll={};s.transportActive=true;s.transportSample=range.start;s.transport="Starting ALSA PCM...";
        if(mixer)mixer->endTransport();redraw();
    }
    void audioSetup(){
        if(playback){notice("Stop playback before changing device settings");redraw();return;}
        char name[256]={},value[16];std::snprintf(name,sizeof name,"%s",device.c_str());std::snprintf(value,sizeof value,"%u",latency);
        if(!ask("Audio device","ALSA PCM device (default, hw:..., plughw:...)",name,sizeof name)||!name[0])return;
        if(!ask("Audio latency","Requested buffer latency in ms (10..500)",value,sizeof value))return;
        unsigned ms;char tail;if(std::sscanf(value,"%u %c",&ms,&tail)!=1||ms<10||ms>500){notice("Invalid audio latency");redraw();return;}
        device=name;latency=ms;notice("ALSA device configured for next playback");redraw();
    }
    void pollPlayback(){
        if(!playback)return;
        ar_play_update(playback,&s.timeline,&s.song);
        auto now=std::chrono::steady_clock::now();
        if(now-lastPoll<std::chrono::milliseconds(100))return;
        lastPoll=now;ArPlaybackStatus p{};ar_play_status(playback,&p);
        if(p.sequence==seen)return;seen=p.sequence;
        if(p.state>=AR_PLAY_STOPPED){
            s.transportActive=false;s.transportSample=p.position;
            if(mixer)mixer->endTransport();
            char end[110];std::snprintf(end,sizeof end,"%s | %.2fs | XRUN %u",p.state==AR_PLAY_FINISHED?"Playback complete":"Playback stopped",static_cast<double>(p.position)/AR_RATE,p.xruns);
            ar_play_free(playback);playback=nullptr;
            std::string done=p.state==AR_PLAY_ERROR?std::string(p.error):end;
            if(fxRun&&fxRun->faults())done+=" | FX bypassed "+std::to_string(fxRun->faults());
            fxRun.reset();notice(done);redraw();return;
        }
        s.transportSample=p.position;
        char msg[150];
        if(p.state==AR_PLAY_STARTING)std::snprintf(msg,sizeof msg,"Starting ALSA PCM...");
        else if(p.delay_known)std::snprintf(msg,sizeof msg,"%s %.2fs | Queue %.1fms | Buf %.1fms | XRUN %u",p.state==AR_PLAY_DRAINING?"DRAIN":"PLAY",static_cast<double>(p.position)/AR_RATE,p.delay_frames*1000.0/AR_RATE,p.buffer_frames*1000.0/AR_RATE,p.xruns);
        else std::snprintf(msg,sizeof msg,"PLAY %.2fs | Queue unknown | Buf %.1fms | XRUN %u",static_cast<double>(p.position)/AR_RATE,p.buffer_frames*1000.0/AR_RATE,p.xruns);
        s.transport=msg;
        s.transport+=" | R "+std::to_string(p.render_queue_frames)+"/"+std::to_string(p.render_queue_capacity)+" | Starve "+std::to_string(p.render_starvations);
        if(s.loop.kind!=AR_LOOP_NONE)s.transport+=" | LOOP "+std::to_string(p.loop_count);if(fxRun&&fxRun->faults())s.transport+=" | FX! "+std::to_string(fxRun->faults());
        if(mixer&&p.state!=AR_PLAY_STARTING)mixer->liveTransport(p.meters);
        redraw();
    }
    void updateMenus(){
        for(ushort c=cTrackPanel;c<=cTrackReset;c++){if(editing())disableCommand(c);else enableCommand(c);}
        for(ushort c=cPartAdd;c<=cPartLonger;c++){if(editing())disableCommand(c);else enableCommand(c);}
        for(ushort c=cNoteAdd;c<=cGrid32;c++){if(piano&&!piano->stepMode())enableCommand(c);else disableCommand(c);}
        for(ushort c=cAllPitchUp;c<=cAllVelocityDown;c++){if(piano&&!piano->stepMode())enableCommand(c);else disableCommand(c);}
        if(piano)enableCommand(cStepGrid);else disableCommand(cStepGrid);
        for(ushort c=cSelectNotes;c<=cMarkPitchDown;c++){if(piano&&!piano->stepMode())enableCommand(c);else disableCommand(c);}
        if(piano&&piano->selectMode()){disableCommand(cNoteAdd);disableCommand(cNoteDelete);}
        if(editing()){disableCommand(cLinkCopy);disableCommand(cUnlink);}else{enableCommand(cLinkCopy);enableCommand(cUnlink);}
        if(!editing()||piano)enableCommand(cToolPanel);else disableCommand(cToolPanel);
        for(ushort c=cRename;c<=cMoveDown;c++){if(editing())disableCommand(c);else enableCommand(c);}
        if(editing())disableCommand(cAudioImport);else enableCommand(cAudioImport);
        for(ushort c=cTempoUp;c<=cMidiControl;c++){if(editing())disableCommand(c);else enableCommand(c);}
        for(ushort c=cAudioSplit;c<=cAudioControls;c++){if(wave)enableCommand(c);else disableCommand(c);}
        for(ushort c=cMixMeasure;c<=cMixSolo;c++){if(mixer)enableCommand(c);else disableCommand(c);}
        if(mixer){enableCommand(cMixAuto);enableCommand(cMixAutoCursor);enableCommand(cMixStock);}else{disableCommand(cMixAuto);disableCommand(cMixAutoCursor);disableCommand(cMixStock);}
    }
    void redraw(){if(piano)piano->drawView();else if(wave)wave->drawView();else if(mixer)mixer->drawView();else view->drawView();}
    void closePiano(){
        if(!editing())return;
        if(piano){uint32_t n=piano->id;deskTop->remove(piano);TObject::destroy(piano);piano=nullptr;view->selectPart(n);}
        if(wave){uint32_t n=wave->id;deskTop->remove(wave);TObject::destroy(wave);wave=nullptr;view->selectClip(n);}
        if(mixer){unsigned n=mixer->id;deskTop->remove(mixer);TObject::destroy(mixer);mixer=nullptr;view->selectLane(n);}
        view->show();view->select();updateMenus();view->drawView();
    }
    void mixerToggle(){
        if(mixer){closePiano();return;}
        if(editing())closePiano();
        view->hide();mixer=new MixerView(deskTop->getExtent(),s,view->id,view->timeCursor());deskTop->insert(mixer);mixer->select();updateMenus();
    }
    void pianoToggle(){
        if(editing()){closePiano();return;}
        ArClip *c=view->audioClip();if(c){uint32_t n=c->id;view->hide();wave=new AudioEditor(deskTop->getExtent(),s,n);deskTop->insert(wave);wave->select();updateMenus();return;}
        ArPart *p=view->part();if(!p){view->status="Select an Audio clip or MIDI part (Insert to add)";view->drawView();return;}
        uint32_t id=p->id;view->hide();piano=new PianoRoll(deskTop->getExtent(),s,id);deskTop->insert(piano);piano->select();updateMenus();
    }
    void history(bool redo){
        bool ok=s.historyStep(redo);
        if((piano&&!piano->part())||(wave&&!wave->clip()))closePiano();
        if(piano){if(ok)piano->clearMarks();piano->status=ok?"Edit restored":"Nothing to undo or redo";}
        else if(wave)wave->status=ok?"Edit restored":"Nothing to undo or redo";
        else if(mixer){mixer->status=ok?"Edit restored":"Nothing to undo or redo";mixer->invalidate();}
        else view->status=ok?"Edit restored":"Nothing to undo or redo";
        redraw();
    }
    bool save(bool as){
        char path[4096]={};
        if(!s.path.empty())std::snprintf(path,sizeof path,"%s",s.path.c_str());
        else std::strcpy(path,"session.arm");
        if((as||s.path.empty())&&!ask("Save project","Media workspace (.arm)",path,sizeof path))return false;
        bool exists=ar_fs_exists(path);
        if(exists&&s.path!=path&&messageBox("Replace project? Backup will be kept.",mfConfirmation|mfYesNoCancel)!=cmYes)return false;
        if(!s.save(path,exists)){messageBox("Cannot save project. Check path and backup.",mfError|mfOKButton);return false;}
        if(piano)piano->status="Project saved";else if(wave)wave->status="Project saved";else if(mixer)mixer->status="Project saved";else view->status="Project saved";redraw();return true;
    }
    void midiFile(ushort cmd){
        if(playback){notice("Stop playback before MIDI file operations");redraw();return;}
        char path[4096]={};
        if(cmd==cMidiImport){
            if((s.song.count||s.song.timing.count||s.song.meter.count||s.song.controls.count)&&messageBox("Replace MIDI arrangement (Undo available)? Audio retained.",mfConfirmation|mfYesNoCancel)!=cmYes)return;
            if(!ask("Import MIDI","SMF0/1 MIDI notes, tempo and meter",path,sizeof path)||!path[0])return;
            bool ok=s.editSong([&]{return ar_song_import_midi(&s.song,path)!=0;});
            if(ok)view->reset();notice(ok?"MIDI arrangement imported (Undo available)":"Unsupported MIDI or invalid file");redraw();return;
        }
        std::strcpy(path,cmd==cMidiExport1?"song.mid":"song-smf0.mid");
        if(!ask(cmd==cMidiExport1?"Export MIDI SMF1":"Export MIDI SMF0","Audible MIDI channels; new file",path,sizeof path)||!path[0])return;
        AmMidi m;am_midi_init(&m);bool ok=ar_song_flatten(&m,&s.song)&&am_midi_save_format(&m,path,cmd==cMidiExport1?1:0);
        am_midi_free(&m);notice(ok?"MIDI file exported":"MIDI export failed (path exists or invalid)");redraw();
    }
    bool saveRack(){
        char path[4096]={};
        std::string suggested=s.rack.path.empty()?(s.path.empty()?"effects.avr":s.path+".avr"):s.rack.path;
        std::snprintf(path,sizeof path,"%s",suggested.c_str());
        if(!ask("Save VST3 rack","Rack file (.avr), independent of .arm project",path,sizeof path)||!path[0])return false;
        bool exists=ar_fs_exists(path);
        if(exists&&s.rack.path!=path&&messageBox("Replace rack? Backup will be kept.",mfConfirmation|mfYesNoCancel)!=cmYes)return false;
        if(!s.rack.save(path,exists)){notice("Cannot save VST3 rack");redraw();return false;}
        notice("VST3 rack saved");redraw();return true;
    }
    void effects(unsigned cmd){
        unsigned bus=mixer?mixer->id:view->id;
        if(cmd==cFxSave){saveRack();return;}
        if(playback){notice("Stop playback before editing inserts");redraw();return;}
        if(cmd==cFxLoad){
            if(s.rack.dirty&&messageBox("Replace unsaved rack?",mfConfirmation|mfYesNoCancel)!=cmYes)return;
            char path[4096]={};
            if(!ask("Load VST3 rack","Rack file (.avr)",path,sizeof path)||!path[0])return;
            if(messageBox("This rack contains native module paths. Load only a trusted rack; modules execute on playback.",mfWarning|(mfOKButton|mfCancelButton))!=cmOK)return;
            notice(s.rack.load(path)?"Rack loaded (processing starts on Play)":"Invalid or missing VST3 rack");redraw();return;
        }
        if(cmd==cFxAdd){std::string result;if(fxAdd(s.rack,bus,result)||!result.empty())notice(result);redraw();return;}
        int i=fxSlot(s.rack,bus);if(i<0)return;
        if(cmd==cFxList){const auto &slot=s.rack.slots[i];std::string msg=fxLabel(slot)+"\n"+safe(slot.module.c_str())+"\nClass "+slot.cid+"\nParameters "+std::to_string(slot.params.size())+"\nLatency compensation is not implemented.";messageBox(msg.c_str(),mfInformation|mfOKButton);return;}
        if(cmd==cFxParam){std::string result;if(fxEdit(s.rack,i,result)||!result.empty())notice(result);}
        else if(cmd==cFxBypass){s.rack.bypass(i);notice(s.rack.slots[i].bypass?"Insert bypassed":"Insert enabled");}
        else if(cmd==cFxRemove){s.rack.remove(i);notice("Insert removed");}
        else if(cmd==cFxUp||cmd==cFxDown){notice(s.rack.move(i,cmd==cFxUp?-1:1)?"Insert order changed":"Already at end of insert chain");}
        if(mixer)mixer->invalidate();redraw();
    }
    bool switchOk(){
        if(s.dirty){auto r=messageBox("Save modified project?",mfConfirmation|mfYesNoCancel);if(r!=cmNo&&(r!=cmYes||!save(false)))return false;}
        if(s.rack.dirty){auto r=messageBox("Save modified VST3 rack separately?",mfConfirmation|mfYesNoCancel);if(r!=cmNo&&(r!=cmYes||!saveRack()))return false;}
        return true;
    }
public:
    DawApp(Session &ss):TProgInit(&initStatusLine,&initMenuBar,&initDeskTop),s(ss){
        if(const char *d=std::getenv("ARDERIUS_AUDIO_DEVICE"))if(*d&&std::strlen(d)<256)device=d;
        if(const char *l=std::getenv("ARDERIUS_AUDIO_LATENCY_MS")){unsigned ms;char extra;if(std::sscanf(l,"%u %c",&ms,&extra)==1&&ms>=10&&ms<=500)latency=ms;}
        view=new Arrangement(deskTop->getExtent(),s);deskTop->insert(view);view->select();updateMenus();
    }
    ~DawApp(){ar_play_free(playback);}
    void idle()override{TApplication::idle();pollPlayback();}
    static TMenuBar *initMenuBar(TRect r){
        r.b.y=r.a.y+1;
        return new TMenuBar(r,*new TSubMenu("~F~ile",kbAltF)+
            *new TMenuItem("New",cNew,kbCtrlN)+*new TMenuItem("Open...",cOpen,kbF3)+*new TMenuItem("Save",cSave,kbF2)+*new TMenuItem("Save As...",cSaveAs,kbShiftF2)+newLine()+*new TMenuItem("~I~mport MIDI...",cMidiImport,kbNoKey)+*new TMenuItem("~E~xport MIDI SMF1...",cMidiExport1,kbNoKey)+*new TMenuItem("Export MIDI SMF0...",cMidiExport0,kbNoKey)+newLine()+*new TMenuItem("Exit",cQuit,kbAltX)+
            *new TSubMenu("~T~rack",kbAltT)+*new TMenuItem("Rename...",cRename,kbF6)+*new TMenuItem("Move Up",cMoveUp,kbCtrlUp)+*new TMenuItem("Move Down",cMoveDown,kbCtrlDown)+*new TMenuItem("~C~ontrol event at cursor...",cMidiControl,kbNoKey)+
            *new TSubMenu("~P~art",kbAltP)+*new TMenuItem("Open Editor / Arrangement",cPiano,kbF4)+
            *new TMenuItem("New MIDI Part",cPartAdd,kbNoKey)+*new TMenuItem("Delete Part",cPartDelete,kbNoKey)+*new TMenuItem("Duplicate Part",cPartDuplicate,kbCtrlD)+*new TMenuItem("~L~inked pattern copy",cLinkCopy,kbNoKey)+*new TMenuItem("Make ~I~ndependent",cUnlink,kbNoKey)+
            *new TMenuItem("Move Left",cPartLeft,kbNoKey)+*new TMenuItem("Move Right",cPartRight,kbNoKey)+*new TMenuItem("Shorten",cPartShorter,kbNoKey)+*new TMenuItem("Lengthen",cPartLonger,kbNoKey)+
            *new TSubMenu("~A~udio",kbAltA)+*new TMenuItem("Import WAV...",cAudioImport,kbNoKey)+*new TMenuItem("Split at Cursor",cAudioSplit,kbNoKey)+*new TMenuItem("Trim to Range",cAudioTrim,kbNoKey)+*new TMenuItem("Clip Controls...",cAudioControls,kbNoKey)+
            *new TMenuItem("Find VST3 Plug-ins...",cVstList,kbNoKey)+
            *new TSubMenu("T~r~ansport",kbAltR)+*new TMenuItem("Play / Stop",cTransport,kbF5)+*new TMenuItem("Stop",cStop,kbNoKey)+*new TMenuItem("Audio Device...",cAudioSetup,kbNoKey)+*new TMenuItem("~T~empo at cursor...",cTempoSet,kbNoKey)+*new TMenuItem("B~P~M + at cursor",cTempoUp,kbNoKey)+*new TMenuItem("BPM - at cursor",cTempoDown,kbNoKey)+*new TMenuItem("Remove tempo point",cTempoRemove,kbNoKey)+*new TMenuItem("~M~eter at bar...",cMeterSet,kbNoKey)+*new TMenuItem("~N~ext meter preset",cMeterCycle,kbNoKey)+*new TMenuItem("Remove meter point",cMeterRemove,kbNoKey)+newLine()+*new TMenuItem("~L~oop selected part / clip",cLoopAsset,kbNoKey)+
            *new TMenuItem("Loop ~W~hole session",cLoopWhole,kbNoKey)+*new TMenuItem("Set loop ~A~ at cursor",cLoopA,kbNoKey)+
            *new TMenuItem("Set loop ~B~ at cursor",cLoopB,kbNoKey)+*new TMenuItem("Loop ~O~ff",cLoopOff,kbNoKey)+
            *new TSubMenu("~M~ixer",kbAltM)+*new TMenuItem("Mixer / Arrangement",cMixer,kbF7)+
            *new TMenuItem("Measure PCM Peak",cMixMeasure,kbF8)+*new TMenuItem("Channel Controls...",cMixControls,kbNoKey)+
            *new TMenuItem("~A~utomation point...",cMixAuto,kbNoKey)+*new TMenuItem("Automation ~c~ursor sample...",cMixAutoCursor,kbNoKey)+*new TMenuItem("Stock ~D~SP...",cMixStock,kbNoKey)+*new TMenuItem("Mute Channel",cMixMute,kbNoKey)+*new TMenuItem("Solo Channel",cMixSolo,kbNoKey)+*new TMenuItem("Export Mix WAV...",cMixExport,kbNoKey)+
            *new TSubMenu("~I~nserts",kbAltI)+*new TMenuItem("~A~dd VST3 Effect...",cFxAdd,kbNoKey)+*new TMenuItem("Channel Inserts...",cFxList,kbF9)+
            *new TMenuItem("Edit Parameter...",cFxParam,kbNoKey)+*new TMenuItem("Toggle Bypass...",cFxBypass,kbNoKey)+*new TMenuItem("Remove Insert...",cFxRemove,kbNoKey)+
            *new TMenuItem("Move Insert Up...",cFxUp,kbNoKey)+*new TMenuItem("Move Insert Down...",cFxDown,kbNoKey)+newLine()+
            *new TMenuItem("~S~ave Rack...",cFxSave,kbNoKey)+*new TMenuItem("~L~oad Rack...",cFxLoad,kbNoKey)+
            *new TSubMenu("~N~ote",kbAltN)+*new TMenuItem("Insert Note",cNoteAdd,kbNoKey)+*new TMenuItem("Delete Note",cNoteDelete,kbNoKey)+*new TMenuItem("Quantize Part",cQuantize,kbCtrlQ)+newLine()+
            *new TMenuItem("~P~itch all +1",cAllPitchUp,kbNoKey)+*new TMenuItem("All pitches -1",cAllPitchDown,kbNoKey)+
            *new TMenuItem("All velocities +",cAllVelocityUp,kbNoKey)+*new TMenuItem("All velocities -",cAllVelocityDown,kbNoKey)+newLine()+
            *new TMenuItem("Grid 1/4",cGrid4,kbNoKey)+*new TMenuItem("Grid 1/8",cGrid8,kbNoKey)+*new TMenuItem("Grid 1/16",cGrid16,kbNoKey)+*new TMenuItem("Grid 1/32",cGrid32,kbNoKey)+newLine()+*new TMenuItem("~S~tep Editor / Piano Roll",cStepGrid,kbNoKey)+
            *new TMenuItem("~M~ulti-select notes / Done",cSelectNotes,kbNoKey)+*new TMenuItem("~Q~uantize marked",cQuantizeMarks,kbNoKey)+
            *new TMenuItem("S~w~ing marked",cSwingMarks,kbNoKey)+*new TMenuItem("~C~lear marks",cClearMarks,kbNoKey)+
            *new TSubMenu("~E~dit",kbAltE)+*new TMenuItem("Undo",cUndo,kbCtrlZ)+*new TMenuItem("Redo",cRedo,kbCtrlY)+
            *new TSubMenu("~V~iew",kbAltV)+*new TMenuItem("Zoom In",cZoomIn,kbNoKey)+*new TMenuItem("Zoom Out",cZoomOut,kbNoKey)+
            *new TSubMenu("~W~indow",kbAltW)+*new TMenuItem("~T~oggle Track Names",cTrackPanel,kbNoKey)+*new TMenuItem("Wider Track Pane",cTrackGrow,kbNoKey)+*new TMenuItem("Narrower Track Pane",cTrackShrink,kbNoKey)+*new TMenuItem("Focus Timeline",cTrackFocus,kbNoKey)+*new TMenuItem("Reset Workspace",cTrackReset,kbNoKey)+*new TMenuItem("DAW Tools Palette",cToolPanel,kbNoKey)+
            *new TSubMenu("~H~elp",kbAltH)+*new TMenuItem("Keys...",cHelp,kbF1));
    }
    static TStatusLine *initStatusLine(TRect r){
        r.a.y=r.b.y-1;
        return new TStatusLine(r,*new TStatusDef(0,0xFFFF)+*new TStatusItem("~F2~ Save",kbF2,cSave)+*new TStatusItem("~F3~ Open",kbF3,cOpen)+*new TStatusItem("~F4~ Editor",kbF4,cPiano)+*new TStatusItem("~F5~ Play/Stop",kbF5,cTransport)+*new TStatusItem("~F7~ Mixer",kbF7,cMixer)+*new TStatusItem("~F8~ Peak",kbF8,cMixMeasure)+*new TStatusItem("~Alt-X~ Exit",kbAltX,cQuit)+*new TStatusItem(nullptr,kbF10,cmMenu));
    }
    void handleEvent(TEvent &e)override{
        if(e.what==evCommand&&(e.message.command==cQuit||e.message.command==cmQuit)){
            if(switchOk()){stopForProject();e.message.command=cmQuit;TApplication::handleEvent(e);}else clearEvent(e);return;
        }
        if(e.what==evKeyDown&&((!editing()&&e.keyDown.keyCode==kbEnter)||(editing()&&e.keyDown.keyCode==kbEsc))){
            pianoToggle();clearEvent(e);return;
        }
        if(piano&&!piano->stepMode()&&e.what==evKeyDown&&(e.keyDown.keyCode==kbCtrlUp||e.keyDown.keyCode==kbCtrlDown)){
            piano->transform(0,e.keyDown.keyCode==kbCtrlUp?1:-1,0,0);clearEvent(e);return;
        }
        TApplication::handleEvent(e);
        if(e.what!=evCommand)return;
        switch(e.message.command){
        case cNew:if(switchOk()){stopForProject();closePiano();s.reset();view->reset();}break;
        case cOpen:{char path[4096]={};if(switchOk()&&ask("Open project","Media workspace (.arm)",path,sizeof path)){if(s.open(path)){stopForProject();closePiano();view->reset();}else messageBox("Invalid or missing project.",mfError|mfOKButton);}break;}
        case cSave:save(false);break;case cSaveAs:save(true);break;
        case cRename:if(!piano)view->rename();break;
        case cMoveUp:if(piano)piano->transform(0,1,0,0);else view->adjacent(-1);break;case cMoveDown:if(piano)piano->transform(0,-1,0,0);else view->adjacent(1);break;
        case cUndo:history(false);break;case cRedo:history(true);break;
        case cZoomIn:if(piano)piano->zoom(true);else if(wave)wave->zoom(true);else view->zoom(true);break;case cZoomOut:if(piano)piano->zoom(false);else if(wave)wave->zoom(false);else view->zoom(false);break;
        case cPiano:pianoToggle();break;
        case cStepGrid:if(piano){piano->toggleSteps();updateMenus();}break;
        case cSelectNotes:if(piano){piano->toggleSelection();updateMenus();}break;
        case cClearMarks:if(piano){piano->clearMarks();piano->status="Selection cleared";piano->drawView();}break;
        case cQuantizeMarks:case cSwingMarks:if(piano)piano->editMarks(true,e.message.command==cSwingMarks?25:0,0,0);break;
        case cMarkVelUp:case cMarkVelDown:if(piano)piano->editMarks(false,0,0,e.message.command==cMarkVelUp?5:-5);break;
        case cMarkPitchUp:case cMarkPitchDown:if(piano)piano->editMarks(false,0,e.message.command==cMarkPitchUp?1:-1,0);break;
        case cMixer:mixerToggle();break;
        case cLoopAsset:case cLoopWhole:case cLoopA:case cLoopB:case cLoopOff:setLoop(e.message.command);break;
        case cTransport:togglePlayback();break;case cStop:if(playback)ar_play_stop(playback);break;case cAudioSetup:audioSetup();break;
        case cMixMeasure:if(mixer&&!s.transportActive)mixer->measure();break;case cMixExport:if(mixer)mixer->exportWav();break;
        case cMixControls:if(mixer)mixer->controls();break;case cMixAuto:if(mixer)mixer->automationEdit();break;case cMixAutoCursor:if(mixer)mixer->automationCursor();break;case cMixStock:if(mixer)mixer->stockEdit();break;case cMixMute:if(mixer)mixer->toggle(false);break;case cMixSolo:if(mixer)mixer->toggle(true);break;
        case cTempoUp:case cTempoDown:case cTempoRemove:case cTempoSet:if(!editing()){if(playback){notice("Stop playback before editing tempo");redraw();}else view->tempoEdit(e.message.command);}break;
        case cMeterCycle:case cMeterRemove:case cMeterSet:if(!editing()){if(playback){notice("Stop playback before editing meter");redraw();}else view->meterEdit(e.message.command);}break;
        case cMidiImport:case cMidiExport1:case cMidiExport0:if(!editing())midiFile(e.message.command);break;
        case cMidiControl:if(!editing()){if(playback){notice("Stop playback before editing MIDI events");redraw();}else view->controlEdit();}break;
        case cAudioImport:if(!editing())view->importAudio();break;
        case cAudioSplit:if(wave)wave->split();break;case cAudioTrim:if(wave)wave->trim();break;case cAudioControls:if(wave)wave->controls();break;
        case cVstList:showVst3();break;
        case cTrackPanel:case cTrackFocus:case cTrackGrow:case cTrackShrink:case cTrackReset:if(!editing())view->windowAction(e.message.command);break;
        case cFxAdd:case cFxList:case cFxParam:case cFxBypass:case cFxRemove:case cFxUp:case cFxDown:case cFxSave:case cFxLoad:effects(e.message.command);break;
        case cPartAdd:if(!editing())view->addPart();break;case cPartDelete:if(!editing())view->removePart();break;case cPartDuplicate:if(!editing())view->duplicatePart();break;
        case cLinkCopy:if(!editing())view->duplicatePart(true);break;case cUnlink:if(!editing())view->unlinkPart();break;
        case cPartLeft:if(!editing())view->movePart(-1,false);break;case cPartRight:if(!editing())view->movePart(1,false);break;
        case cPartShorter:if(!editing())view->movePart(-1,true);break;case cPartLonger:if(!editing())view->movePart(1,true);break;
        case cNoteAdd:if(piano)piano->add(false);break;case cNoteDelete:if(piano)piano->remove();break;
        case cQuantize:if(piano)piano->quantize();break;
        case cAllPitchUp:case cAllPitchDown:case cAllVelocityUp:case cAllVelocityDown:
            if(piano)piano->transformAll(e.message.command==cAllPitchUp?1:e.message.command==cAllPitchDown?-1:0,
                e.message.command==cAllVelocityUp?5:e.message.command==cAllVelocityDown?-5:0);break;
        case cToolPanel:if(piano)piano->toggleTools();else if(!editing())view->windowAction(cToolPanel);break;
        case cGrid4:case cGrid8:case cGrid16:case cGrid32:if(piano)piano->setGrid(1u<<(e.message.command-cGrid4));break;
        case cHelp:messageBox(mixer?"Mixer: Left/Right selects a strip. Up/Down gain, Shift for fine steps, Enter exact controls, [/] pan, J/K send, M mute, S solo, Ctrl+Left/Right reorder. F8 measures actual PCM at arrangement cursor; export WAV via Mixer menu. AUX and MASTER are pinned. F5 starts/stops ALSA playback; live mixer controls update per block. Arrangement edits apply on restart.":wave?"Audio Editor: Left/Right seek; Shift+arrows fine seek; I/O mark range, T trims; S splits; +/- gain; F/G fades; Ctrl+Left/Right moves clip. Audio menu offers clip controls. Esc returns.":piano?"Piano Roll: arrows navigate, Space toggles notes, Insert/Delete add/remove. Ctrl+arrows move pitch or time; Shift+Left/Right changes length; +/- velocity. Note menu changes grid and quantizes. Esc returns.":"Arrangement: Up/Down select; Ctrl+Up/Down reorders. Left/Right moves time cursor. Insert creates MIDI part, Tab selects next part, F4 opens Piano Roll. Ctrl+Left/Right moves part; Shift+Left/Right resizes. Ctrl+Z/Y undo/redo. F5 starts/stops ALSA playback from cursor; Transport menu: device, loop selected asset/whole session or A/B range, and latency.",mfInformation|mfOKButton);break;
        default:return;
        }
        clearEvent(e);
    }
};
}
int main(int argc,char **argv){
    if(argc>2||(argc==2&&!std::strcmp(argv[1],"--help"))){std::printf("Usage: %s [project.arm]\n",argv[0]);return argc>2?2:0;}
    if(!isatty(STDIN_FILENO)||!isatty(STDOUT_FILENO)){std::fprintf(stderr,"A terminal is required.\n");return 2;}
    Session s;
    if(argc==2&&!s.open(argv[1])){std::fprintf(stderr,"Cannot open project: %s\n",argv[1]);return 1;}
    {DawApp app(s);app.run();}
    return 0;
}
