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
}
#include "ui.h"
#include "../vst3/catalog.h"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <cstdlib>
#include <cmath>
#include <unistd.h>
namespace {
using namespace ard_tv;
enum : ushort { cOpen=160,cSave,cSaveAs,cRename,cMoveUp,cMoveDown,cUndo,cRedo,cZoomIn,cZoomOut,cHelp,cNew,cQuit,cPiano,cPartAdd,cPartDelete,cPartDuplicate,cPartLeft,cPartRight,cPartShorter,cPartLonger,cNoteAdd,cNoteDelete,cQuantize,cGrid4,cGrid8,cGrid16,cGrid32,cAudioImport,cAudioSplit,cAudioTrim,cAudioControls,cVstList,cMixer,cMixMeasure,cMixExport,cMixControls,cMixMute,cMixSolo };
struct Session {
    ArTimeline timeline;ArSong song;ArHistory history;ArSessionTarget target{&timeline,&song};
    std::string path;bool dirty=false;
    Session(){ar_timeline_init(&timeline);ar_song_init(&song);ar_history_init(&history,2*1024*1024);}
    ~Session(){ar_history_clear(&history);ar_timeline_free(&timeline);ar_song_free(&song);}
    void reset(){ar_history_clear(&history);ar_timeline_free(&timeline);ar_song_free(&song);path.clear();dirty=false;}
    bool open(const char *p){
        if(!ar_session_load(&timeline,&song,p))return false;
        ar_history_clear(&history);path=p;dirty=false;return true;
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
#include "daw_piano.h"
#include "daw_audio.h"
#include "daw_vst3.h"
#include "daw_mixer.h"
class Arrangement : public TView {
    Session &s;
    unsigned first=0;uint64_t origin=0;uint32_t cursor=0;
    unsigned scale=4;
    int gutter()const{return std::min(28,std::max(15,size.x/3));}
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
        uint64_t span=step()*static_cast<unsigned>(std::max(1,size.x-gutter()));
        if(cursor<origin)origin=cursor/step()*step();
        else if(cursor>=origin+span)origin=cursor/step()*step()-span+step();
    }
    void drawClip(TDrawBuffer &b,uint64_t a,uint64_t z,char ch,TColorAttr color){
        int w=size.x-gutter();uint64_t st=step(),end=origin+st*static_cast<unsigned>(std::max(0,w));
        if(w<=0||z<=origin||a>=end||z<=a)return;
        int left=static_cast<int>((std::max(a,origin)-origin)/st);
        int right=static_cast<int>((std::min(z,end)-origin+st-1)/st);
        if(right>left)b.moveChar(gutter()+left,ch,color,right-left);
    }
public:
    unsigned id=1;
    std::string status="Up/Down select | Ctrl+Up/Down or drag track name to reorder";
    Arrangement(const TRect &r,Session &ss):TView(r),s(ss){options|=ofSelectable;growMode=gfGrowHiX|gfGrowHiY;eventMask|=evMouseDown;}
    uint32_t timeCursor()const{return cursor;}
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
        uint32_t start=static_cast<uint32_t>(cursor/step()*step()),length=static_cast<uint32_t>(s.song.ppqn)*4,newId=0;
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
    void duplicatePart(){
        ArPart *p=part();if(!p){status="Select a MIDI part";drawView();return;}
        uint32_t n=p->id,start=p->start+p->length,newId=0;unsigned slot=p->track;
        bool ok=s.editSong([&]{newId=ar_song_duplicate(&s.song,n,slot,start);return newId!=0;});
        if(ok)selectPart(newId);
        status=ok?"Part duplicated":"Cannot duplicate: destination overlaps or exceeds timeline";drawView();
    }
    void movePart(int direction,bool resize){
        ArPart *p=part();if(!p){status="Select a MIDI part";drawView();return;}
        uint32_t n=p->id;unsigned slot=p->track;
        int64_t value=static_cast<int64_t>(resize?p->length:p->start)+direction*static_cast<int64_t>(step());
        if(value<(resize?1:0)||value>UINT32_MAX){status="Part boundary reached";drawView();return;}
        bool ok=s.editSong([&]{return resize?ar_song_resize(&s.song,n,static_cast<uint32_t>(value))!=0:ar_song_move(&s.song,n,slot,static_cast<uint32_t>(value))!=0;});
        if(ok)selectPart(n);
        status=ok?"Part updated":"Part overlaps or would truncate notes";drawView();
    }
    void zoom(bool in){scale=in?std::min(32u,scale*2):std::max(1u,scale/2);drawView();}
    void draw()override{
        if(size.x<32||size.y<6){line(0,"Enlarge terminal",bar);return;}
        ensure();
        line(0,"Arderius DAW | Arrangement | "+(s.path.empty()?std::string("Untitled"):safe(s.path.c_str()))+(s.dirty?" *":""),bar);
        char info[128];uint64_t sample=0;ar_session_sample(&s.song,cursor,&sample);
        std::snprintf(info,sizeof info,"Bar %u Beat %u | Tick %u | %.2fs | %u cells/beat | Preview disabled",cursor/(4u*s.song.ppqn)+1,(cursor/s.song.ppqn)%4+1,cursor,static_cast<double>(sample)/AR_RATE,scale);
        line(1,info,field);
        ArPart *activePart=part();ArClip *activeAudio=audioClip();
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
            for(int x=gutter();x<size.x;x++)b.moveChar(x,(origin+static_cast<uint64_t>(x-gutter())*step())%s.song.ppqn==0?'|':'.',field,1);
            if(a){
                for(size_t i=0;i<s.timeline.count;i++){const ArClip &c=s.timeline.clips[i];if(c.track==slot){uint64_t start=ar_session_tick(&s.song,c.start),end=ar_session_tick(&s.song,c.start+c.len);drawClip(b,start,std::max(start+1,end),c.kind==AR_VIDEO?'#':'=',activeAudio==&c?selected:color);}}
            }else{
                for(size_t i=0;i<s.song.count;i++){const ArPart &p=s.song.parts[i];if(p.track==slot)drawClip(b,p.start,static_cast<uint64_t>(p.start)+p.length,'+',activePart==&p?selected:color);}
            }
            if(lane==id&&cursor>=origin){uint64_t x=(cursor-origin)/step();if(x<static_cast<unsigned>(size.x-gutter()))b.moveChar(gutter()+static_cast<int>(x),'|',selected,1);}
            writeLine(0,y,size.x,1,b);
        }
        line(size.y-2,"A = Audio   M = MIDI   = Audio clip   + MIDI part   # Video placeholder",field);
        line(size.y-1,status,bar);
    }
    void handleEvent(TEvent &e)override{
        if(e.what==evMouseDown){
            TPoint p=makeLocal(e.mouse.where);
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
    bool editing()const{return piano||wave||mixer;}
    void updateMenus(){
        for(ushort c=cPartAdd;c<=cPartLonger;c++){if(editing())disableCommand(c);else enableCommand(c);}
        for(ushort c=cNoteAdd;c<=cGrid32;c++){if(piano)enableCommand(c);else disableCommand(c);}
        for(ushort c=cRename;c<=cMoveDown;c++){if(editing())disableCommand(c);else enableCommand(c);}
        if(editing())disableCommand(cAudioImport);else enableCommand(cAudioImport);
        for(ushort c=cAudioSplit;c<=cAudioControls;c++){if(wave)enableCommand(c);else disableCommand(c);}
        for(ushort c=cMixMeasure;c<=cMixSolo;c++){if(mixer)enableCommand(c);else disableCommand(c);}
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
        if(piano)piano->status=ok?"Edit restored":"Nothing to undo or redo";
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
    bool switchOk(){if(!s.dirty)return true;auto r=messageBox("Save modified project?",mfConfirmation|mfYesNoCancel);return r==cmNo||(r==cmYes&&save(false));}
public:
    DawApp(Session &ss):TProgInit(&initStatusLine,&initMenuBar,&initDeskTop),s(ss){
        view=new Arrangement(deskTop->getExtent(),s);deskTop->insert(view);view->select();updateMenus();
    }
    static TMenuBar *initMenuBar(TRect r){
        r.b.y=r.a.y+1;
        return new TMenuBar(r,*new TSubMenu("~F~ile",kbAltF)+
            *new TMenuItem("New",cNew,kbCtrlN)+*new TMenuItem("Open...",cOpen,kbF3)+*new TMenuItem("Save",cSave,kbF2)+*new TMenuItem("Save As...",cSaveAs,kbShiftF2)+newLine()+*new TMenuItem("Exit",cQuit,kbAltX)+
            *new TSubMenu("~T~rack",kbAltT)+*new TMenuItem("Rename...",cRename,kbF6)+*new TMenuItem("Move Up",cMoveUp,kbCtrlUp)+*new TMenuItem("Move Down",cMoveDown,kbCtrlDown)+
            *new TSubMenu("~P~art",kbAltP)+*new TMenuItem("Open Editor / Arrangement",cPiano,kbF4)+
            *new TMenuItem("New MIDI Part",cPartAdd,kbNoKey)+*new TMenuItem("Delete Part",cPartDelete,kbNoKey)+*new TMenuItem("Duplicate Part",cPartDuplicate,kbCtrlD)+
            *new TMenuItem("Move Left",cPartLeft,kbNoKey)+*new TMenuItem("Move Right",cPartRight,kbNoKey)+*new TMenuItem("Shorten",cPartShorter,kbNoKey)+*new TMenuItem("Lengthen",cPartLonger,kbNoKey)+
            *new TSubMenu("~A~udio",kbAltA)+*new TMenuItem("Import WAV...",cAudioImport,kbNoKey)+*new TMenuItem("Split at Cursor",cAudioSplit,kbNoKey)+*new TMenuItem("Trim to Range",cAudioTrim,kbNoKey)+*new TMenuItem("Clip Controls...",cAudioControls,kbNoKey)+
            *new TMenuItem("Find VST3 Plug-ins...",cVstList,kbNoKey)+
            *new TSubMenu("~M~ixer",kbAltM)+*new TMenuItem("Mixer / Arrangement",cMixer,kbF7)+
            *new TMenuItem("Measure PCM Peak",cMixMeasure,kbF8)+*new TMenuItem("Channel Controls...",cMixControls,kbNoKey)+
            *new TMenuItem("Mute Channel",cMixMute,kbNoKey)+*new TMenuItem("Solo Channel",cMixSolo,kbNoKey)+*new TMenuItem("Export Mix WAV...",cMixExport,kbNoKey)+
            *new TSubMenu("~N~ote",kbAltN)+*new TMenuItem("Insert Note",cNoteAdd,kbNoKey)+*new TMenuItem("Delete Note",cNoteDelete,kbNoKey)+*new TMenuItem("Quantize Part",cQuantize,kbCtrlQ)+newLine()+
            *new TMenuItem("Grid 1/4",cGrid4,kbNoKey)+*new TMenuItem("Grid 1/8",cGrid8,kbNoKey)+*new TMenuItem("Grid 1/16",cGrid16,kbNoKey)+*new TMenuItem("Grid 1/32",cGrid32,kbNoKey)+
            *new TSubMenu("~E~dit",kbAltE)+*new TMenuItem("Undo",cUndo,kbCtrlZ)+*new TMenuItem("Redo",cRedo,kbCtrlY)+
            *new TSubMenu("~V~iew",kbAltV)+*new TMenuItem("Zoom In",cZoomIn,kbNoKey)+*new TMenuItem("Zoom Out",cZoomOut,kbNoKey)+
            *new TSubMenu("~H~elp",kbAltH)+*new TMenuItem("Keys...",cHelp,kbF1));
    }
    static TStatusLine *initStatusLine(TRect r){
        r.a.y=r.b.y-1;
        return new TStatusLine(r,*new TStatusDef(0,0xFFFF)+*new TStatusItem("~F2~ Save",kbF2,cSave)+*new TStatusItem("~F3~ Open",kbF3,cOpen)+*new TStatusItem("~F4~ Editor",kbF4,cPiano)+*new TStatusItem("~F7~ Mixer",kbF7,cMixer)+*new TStatusItem("~F8~ Peak",kbF8,cMixMeasure)+*new TStatusItem("~Alt-X~ Exit",kbAltX,cQuit)+*new TStatusItem(nullptr,kbF10,cmMenu));
    }
    void handleEvent(TEvent &e)override{
        if(e.what==evCommand&&(e.message.command==cQuit||e.message.command==cmQuit)){
            if(switchOk()){e.message.command=cmQuit;TApplication::handleEvent(e);}else clearEvent(e);return;
        }
        if(e.what==evKeyDown&&((!editing()&&e.keyDown.keyCode==kbEnter)||(editing()&&e.keyDown.keyCode==kbEsc))){
            pianoToggle();clearEvent(e);return;
        }
        if(piano&&e.what==evKeyDown&&(e.keyDown.keyCode==kbCtrlUp||e.keyDown.keyCode==kbCtrlDown)){
            piano->transform(0,e.keyDown.keyCode==kbCtrlUp?1:-1,0,0);clearEvent(e);return;
        }
        TApplication::handleEvent(e);
        if(e.what!=evCommand)return;
        switch(e.message.command){
        case cNew:if(switchOk()){closePiano();s.reset();view->reset();}break;
        case cOpen:{char path[4096]={};if(switchOk()&&ask("Open project","Media workspace (.arm)",path,sizeof path)){if(s.open(path)){closePiano();view->reset();}else messageBox("Invalid or missing project.",mfError|mfOKButton);}break;}
        case cSave:save(false);break;case cSaveAs:save(true);break;
        case cRename:if(!piano)view->rename();break;
        case cMoveUp:if(piano)piano->transform(0,1,0,0);else view->adjacent(-1);break;case cMoveDown:if(piano)piano->transform(0,-1,0,0);else view->adjacent(1);break;
        case cUndo:history(false);break;case cRedo:history(true);break;
        case cZoomIn:if(piano)piano->zoom(true);else if(wave)wave->zoom(true);else view->zoom(true);break;case cZoomOut:if(piano)piano->zoom(false);else if(wave)wave->zoom(false);else view->zoom(false);break;
        case cPiano:pianoToggle();break;
        case cMixer:mixerToggle();break;
        case cMixMeasure:if(mixer)mixer->measure();break;case cMixExport:if(mixer)mixer->exportWav();break;
        case cMixControls:if(mixer)mixer->controls();break;case cMixMute:if(mixer)mixer->toggle(false);break;case cMixSolo:if(mixer)mixer->toggle(true);break;
        case cAudioImport:if(!editing())view->importAudio();break;
        case cAudioSplit:if(wave)wave->split();break;case cAudioTrim:if(wave)wave->trim();break;case cAudioControls:if(wave)wave->controls();break;
        case cVstList:showVst3();break;
        case cPartAdd:if(!editing())view->addPart();break;case cPartDelete:if(!editing())view->removePart();break;case cPartDuplicate:if(!editing())view->duplicatePart();break;
        case cPartLeft:if(!editing())view->movePart(-1,false);break;case cPartRight:if(!editing())view->movePart(1,false);break;
        case cPartShorter:if(!editing())view->movePart(-1,true);break;case cPartLonger:if(!editing())view->movePart(1,true);break;
        case cNoteAdd:if(piano)piano->add(false);break;case cNoteDelete:if(piano)piano->remove();break;
        case cQuantize:if(piano)piano->quantize();break;
        case cGrid4:case cGrid8:case cGrid16:case cGrid32:if(piano)piano->setGrid(1u<<(e.message.command-cGrid4));break;
        case cHelp:messageBox(mixer?"Mixer: Left/Right selects a strip. Up/Down gain, Shift for fine steps, Enter exact controls, [/] pan, J/K send, M mute, S solo, Ctrl+Left/Right reorder. F8 measures actual PCM at arrangement cursor; export WAV via Mixer menu. AUX and MASTER are pinned. No live playback.":wave?"Audio Editor: Left/Right seek; Shift+arrows fine seek; I/O mark range, T trims; S splits; +/- gain; F/G fades; Ctrl+Left/Right moves clip. Audio menu offers clip controls. Esc returns.":piano?"Piano Roll: arrows navigate, Space toggles notes, Insert/Delete add/remove. Ctrl+arrows move pitch or time; Shift+Left/Right changes length; +/- velocity. Note menu changes grid and quantizes. Esc returns.":"Arrangement: Up/Down select; Ctrl+Up/Down reorders. Left/Right moves time cursor. Insert creates MIDI part, Tab selects next part, F4 opens Piano Roll. Ctrl+Left/Right moves part; Shift+Left/Right resizes. Ctrl+Z/Y undo/redo. Live playback is not enabled.",mfInformation|mfOKButton);break;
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
