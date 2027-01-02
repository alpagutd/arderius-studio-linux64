// Terminal view of the same Office PageDoc, rich text and history as X11.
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
#define Uses_TScrollBar
#define Uses_TListViewer
#define Uses_MsgBox
#include <tvision/tv.h>
#include "word.h"
extern "C" {
#include "../typography.h"
}
#include "sheet_session.h"
#include "dtp_session.h"
#include "../preview/preview.h"
#include "ui.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <memory>
#include <new>
#include <vector>
#include <unistd.h>
#include <cerrno>
#include <sys/wait.h>
namespace {
using namespace ard_tv;
enum : ushort { cNew=150,cOpen,cSave,cSaveAs,cUndo,cRedo,cAll,cBold,cItalic,cUnder,cFont,cSize,
    cLeft,cCenter,cRight,cJustify,cStyleBody,cStyleTitle,cStyleH1,cStyleH2,cStyleQuote,cStyleCaption,cClear,cPortrait,cLandscape,cMargins,cPDF,cHelp,cNewWord,cNewSheet,cEditCell,cGoto,cCopy,cCut,cPaste,cCellClear,
    cFillDown,cFillRight,cCSVOpen,cCSVSave,cDbOpen,cDbCreate,cDbClose,cDbQuery,cDbImport,cPivot,cPivotImport,cMath,cPreview,cNewDtp,cStory,cAddText,cAddTable,cAddChart,cAddRect,cAddEllipse,cAddImage,cPageAdd,cPageGoto,cSelectObject,cGeometry,cDeleteObject,cLayerUp,cLayerDown,cLink,cBind,cEditData,cColor,cArrange,cNamedLayers,cAddLine,cAddCurve,cAddPath,cConvertPath,cPen,cNodeTool,cEditPath,cStrokeWidth,cGuides,cPaper,cWindowPanel,cWindowFocus,cWindowGrow,cWindowShrink,cWindowReset,cWindowArrange,cNewVector,cSVG,cGroup,cUngroup,cSmartSnap,cSnapObjects,cSnapPage,cSnapGrid,cBooleanUnion,cBooleanIntersect,cBooleanDifference,cBooleanXor,cNodeCorner,cNodeSmooth,cNodeSymmetric,cNodeSplit,cNodeDelete,cNodeAll,cNodeClear,cPaintPanel,cPaintSpec,cQuit };
const TColorAttr paper=0x70,bar=0x1F,selection=0x3F,toolColor=0x17;
class NamedFontList : public TListViewer {
    const ArFontList &fonts;
public:
    NamedFontList(const TRect &r,TScrollBar *scroll,const ArFontList &f):TListViewer(r,1,nullptr,scroll),fonts(f){
        setRange(static_cast<short>(std::min<size_t>(fonts.count,32767)));
    }
    void getText(char *out,short item,short maxLen) override {
        if(item<0||static_cast<size_t>(item)>=fonts.count||maxLen<1){out[0]=0;return;}
        const char *name=fonts.names[item];size_t len=std::min<size_t>(strlen(name),maxLen);
        while(len&&(static_cast<unsigned char>(name[len])&0xc0)==0x80)--len;
        memcpy(out,name,len);out[len]=0;
    }
    void selectItem(short item) override {
        if(item>=0&&item<range){focusItem(item);endModal(cmOK);}
    }
    void handleEvent(TEvent &e) override {
        if(e.what==evKeyDown&&range){
            auto key=e.keyDown.keyCode;
            if(key==kbEnter){selectItem(focused);clearEvent(e);return;}
            if(key==kbHome||key==kbEnd){focusItem(key==kbHome?0:range-1);drawView();clearEvent(e);return;}
            // Jump by first letter. Cycling the same letter visits all matches.
            if(e.keyDown.textLength==1){
                char c=e.keyDown.text[0];if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
                if(c>='a'&&c<='z'){
                    for(int step=1;step<=range;step++){
                        short i=static_cast<short>((focused+step)%range);char f=fonts.names[i][0];
                        if(f>='A'&&f<='Z')f=static_cast<char>(f-'A'+'a');
                        if(f==c){focusItem(i);drawView();break;}
                    }
                    clearEvent(e);return;
                }
            }
        }
        TListViewer::handleEvent(e);
    }
};
static bool chooseFont(char *name,size_t cap){
    ArFontList fonts{};
    if(!ar_font_list(&fonts)||!fonts.count){
        ar_font_list_free(&fonts);
        return ask("Font family","Catalog unavailable; enter a font family name",name,cap);
    }
    TRect area=TProgram::deskTop->getExtent();
    int w=std::min(66,area.b.x-area.a.x),h=std::min(23,area.b.y-area.a.y);
    if(w<30||h<11){ar_font_list_free(&fonts);return ask("Font family","Enter system font name",name,cap);}
    auto *dialog=new TDialog(TRect(0,0,w,h),"Font family");
    dialog->options|=ofCentered;
    dialog->insert(new TStaticText(TRect(2,1,w-2,2),"Choose installed font by name (arrows / Enter)"));
    auto *scroll=new TScrollBar(TRect(w-3,3,w-2,h-4));
    dialog->insert(scroll);
    auto *list=new NamedFontList(TRect(2,3,w-3,h-4),scroll,fonts);
    dialog->insert(list);
    for(short i=0;i<list->range;i++)if(!strcmp(name,fonts.names[i])){list->focusItem(i);break;}
    dialog->insert(new TStaticText(TRect(2,h-4,w-2,h-3),"F9 PDF preview uses the actual font."));
    dialog->insert(new TButton(TRect(w-22,h-3,w-12,h-1),"~A~pply",cmOK,bfDefault));
    dialog->insert(new TButton(TRect(w-11,h-3,w-1,h-1),"Cancel",cmCancel,bfNormal));
    list->select();ushort result=TProgram::deskTop->execView(dialog);
    bool ok=result==cmOK&&list->focused>=0&&static_cast<size_t>(list->focused)<fonts.count;
    if(ok){const char *chosen=fonts.names[list->focused];ok=strlen(chosen)<cap;if(ok)strcpy(name,chosen);}
    TObject::destroy(dialog);ar_font_list_free(&fonts);return ok;
}
static bool choosePaper(ArOfficeLayout &layout){
    char *names[AR_PAPER_COUNT];for(unsigned i=0;i<AR_PAPER_COUNT;i++)names[i]=const_cast<char *>(page_paper_name(i));
    ArFontList choices{};choices.names=names;choices.count=AR_PAPER_COUNT;
    auto *dialog=new TDialog(TRect(0,0,44,16),"Paper size");dialog->options|=ofCentered;
    dialog->insert(new TStaticText(TRect(2,1,42,2),"Choose physical paper (arrows / Enter)"));
    auto *list=new NamedFontList(TRect(2,3,41,11),nullptr,choices);dialog->insert(list);list->focusItem(layout.paper);
    dialog->insert(new TButton(TRect(20,12,30,14),"Apply",cmOK,bfDefault));
    dialog->insert(new TButton(TRect(32,12,42,14),"Cancel",cmCancel,bfNormal));
    list->select();ushort result=TProgram::deskTop->execView(dialog);
    int selected=list->focused;TObject::destroy(dialog);
    if(result!=cmOK||selected<0||selected>=AR_PAPER_COUNT)return false;
    layout.paper=selected;
    if(selected==AR_PAPER_CUSTOM){
        char mm[40];std::snprintf(mm,sizeof mm,"%.1f %.1f",layout.custom_w10?layout.custom_w10/10.:210.,layout.custom_h10?layout.custom_h10/10.:297.);
        if(!ask("Custom paper","Width height (mm; 100-1000)",mm,sizeof mm))return false;
        if(!page_paper_custom(&layout,mm)){messageBox("Invalid dimensions.",mfError|mfOKButton);return false;}
    }else layout.custom_w10=layout.custom_h10=0;
    return true;
}
struct Line {size_t a,b,next;};
class WordView : public TView {
    std::vector<Line> lines;
    size_t top=0;
    struct ToolHit{int x,y,w;ushort command;};
    std::vector<ToolHit> tools;
    static constexpr int textTop=3;
    int columns() const {return std::max(1,size.x-6);}
    int height() const {return std::max(1,size.y-textTop-2);}
    void wrap(){
        lines.clear();const char *s=ar_word_text(&doc);const size_t len=std::strlen(s);
        size_t a=0;
        for(;;){
            size_t b=a,space=a,width=0;
            while(b<len&&s[b]!='\n'){
                size_t n=std::max<size_t>(1,TText::next(TStringView(s+b,len-b)));
                n=std::min(n,len-b);
                size_t w=TText::width(tv(clean(s+b,n)));
                if(b>a&&width+w>static_cast<size_t>(columns()))break;
                width+=w;b+=n;if(s[b-1]==' ')space=b;
            }
            size_t next=b;
            if(b<len&&s[b]=='\n')next++;
            else if(b<len&&space>a&&s[b]!=' ')b=next=space;
            lines.push_back({a,b,next});
            if(next==len&&!(b<len&&s[b]=='\n'))break;
            a=next;
        }
    }
    size_t row() const {
        auto it=std::upper_bound(lines.begin(),lines.end(),doc.cursor,[](size_t pos,const Line &line){return pos<line.a;});
        return it==lines.begin()?0:static_cast<size_t>(it-lines.begin()-1);
    }
    std::string text(const Line &l){return clean(ar_word_text(&doc)+l.a,l.b-l.a);}
    size_t width(const Line &l,size_t to){return TText::width(tv(clean(ar_word_text(&doc)+l.a,std::min(to,l.b)-l.a)));}
    int origin(const Line &l){
        Frame *f=ar_word_frame(&doc);ArFormat fmt=ar_rich_at(&f->rich,l.a);
        unsigned align=fmt.mask&AR_R_ALIGN?fmt.align:f->style.align;
        int unused=std::max(0,columns()-static_cast<int>(width(l,l.b)));
        return 3+(align==1?unused/2:align==2?unused:0);
    }
    void wholeLine(int y,const std::string &s,TColorAttr color){
        if(size.x<=0||y<0||y>=size.y)return;
        TDrawBuffer b;b.moveChar(0,' ',color,size.x);b.moveStr(0,tv(s),color,size.x);writeLine(0,y,size.x,1,b);
    }
    void tool(TDrawBuffer &b,int &x,int y,int w,const std::string &name,ushort command,bool chosen=false){
        if(x+w>size.x)return;
        TColorAttr color=chosen?selection:toolColor;
        b.moveChar(x,' ',color,w);b.moveChar(x,'[',color,1);b.moveChar(x+w-1,']',color,1);
        b.moveStr(x+1,tv(name),color,w-2);
        tools.push_back({x,y,w,command});x+=w+1;
    }
    void toolbar(Frame *f){
        tools.clear();
        TDrawBuffer first;first.moveChar(0,' ',bar,size.x);int x=0;
        tool(first,x,1,6,"+New",cNew);tool(first,x,1,7,">Open",cOpen);tool(first,x,1,6,"Save",cSave);
        tool(first,x,1,7,"<Undo",cUndo);tool(first,x,1,7,">Redo",cRedo);
        tool(first,x,1,5,"PDF",cPDF);tool(first,x,1,12,"F9 Preview",cPreview);tool(first,x,1,12,std::string(page_paper_name(doc.doc.layout.paper))+" Paper",cPaper);
        writeLine(0,1,size.x,1,first);
        TDrawBuffer second;second.moveChar(0,' ',bar,size.x);x=0;
        ArFormat r=ar_rich_at(&f->rich,ar_word_start(&doc));
        int fw=std::min(29,std::max(12,size.x-43));
        tool(second,x,2,fw,"Font: "+safe(ar_word_current_font(&doc))+" v",cFont);
        tool(second,x,2,10,std::to_string(ar_word_current_size(&doc))+" pt v",cSize);
        tool(second,x,2,3,"B",cBold,r.mask&AR_R_BOLD?r.bold:f->style.bold);
        tool(second,x,2,3,"I",cItalic,r.mask&AR_R_ITALIC&&r.italic);
        tool(second,x,2,3,"U",cUnder,r.mask&AR_R_UNDER&&r.under);
        unsigned align=r.mask&AR_R_ALIGN?r.align:f->style.align;
        tool(second,x,2,3,"L",cLeft,align==0);tool(second,x,2,3,"C",cCenter,align==1);
        tool(second,x,2,3,"R",cRight,align==2);tool(second,x,2,3,"J",cJustify,align==3);
        writeLine(0,2,size.x,1,second);
    }
    size_t position(size_t index,int x){
        const Line &l=lines[index];auto s=text(l);
        return l.a+TText::scroll(tv(s),std::max(0,x-origin(l)),False);
    }
    TColorAttr attributes(Frame *f,size_t at){
        if(at>=ar_word_start(&doc)&&at<ar_word_end(&doc))return selection;
        ArFormat r=ar_rich_at(&f->rich,at);
        ushort style=0;
        if(r.mask&AR_R_BOLD?r.bold:f->style.bold)style|=slBold;
        if(r.mask&AR_R_ITALIC&&r.italic)style|=slItalic;
        if(r.mask&AR_R_UNDER&&r.under)style|=slUnderline;
        auto fg=TColorRGB(r.mask&AR_R_COLOR?r.color:f->style.color);
        return TColorAttr(fg,TColorBIOS(7),style);
    }
public:
    ArWordSession &doc;
    std::string status="Ready";
    WordView(const TRect &r,ArWordSession &d):TView(r),doc(d){options|=ofSelectable;growMode=gfGrowHiX|gfGrowHiY;eventMask|=evMouseDown;showCursor();}
    void reset(){top=0;drawView();}
    void draw() override{
        if(size.x<16||size.y<textTop+3){tools.clear();wholeLine(0,"Enlarge terminal",bar);hideCursor();return;}
        wrap();size_t current=row();
        if(current<top)top=current;else if(current>=top+static_cast<size_t>(height()))top=current-height()+1;
        Frame *f=ar_word_frame(&doc);
        wholeLine(0,std::string(doc.doc.mode==AR_MODE_DTP?"Arderius Office | DTP Story | ":"Arderius Office | Word Processor | ")+(doc.path[0]?safe(doc.path):"Untitled")+(doc.dirty?" *":""),bar);
        toolbar(f);
        for(int y=0;y<height();y++){
            TDrawBuffer b;b.moveChar(0,' ',paper,size.x);size_t at=top+static_cast<size_t>(y);
            if(at<lines.size()){
                const auto &l=lines[at];std::string t=text(l);int x=origin(l);
                b.moveStr(x,tv(t),paper,size.x-x);
                size_t i=0,col=0;
                while(i<t.size()){
                    size_t old=i;TText::next(tv(t),i,col);
                    if(i<=old)break;
                    size_t ncol=TText::width(TStringView(t.data()+old,i-old));
                    size_t start=col>=ncol?col-ncol:0;
                    TColorAttr a=attributes(f,l.a+old);
                    for(size_t dx=start;dx<col&&static_cast<size_t>(x)+dx<static_cast<size_t>(size.x);dx++)b.putAttribute(x+dx,a);
                }
            }
            writeLine(0,textTop+y,size.x,1,b);
        }
        ArFormat r=ar_rich_at(&f->rich,std::min(doc.cursor,std::strlen(frame_text(f))));
        std::string fmt="Font: "+safe(ar_word_current_font(&doc))+"  "+std::to_string(ar_word_current_size(&doc))+" pt";
        if(r.mask&AR_R_BOLD?r.bold:f->style.bold)fmt+=" Bold";
        if(r.mask&AR_R_ITALIC&&r.italic)fmt+=" Italic";
        if(r.mask&AR_R_UNDER&&r.under)fmt+=" Underline";
        wholeLine(size.y-2,fmt+" | "+(doc.doc.mode==AR_MODE_DTP?"DTP linked story":doc.doc.layout.word_landscape?"Landscape":"Portrait"),bar);
        wholeLine(size.y-1,"Line "+std::to_string(current+1)+" / "+std::to_string(lines.size())+" | "+(doc.doc.mode==AR_MODE_DTP?"F4/Esc Layout | ":"")+status,bar);
        int x=origin(lines[current])+static_cast<int>(width(lines[current],doc.cursor));
        setCursor(std::min(x,size.x-1),textTop+static_cast<int>(current-top));showCursor();
    }
    void handleEvent(TEvent &e) override{
        if(e.what==evMouseDown){
            TPoint p=makeLocal(e.mouse.where);
            for(const auto &t:tools)if(p.y==t.y&&p.x>=t.x&&p.x<t.x+t.w){
                TEvent command{};command.what=evCommand;command.message.command=t.command;
                putEvent(command);clearEvent(e);return;
            }
            wrap();
            if(p.y>=textTop&&p.y<textTop+height()&&top+static_cast<size_t>(p.y-textTop)<lines.size()){
                ar_word_select(&doc,position(top+p.y-textTop,p.x),!!(e.mouse.controlKeyState&kbShift));drawView();
            }
            clearEvent(e);return;
        }
        if(e.what!=evKeyDown){TView::handleEvent(e);return;}
        wrap();size_t pos=doc.cursor,i=row();bool used=true,moving=true;auto key=e.keyDown.keyCode;
        const char *s=ar_word_text(&doc);size_t len=std::strlen(s);
        switch(key){
        case kbLeft:if(pos)pos-=std::max<size_t>(1,TText::prev(TStringView(s,len),pos));break;
        case kbRight:if(pos<len)pos+=std::max<size_t>(1,TText::next(TStringView(s+pos,len-pos)));break;
        case kbHome:pos=lines[i].a;break;case kbEnd:pos=lines[i].b;break;
        case kbCtrlHome:pos=0;break;case kbCtrlEnd:pos=len;break;
        case kbUp:case kbDown:case kbPgUp:case kbPgDn:{
            int x=origin(lines[i])+static_cast<int>(width(lines[i],pos));size_t step=key==kbPgUp||key==kbPgDn?static_cast<size_t>(height()):1;
            size_t n=key==kbUp||key==kbPgUp?(i>step?i-step:0):std::min(i+step,lines.size()-1);
            pos=position(n,x);break;}
        default:moving=false;break;
        }
        if(moving)ar_word_select(&doc,pos,!!(e.keyDown.controlKeyState&kbShift));
        else if(key==kbBack||key==kbDel)ar_word_erase(&doc,key==kbBack);
        else if(key==kbEnter)ar_word_replace(&doc,"\n",1);
        else if(key==kbTab)ar_word_replace(&doc,"\t",1);
        else if(e.keyDown.textLength&&!(e.keyDown.controlKeyState&(kbCtrlShift|kbAltShift))){
            if(!ar_word_replace(&doc,e.keyDown.text,e.keyDown.textLength))status="Cannot insert text";
        }else used=false;
        if(used){drawView();clearEvent(e);}else TView::handleEvent(e);
    }
};
#include "sheet_view.h"
#include "dtp_view.h"
class OfficeApp : public TApplication {
    ArOfficeSession &doc;WordView *view=nullptr;SheetView *grid=nullptr;DtpView *layoutView=nullptr;TView *active=nullptr;
    ArWorkspace dtpWorkspace=AR_WORKSPACE_INIT(AR_WS_RIGHT,0,26,0),vectorWorkspace=AR_WORKSPACE_INIT(AR_WS_RIGHT,0,30,0);
    ArWorkspace &graphicsWorkspace(){return doc.doc.mode==AR_MODE_VECTOR?vectorWorkspace:dtpWorkspace;}
    std::unique_ptr<ArdDbWorkspace> database;
    std::unique_ptr<ArdPivotTable> pivot;
    void clearDb(){if(database)ard_workspace_close(database.get());database.reset();pivot.reset();}
    void note(const std::string &text){if(grid)grid->status=text;else if(view)view->status=text;else if(layoutView)layoutView->status=text;}
    void rebuild(bool story=false){
        clearDb();ar_word_clear_pending(&doc);if(active){deskTop->remove(active);TObject::destroy(active);}
        view=nullptr;grid=nullptr;layoutView=nullptr;
        if(doc.doc.mode==AR_MODE_SHEET){grid=new SheetView(deskTop->getExtent(),doc);active=grid;}
        else if(ar_graphics_mode(doc.doc.mode)&&!story){layoutView=new DtpView(deskTop->getExtent(),doc,graphicsWorkspace());active=layoutView;}
        else{view=new WordView(deskTop->getExtent(),doc);active=view;}
        deskTop->insert(active);active->select();
        for(ushort c=cBold;c<=cMargins;c++){if(!view||(doc.doc.mode==AR_MODE_DTP&&c>=cPortrait))disableCommand(c);else enableCommand(c);}
        for(ushort c=cEditCell;c<=cMath;c++){if(grid)enableCommand(c);else disableCommand(c);}
        for(ushort c=cStory;c<=cGuides;c++){if(layoutView||(c==cStory&&doc.doc.mode==AR_MODE_DTP))enableCommand(c);else disableCommand(c);}
        if(doc.doc.mode!=AR_MODE_SHEET){enableCommand(cPaper);enableCommand(cPortrait);enableCommand(cLandscape);}else{disableCommand(cPaper);disableCommand(cPortrait);disableCommand(cLandscape);}
        for(ushort c=cWindowPanel;c<=cWindowArrange;c++){if(layoutView)enableCommand(c);else disableCommand(c);}
        for(ushort c=cSmartSnap;c<=cBooleanXor;c++){if(layoutView)enableCommand(c);else disableCommand(c);}
        for(ushort c=cNodeCorner;c<=cNodeClear;c++){if(layoutView)enableCommand(c);else disableCommand(c);}
        for(ushort c=cPaintPanel;c<=cPaintSpec;c++){if(layoutView)enableCommand(c);else disableCommand(c);}
        if(doc.doc.mode==AR_MODE_VECTOR){
            for(ushort c:{cStory,cAddText,cAddTable,cAddChart,cAddImage,cPageAdd,cPageGoto,cLink,cBind,cEditData})disableCommand(c);
            enableCommand(cSVG);
        }else disableCommand(cSVG);
        // CSV import may create a spreadsheet from either workspace.
        enableCommand(cCSVOpen);
    }
    bool commit(){return !grid||grid->commit();}
    bool save(bool as){
        if(!commit())return false;
        char path[sizeof doc.path]={};if(doc.path[0])std::strcpy(path,doc.path);
        if(as||!path[0]){if(!path[0])std::strcpy(path,grid?"sheet.arp":doc.doc.mode==AR_MODE_DTP?"layout.arp":doc.doc.mode==AR_MODE_VECTOR?"drawing.arp":"document.arp");if(!ask("Save document","Arderius Office document",path,sizeof path))return false;}
        bool replace=doc.path[0]&&!strcmp(path,doc.path);
        if(!replace&&access(path,F_OK)==0){
            if(messageBox("Replace document? A backup will be kept.",mfConfirmation|mfYesNoCancel)!=cmYes)return false;
            replace=true;
        }
        if(!ar_office_save(&doc,path,replace)){messageBox("Document save failed.",mfError|mfOKButton);return false;}
        note("Document saved");return true;
    }
    bool switchOk(){
        if(!commit())return false;
        if(!doc.dirty)return true;
        auto r=messageBox("Save modified document?",mfConfirmation|mfYesNoCancel);return r==cmNo||(r==cmYes&&save(false));
    }
    bool newMode(ArOfficeMode mode){
        if(!switchOk()||!ar_office_new(&doc,mode,1))return false;
        rebuild();note("New document");return true;
    }
    void dbOpen(bool create){
        char path[1024]="data.db";
        if(!ask(create?"Create SQLite database":"Open SQLite database","Separate database path",path,sizeof path))return;
        if(!database)database.reset(new(std::nothrow) ArdDbWorkspace{});
        if(!database){note("Not enough memory");return;}
        if(ard_workspace_open(database.get(),path,create))pivot.reset();
        note(database->status);
    }
    void dbImport(bool usePivot){
        if(!database||!database->db||(usePivot&&!pivot)){note("Open a database and run the query or pivot first");return;}
        char msg[160];ar_cells_import_sql(&doc,&database->grid,usePivot?pivot.get():nullptr,msg,sizeof msg);note(msg);
    }
    void dbQuery(){
        if(!database||!database->db){note("Open a database first");return;}
        char statement[ARD_SQL_QUERY];std::snprintf(statement,sizeof statement,"%s",database->query);
        if(!ask("Execute SQL","One SQL statement (may modify this database)",statement,sizeof statement))return;
        pivot.reset();if(ard_workspace_statement(database.get(),statement))ard_workspace_run(database.get());
        note(database->status);
    }
    void dbPivot(){
        if(!database||!database->db){note("Open a database first");return;}
        ArdPivotSpec p{};std::strcpy(p.table,"records");std::strcpy(p.row,"name");std::strcpy(p.value,"quantity");
        char aggregate[16]="SUM",filter[128]="";
        if(!ask("Pivot Table","Table name",p.table,sizeof p.table)||
           !ask("Pivot Table","Row field",p.row,sizeof p.row)||
           !ask("Pivot Table","Column field (optional)",p.column,sizeof p.column)||
           !ask("Pivot Table","Aggregate: SUM, COUNT, AVG, MIN, MAX",aggregate,sizeof aggregate))return;
        const char *names[]={"SUM","COUNT","AVG","MIN","MAX"};
        int a=0;while(a<5&&strcmp(aggregate,names[a]))a++;
        if(a==5){note("Unknown aggregate");return;}p.aggregate=a;
        if(a!=ARD_PIVOT_COUNT&&!ask("Pivot Table","Numeric value field",p.value,sizeof p.value))return;
        if(!ask("Pivot Table","Filter field (optional)",p.filter_field,sizeof p.filter_field))return;
        if(p.filter_field[0]){if(!ask("Pivot Table","Filter value",filter,sizeof filter))return;std::strcpy(p.filter_value,filter);}
        pivot.reset(new(std::nothrow) ArdPivotTable{});
        if(!pivot){note("Not enough memory");return;}
        if(!ard_workspace_pivot(database.get(),&p,pivot.get()))pivot.reset();
        note(database->status);
    }
    bool sheetCommand(ushort c){
        if(!grid)return false;
        if(c<cEditCell||c>cMath)return false;
        if(c!=cEditCell&&!commit())return true;
        char path[4096]={};
        switch(c){
        case cEditCell:grid->edit();break;
        case cGoto:{char cell[24]="A1";uint32_t row,col;
            if(ask("Go to cell","Cell address",cell,sizeof cell)){
                if(ar_cell_address(cell,&row,&col))ar_cells_select(&doc,row,col,0);else note("Invalid cell address");
            }break;}
        case cCopy:note(ar_cells_copy(&doc)?"Range copied":"Copy failed");break;
        case cCut:note(ar_cells_cut(&doc)?"Range cut":"Cut failed");break;
        case cPaste:note(ar_cells_paste(&doc)?"Range pasted":"Paste failed");break;
        case cCellClear:note(ar_cells_clear(&doc)?"Cells cleared":"Clear failed");break;
        case cFillDown:case cFillRight:{
            auto r=ar_cells_range(&doc);
            uint64_t count=static_cast<uint64_t>(r.r1-r.r0+1)*(r.c1-r.c0+1);
            if(count>100000&&messageBox("Fill a large range? This may allocate many cells.",mfConfirmation|mfYesNoCancel)!=cmYes)break;
            note(ar_cells_fill(&doc,c==cFillRight)?"Range filled":"Fill failed");break;}
        case cCSVSave:std::strcpy(path,"sheet.csv");if(ask("Export CSV","New CSV file",path,sizeof path))note(ar_cells_csv_save(&doc,path)?"CSV exported":"CSV export failed (existing file protected)");break;
        case cDbOpen:dbOpen(false);break;case cDbCreate:dbOpen(true);break;
        case cDbClose:clearDb();note("Database closed");break;
        case cDbQuery:dbQuery();break;case cDbImport:dbImport(false);break;
        case cPivot:dbPivot();break;case cPivotImport:dbImport(true);break;
        case cMath:messageBox("SUM, AVERAGE, COUNT, IF, scientific functions, statistics and matrix functions use the shared engine. MDETERM and INDEX(MINVERSE(...),row,col) use optional LAPACK for advanced matrices.",mfInformation|mfOKButton);break;
        }
        return true;
    }
    void apply(ArFormat p,unsigned clear=0,bool para=false){
        view->status=ar_word_format(&doc,p,clear,para)?"Format applied":"Select text or a nonempty paragraph first";
    }
    void preview(){
        if(!commit())return;
        if(!ar_preview_console()){
            messageBox("Live KMS preview needs an active physical Linux TTY. Ctrl+F9 exports PDF here.",mfInformation|mfOKButton);
            return;
        }
        char executable[4096];ssize_t len=readlink("/proc/self/exe",executable,sizeof executable-1);
        if(len<1||static_cast<size_t>(len)>=sizeof executable-1){note("Cannot locate preview helper");return;}
        executable[len]=0;std::string helper=executable;helper.resize(helper.find_last_of('/')+1);helper+="arderius-preview";
        if(access(helper.c_str(),X_OK)!=0){note("Build arderius-preview with preview-build.sh");return;}
        char tmp[]="/tmp/arderius-preview.XXXXXX";
        if(!mkdtemp(tmp)){note("Cannot create private preview directory");return;}
        std::string pdf=std::string(tmp)+"/page.pdf";
        bool made=ar_office_pdf(&doc,pdf.c_str());int result=-1;
        if(made){
            // Leave Tvision's terminal state before the helper takes over the
            // physical console. The helper restores the original scanout/VT.
            suspend();
            pid_t pid=fork();
            if(pid==0){execl(helper.c_str(),helper.c_str(),"--kms",pdf.c_str(),static_cast<char *>(nullptr));_exit(127);}
            if(pid>0){int status;pid_t got;do got=waitpid(pid,&status,0);while(got<0&&errno==EINTR);
                if(got==pid&&WIFEXITED(status))result=WEXITSTATUS(status);}
            resume();
        }
        unlink(pdf.c_str());unlink((pdf+".new").c_str());unlink((pdf+".tmp").c_str());rmdir(tmp);
        if(!made)note("Preview PDF failed; document unchanged");
        else if(result==0)note("Preview closed");
        else messageBox("Preview unavailable. Check Poppler, DRM console access and optional libdrm build. Document unchanged.",mfInformation|mfOKButton);
    }
    void command(ushort c){
        char path[4096]={};
        switch(c){
        case cPaintPanel:if(layoutView)layoutView->togglePaint();break;
        case cPaintSpec:if(layoutView){
            Frame *f=ar_dtp_selected(&doc);if(!f||!ar_vector_kind(f->kind)){note("Select a vector object");break;}
            char spec[256];if(!ar_paint_format(page_frame_paint(f),spec,sizeof spec))break;
            if(ask("Paint Values","mode fillRGB strokeRGB width dash cap join",spec,sizeof spec)){
                ArPaint p{};if(ar_paint_parse(&p,spec)&&change_paint(&doc.doc,&doc.history,f->id,p)){doc.dirty=1;layoutView->activatePaint();note("Paint updated | one Undo");}
                else note("Invalid paint or protected object");
            }
        }break;
        case cNodeCorner:case cNodeSmooth:case cNodeSymmetric:case cNodeSplit:case cNodeDelete:case cNodeAll:case cNodeClear:
            if(layoutView)layoutView->nodeCommand(c-cNodeCorner);break;
        case cWindowArrange:if(layoutView)layoutView->toggleArrange();break;
        case cSmartSnap:if(layoutView)layoutView->toggleSnap();break;
        case cSnapObjects:case cSnapPage:case cSnapGrid:
            if(layoutView)layoutView->toggleSnapSource(c==cSnapObjects?AR_SNAP_OBJECTS:c==cSnapPage?AR_SNAP_PAGE:AR_SNAP_GRID);break;
        case cBooleanUnion:case cBooleanIntersect:case cBooleanDifference:case cBooleanXor:
            if(layoutView)layoutView->booleanCommand(static_cast<ArBoolean>(c-cBooleanUnion));break;
        case cGroup:case cUngroup:if(layoutView)layoutView->groupCommand(c==cUngroup);break;
        case cWindowPanel:case cWindowFocus:case cWindowGrow:case cWindowShrink:case cWindowReset:
            if(layoutView){
                if(c==cWindowPanel)ar_ws_toggle(&graphicsWorkspace(),AR_WS_RIGHT);
                else if(c==cWindowFocus)ar_ws_focus(&graphicsWorkspace());
                else if(c==cWindowReset)ar_ws_reset(&graphicsWorkspace());
                else {ar_ws_show(&graphicsWorkspace(),AR_WS_RIGHT);ar_ws_resize(&graphicsWorkspace(),AR_WS_RIGHT,c==cWindowGrow?4:-4,26,60);}
                note(graphicsWorkspace().focus?"Focus mode":ar_ws_visible(&graphicsWorkspace(),AR_WS_RIGHT)?"Object palette enabled (84+ columns)":"Object palette hidden");
                layoutView->drawView();
            }break;
        case cNew:newMode(doc.doc.mode);break;
        case cNewWord:newMode(AR_MODE_WORD);break;
        case cNewSheet:newMode(AR_MODE_SHEET);break;
        case cNewDtp:newMode(AR_MODE_DTP);break;
        case cNewVector:newMode(AR_MODE_VECTOR);break;
        case cSVG:if(doc.doc.mode==AR_MODE_VECTOR){std::strcpy(path,"drawing.svg");if(ask("Export SVG","Vector file",path,sizeof path))note(page_svg(&doc.doc,path)?"SVG exported":"SVG export failed or file exists");}break;
        case cOpen:if(switchOk()&&ask("Open document","Word, Spreadsheet, DTP or Vector (.arp)",path,sizeof path)){
            if(ar_office_open(&doc,path,static_cast<ArOfficeMode>(0),1)){rebuild();note("Document opened");}
            else messageBox("Cannot open document. Check the ARP file.",mfError|mfOKButton);
        }break;
        case cCSVOpen:if(switchOk()&&ask("Import CSV","CSV file (opens as new spreadsheet)",path,sizeof path)){
            if(ar_cells_csv_open(&doc,path,1)){rebuild();note("CSV imported");}else note("CSV import failed; document retained");
        }break;
        case cSave:save(false);break;case cSaveAs:save(true);break;
        case cUndo:case cRedo:if(commit()){
            bool ok=view?ar_word_undo(&doc,c==cRedo):ar_office_undo(&doc,c==cRedo);if(view&&doc.doc.mode==AR_MODE_DTP&&!ar_word_frame(&doc))rebuild();if(layoutView&&ok)layoutView->resetNodeSelection();note(ok?(c==cRedo?"Redo":"Undo"):"Nothing to undo/redo");
        }break;
        case cAll:if(grid){if(commit()){
            ar_cells_select(&doc,0,0,0);ar_cells_select(&doc,SHEET_ROWS-1,SHEET_COLS-1,1);
            // Keep the active cell at A1 while selecting the whole sparse grid.
            doc.anchor_row=doc.row;doc.anchor_col=doc.col;doc.row=doc.col=0;
        }}else if(view){ar_word_select(&doc,0,0);ar_word_select(&doc,std::strlen(ar_word_text(&doc)),1);}break;
        case cPaper:case cPortrait:case cLandscape:{
            if(doc.doc.mode==AR_MODE_SHEET)break;ArOfficeLayout l=doc.doc.layout;
            if(c==cPaper){if(!choosePaper(l))break;}
            else if(ar_graphics_mode(doc.doc.mode))l.dtp_portrait=c==cPortrait;else l.word_landscape=c==cLandscape;
            if(std::memcmp(&l,&doc.doc.layout,sizeof l)==0)break;
            if(change_layout(&doc.doc,&doc.history,l)){doc.dirty=1;note("Page layout changed");}
            else note("Existing objects or margins do not fit this paper");
            break;}
        case cPreview:preview();break;
        case cPDF:if(commit()){std::strcpy(path,grid?"sheet.pdf":doc.doc.mode==AR_MODE_DTP?"layout.pdf":doc.doc.mode==AR_MODE_VECTOR?"drawing.pdf":"document.pdf");
            if(ask("Export PDF","New PDF path",path,sizeof path)){
                if(ar_office_pdf(&doc,path))note("PDF exported");else messageBox("PDF export failed. Choose a new path; rich text needs Pango/Cairo.",mfError|mfOKButton);
            }}break;
        case cHelp:messageBox(layoutView?"Tab selects objects; arrows move, Shift+arrows resize. Drag with mouse. F4 edit story, F5 add page, Ctrl+T add text, PgUp/PgDn navigate. Use Layout for objects/layers/data. Precision (Alt+R): Smart Snap and Boolean. Path (Alt+T): Node Tool, C/S/Y modes, I split, Del deletes node. F8 Paper; F9 preview (+/- zoom, f/w fit, arrows pan); Ctrl+F9 PDF.":grid?"Type to replace a cell; F4 edits it. Enter/Tab applies; Esc cancels. Arrows and Shift+arrows navigate/select; Ctrl+G jumps to an address. Sheet/Data menus contain range, CSV, SQL and Pivot operations. F2 Save, F9 Preview, Ctrl+F9 PDF.":"F2 Save, F3 Open, F9 Preview, Ctrl+F9 Export PDF. Shift+arrows or Ctrl+A select. Ctrl+B/U and Alt+I format text. F6 Font, F7 Point Size, F8 Paper. Preview: +/- zoom, f/w fit, arrows pan. Font size and family are saved in the shared ARP document and used by PDF. Terminal display uses fixed-width cells.",mfInformation|mfOKButton);break;
        default:
            if(sheetCommand(c)||dtpCommand(c))break;
            if(view)wordCommand(c);
        }
        active->drawView();
    }
    static bool unsignedValue(const char *s,uint32_t &v){
        if(!s||!*s||*s<'0'||*s>'9')return false;
        char *end=nullptr;errno=0;unsigned long n=std::strtoul(s,&end,10);
        if(errno||*end||n>UINT32_MAX)return false;
        v=static_cast<uint32_t>(n);return true;
    }
    bool dtpCommand(ushort c){
        if(!ar_graphics_mode(doc.doc.mode)||c<cStory||c>cGuides)return false;
        if(doc.doc.mode==AR_MODE_VECTOR&&(c==cStory||c==cAddText||c==cAddTable||c==cAddChart||c==cAddImage||c==cPageAdd||c==cPageGoto||c==cLink||c==cBind||c==cEditData))return true;
        if(c==cStory){
            if(view){rebuild();note("Layout");return true;}
            Frame *f=ar_dtp_selected(&doc);
            if(f&&f->kind==F_TEXT&&ar_word_frame(&doc)){ar_word_select(&doc,0,0);rebuild(true);note("Editing linked story");}
            else note("Select a text frame first");
            return true;
        }
        if(!layoutView)return true;
        Frame *f=ar_dtp_selected(&doc);char path[8192]={};uint32_t n=0,row,col;bool ok=false;
        switch(c){
        case cAddText:ok=ar_dtp_add(&doc,F_TEXT);break;
        case cAddTable:ok=ar_dtp_add(&doc,F_TABLE);break;
        case cAddChart:ok=ar_dtp_add(&doc,F_CHART);break;
        case cAddRect:ok=ar_dtp_add(&doc,F_RECT);break;
        case cAddEllipse:ok=ar_dtp_add(&doc,F_ELLIPSE);break;
        case cAddLine:ok=ar_dtp_path(&doc,"stroke M 0 0 L 10000 10000");break;
        case cAddCurve:ok=ar_dtp_path(&doc,"stroke M 0 0 C 3000 0 7000 10000 10000 10000");break;
        case cConvertPath:ok=ar_dtp_convert_path(&doc);break;
        case cPen:
            std::snprintf(path,sizeof path,"open 30 40 30 40 140 80 180 80 220 140 220 140");
            if(!ask("Pen Tool","open/close/fill then x y handle-x handle-y per node",path,sizeof path))return true;
            ok=ar_dtp_pen(&doc,path);break;
        case cNodeTool:layoutView->toggleNodes();return true;
        case cEditPath:
            if(!f||f->kind!=F_PATH||!ar_path_format(&f->path,path,sizeof path))break;
            if(!ask("Edit Path","stroke [width]/fill M L C Z (0..10000)",path,sizeof path))return true;
            ok=ar_dtp_path_edit(&doc,path);break;
        case cStrokeWidth:
            if(!f||!ar_vector_kind(f->kind)||!(page_frame_paint(f).flags&AR_PAINT_STROKE))break;
            std::snprintf(path,sizeof path,"%u",page_frame_paint(f).width);
            if(!ask("Stroke Width","Width 1..40 logical units",path,sizeof path))return true;
            ok=unsignedValue(path,n)&&ar_dtp_stroke(&doc,n);break;
        case cAddPath:
            std::snprintf(path,sizeof path,"fill M 0 0 C 0 10000 10000 10000 10000 0 Z");
            if(!ask("New path","stroke/fill M L C Z (0..10000)",path,sizeof path))return true;
            ok=ar_dtp_path(&doc,path);break;
        case cAddImage:if(!ask("Insert image","BMP, PNG or JPEG (optional loader)",path,sizeof path))return true;ok=ar_dtp_image(&doc,path);break;
        case cPageAdd:ok=ar_dtp_append_page(&doc);break;
        case cPageGoto:
            std::snprintf(path,sizeof path,"%u",doc.dtp_page+1);
            if(!ask("Go to page","Page number",path,sizeof path))return true;
            ok=unsignedValue(path,n)&&n&&ar_dtp_page(&doc,n-1);break;
        case cSelectObject:
            std::snprintf(path,sizeof path,"%u",doc.dtp_selected);
            if(!ask("Select object","Object ID on this page (0 clears)",path,sizeof path))return true;
            ok=unsignedValue(path,n)&&ar_dtp_select(&doc,n);break;
        case cGeometry:if(f){
            ArTransform t=f->transform;auto r=t.rect;long values[6]={};
            std::snprintf(path,sizeof path,"%d %d %d %d %d %u",r.x,r.y,r.w,r.h,t.angle,t.flip);
            if(!ask("Object geometry","X Y Width Height Angle Flip(0-3)",path,sizeof path))return true;
            // Bound input to logical page units before the shared normalizer.
            char *at=path,*end=nullptr;bool valid=true;
            for(long &v:values){errno=0;v=std::strtol(at,&end,10);if(errno||end==at){valid=false;break;}at=end;}
            if(valid&&*at=='\0'&&values[0]>=0&&values[0]<page_canvas_width(&doc.doc)&&values[1]>=0&&values[1]<page_canvas_height(&doc.doc)&&values[2]>=FRAME_MIN&&values[2]<=page_canvas_width(&doc.doc)&&values[3]>=FRAME_MIN&&values[3]<=page_canvas_height(&doc.doc)&&values[4]>=-360&&values[4]<=360&&values[5]>=0&&values[5]<=3){
                t.rect={static_cast<int>(values[0]),static_cast<int>(values[1]),static_cast<int>(values[2]),static_cast<int>(values[3])};t.angle=static_cast<int>(values[4]);t.flip=static_cast<unsigned>(values[5]);ok=ar_dtp_transform(&doc,t);
            }}break;
        case cDeleteObject:
            if(!f)return true;
            if(messageBox("Delete selected object? Structural edits reset undo history.",mfConfirmation|mfYesNoCancel)!=cmYes)return true;
            ok=ar_dtp_delete(&doc);break;
        case cLayerUp:case cLayerDown:ok=ar_dtp_layer(&doc,c==cLayerUp);break;
        case cLink:
            if(!ask("Link text frames","Empty target text frame ID (may be on another page)",path,sizeof path))return true;
            ok=unsignedValue(path,n)&&ar_dtp_link(&doc,n);break;
        case cBind:
            if(!f||(f->kind!=F_TABLE&&f->kind!=F_CHART))break;
            {char colname[16];sheet_column(f->col,colname,sizeof colname);std::snprintf(path,sizeof path,"%s%u",colname,f->row+1);}
            if(!ask("Bind data","Starting cell address, e.g. A1",path,sizeof path))return true;
            ok=ar_cell_address(path,&row,&col)&&ar_dtp_bind(&doc,row,col);break;
        case cEditData:
            std::strcpy(path,"A1");if(!ask("Edit data cell","Cell address",path,sizeof path))return true;
            if(!ar_cell_address(path,&row,&col))break;
            {const char *old=sheet_input(&doc.doc.data.sheet,row,col);
            if(std::strlen(old)>=sizeof path){note("Cell too long for this dialog");return true;}
            std::strcpy(path,old);}
            if(!ask("Cell value","Text, number or formula",path,sizeof path))return true;
            ok=ar_dtp_cell(&doc,row,col,path);break;
        case cColor:
            if(!f)break;
            std::snprintf(path,sizeof path,"%06X",f->color);
            if(!ask("Object color","Six hexadecimal RGB digits",path,sizeof path))return true;
            if(std::strlen(path)==6&&std::strspn(path,"0123456789abcdefABCDEF")==6)
                ok=ar_dtp_color(&doc,static_cast<unsigned>(std::strtoul(path,nullptr,16)));
            break;
        case cArrange:
            if(f)std::snprintf(path,sizeof path,"left %u",f->id);
            if(!ask("Arrange objects","left/hcenter/right/top/vcenter/bottom; distribute-x/y; snap; then IDs",path,sizeof path))return true;
            ok=ar_dtp_arrange(&doc,path);break;
        case cNamedLayers:{
            size_t first=0;
            auto showLayers=[&](){
                std::string info="Layers (back to front)\n";
                for(size_t i=first;i<first+5&&i<page_layers_count(&doc.doc);i++){
                    const ArLayer *q=page_layer_at(&doc.doc,i);
                    info+="#"+std::to_string(q->id)+" "+std::string(q->name).substr(0,32)+(q->flags&AR_LAYER_VISIBLE?" Show":" Hide")+(q->flags&AR_LAYER_LOCKED?" Lock":" Edit")+(q->flags&AR_LAYER_PRINT?" Print\n":" NoPrint\n");
                }
                info+="Commands: add Name; assign layerID objectIDs;\nflags ID show lock print (0/1); rename ID Name;\nup ID; down ID; next; prev.";
                messageBox(info.c_str(),mfInformation|mfOKButton);
            };
            for(;;){showLayers();path[0]=0;
                if(!ask("Named layers","Enter command (see layer list)",path,sizeof path))return true;
                if(!std::strcmp(path,"next")){if(first+5<page_layers_count(&doc.doc))first+=5;continue;}
                if(!std::strcmp(path,"prev")){if(first>=5)first-=5;continue;}
                ok=ar_dtp_action_text(&doc.doc,&doc.history,doc.dtp_page,AR_DTP_NAMED_LAYERS,path)!=AR_DTP_REJECTED;
                if(ok){doc.dirty=1;if(!ar_dtp_selected(&doc))ar_dtp_select(&doc,0);}break;
            }break;
        }
        case cGuides:layoutView->toggleGuides();return true;
        default:return false;
        }
        if(ok&&c==cEditPath)layoutView->resetNodeSelection();
        note(ok?"Layout updated":"Action unavailable or invalid input");
        return true;
    }
    void wordCommand(ushort c){
        char path[4096]={};Frame *f=ar_word_frame(&doc);ArFormat old=ar_rich_at(&f->rich,ar_word_start(&doc)),p{};ArOfficeLayout layout=doc.doc.layout;
        switch(c){
        case cBold:p.mask=AR_R_BOLD;p.bold=!(old.mask&AR_R_BOLD?old.bold:f->style.bold);apply(p);break;
        case cItalic:p.mask=AR_R_ITALIC;p.italic=!old.italic;apply(p);break;
        case cUnder:p.mask=AR_R_UNDER;p.under=!old.under;apply(p);break;
        case cFont:std::snprintf(path,sizeof path,"%s",ar_word_current_font(&doc));
            if(chooseFont(path,sizeof path))
                view->status=ar_word_font(&doc,path)?(doc.pending_font[0]?"Font selected for next text":"Font applied"):"Invalid font name";
            break;
        case cSize:std::snprintf(path,sizeof path,"%u",ar_word_current_size(&doc));
            if(ask("Point size","4 to 144 points",path,sizeof path)){uint32_t v;if(!unsignedValue(path,v)||!ar_word_size(&doc,v))view->status="Invalid point size";else view->status=doc.pending_point?"Point size selected for next text":"Point size applied";}break;
        case cLeft:case cCenter:case cRight:case cJustify:p.mask=AR_R_ALIGN;p.align=c-cLeft;apply(p,0,true);break;
        case cStyleBody:case cStyleTitle:case cStyleH1:case cStyleH2:case cStyleQuote:case cStyleCaption:
            view->status=ar_word_preset(&doc,static_cast<ArParagraphPreset>(c-cStyleBody))?"Paragraph style applied":"Select a nonempty paragraph; typography required";break;
        case cClear:ar_word_clear_pending(&doc);apply(p,AR_R_ALL);break;
        case cPortrait:case cLandscape:layout.word_landscape=c==cLandscape;if(ar_word_layout(&doc,layout))view->status="Page layout changed";break;
        case cMargins:std::snprintf(path,sizeof path,"%u",layout.word_margin);
            if(ask("Page margin","15 to 75 logical units",path,sizeof path)){char *end=nullptr;long v=std::strtol(path,&end,10);if(*end||v<15||v>75)view->status="Invalid margin";else{layout.word_margin=static_cast<uint32_t>(v);if(ar_word_layout(&doc,layout))view->status="Margin changed";}}break;
        }
    }
public:
    OfficeApp(ArOfficeSession &d):TProgInit(&initStatusLine,&initMenuBar,&initDeskTop),doc(d){rebuild();}
    ~OfficeApp(){clearDb();}
    static TMenuBar *initMenuBar(TRect r){
        r.b.y=r.a.y+1;
        return new TMenuBar(r,*new TSubMenu("~F~ile",kbAltF)+
            *new TMenuItem("New",cNew,kbCtrlN)+*new TMenuItem("New Word Document",cNewWord,kbNoKey)+*new TMenuItem("New Spreadsheet",cNewSheet,kbNoKey)+*new TMenuItem("New DTP Document",cNewDtp,kbNoKey)+*new TMenuItem("New Vector Drawing",cNewVector,kbNoKey)+newLine()+*new TMenuItem("Open...",cOpen,kbF3)+*new TMenuItem("Save",cSave,kbF2)+*new TMenuItem("Save As...",cSaveAs,kbShiftF2)+
            *new TMenuItem("Print Preview",cPreview,kbF9)+*new TMenuItem("Export PDF...",cPDF,kbCtrlF9)+*new TMenuItem("Export SVG...",cSVG,kbNoKey)+newLine()+*new TMenuItem("Exit",cQuit,kbAltX)+
            *new TSubMenu("~E~dit",kbAltE)+*new TMenuItem("Undo",cUndo,kbCtrlZ)+*new TMenuItem("Redo",cRedo,kbCtrlY)+*new TMenuItem("Select All",cAll,kbCtrlA)+
            *new TSubMenu("F~o~rmat",kbAltO)+*new TMenuItem("Bold",cBold,kbCtrlB)+*new TMenuItem("Italic",cItalic,kbAltI)+*new TMenuItem("Underline",cUnder,kbCtrlU)+
            *new TMenuItem("Font Family...",cFont,kbNoKey)+*new TMenuItem("Point Size...",cSize,kbNoKey)+newLine()+
            *new TMenuItem("Align Left",cLeft,kbNoKey)+*new TMenuItem("Center",cCenter,kbNoKey)+*new TMenuItem("Align Right",cRight,kbNoKey)+*new TMenuItem("Justify",cJustify,kbNoKey)+*new TMenuItem("Clear Formatting",cClear,kbNoKey)+newLine()+
            *new TMenuItem("Style: Body",cStyleBody,kbNoKey)+*new TMenuItem("Style: Title",cStyleTitle,kbNoKey)+*new TMenuItem("Style: Heading 1",cStyleH1,kbNoKey)+*new TMenuItem("Style: Heading 2",cStyleH2,kbNoKey)+*new TMenuItem("Style: Quote",cStyleQuote,kbNoKey)+*new TMenuItem("Style: Caption",cStyleCaption,kbNoKey)+
            *new TSubMenu("~P~age",kbAltP)+*new TMenuItem("Paper Size...",cPaper,kbF8)+*new TMenuItem("Portrait",cPortrait,kbNoKey)+*new TMenuItem("Landscape",cLandscape,kbNoKey)+*new TMenuItem("Margins...",cMargins,kbNoKey)+
            *new TSubMenu("~S~heet",kbAltS)+*new TMenuItem("Edit Cell",cEditCell,kbF4)+*new TMenuItem("Go to Cell...",cGoto,kbCtrlG)+newLine()+
            *new TMenuItem("Cut Range",cCut,kbCtrlX)+*new TMenuItem("Copy Range",cCopy,kbCtrlC)+*new TMenuItem("Paste Range",cPaste,kbCtrlV)+
            *new TMenuItem("Clear Range",cCellClear,kbNoKey)+*new TMenuItem("Fill Down",cFillDown,kbCtrlD)+*new TMenuItem("Fill Right",cFillRight,kbCtrlR)+newLine()+
            *new TMenuItem("Import CSV...",cCSVOpen,kbNoKey)+*new TMenuItem("Export CSV...",cCSVSave,kbNoKey)+*new TMenuItem("Formula Functions...",cMath,kbNoKey)+
            *new TSubMenu("~D~ata",kbAltD)+*new TMenuItem("~O~pen SQLite...",cDbOpen,kbF5)+*new TMenuItem("Create SQLite...",cDbCreate,kbNoKey)+*new TMenuItem("Close Database",cDbClose,kbNoKey)+newLine()+
            *new TMenuItem("~E~xecute SQL...",cDbQuery,kbF6)+*new TMenuItem("~I~mport Result",cDbImport,kbF7)+*new TMenuItem("Build ~P~ivot...",cPivot,kbF8)+*new TMenuItem("Import Pi~v~ot",cPivotImport,kbNoKey)+
            *new TSubMenu("~L~ayout",kbAltL)+*new TMenuItem("Edit Story / Layout",cStory,kbNoKey)+*new TMenuItem("Add Text Frame",cAddText,kbNoKey)+*new TMenuItem("Add Table",cAddTable,kbNoKey)+*new TMenuItem("Add Chart",cAddChart,kbNoKey)+*new TMenuItem("Add Rectangle",cAddRect,kbNoKey)+*new TMenuItem("Add Ellipse",cAddEllipse,kbNoKey)+*new TMenuItem("Import Image...",cAddImage,kbNoKey)+newLine()+
            *new TMenuItem("Add Page",cPageAdd,kbNoKey)+*new TMenuItem("Go to Page...",cPageGoto,kbNoKey)+*new TMenuItem("Select Object...",cSelectObject,kbNoKey)+*new TMenuItem("Geometry...",cGeometry,kbNoKey)+*new TMenuItem(AR_DTP_ARRANGE_LABEL,cArrange,kbNoKey)+*new TMenuItem("Group",cGroup,kbNoKey)+*new TMenuItem("Ungroup",cUngroup,kbNoKey)+*new TMenuItem(AR_DTP_LAYERS_LABEL,cNamedLayers,kbNoKey)+*new TMenuItem("Move Forward",cLayerUp,kbNoKey)+*new TMenuItem("Move Backward",cLayerDown,kbNoKey)+*new TMenuItem("Delete Object...",cDeleteObject,kbNoKey)+
            *new TMenuItem("Link Text Frames...",cLink,kbNoKey)+*new TMenuItem("Bind Data...",cBind,kbNoKey)+*new TMenuItem("Edit Data Cell...",cEditData,kbNoKey)+*new TMenuItem("Shape Color...",cColor,kbNoKey)+*new TMenuItem("Toggle Guides",cGuides,kbNoKey)+
            *new TSubMenu("Pa~t~h",kbAltT)+*new TMenuItem("~P~en Tool...",cPen,kbNoKey)+*new TMenuItem("~N~ode Tool",cNodeTool,kbNoKey)+*new TMenuItem("Add Line",cAddLine,kbNoKey)+*new TMenuItem("Add Bezier",cAddCurve,kbNoKey)+*new TMenuItem("Path Commands...",cAddPath,kbNoKey)+*new TMenuItem("Convert to Path",cConvertPath,kbNoKey)+*new TMenuItem("Edit Path...",cEditPath,kbNoKey)+*new TMenuItem("~S~troke Width...",cStrokeWidth,kbNoKey)+*new TMenuItem("~F~ill & Stroke Palette",cPaintPanel,kbNoKey)+*new TMenuItem("Paint ~V~alues...",cPaintSpec,kbNoKey)+newLine()+*new TMenuItem("~C~orner Nodes",cNodeCorner,kbNoKey)+*new TMenuItem("S~m~ooth Nodes",cNodeSmooth,kbNoKey)+*new TMenuItem("S~y~mmetric Nodes",cNodeSymmetric,kbNoKey)+*new TMenuItem("Spl~i~t Next Segment",cNodeSplit,kbNoKey)+*new TMenuItem("~D~elete Node",cNodeDelete,kbNoKey)+*new TMenuItem("Select ~A~ll Nodes",cNodeAll,kbNoKey)+*new TMenuItem("Clear Node Selection",cNodeClear,kbNoKey)+
            *new TSubMenu("P~r~ecision",kbAltR)+*new TMenuItem("~M~agnet: Smart Snapping",cSmartSnap,kbNoKey)+*new TMenuItem("Toggle ~O~bject Snap",cSnapObjects,kbNoKey)+*new TMenuItem("Toggle ~P~age Snap",cSnapPage,kbNoKey)+*new TMenuItem("Toggle ~G~rid Snap",cSnapGrid,kbNoKey)+newLine()+*new TMenuItem("~A~rrange Selection",cWindowArrange,kbNoKey)+*new TMenuItem("~U~nion",cBooleanUnion,kbNoKey)+*new TMenuItem("~I~ntersection",cBooleanIntersect,kbNoKey)+*new TMenuItem("~S~ubtract (back - front)",cBooleanDifference,kbNoKey)+*new TMenuItem("~X~OR",cBooleanXor,kbNoKey)+
            *new TSubMenu("~W~indow",kbAltW)+*new TMenuItem("~T~oggle Object Palette",cWindowPanel,kbNoKey)+*new TMenuItem("Wider Palette",cWindowGrow,kbNoKey)+*new TMenuItem("Narrower Palette",cWindowShrink,kbNoKey)+*new TMenuItem("Focus Mode",cWindowFocus,kbNoKey)+*new TMenuItem("Reset Workspace",cWindowReset,kbNoKey)+*new TMenuItem("~A~rrange Palette",cWindowArrange,kbNoKey)+
            *new TSubMenu("~H~elp",kbAltH)+*new TMenuItem("Keys...",cHelp,kbF1));
    }
    static TStatusLine *initStatusLine(TRect r){r.a.y=r.b.y-1;return new TStatusLine(r,*new TStatusDef(0,0xFFFF)+*new TStatusItem("~F2~ Save",kbF2,cSave)+*new TStatusItem("~F3~ Open",kbF3,cOpen)+*new TStatusItem("~F9~ Preview",kbF9,cPreview)+*new TStatusItem("~Ctrl-F9~ PDF",kbCtrlF9,cPDF)+*new TStatusItem("~Alt-X~ Exit",kbAltX,cQuit)+*new TStatusItem(nullptr,kbF10,cmMenu));}
    void handleEvent(TEvent &e) override{
        if(e.what==evKeyDown&&e.keyDown.keyCode==kbF8){command(grid?cPivot:cPaper);clearEvent(e);return;}
        if(e.what==evKeyDown&&view&&(e.keyDown.keyCode==kbF6||e.keyDown.keyCode==kbF7)){
            command(e.keyDown.keyCode==kbF6?cFont:cSize);clearEvent(e);return;
        }
        if(e.what==evKeyDown&&ar_graphics_mode(doc.doc.mode)){
            ushort c=0;auto k=e.keyDown.keyCode;
            if(doc.doc.mode==AR_MODE_VECTOR){if(k==kbDel&&layoutView&&!layoutView->nodesActive())c=cDeleteObject;}
            else if(k==kbF4||(view&&k==kbEsc))c=cStory;
            else if(layoutView&&k==kbF5)c=cPageAdd;
            else if(layoutView&&k==kbCtrlT)c=cAddText;
            else if(layoutView&&k==kbDel&&!layoutView->nodesActive())c=cDeleteObject;
            if(c){command(c);clearEvent(e);return;}
        }
        if(e.what==evCommand&&(e.message.command==cQuit||e.message.command==cmQuit)){
            if(switchOk()){e.message.command=cmQuit;TApplication::handleEvent(e);}else clearEvent(e);return;
        }
        TApplication::handleEvent(e);
        if(e.what==evCommand&&e.message.command>=cNew&&e.message.command<cQuit){command(e.message.command);clearEvent(e);}
    }
};
}
int main(int argc,char **argv){
    if(argc>2||(argc==2&&!std::strcmp(argv[1],"--help"))){std::printf("Usage: %s [document.arp | --sheet | --dtp | --vector]\n",argv[0]);return argc>2?2:0;}
    if(!isatty(STDIN_FILENO)||!isatty(STDOUT_FILENO)){std::fprintf(stderr,"A terminal is required.\n");return 2;}
    ArOfficeSession d;bool sheet=argc==2&&!std::strcmp(argv[1],"--sheet");
    bool dtp=argc==2&&!std::strcmp(argv[1],"--dtp");bool vector=argc==2&&!std::strcmp(argv[1],"--vector");
    if(!ar_office_init(&d,vector?AR_MODE_VECTOR:dtp?AR_MODE_DTP:sheet?AR_MODE_SHEET:AR_MODE_WORD))return 1;
    if(argc==2&&!sheet&&!dtp&&!vector&&!ar_office_open(&d,argv[1],static_cast<ArOfficeMode>(0),0)){std::fprintf(stderr,"Cannot open Office document: %s\n",argv[1]);ar_office_free(&d);return 1;}
    {OfficeApp app(d);app.run();}
    ar_office_free(&d);return 0;
}
