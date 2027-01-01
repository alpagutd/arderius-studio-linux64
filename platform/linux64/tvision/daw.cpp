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
}
#include "ui.h"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <unistd.h>
namespace {
using namespace ard_tv;
enum : ushort { cOpen=160,cSave,cSaveAs,cRename,cMoveUp,cMoveDown,cUndo,cRedo,cZoomIn,cZoomOut,cHelp,cNew,cQuit };
struct Session {
    ArTimeline timeline;ArSong song;ArHistory history;
    std::string path;bool dirty=false;
    Session(){ar_timeline_init(&timeline);ar_song_init(&song);ar_history_init(&history,2*1024*1024);}
    ~Session(){ar_history_clear(&history);ar_timeline_free(&timeline);ar_song_free(&song);}
    void reset(){ar_history_clear(&history);ar_timeline_free(&timeline);ar_song_free(&song);path.clear();dirty=false;}
    bool open(const char *p){
        if(!ar_session_load(&timeline,&song,p))return false;
        ar_history_clear(&history);path=p;dirty=false;return true;
    }
    bool save(const char *p,bool replace){
        // Same shared checked/backup transaction as the X11 media workspace.
        if(!ar_session_save(&timeline,&song,p,replace))return false;
        path=p;dirty=false;return true;
    }
};
const TColorAttr bar=0x1F, field=0x07, audio=0x09, midi=0x0A, selected=0x6F, muted=0x08;
class Arrangement : public TView {
    Session &s;
    unsigned first=0;uint64_t origin=0;
    unsigned scale=4;
    int gutter()const{return std::min(28,std::max(15,size.x/3));}
    int rows()const{return std::max(1,size.y-4);}
    uint64_t step()const{
        uint64_t quarter=24000;
        ar_session_sample(&s.song,s.song.ppqn,&quarter);
        return std::max<uint64_t>(1,quarter/scale);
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
    void reset(){id=s.timeline.layout.order[0];first=0;origin=0;drawView();}
    void moveTo(unsigned p){
        int old=ar_track_position(&s.timeline.layout,id);
        if(old<0||p>=AR_LANES||p==(unsigned)old)return;
        ArTimeline before;ar_timeline_init(&before);
        if(!ar_timeline_clone(&before,&s.timeline)){status="Not enough memory";return;}
        if(ar_track_reorder(&s.timeline.layout,id,p)&&ar_record(&s.history,&s.timeline,&before)){s.dirty=true;status="Track order changed";}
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
        if(ar_timeline_clone(&before,&s.timeline)&&ar_track_rename(&s.timeline.layout,id,name)&&ar_record(&s.history,&s.timeline,&before)){s.dirty=true;status="Track renamed";}
        else status="Rename failed";
        ar_timeline_free(&before);drawView();
    }
    void history(bool redo){
        bool ok=redo?ar_history_redo(&s.history,&s.timeline):ar_history_undo(&s.history,&s.timeline);
        if(ok)s.dirty=true;status=ok?"Track layout restored":"Nothing to undo or redo";ensure();drawView();
    }
    void zoom(bool in){scale=in?std::min(32u,scale*2):std::max(1u,scale/2);drawView();}
    void draw()override{
        if(size.x<32||size.y<6){line(0,"Enlarge terminal",bar);return;}
        ensure();
        line(0,"Arderius DAW | Arrangement | "+(s.path.empty()?std::string("Untitled"):safe(s.path.c_str()))+(s.dirty?" *":""),bar);
        char info[128];std::snprintf(info,sizeof info,"Tracks: %u audio + %u MIDI | Time %.2fs | %u cells/beat | Preview disabled",AR_TRACKS,AR_MIDI_TRACKS,static_cast<double>(origin)/AR_RATE,scale);
        line(1,info,field);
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
            for(int x=gutter();x<size.x;x++)b.moveChar(x,(x-gutter())%static_cast<int>(scale)==0?'|':'.',field,1);
            if(a){
                for(size_t i=0;i<s.timeline.count;i++){const ArClip &c=s.timeline.clips[i];if(c.track==slot)drawClip(b,c.start,c.start+c.len,c.kind==AR_VIDEO?'#':'=',color);}
            }else{
                for(size_t i=0;i<s.song.count;i++){const ArPart &p=s.song.parts[i];uint64_t start,end;if(p.track==slot&&ar_session_sample(&s.song,p.start,&start)&&ar_session_sample(&s.song,p.start+p.length,&end))drawClip(b,start,end,'+',color);}
            }
            writeLine(0,y,size.x,1,b);
        }
        line(size.y-2,"A = Audio   M = MIDI   = Audio clip   + MIDI part   # Video placeholder",field);
        line(size.y-1,status,bar);
    }
    void handleEvent(TEvent &e)override{
        if(e.what==evMouseDown){
            TPoint p=makeLocal(e.mouse.where);
            if(p.y>=2&&p.y<2+rows()&&first+static_cast<unsigned>(p.y-2)<AR_LANES){
                id=s.timeline.layout.order[first+p.y-2];drawView();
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
            else if(k==kbLeft){uint64_t d=step()*4;origin=origin>d?origin-d:0;}
            else if(k==kbRight){uint64_t d=step()*4;if(origin<=UINT64_C(48000)*60*60*24*7-d)origin+=d;}
            else {TView::handleEvent(e);return;}
            ensure();drawView();clearEvent(e);return;
        }
        TView::handleEvent(e);
    }
};
class DawApp:public TApplication{
    Session &s;Arrangement *view;
    bool save(bool as){
        char path[4096]={};
        if(!s.path.empty())std::snprintf(path,sizeof path,"%s",s.path.c_str());
        else std::strcpy(path,"session.arm");
        if((as||s.path.empty())&&!ask("Save project","Media workspace (.arm)",path,sizeof path))return false;
        bool exists=ar_fs_exists(path);
        if(exists&&s.path!=path&&messageBox("Replace project? Backup will be kept.",mfConfirmation|mfYesNoCancel)!=cmYes)return false;
        if(!s.save(path,exists)){messageBox("Cannot save project. Check path and backup.",mfError|mfOKButton);return false;}
        view->status="Project saved";view->drawView();return true;
    }
    bool switchOk(){if(!s.dirty)return true;auto r=messageBox("Save modified project?",mfConfirmation|mfYesNoCancel);return r==cmNo||(r==cmYes&&save(false));}
public:
    DawApp(Session &ss):TProgInit(&initStatusLine,&initMenuBar,&initDeskTop),s(ss){
        view=new Arrangement(deskTop->getExtent(),s);deskTop->insert(view);view->select();
    }
    static TMenuBar *initMenuBar(TRect r){
        r.b.y=r.a.y+1;
        return new TMenuBar(r,*new TSubMenu("~F~ile",kbAltF)+
            *new TMenuItem("New",cNew,kbCtrlN)+*new TMenuItem("Open...",cOpen,kbF3)+*new TMenuItem("Save",cSave,kbF2)+*new TMenuItem("Save As...",cSaveAs,kbShiftF2)+newLine()+*new TMenuItem("Exit",cQuit,kbAltX)+
            *new TSubMenu("~T~rack",kbAltT)+*new TMenuItem("Rename...",cRename,kbF6)+*new TMenuItem("Move Up",cMoveUp,kbCtrlUp)+*new TMenuItem("Move Down",cMoveDown,kbCtrlDown)+
            *new TSubMenu("~E~dit",kbAltE)+*new TMenuItem("Undo",cUndo,kbCtrlZ)+*new TMenuItem("Redo",cRedo,kbCtrlY)+
            *new TSubMenu("~V~iew",kbAltV)+*new TMenuItem("Zoom In",cZoomIn,kbNoKey)+*new TMenuItem("Zoom Out",cZoomOut,kbNoKey)+
            *new TSubMenu("~H~elp",kbAltH)+*new TMenuItem("Keys...",cHelp,kbF1));
    }
    static TStatusLine *initStatusLine(TRect r){
        r.a.y=r.b.y-1;
        return new TStatusLine(r,*new TStatusDef(0,0xFFFF)+*new TStatusItem("~F2~ Save",kbF2,cSave)+*new TStatusItem("~F3~ Open",kbF3,cOpen)+*new TStatusItem("~F6~ Rename",kbF6,cRename)+*new TStatusItem("~Alt-X~ Exit",kbAltX,cQuit)+*new TStatusItem(nullptr,kbF10,cmMenu));
    }
    void handleEvent(TEvent &e)override{
        if(e.what==evCommand&&(e.message.command==cQuit||e.message.command==cmQuit)){
            if(switchOk()){e.message.command=cmQuit;TApplication::handleEvent(e);}else clearEvent(e);return;
        }
        TApplication::handleEvent(e);
        if(e.what!=evCommand)return;
        switch(e.message.command){
        case cNew:if(switchOk()){s.reset();view->reset();}break;
        case cOpen:{char path[4096]={};if(switchOk()&&ask("Open project","Media workspace (.arm)",path,sizeof path)){if(s.open(path))view->reset();else messageBox("Invalid or missing project.",mfError|mfOKButton);}break;}
        case cSave:save(false);break;case cSaveAs:save(true);break;
        case cRename:view->rename();break;
        case cMoveUp:view->adjacent(-1);break;case cMoveDown:view->adjacent(1);break;
        case cUndo:view->history(false);break;case cRedo:view->history(true);break;
        case cZoomIn:view->zoom(true);break;case cZoomOut:view->zoom(false);break;
        case cHelp:messageBox("Up/Down select, Ctrl+Up/Down reorder or drag track name. Left/Right scroll. F6 rename. Ctrl+Z/Y undo/redo. F2 saves both MIDI and audio. Clip editing and playback are not enabled in this stage.",mfInformation|mfOKButton);break;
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
