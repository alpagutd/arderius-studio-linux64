// Included in the Office frontend's anonymous namespace after Tvision types.
class SheetView : public TView {
    static constexpr int gutter=9, cellWidth=14;
    uint32_t top=0,left=0;
    bool editing=false;
    std::string input;
    size_t cursor=0;
    int rows() const {return std::max(1,size.y-4);}
    int cols() const {return std::max(1,(size.x-gutter)/cellWidth);}
    static uint32_t bound(int64_t n,uint32_t limit){return n<0?0:n>=limit?limit-1:static_cast<uint32_t>(n);}
    void scroll(){
        if(doc.row<top)top=doc.row;
        else if(doc.row>=top+static_cast<uint32_t>(rows()))top=doc.row-rows()+1;
        if(doc.col<left)left=doc.col;
        else if(doc.col>=left+static_cast<uint32_t>(cols()))left=doc.col-cols()+1;
    }
    std::string address(uint32_t r,uint32_t c){char name[12];sheet_column(c,name,sizeof name);return std::string(name)+std::to_string(r+1);}
    void whole(int y,const std::string &s,TColorAttr attr){
        if(size.x<=0||y<0||y>=size.y)return;
        TDrawBuffer b;b.moveChar(0,' ',attr,size.x);b.moveStr(0,tv(s),attr,size.x);writeLine(0,y,size.x,1,b);
    }
    void move(int dx,int dy,bool extend){
        ar_cells_select(&doc,bound(static_cast<int64_t>(doc.row)+dy,SHEET_ROWS),bound(static_cast<int64_t>(doc.col)+dx,SHEET_COLS),extend);
    }
    void start(bool keep){
        input=keep?sheet_input(&doc.doc.data.sheet,doc.row,doc.col):"";
        cursor=input.size();editing=true;status="Enter/Tab apply | Esc cancel";
    }
public:
    ArOfficeSession &doc;
    std::string status="Ready";
    SheetView(const TRect &r,ArOfficeSession &d):TView(r),doc(d){
        options|=ofSelectable;growMode=gfGrowHiX|gfGrowHiY;eventMask|=evMouseDown;showCursor();
    }
    bool commit(){
        if(!editing)return true;
        if(!ar_cells_set(&doc,input.c_str())){status="Cannot save cell";drawView();return false;}
        editing=false;input.clear();cursor=0;status="Cell updated";return true;
    }
    void edit(){if(!editing)start(true);drawView();}
    void draw() override{
        if(size.x<gutter+cellWidth||size.y<8){whole(0,"Enlarge terminal",bar);hideCursor();return;}
        scroll();Sheet &s=doc.doc.data.sheet;
        whole(0,std::string("Arderius Office | Spreadsheet | ")+(doc.path[0]?safe(doc.path):"Untitled")+((doc.dirty||editing)?" *":""),bar);
        std::string label=address(doc.row,doc.col)+"  fx  ";
        std::string formula=editing?clean(input.data(),input.size()):safe(sheet_input(&s,doc.row,doc.col));
        size_t offset=0;int avail=std::max(1,size.x-static_cast<int>(label.size()));
        if(editing){
            auto n=TText::width(TStringView(formula.data(),cursor));
            if(n>=static_cast<size_t>(avail))offset=TText::scroll(tv(formula),n-avail+1,True);
            offset=std::min(offset,cursor);
        }
        whole(1,label+formula.substr(offset),editing?selection:bar);
        TDrawBuffer header;header.moveChar(0,' ',bar,size.x);
        for(int i=0;i<cols()&&left+static_cast<uint32_t>(i)<SHEET_COLS;i++){
            char name[12];sheet_column(left+i,name,sizeof name);
            int x=gutter+i*cellWidth;header.moveStr(x+(cellWidth-static_cast<int>(strlen(name)))/2,TStringView(name,strlen(name)),bar,cellWidth);
        }
        writeLine(0,2,size.x,1,header);
        ArCellRange range=ar_cells_range(&doc);
        for(int i=0;i<rows();i++){
            uint32_t r=top+i;TDrawBuffer b;b.moveChar(0,' ',paper,size.x);
            if(r<SHEET_ROWS){
                std::string num=std::to_string(r+1);
                b.moveChar(0,' ',bar,gutter);b.moveStr(gutter-1-static_cast<int>(num.size()),tv(num),bar,gutter-1);
                for(int j=0;j<cols();j++){
                    uint32_t c=left+j;if(c>=SHEET_COLS)break;
                    int x=gutter+j*cellWidth;
                    bool selected=r>=range.r0&&r<=range.r1&&c>=range.c0&&c<=range.c1;
                    TColorAttr attr=r==doc.row&&c==doc.col?TColorAttr(0x1f):selected?selection:paper;
                    b.moveChar(x,' ',attr,cellWidth);
                    Sv v=sheet_value(&s,r,c);char numeric[64];
                    std::string value;
                    if(v.type==SV_TEXT)value=safe(sheet_input(&s,r,c));
                    else{sheet_format(&s,r,c,numeric,sizeof numeric);value=numeric;}
                    if(v.type==SV_TEXT&&!value.empty()&&value[0]=='\'')value.erase(0,1);
                    int used=std::min(cellWidth-1,static_cast<int>(TText::width(tv(value))));
                    int align=v.type==SV_NUMBER?cellWidth-1-used:0;
                    b.moveStr(x+align,tv(value),attr,cellWidth-1-align);
                    b.moveChar(x+cellWidth-1,'|',selected?attr:bar,1);
                }
            }
            writeLine(0,i+3,size.x,1,b);
        }
        ArRangeStats st=ar_sheet_stats(&s,range);
        char detail[160];std::snprintf(detail,sizeof detail,"%s:%s | Count %zu | Sum %.10g | Errors %zu | %s",
            address(range.r0,range.c0).c_str(),address(range.r1,range.c1).c_str(),st.numbers,st.total,st.errors,status.c_str());
        whole(size.y-1,detail,bar);
        if(editing){int x=static_cast<int>(label.size()+TText::width(TStringView(formula.data()+offset,cursor-offset)));setCursor(std::min(x,size.x-1),1);}
        else setCursor(gutter+static_cast<int>(doc.col-left)*cellWidth,3+static_cast<int>(doc.row-top));
        showCursor();
    }
    void handleEvent(TEvent &e) override{
        if(e.what==evMouseDown){
            TPoint p=makeLocal(e.mouse.where);
            if(p.y>=3&&p.y<3+rows()&&p.x>=gutter&&p.x<gutter+cols()*cellWidth&&commit()){
                ar_cells_select(&doc,bound(static_cast<int64_t>(top)+p.y-3,SHEET_ROWS),bound(static_cast<int64_t>(left)+(p.x-gutter)/cellWidth,SHEET_COLS),!!(e.mouse.controlKeyState&kbShift));drawView();
            }
            clearEvent(e);return;
        }
        if(e.what!=evKeyDown){TView::handleEvent(e);return;}
        auto key=e.keyDown.keyCode;bool used=true,shift=!!(e.keyDown.controlKeyState&kbShift);
        bool text=e.keyDown.textLength&&!(e.keyDown.controlKeyState&(kbCtrlShift|kbAltShift));
        if(editing){
            switch(key){
            case kbEsc:editing=false;input.clear();status="Edit cancelled";break;
            case kbEnter:case kbTab:if(commit())move(key==kbTab?(shift?-1:1):0,key==kbEnter?(shift?-1:1):0,false);break;
            case kbLeft:if(cursor)cursor-=std::max<size_t>(1,TText::prev(tv(input),cursor));break;
            case kbRight:if(cursor<input.size())cursor+=std::max<size_t>(1,TText::next(TStringView(input.data()+cursor,input.size()-cursor)));break;
            case kbHome:cursor=0;break;case kbEnd:cursor=input.size();break;
            case kbBack:if(cursor){size_t n=std::max<size_t>(1,TText::prev(tv(input),cursor));input.erase(cursor-n,n);cursor-=n;}break;
            case kbDel:if(cursor<input.size())input.erase(cursor,std::max<size_t>(1,TText::next(TStringView(input.data()+cursor,input.size()-cursor))));break;
            default:if(text){input.insert(cursor,e.keyDown.text,e.keyDown.textLength);cursor+=e.keyDown.textLength;}else used=false;break;
            }
        }else{
            switch(key){
            case kbLeft:move(-1,0,shift);break;case kbRight:move(1,0,shift);break;
            case kbUp:move(0,-1,shift);break;case kbDown:move(0,1,shift);break;
            case kbPgUp:move(0,-rows(),shift);break;case kbPgDn:move(0,rows(),shift);break;
            case kbHome:ar_cells_select(&doc,doc.row,0,shift);break;
            case kbCtrlHome:ar_cells_select(&doc,0,0,shift);break;
            case kbEnd:ar_cells_select(&doc,doc.row,SHEET_COLS-1,shift);break;
            case kbCtrlEnd:ar_cells_select(&doc,SHEET_ROWS-1,SHEET_COLS-1,shift);break;
            case kbTab:move(shift?-1:1,0,false);break;
            case kbEnter:move(0,shift?-1:1,false);break;
            case kbF4:start(true);break;
            case kbDel:status=ar_cells_clear(&doc)?"Cells cleared":"Cannot clear cells";break;
            case kbBack:start(false);break;
            default:if(text){start(false);input.assign(e.keyDown.text,e.keyDown.textLength);cursor=input.size();}else used=false;break;
            }
        }
        if(used){drawView();clearEvent(e);}else TView::handleEvent(e);
    }
};
