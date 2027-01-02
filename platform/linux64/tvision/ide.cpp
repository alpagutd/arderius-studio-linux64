// Optional Magiblot Turbo Vision frontend. All program execution and files
// go through the same C services used by the X11 IDE.
#define Uses_TApplication
#define Uses_TDeskTop
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TView
#define Uses_TDrawBuffer
#define Uses_TColorAttr
#define Uses_TText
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
#include "session.h"
#include "ui.h"
#include "../team/git_service.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <unistd.h>
#include <sys/stat.h>

namespace {
using namespace ard_tv;
enum : ushort {
    cNewPas=1000,cNewC,cNewLua,cOpen,cSave,cSaveAs,cUndo,cRedo,cSelect,
    cBuild,cRun,cStop,cDebug,cBreak,cCondition,cStep,cNext,cFinish,cInterrupt,
    cWatch,cClearWatch,cLocals,cWatches,cStack,cBreaks,cTrace,cMemory,cRegs,cThreads,
    cOutput,cMemoryRead,cReport,cMeasure,cChecks,cValgrind,cCoverage,cProfile,cSuite,
    cLuaTrace,cHelp,cProjectPane,cProjectNew,cProjectOpen,cProjectSave,cProjectSaveAs,
    cProjectAdd,cProjectAddCurrent,cProjectOpenSelected,cProjectMain,cProjectRemove,cProjectClose,
    cGitStatus,cGitBranches,cGitDiff,cGitStaged,cGitHistory,cTogglePanel,cPanelLarger,cPanelSmaller,cFocusWorkspace,cResetWorkspace,cQuit
};
const char *const langs[]={"Pascal","C","Lua"};
const char *const panes[]={"Locals","Watch","Stack","Breakpoints","Trace","Memory","Registers","Threads","Output","Project Explorer","Team Git"};
const TColorAttr normal=0x17,selected=0x70,heading=0x1F,marked=0x3F,active=0x4F;
class Workspace : public TView {
public:
    ArTuiSession &s;
    size_t top=0,left=0,first=0;
    int pane=0; bool panelFocus=false;
    ArWorkspace panesLayout=AR_WORKSPACE_INIT(AR_WS_BOTTOM,0,0,0);
    std::string notice;
    ArGitResult gitResult{};
    std::string gitOperation;
    Workspace(const TRect &r,ArTuiSession &session):TView(r),s(session) {
        options|=ofSelectable;growMode=gfGrowHiX|gfGrowHiY;eventMask|=evMouseDown;
        showCursor();
    }
    ~Workspace(){ar_git_free(&gitResult);}
    int panelHeight() const {
        ArWorkspace layout=panesLayout;
        if(!layout.preferred[2])layout.preferred[2]=std::max(4,size.y/3);
        return ar_ws_extent(&layout,AR_WS_BOTTOM,std::max(0,size.y-3),4,4);
    }
    int sourceHeight() const {int h=panelHeight();return std::max(0,size.y-(h?h+3:2));}
    void windowAction(ushort c){
        switch(c){
        case cTogglePanel:ar_ws_toggle(&panesLayout,AR_WS_BOTTOM);break;
        case cFocusWorkspace:ar_ws_focus(&panesLayout);break;
        case cResetWorkspace:ar_ws_reset(&panesLayout);break;
        case cPanelLarger:case cPanelSmaller:
            ar_ws_show(&panesLayout,AR_WS_BOTTOM);
            if(!panesLayout.preferred[2])panesLayout.preferred[2]=std::max(4,size.y/3);
            ar_ws_resize(&panesLayout,AR_WS_BOTTOM,c==cPanelLarger?2:-2,4,40);break;
        }
        if(!panelHeight())panelFocus=false;
        notice=panesLayout.focus?"Focus mode":panelHeight()?"Workspace panel visible":"Workspace panel hidden or screen too small";
        ensure();drawView();
    }
    size_t row() const {return editor_current_line(&s.editor);}
    size_t widthTo(size_t at) const {
        size_t start=editor_line_start(&s.editor,row());
        return TText::width(tv(clean(s.editor.data+start,at-start)));
    }
    void reset(){top=left=first=0;panelFocus=false;}
    void setPane(int p){pane=p;first=0;ar_ws_show(&panesLayout,AR_WS_BOTTOM);panelFocus=panelHeight()>0;drawView();}
    void gitView(const char *op){
        ar_git_free(&gitResult);ar_git_view(op,&gitResult);
        gitOperation=std::string("Git ")+op+(gitResult.code?" (failed)":"")+(gitResult.truncated?" (truncated)":"");
        notice=gitOperation+" | saved files only";
        setPane(10);
    }
    void ensure(){
        size_t line=row(),h=static_cast<size_t>(std::max(1,sourceHeight()));
        if(line<top)top=line;else if(line>=top+h)top=line-h+1;
        size_t col=widthTo(s.editor.cursor),w=static_cast<size_t>(std::max(1,size.x-9));
        if(col<left)left=col;else if(col>=left+w)left=col-w+1;
    }
    void cursorUpdate(){
        if(panelFocus||sourceHeight()==0||size.x<10){hideCursor();return;}
        size_t col=widthTo(s.editor.cursor);
        size_t a=editor_line_start(&s.editor,row()),e=a;
        while(e<s.editor.length&&s.editor.data[e]!='\n')++e;
        auto text=clean(s.editor.data+a,e-a);
        size_t skip=TText::scroll(tv(text),static_cast<int>(left),False);
        size_t actualLeft=TText::width(TStringView(text.data(),skip));
        setCursor(8+static_cast<int>(col-actualLeft),1+static_cast<int>(row()-top));showCursor();
    }
    const ArDebugList *list() const {
        const auto *m=ard_ide_debug_model();
        switch(pane){case 0:return &m->locals;case 1:return &m->watches;case 2:return &m->stack;
        case 3:return &m->breakpoints;case 4:return &m->trace;case 5:return &m->memory;
        case 6:return &m->registers;case 7:return &m->threads;default:return nullptr;}
    }
    void line(int y,const std::string &str,TColorAttr col){
        if(y<0||y>=size.y||size.x<=0)return;
        TDrawBuffer b;b.moveChar(0,' ',col,size.x);
        b.moveStr(0,tv(str),col,size.x);writeLine(0,y,size.x,1,b);
    }
    void draw() override{
        if(size.x<20||size.y<10){line(0,"Enlarge terminal",heading);hideCursor();return;}
        if(!panelHeight())panelFocus=false;
        ensure();
        std::string title="Arderius IDE | "+std::string(langs[s.language])+" | "+(s.path[0]?safe(s.path):"Untitled");
        if(s.dirty)title+=" *";
        if(s.project_active)title+=" | Project"+std::string(s.project_dirty?"*":"");
        line(0,title,heading);
        const auto *m=ard_ide_debug_model();
        size_t offset=editor_line_start(&s.editor,top),current=row();
        for(int y=0;y<sourceHeight();++y){
            size_t ln=top+static_cast<size_t>(y);
            bool exists=offset<s.editor.length || (offset==s.editor.length && ln==editor_line_count(&s.editor)-1);
            TDrawBuffer b;TColorAttr color=ln==current?selected:normal;
            const bool stopped=exists && m->state==ARD_DBG_PAUSED && m->line==ln+1 && m->path && !strcmp(m->path,s.path);
            if(stopped)color=active;
            b.moveChar(0,' ',color,size.x);
            if(exists){
                char gutter[24];
                std::snprintf(gutter,sizeof gutter,"%c%5zu ",stopped?'>':ard_ide_has_breakpoint(s.path,ln+1)?'*':' ',ln+1);
                b.moveStr(0,gutter,stopped?active:heading,8);
                size_t end=offset;
                while(end<s.editor.length&&s.editor.data[end]!='\n')++end;
                std::string txt=clean(s.editor.data+offset,end-offset);
                size_t skipped=TText::scroll(tv(txt),static_cast<int>(left),False);
                std::string visible=txt.substr(skipped);
                b.moveStr(8,tv(visible),color,size.x-8);
                size_t selA=std::max(offset,editor_selection_start(&s.editor)),selB=std::min(end,editor_selection_end(&s.editor));
                if(selB>selA){
                    size_t a=TText::width(TStringView(txt.data(),selA-offset)),z=TText::width(TStringView(txt.data(),selB-offset));
                    size_t actualLeft=TText::width(TStringView(txt.data(),skipped));
                    size_t firstCol=a>actualLeft?a-actualLeft:0,lastCol=z>actualLeft?z-actualLeft:0;
                    for(size_t x=firstCol;x<lastCol&&x<static_cast<size_t>(size.x-8);++x)b.putAttribute(8+x,marked);
                }
                offset=end<s.editor.length?end+1:s.editor.length;
            }
            writeLine(0,y+1,size.x,1,b);
        }
        if(panelHeight()>0){
        std::string state=m->state==ARD_DBG_PAUSED?"Paused":ard_ide_running()?"Running":"Idle";
        line(sourceHeight()+1,std::string(panelFocus?"[":" ")+panes[pane]+(panelFocus?"] ":"  ")+state+"  "+safe(m->reason)+"  (F6 next pane, Ctrl-Tab focus)",heading);
        const int rows=panelHeight();
        if(pane==9){
            if(s.project_selected!=SIZE_MAX){
                if(s.project_selected<first)first=s.project_selected;
                if(s.project_selected>=first+static_cast<size_t>(std::max(1,rows)))first=s.project_selected-static_cast<size_t>(std::max(1,rows))+1;
            }
            for(int i=0;i<rows;i++){
                size_t at=first+static_cast<size_t>(i);std::string str;
                if(!s.project_active&&i==0)str="Project > New Project or Open Project";
                else if(s.project_active&&!s.files.count&&i==0)str="No source registered. Project > Add File.";
                else if(at<s.files.count){
                    const auto &f=s.files.items[at];str=f.main?"[MAIN] ":"       ";
                    str+=!strcmp(f.path,s.path)?"> ":"  ";str+=safe(f.path);
                }
                line(sourceHeight()+2+i,str,at==s.project_selected?selected:normal);
            }
        }else if(pane==10){
            size_t width=static_cast<size_t>(std::max(1,size.x));
            std::vector<char> log(static_cast<size_t>(std::max(rows,1))*(width+1)+1);
            ar_git_page(&gitResult,first,rows,width,log.data(),log.size());
            const char *p=log.data();
            for(int i=0;i<rows;i++){
                size_t n=strcspn(p,"\n");
                std::string str=clean(p,n);
                if(i==0&&!gitResult.length)str=gitOperation.empty()?"Team menu: Git status, branches, diff, history":gitOperation+" | no output";
                line(sourceHeight()+2+i,str,normal);p+=n;if(*p)++p;
            }
        }else if(const auto *l=list()){
            for(int i=0;i<rows;i++){
                size_t at=first+static_cast<size_t>(i);std::string str;
                if(at<l->count){const auto &r=l->rows[at];str=safe(r.name);
                    if(r.value&&*r.value)str+=" = "+safe(r.value);
                    if(r.path&&*r.path)str+="  "+safe(r.path)+":"+std::to_string(r.line);}
                line(sourceHeight()+2+i,str,normal);
            }
        }else{
            std::vector<char> log(static_cast<size_t>(std::max(rows,1))*80+1);
            ard_ide_log_page(first,rows,log.data(),log.size());
            const char *p=log.data();
            for(int i=0;i<rows;i++){size_t n=strcspn(p,"\n");line(sourceHeight()+2+i,clean(p,n),normal);p+=n;if(*p)++p;}
        }
        }
        std::string bottom=notice.empty()?safe(ard_ide_build_message()):notice;
        line(size.y-1,"Ln "+std::to_string(current+1)+" Col "+std::to_string(widthTo(s.editor.cursor)+1)+" | "+bottom,heading);
        cursorUpdate();
    }
    void gotoLine(size_t ln){s.editor.cursor=editor_line_start(&s.editor,ln);editor_selection_clear(&s.editor);s.editor.preferred_column_valid=0;panelFocus=false;}
    void sendCommand(ushort c){
        TEvent event{};event.what=evCommand;event.message.command=c;putEvent(event);
    }
    bool panelKey(ushort key){
        if(pane==9){
            size_t count=s.files.count;
            if(!count)return key==kbUp||key==kbDown||key==kbEnter||key==kbHome||key==kbEnd||key==kbPgUp||key==kbPgDn;
            size_t i=s.project_selected<count?s.project_selected:0,step=static_cast<size_t>(std::max(1,panelHeight()));
            switch(key){
            case kbUp:if(i)--i;break;case kbDown:if(i+1<count)++i;break;
            case kbPgUp:i=i>step?i-step:0;break;case kbPgDn:i=std::min(i+step,count-1);break;
            case kbHome:i=0;break;case kbEnd:i=count-1;break;
            case kbEnter:sendCommand(cProjectOpenSelected);return true;
            case kbDel:sendCommand(cProjectRemove);return true;
            default:return false;
            }
            s.project_selected=i;return true;
        }
        size_t count=pane==10?ar_git_page(&gitResult,0,0,0,nullptr,0):list()?list()->count:ard_ide_log_page(0,0,nullptr,0),step=static_cast<size_t>(std::max(1,panelHeight()));
        switch(key){case kbUp:if(first)--first;break;case kbDown:if(first+1<count)++first;break;
        case kbPgUp:first=first>step?first-step:0;break;
        case kbPgDn:first=std::min(first+step,count?count-1:0);break;
        case kbHome:first=0;break;case kbEnd:first=count>step?count-step:0;break;
        default:return false;}return true;
    }
    void handleEvent(TEvent &e) override{
        if(e.what==evMouseDown){
            TPoint p=makeLocal(e.mouse.where);
            if(p.y>=1&&p.y<=sourceHeight()){
                gotoLine(top+p.y-1);
                size_t a=s.editor.cursor,end=a;while(end<s.editor.length&&s.editor.data[end]!='\n')++end;
                auto str=clean(s.editor.data+a,end-a);
                s.editor.cursor=a+TText::scroll(tv(str),static_cast<int>(left)+std::max(0,p.x-8),False);
                if(p.x<7&&s.path[0]&&!s.dirty)ar_tui_breakpoint(&s,row()+1);
            }else if(panelHeight()>0&&p.y>sourceHeight()+1&&p.y<size.y-1){panelFocus=true;
                if(pane==9){size_t i=first+p.y-sourceHeight()-2;
                    if(i<s.files.count){s.project_selected=i;if(e.mouse.eventFlags&meDoubleClick)sendCommand(cProjectOpenSelected);}}
                if(pane==2){size_t i=first+p.y-sourceHeight()-2;const auto *l=list();
                    if(l&&i<l->count)ard_ide_debug_select_frame(i);}}
            notice.clear();drawView();clearEvent(e);return;
        }
        if(e.what!=evKeyDown){TView::handleEvent(e);return;}
        auto &b=s.editor;ushort key=e.keyDown.keyCode;
        if(key==kbF6){setPane((pane+1)%11);clearEvent(e);return;}
        if(key==kbCtrlTab){if(!panelHeight())ar_ws_show(&panesLayout,AR_WS_BOTTOM);panelFocus=panelHeight()>0&&!panelFocus;drawView();clearEvent(e);return;}
        if(panelFocus&&key==kbTab){panelFocus=false;drawView();clearEvent(e);return;}
        if(panelFocus&&panelKey(key)){drawView();clearEvent(e);return;}
        if(panelFocus){TView::handleEvent(e);return;}
        bool used=true,moving=true;size_t before=b.cursor;
        switch(key){
        case kbLeft: if(b.cursor)b.cursor-=std::max<size_t>(1,TText::prev(TStringView(b.data,b.length),b.cursor));break;
        case kbRight: if(b.cursor<b.length)b.cursor+=std::max<size_t>(1,TText::next(TStringView(b.data+b.cursor,b.length-b.cursor)));break;
        case kbHome:editor_home(&b);break;case kbEnd:editor_end(&b);break;
        case kbUp:editor_up(&b);break;case kbDown:editor_down(&b);break;
        case kbPgUp:for(int i=0;i<sourceHeight();i++)editor_up(&b);break;
        case kbPgDn:for(int i=0;i<sourceHeight();i++)editor_down(&b);break;
        case kbCtrlHome:b.cursor=0;break;case kbCtrlEnd:b.cursor=b.length;break;
        default:moving=false;break;}
        if(moving){
            // Shared editor vertical movement uses byte columns; align to UTF-8 boundary.
            while(b.cursor && b.cursor<b.length && (static_cast<unsigned char>(b.data[b.cursor])&0xC0)==0x80)--b.cursor;
            if(e.keyDown.controlKeyState&kbShift){
                if(!b.selection_active){b.selection_anchor=before;b.selection_active=1;}
            }else editor_selection_clear(&b);
            if(key!=kbUp&&key!=kbDown&&key!=kbPgUp&&key!=kbPgDn)b.preferred_column_valid=0;
        }else if(key==kbBack||key==kbDel){
            if(!ard_ide_running()&&editor_selection_start(&b)==editor_selection_end(&b)){
                size_t n=key==kbBack&&b.cursor?TText::prev(TStringView(b.data,b.length),b.cursor):
                    key==kbDel&&b.cursor<b.length?TText::next(TStringView(b.data+b.cursor,b.length-b.cursor)):0;
                if(n>1){editor_selection_begin(&b);if(key==kbBack)b.cursor-=n;else b.cursor+=n;}
            }
            ar_tui_erase(&s,key==kbBack);
        }else if(key==kbEnter)ar_tui_insert(&s,"\n");
        else if(key==kbTab)ar_tui_insert(&s,"    ");
        else if(e.keyDown.textLength && !(e.keyDown.controlKeyState&(kbCtrlShift|kbAltShift))){
            std::string txt(e.keyDown.text,e.keyDown.textLength);
            if(txt.find('\0')==std::string::npos&&static_cast<unsigned char>(txt[0])>=32)ar_tui_insert(&s,txt.c_str());
        }else used=false;
        if(used){notice.clear();drawView();clearEvent(e);}else TView::handleEvent(e);
    }
};
class IdeApp : public TApplication {
    ArTuiSession &s;
    Workspace *work;
    bool save(bool as){
        if(ard_ide_running())return false;
        char path[sizeof s.path]={};
        if(s.path[0])std::strcpy(path,s.path);
        if(as||!s.path[0]){
            if(!path[0])std::snprintf(path,sizeof path,"main.%s",s.language==0?"pas":s.language==1?"c":"lua");
            if(!ask("Save source","Source file path",path,sizeof path))return false;
        }
        bool replace=s.path[0]&&!strcmp(path,s.path);
        if(!replace&&access(path,F_OK)==0){
            if(messageBox("Replace existing source? A backup will be kept.",mfConfirmation|mfYesNoCancel)!=cmYes)return false;
            replace=true;
        }
        if(ar_tui_save(&s,path,replace)!=1){messageBox("Save failed. Check the path, permissions or recovery file.",mfError|mfOKButton);return false;}
        work->notice="Source saved";return true;
    }
    bool switchOk(){
        if(ard_ide_running()){messageBox("Stop the running program first.",mfWarning|mfOKButton);return false;}
        if(!s.dirty)return true;
        auto r=messageBox("Save modified source?",mfConfirmation|mfYesNoCancel);
        return r==cmNo||(r==cmYes&&save(false));
    }
    bool projectSave(bool as){
        if(!s.project_active||ard_ide_running()){
            messageBox("Open a project and stop the program before saving.",mfWarning|mfOKButton);return false;
        }
        char path[sizeof s.project_path]={};
        if(s.project_path[0])std::strcpy(path,s.project_path);
        if(as||!path[0]){
            if(!path[0])std::strcpy(path,"project.db");
            if(!ask("Save project","SQLite project path",path,sizeof path))return false;
        }
        if(!ar_tui_project_save(&s,path)){messageBox("Project not saved. Check SQLite, path or protected destination.",mfError|mfOKButton);return false;}
        work->notice="SQLite project saved";return true;
    }
    bool projectSwitchOk(){
        if(!switchOk())return false;
        if(!s.project_dirty)return true;
        ushort r=messageBox("Save modified project and debugger settings?",mfConfirmation|mfYesNoCancel);
        return r==cmNo||(r==cmYes&&projectSave(false));
    }
    bool ready(){return !ard_ide_running()&&((!s.dirty&&s.path[0])||save(false));}
    bool buildReady(){
        if(ard_ide_running())return false;
        if(!s.project_active)return ready();
        if(s.dirty&&!save(false))return false;
        if(!art_files_main(&s.files)){messageBox("Select an executable project file as Main first.",mfWarning|mfOKButton);return false;}
        return true;
    }
    void start(int mode,const char *suite=nullptr){
        if(!buildReady())return;
        work->notice.clear();
        if(!ar_tui_start(&s,mode,suite))work->notice="Cannot start. Check source extension and tools. "+safe(ard_ide_build_message());
        else work->setPane(mode==AR_TUI_DEBUG?0:8);
        work->panelFocus=false;
    }
    void command(ushort c){
        char buf[4096]={};
        switch(c){
        case cNewPas:case cNewC:case cNewLua:if(switchOk()){ar_tui_new(&s,c-cNewPas,1);work->reset();}break;
        case cOpen:if(switchOk()&&ask("Open source","Pascal, C or Lua path",buf,sizeof buf)){
            if(ar_tui_open(&s,buf,1))work->reset();else messageBox("Source could not be opened.",mfError|mfOKButton);}break;
        case cSave:save(false);break;case cSaveAs:save(true);break;
        case cUndo:ar_tui_history(&s,0);break;case cRedo:ar_tui_history(&s,1);break;
        case cSelect:s.editor.cursor=0;editor_selection_begin(&s.editor);s.editor.cursor=s.editor.length;work->panelFocus=false;break;
        case cBuild:start(AR_TUI_BUILD);break;case cRun:start(AR_TUI_RUN);break;
        case cStop:ard_ide_stop();break;
        case cDebug:if(ard_ide_debugging())ard_ide_debug_command(ARD_DEBUG_CONTINUE);else start(AR_TUI_DEBUG);break;
        case cBreak:if(ready())ar_tui_breakpoint(&s,work->row()+1);break;
        case cCondition:
            if(s.language==2)messageBox("Conditional breakpoints are native GDB only.",mfInformation|mfOKButton);
            else if(ready()&&ask("Conditional breakpoint","Expression (empty clears)",buf,sizeof buf))ar_tui_condition(&s,work->row()+1,buf);
            break;
        case cStep:ard_ide_debug_command(ARD_DEBUG_STEP);break;case cNext:ard_ide_debug_command(ARD_DEBUG_NEXT);break;
        case cFinish:ard_ide_debug_command(ARD_DEBUG_FINISH);break;case cInterrupt:ard_ide_debug_command(ARD_DEBUG_INTERRUPT);break;
        case cWatch:if(ask("Watch","Expression",buf,sizeof buf)&&*buf){ar_tui_watch(&s,buf);work->setPane(1);}break;
        case cClearWatch:ar_tui_watch_clear(&s);work->setPane(1);break;
        case cRegs:ard_ide_debug_inspect(ARD_INSPECT_REGISTERS);work->setPane(6);break;
        case cThreads:ard_ide_debug_inspect(ARD_INSPECT_THREADS);work->setPane(7);break;
        case cLocals:case cWatches:case cStack:case cBreaks:case cTrace:case cMemory:work->setPane(c-cLocals);break;
        case cOutput:work->setPane(8);break;
        case cMemoryRead:if(ask("Read native memory","Address expression",buf,sizeof buf)&&ard_ide_debug_memory(buf))work->setPane(5);break;
        case cReport:if(ask("Export report","New report file",buf,sizeof buf)){
            if(ard_ide_debug_report(buf))work->notice="Report exported";else messageBox("Report not written (existing file or I/O error).",mfError|mfOKButton);}break;
        case cMeasure:start(ARD_VERIFY_MEASURE);break;case cChecks:start(ARD_VERIFY_MEMORY);break;
        case cValgrind:start(ARD_VERIFY_VALGRIND);break;case cCoverage:start(ARD_VERIFY_COVERAGE);break;
        case cProfile:start(ARD_VERIFY_PROFILE);break;case cLuaTrace:start(ARD_VERIFY_TRACE);break;
        case cSuite:if(ask("Regression suite","Existing TSV manifest",buf,sizeof buf))start(ARD_VERIFY_TEST,buf);break;
        case cProjectPane:work->setPane(9);break;
        case cProjectNew:
            if(projectSwitchOk()&&ar_tui_project_new(&s,s.language,1)){work->reset();work->setPane(9);work->notice="New project";}
            break;
        case cProjectOpen:
            if(projectSwitchOk()&&ask("Open project","Existing SQLite project",buf,sizeof buf)){
                if(ar_tui_project_open(&s,buf,1)){work->reset();work->setPane(9);work->notice=s.path[0]?"SQLite project opened":"Project opened; no readable main source";}
                else messageBox("Invalid project or debugger settings.",mfError|mfOKButton);
            }break;
        case cProjectSave:projectSave(false);break;
        case cProjectSaveAs:projectSave(true);break;
        case cProjectAdd:
            if(s.project_active&&ask("Register source","Existing Pascal, C or Lua file",buf,sizeof buf)){
                if(ar_tui_project_add(&s,buf)){work->setPane(9);work->notice="Source registered (not copied)";}
                else messageBox("Cannot register this source file.",mfError|mfOKButton);
            }else if(!s.project_active)messageBox("Create or open a project first.",mfInformation|mfOKButton);
            break;
        case cProjectAddCurrent:
            if(s.project_active&&ready()&&ar_tui_project_add(&s,s.path)){work->setPane(9);work->notice="Current source registered";}
            else work->notice="Create a project and save the current source first";
            break;
        case cProjectOpenSelected:
            if(s.project_selected<s.files.count&&switchOk()){
                if(ar_tui_project_select(&s,s.project_selected,1)){work->reset();work->pane=9;work->notice="Project source opened";}
                else messageBox("Selected source is unavailable.",mfError|mfOKButton);
            }break;
        case cProjectMain:
            if(ar_tui_project_main(&s,s.project_selected)){work->setPane(9);work->notice="Main source selected";}
            else messageBox("Select an executable source while stopped.",mfWarning|mfOKButton);
            break;
        case cProjectRemove:
            if(s.project_selected<s.files.count&&!ard_ide_running()&&messageBox("Remove reference only? The source file stays on disk.",mfConfirmation|mfYesNoCancel)==cmYes){
                ar_tui_project_remove(&s,s.project_selected);work->setPane(9);work->notice="Project reference removed";
            }break;
        case cProjectClose:
            if(s.project_active&&projectSwitchOk()&&ar_tui_project_close(&s,1)){work->reset();work->pane=0;work->notice="Project closed";}
            break;
        case cGitStatus: case cGitBranches: case cGitDiff: case cGitStaged: case cGitHistory: {
            const char *ops[]={"status","branches","diff","staged-diff","history"};
            work->gitView(ops[c-cGitStatus]);break;
        }
        case cTogglePanel:case cPanelLarger:case cPanelSmaller:case cFocusWorkspace:case cResetWorkspace:work->windowAction(c);break;
        case cHelp:messageBox("F2 Save, F3 Open, F5 Breakpoint, F7 Step, F8 Next, F9 Debug/Continue.\nF4 Project Explorer, F6 cycles panels; Ctrl-Tab changes focus. Click source gutter to toggle breakpoint.\nUses shared editor, file I/O, GDB and Lua runtime.",mfInformation|mfOKButton);break;
        }
        if(c!=cSave&&c!=cSaveAs&&c!=cReport&&c!=cBuild&&c!=cRun&&c!=cDebug&&c<cMeasure)work->notice.clear();
        work->drawView();
    }
public:
    IdeApp(ArTuiSession &session):TProgInit(&initStatusLine,&initMenuBar,&initDeskTop),s(session){
        work=new Workspace(deskTop->getExtent(),s);deskTop->insert(work);work->select();
        if(s.project_active)work->setPane(9);
    }
    static TMenuBar *initMenuBar(TRect r){
        r.b.y=r.a.y+1;
        return new TMenuBar(r,
            *new TSubMenu("~F~ile",kbAltF)+
              *new TMenuItem("New Pascal",cNewPas,kbNoKey)+*new TMenuItem("New C",cNewC,kbNoKey)+*new TMenuItem("New Lua",cNewLua,kbNoKey)+newLine()+
              *new TMenuItem("~O~pen...",cOpen,kbF3,hcNoContext,"F3")+*new TMenuItem("~S~ave",cSave,kbF2,hcNoContext,"F2")+*new TMenuItem("Save As...",cSaveAs,kbShiftF2)+newLine()+*new TMenuItem("E~x~it",cQuit,kbAltX)+
            *new TSubMenu("~E~dit",kbAltE)+*new TMenuItem("Undo",cUndo,kbCtrlZ)+*new TMenuItem("Redo",cRedo,kbCtrlY)+*new TMenuItem("Select All",cSelect,kbCtrlA)+
            *new TSubMenu("~P~roject",kbAltP)+
              *new TMenuItem("Project Explorer",cProjectPane,kbF4,hcNoContext,"F4")+
              *new TMenuItem("New Project",cProjectNew,kbNoKey)+*new TMenuItem("Open Project...",cProjectOpen,kbNoKey)+
              *new TMenuItem("Save Project",cProjectSave,kbCtrlF4)+*new TMenuItem("Save Project As...",cProjectSaveAs,kbNoKey)+newLine()+
              *new TMenuItem("Add File...",cProjectAdd,kbNoKey)+*new TMenuItem("Add Current Source",cProjectAddCurrent,kbNoKey)+
              *new TMenuItem("Open Selected",cProjectOpenSelected,kbNoKey)+*new TMenuItem("Set Main File",cProjectMain,kbNoKey)+
              *new TMenuItem("Remove Selected",cProjectRemove,kbNoKey)+newLine()+*new TMenuItem("Close Project",cProjectClose,kbNoKey)+
            *new TSubMenu("~T~eam",kbAltT)+*new TMenuItem("~S~tatus",cGitStatus,kbNoKey)+
              *new TMenuItem("~B~ranches",cGitBranches,kbNoKey)+*new TMenuItem("~D~iff",cGitDiff,kbNoKey)+
              *new TMenuItem("St~a~ged Diff",cGitStaged,kbNoKey)+*new TMenuItem("~H~istory",cGitHistory,kbNoKey)+
            *new TSubMenu("~B~uild",kbAltB)+*new TMenuItem("Compile / Check",cBuild,kbCtrlF9)+*new TMenuItem("Run",cRun,kbCtrlR)+*new TMenuItem("Stop",cStop,kbCtrlF2)+
            *new TSubMenu("~D~ebug",kbAltD)+*new TMenuItem("Debug / Continue",cDebug,kbF9)+*new TMenuItem("Toggle Breakpoint",cBreak,kbF5)+*new TMenuItem("Conditional Breakpoint...",cCondition,kbNoKey)+
              *new TMenuItem("Step Into",cStep,kbF7)+*new TMenuItem("Step Over",cNext,kbF8)+*new TMenuItem("Step Out",cFinish,kbShiftF8)+*new TMenuItem("Interrupt",cInterrupt,kbNoKey)+
              *new TMenuItem("Add Watch...",cWatch,kbNoKey)+*new TMenuItem("Clear Watches",cClearWatch,kbNoKey)+*new TMenuItem("Read Native Memory...",cMemoryRead,kbNoKey)+
            *new TSubMenu("~V~iew",kbAltV)+*new TMenuItem("Locals",cLocals,kbNoKey)+*new TMenuItem("Watches",cWatches,kbNoKey)+*new TMenuItem("Stack",cStack,kbNoKey)+*new TMenuItem("Breakpoints",cBreaks,kbNoKey)+*new TMenuItem("Stop Trace",cTrace,kbNoKey)+*new TMenuItem("Memory",cMemory,kbNoKey)+*new TMenuItem("Registers",cRegs,kbNoKey)+*new TMenuItem("Threads",cThreads,kbNoKey)+*new TMenuItem("Output",cOutput,kbNoKey)+
            *new TSubMenu("Ve~r~ify",kbAltR)+*new TMenuItem("Benchmark",cMeasure,kbNoKey)+*new TMenuItem("Runtime Checks",cChecks,kbNoKey)+*new TMenuItem("Valgrind",cValgrind,kbNoKey)+*new TMenuItem("Coverage",cCoverage,kbNoKey)+*new TMenuItem("Profile",cProfile,kbNoKey)+*new TMenuItem("Lua Line Trace",cLuaTrace,kbNoKey)+*new TMenuItem("Regression Suite...",cSuite,kbNoKey)+*new TMenuItem("Export Debug Report...",cReport,kbNoKey)+
            *new TSubMenu("~W~indow",kbAltW)+*new TMenuItem("~T~oggle Panel",cTogglePanel,kbNoKey)+*new TMenuItem("Larger Panel",cPanelLarger,kbNoKey)+*new TMenuItem("Smaller Panel",cPanelSmaller,kbNoKey)+*new TMenuItem("Focus Mode",cFocusWorkspace,kbNoKey)+*new TMenuItem("Reset Workspace",cResetWorkspace,kbNoKey)+
            *new TSubMenu("~H~elp",kbAltH)+*new TMenuItem("Keys...",cHelp,kbF1));
    }
    static TStatusLine *initStatusLine(TRect r){
        r.a.y=r.b.y-1;
        return new TStatusLine(r,*new TStatusDef(0,0xFFFF)+
            *new TStatusItem("~F2~ Save",kbF2,cSave)+*new TStatusItem("~F3~ Open",kbF3,cOpen)+
            *new TStatusItem("~F4~ Project",kbF4,cProjectPane)+*new TStatusItem("~F5~ Break",kbF5,cBreak)+*new TStatusItem("~F9~ Debug",kbF9,cDebug)+
            *new TStatusItem("~Alt-X~ Exit",kbAltX,cQuit)+*new TStatusItem(nullptr,kbF10,cmMenu));
    }
    void idle() override{
        TApplication::idle();
        if(ar_tui_poll(&s)){work->notice.clear();work->drawView();}
    }
    void handleEvent(TEvent &e) override{
        if(e.what==evCommand&&(e.message.command==cQuit||e.message.command==cmQuit)){
            if(projectSwitchOk()){e.message.command=cmQuit;TApplication::handleEvent(e);}else clearEvent(e);
            return;
        }
        TApplication::handleEvent(e);
        if(e.what==evCommand&&e.message.command>=cNewPas&&e.message.command<cQuit){command(e.message.command);clearEvent(e);}
    }
};
}
int main(int argc,char **argv)
{
    if(argc>2 || (argc==2&&!strcmp(argv[1],"--help"))){
        std::printf("Usage: %s [source.pas|source.c|source.lua|project.db]\n",argv[0]);return argc>2?2:0;
    }
    if(!isatty(STDIN_FILENO)||!isatty(STDOUT_FILENO)){std::fprintf(stderr,"A terminal is required.\n");return 2;}
    if(!ard_ide_host_init(argv[0]))return 1;
    ArTuiSession s;
    if(!ar_tui_init(&s)){ard_ide_shutdown();return 1;}
    if(argc==2&&!(art_file_language(argv[1])>=0?ar_tui_open(&s,argv[1],0):ar_tui_project_open(&s,argv[1],0))){
        std::fprintf(stderr,"Cannot open source: %s\n",argv[1]);ar_tui_free(&s);ard_ide_shutdown();return 1;
    }
    {IdeApp app(s);app.run();}
    ar_tui_free(&s);ard_ide_shutdown();return 0;
}
