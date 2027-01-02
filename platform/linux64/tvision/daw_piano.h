// Included inside the DAW frontend namespace after Session and palette definitions.
class PianoRoll : public TView {
    Session &s;
    uint32_t tick=0,origin=0;
    unsigned key=60,topKey=72,division=4,zoomCells=2,velocity=96;
    static constexpr int ruler=9;
    bool steps=false,marking=false;ArNoteSelection marks{};unsigned stepRow=0,stepCol=0;static constexpr int stepLabel=12,stepWidth=3;
    ArWorkspace noteWorkspace=AR_WORKSPACE_INIT(AR_WS_RIGHT,0,20,0);
    int dockWidth()const{return size.x>=84?ar_ws_extent(&noteWorkspace,AR_WS_RIGHT,size.x,64,16):0;}
    int canvasWidth()const{return size.x-dockWidth();}
    unsigned toolsFlags()const{unsigned f=daw_session_flags(s);ArPart *p=part();if(p){f|=AR_DAW_HAS_PART;if(p->pattern->notes.count)f|=AR_DAW_HAS_NOTES;}if(marking&&marks.count)f|=AR_DAW_HAS_SELECTION;return f;}
    void drawTools(){
        int w=dockWidth();if(!w)return;int x=canvasWidth();size_t n;const ArDawTool *tools=ar_daw_tools(steps?2:marking?3:1,&n);unsigned flags=toolsFlags();
        for(int y=2;y<size.y-2;y++){TDrawBuffer b;const char *label=y==2?(steps?"STEP TOOLS":marking?"MARKED NOTES":"NOTE TOOLS"):y-3<(int)n?tools[y-3].label:"";
            TColorAttr c=y==2?bar:(y-3<(int)n&&ar_daw_tool_enabled(tools+y-3,flags)?selected:muted);
            b.moveChar(0,' ',c,w);b.moveStr(1,tv(label),c,w-1);writeLine(x,y,w,1,b);}
    }
    int rows()const{return std::min(128,std::max(1,size.y-4));}
    uint32_t grid()const{return std::max(1u,static_cast<unsigned>(s.song.ppqn)/division);}
    unsigned columns()const{return static_cast<unsigned>(std::max(1,canvasWidth()-ruler))/zoomCells+1;}
    void line(int y,const std::string &text,TColorAttr color){
        if(y<0||y>=size.y||size.x<=0)return;
        TDrawBuffer b;b.moveChar(0,' ',color,size.x);b.moveStr(0,tv(text),color,size.x);writeLine(0,y,size.x,1,b);
    }
    void ensure(){
        ArPart *p=part();if(!p)return;
        tick=std::min(tick,p->length-1);
        if(key>topKey)topKey=key;
        else if(static_cast<int>(key)<static_cast<int>(topKey)-rows()+1)topKey=std::min(127u,key+rows()-1);
        if(tick<origin)origin=tick/grid()*grid();
        else if(static_cast<uint64_t>(tick)>=static_cast<uint64_t>(origin)+static_cast<uint64_t>(std::max(1u,columns()-1))*grid())
            origin=(tick/grid()-std::max(1u,columns()-1)+1)*grid();
    }
    void cursorMove(int dx,int dy){
        ArPart *p=part();if(!p)return;
        int64_t n=static_cast<int64_t>(tick)+static_cast<int64_t>(dx)*grid();
        tick=static_cast<uint32_t>(std::max<int64_t>(0,std::min<int64_t>(p->length-1,n)));
        key=static_cast<unsigned>(std::max(0,std::min(127,static_cast<int>(key)+dy)));
    }
    size_t hit() const{return ar_song_note_at(&s.song,id,tick,key);}
    bool update(size_t index,AmNote n){
        if(!s.editSong([&]{return ar_song_note_update(&s.song,id,index,n)!=0;})){
            status="Note overlaps another note or is outside part";return false;
        }
        tick=n.start;key=n.key;status="Note updated";return true;
    }
    bool stepFits()const{return canvasWidth()>=stepLabel+AR_DAW_STEP_COLUMNS*stepWidth&&size.y>=AR_DAW_STEP_ROWS+6;}
    void toggleCell(){
        if(!part())return;
        bool ok=s.editSong([&]{return ar_song_step_toggle(&s.song,id,ar_daw_drums()[stepRow].key,AR_DAW_STEP_COLUMNS,stepCol,velocity)!=0;});
        status=ok?"Step toggled (one Undo)":"Step protected or outside part";
    }
    void drawSteps(){
        for(int y=0;y<size.y;y++)line(y,"",field);
        if(!stepFits()){line(0,"Step Editor | widen terminal (60 columns) or hide tools",bar);return;}
        char label[120];line(0,"Step Editor | 16 steps across selected part"+s.loopText(),bar);
        std::snprintf(label,sizeof label,"MIDI %02u | Part %u | Step %u | Velocity %u",part()->track+1,id,stepCol+1,velocity);line(1,label,field);
        TDrawBuffer rulerLine;rulerLine.moveChar(0,' ',field,size.x);
        for(unsigned c=0;c<AR_DAW_STEP_COLUMNS;c++){std::snprintf(label,sizeof label,"%2u",c+1);rulerLine.moveStr(stepLabel+c*stepWidth,tv(label),field,stepWidth);}
        writeLine(0,2,size.x,1,rulerLine);
        for(unsigned r=0;r<AR_DAW_STEP_ROWS;r++){
            TDrawBuffer b;b.moveChar(0,' ',field,size.x);std::snprintf(label,sizeof label,"%s %u",ar_daw_drums()[r].label,ar_daw_drums()[r].key);
            b.moveStr(0,tv(label),r==stepRow?selected:field,stepLabel-1);
            for(unsigned c=0;c<AR_DAW_STEP_COLUMNS;c++){
                int a=ar_song_step_state(&s.song,id,ar_daw_drums()[r].key,AR_DAW_STEP_COLUMNS,c);
                char ch=a==AR_STEP_ON?'#':a==AR_STEP_OCCUPIED?'X':a==AR_STEP_INVALID?'-':'.';
                TColorAttr color=r==stepRow&&c==stepCol?selected:a==AR_STEP_ON?midi:a==AR_STEP_OCCUPIED?bar:field;
                b.moveChar(stepLabel+c*stepWidth,' ',color,stepWidth);b.moveChar(stepLabel+c*stepWidth+1,ch,color,1);
            }writeLine(0,3+r,size.x,1,b);
        }
        line(size.y-3,"GM note labels only | # step | X protected freeform note",field);
        line(size.y-2,"Arrows | Space/Enter toggle | +/- velocity | Note > Step Editor",field);
        drawTools();line(size.y-1,s.transportActive?s.transport:status,bar);
    }
public:
    uint32_t id=0;
    bool stepMode()const{return steps;}
    bool selectMode()const{return marking;}
    ~PianoRoll(){ar_note_selection_free(&marks);}
    void clearMarks(){ar_note_selection_clear(&marks);}
    void toggleSelection(){
        if(steps||!part())return;
        if(!marking&&!part()->pattern->notes.count){status="Insert notes first";drawView();return;}
        marking=!marking;clearMarks();
        status=marking?"Mark notes with Space or mouse":"Piano Roll ready";drawView();
    }
    void markAtCursor(){
        size_t i=hit();ArPart *p=part();
        if(p&&i==SIZE_MAX){
            // Off-grid notes may be shorter than a character cell. Mark the
            // earliest note whose rendered cell intersects the cursor.
            uint64_t end=static_cast<uint64_t>(tick)+grid();uint32_t earliest=UINT32_MAX;
            for(size_t j=0;j<p->pattern->notes.count;j++){AmNote n=p->pattern->notes.notes[j];if(n.key==key&&n.start<end&&static_cast<uint64_t>(n.start)+n.length>tick&&n.start<earliest){earliest=n.start;i=j;}}
        }
        if(!p||i==SIZE_MAX){status="No note at cursor";return;}
        status=ar_note_selection_toggle(&marks,i,p->pattern->notes.count)?std::to_string(marks.count)+" notes marked":"Cannot mark note";
    }
    void editMarks(bool rhythm,unsigned swing,int pitch,int velocityDelta){
        if(!marking||!marks.count){status="Mark notes first";drawView();return;}
        bool ok=s.editSong([&]{return rhythm?ar_song_quantize_selected(&s.song,id,marks.items,marks.count,grid(),swing)!=0:ar_song_transform_notes(&s.song,id,marks.items,marks.count,0,pitch,0,velocityDelta)!=0;});
        status=ok?(rhythm?(swing?"Marked notes swung":"Marked notes quantized"):"Marked notes updated"):"Marked edit rejected: collision or boundary";
        drawView();
    }
    void toggleSteps(){steps=!steps;marking=false;clearMarks();stepRow=stepCol=0;status=steps?"Step Editor ready":"Piano Roll ready";drawView();}
    std::string status="Arrows navigate | Space toggle | Esc arrangement";
    PianoRoll(const TRect &r,Session &ss,uint32_t partId):TView(r),s(ss),id(partId){
        options|=ofSelectable;growMode=gfGrowHiX|gfGrowHiY;eventMask|=evMouseDown;
        ArPart *p=part();if(p&&p->pattern->notes.count){tick=p->pattern->notes.notes[0].start;key=p->pattern->notes.notes[0].key;}
    }
    ArPart *part()const{return ar_part(&s.song,id);}
    uint32_t playCursor()const{ArPart *p=part();if(!p)return 0;
        uint32_t rel=steps?static_cast<uint32_t>(static_cast<uint64_t>(p->length)*stepCol/AR_DAW_STEP_COLUMNS):std::min(tick,p->length-1);
        return p->start+rel;
    }

    void toggleTools(){ar_ws_toggle(&noteWorkspace,AR_WS_RIGHT);ensure();drawView();}
    void transformAll(int pitch,int velocity){
        if(marking){editMarks(false,0,pitch,velocity);return;}
        if(!part())return;
        bool ok=s.editSong([&]{return ar_song_transform_notes(&s.song,id,nullptr,0,0,pitch,0,velocity)!=0;});
        status=ok?"All notes updated (one Undo)":"Part edit rejected: note boundary or collision";
        if(ok&&pitch)key=static_cast<unsigned>(std::max(0,std::min(127,static_cast<int>(key)+pitch)));
        ensure();drawView();
    }
    void setGrid(unsigned d){division=d;ensure();drawView();}
    void zoom(bool in){zoomCells=in?std::min(8u,zoomCells*2):std::max(1u,zoomCells/2);ensure();drawView();}
    void quantize(){
        if(marking){editMarks(true,0,0,0);return;}
        if(!part())return;
        status=s.editSong([&]{return ar_song_quantize(&s.song,id,grid())!=0;})?"Part quantized":"Quantize rejected: collision or part boundary";
        drawView();
    }
    void add(bool toggle){
        if(marking){markAtCursor();drawView();return;}
        ArPart *p=part();if(!p)return;size_t i=hit();
        if(i!=SIZE_MAX){if(toggle)remove();else status="Note already exists";drawView();return;}
        AmNote n={tick,std::min(grid(),p->length-tick),static_cast<uint8_t>(key),static_cast<uint8_t>(velocity),0};
        status=s.editSong([&]{return ar_song_note(&s.song,id,n)!=0;})?"Note inserted":"Note insertion rejected";
        drawView();
    }
    void remove(){
        if(marking){status="Leave mark mode before removing notes";drawView();return;}
        size_t i=hit();
        if(i==SIZE_MAX){status="No note at cursor";drawView();return;}
        status=s.editSong([&]{return ar_song_note_remove(&s.song,id,i)!=0;})?"Note removed":"Note removal failed";drawView();
    }
    void transform(int dx,int dy,int duration,int volume){
        if(marking){
            if(dx||duration){status="Use quantize/swing for marked timing";drawView();return;}
            editMarks(false,0,dy,volume);return;
        }
        ArPart *p=part();size_t i=hit();
        if(!p||i==SIZE_MAX){
            if(volume){velocity=static_cast<unsigned>(std::max(1,std::min(127,static_cast<int>(velocity)+volume)));status="Default velocity changed";}
            else status="Select a note first";
            drawView();return;
        }
        AmNote n=p->pattern->notes.notes[i];int64_t start=static_cast<int64_t>(n.start)+static_cast<int64_t>(dx)*grid();
        int64_t len=static_cast<int64_t>(n.length)+static_cast<int64_t>(duration)*grid();
        int pitch=static_cast<int>(n.key)+dy;
        if(start<0||start>=p->length||len<1||len>p->length-start||pitch<0||pitch>127){status="Note would exceed part or pitch bounds";drawView();return;}
        n.start=static_cast<uint32_t>(start);n.length=static_cast<uint32_t>(len);n.key=static_cast<uint8_t>(pitch);
        n.velocity=static_cast<uint8_t>(std::max(1,std::min(127,static_cast<int>(n.velocity)+volume)));
        update(i,n);ensure();drawView();
    }
    void draw()override{
        if(size.x<26||size.y<6){line(0,"Enlarge terminal",bar);return;}
        ArPart *p=part();if(!p){line(0,"Piano Roll | Part unavailable - Esc to arrangement",bar);return;}
        if(steps){drawSteps();return;}
        ensure();
        char btext[160];std::snprintf(btext,sizeof btext,"Piano Roll | MIDI %02u | Part %u | Pattern %u x%zu | %s%s",p->track+1,p->id,p->pattern->id,p->pattern->refs,s.path.empty()?"Untitled":s.path.c_str(),s.dirty?" *":"");
        line(0,safe(btext)+s.loopText(),bar);
        size_t n=hit();
        if(marking)std::snprintf(btext,sizeof btext,"Tick %u | Pitch %u | Grid 1/%u | %zu notes marked",tick,key,division*4,marks.count);
        else std::snprintf(btext,sizeof btext,"Tick %u / %u | Pitch %u | Velocity %u | Grid 1/%u | Notes %zu",tick,p->length,key,n==SIZE_MAX?velocity:p->pattern->notes.notes[n].velocity,division*4,p->pattern->notes.count);
        line(1,btext,field);
        static const char *names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        const unsigned width=static_cast<unsigned>(canvasWidth()-ruler);
        const uint64_t span=(static_cast<uint64_t>(width)+zoomCells-1)/zoomCells*grid(),end=static_cast<uint64_t>(origin)+span;
        for(int y=0;y<rows();y++){
            int pitch=static_cast<int>(topKey)-y;
            if(pitch<0){line(y+2,"",field);continue;}
            TDrawBuffer b;b.moveChar(0,' ',field,size.x);
            TColorAttr label=static_cast<unsigned>(pitch)==key?selected:((pitch%12==0)?bar:field);
            b.moveChar(0,' ',label,ruler);
            std::snprintf(btext,sizeof btext,"%3s%d %3d",names[pitch%12],pitch/12-1,pitch);b.moveStr(0,tv(btext),label,ruler);
            for(unsigned x=0;x<width;x++){
                uint64_t t=static_cast<uint64_t>(origin)+static_cast<uint64_t>(x/zoomCells)*grid();
                char ch=t>=p->length?' ':(x%zoomCells==0?(t%s.song.ppqn==0?'|':'.'):' ');
                b.moveChar(ruler+x,ch,field,1);
            }
            for(size_t i=0;i<p->pattern->notes.count;i++){
                AmNote note=p->pattern->notes.notes[i];uint64_t z=static_cast<uint64_t>(note.start)+note.length;
                if(note.key!=pitch||z<=origin||note.start>=end)continue;
                unsigned left=static_cast<unsigned>((std::max<uint64_t>(note.start,origin)-origin)/grid()*zoomCells);
                unsigned right=static_cast<unsigned>(((std::min(z,end)-origin+grid()-1)/grid())*zoomCells);
                left=std::min(width,left);right=std::min(width,right);
                if(right>left){bool marked=marking&&ar_note_selection_has(&marks,i);b.moveChar(ruler+left,marked?'*':'=',marked||(!marking&&i==n)?selected:midi,right-left);}
            }
            if(static_cast<unsigned>(pitch)==key&&tick>=origin){
                uint64_t x=static_cast<uint64_t>((tick-origin)/grid())*zoomCells;
                if(x<width)b.moveChar(ruler+static_cast<unsigned>(x),n==SIZE_MAX?'+':'#',selected,1);
            }
            writeLine(0,y+2,size.x,1,b);
        }
        for(int y=rows()+2;y<size.y-2;y++)line(y,"",field);
        drawTools();
        line(size.y-2,marking?"Space mark | Q quantize | W swing | +/- velocity | M done | C clear":"Ctrl+arrows move | Shift+Left/Right length | +/- velocity | Del remove",field);
        line(size.y-1,s.transportActive?s.transport:status,bar);
    }
    void handleEvent(TEvent &e)override{
        if(e.what==evMouseDown){
            TPoint q=makeLocal(e.mouse.where);ArPart *p=part();
            if(dockWidth()&&q.x>=canvasWidth()&&q.y>=2&&q.y<size.y-2){if(ushort cmd=daw_palette_hit(q.y-3,steps?2:marking?3:1,toolsFlags())){TEvent ev{};ev.what=evCommand;ev.message.command=cmd;putEvent(ev);}clearEvent(e);return;}
            if(steps){
                if(p&&stepFits()&&q.x>=stepLabel&&q.x<stepLabel+AR_DAW_STEP_COLUMNS*stepWidth&&q.y>=3&&q.y<3+AR_DAW_STEP_ROWS){
                    stepCol=(q.x-stepLabel)/stepWidth;stepRow=q.y-3;toggleCell();
                }drawView();clearEvent(e);return;
            }
            if(p&&q.x>=ruler&&q.y>=2&&q.y<2+rows()&&q.y-2<=static_cast<int>(topKey)){
                uint64_t at=static_cast<uint64_t>(origin)+static_cast<uint64_t>((q.x-ruler)/zoomCells)*grid();
                if(at<p->length){
                    tick=static_cast<uint32_t>(at);key=topKey-static_cast<unsigned>(q.y-2);
                    if(marking)markAtCursor();else if(e.mouse.eventFlags&meDoubleClick)add(true);
                }
            }
            ensure();drawView();clearEvent(e);return;
        }
        if(e.what==evKeyDown){
            auto k=e.keyDown.keyCode;auto mods=e.keyDown.controlKeyState;
            if(steps){
                if(k==kbLeft&&stepCol)stepCol--;else if(k==kbRight&&stepCol+1<AR_DAW_STEP_COLUMNS)stepCol++;
                else if(k==kbUp&&stepRow)stepRow--;else if(k==kbDown&&stepRow+1<AR_DAW_STEP_ROWS)stepRow++;
                else if(k==kbEnter||k==kbIns||(e.keyDown.textLength==1&&e.keyDown.text[0]==' '))toggleCell();
                else if(e.keyDown.textLength==1&&e.keyDown.text[0]=='+')velocity=std::min(127u,velocity+5);
                else if(e.keyDown.textLength==1&&e.keyDown.text[0]=='-')velocity=std::max(1,static_cast<int>(velocity)-5);
                else{TView::handleEvent(e);return;}
                drawView();clearEvent(e);return;
            }
            if(marking&&e.keyDown.textLength==1&&!(mods&(kbCtrlShift|kbAltShift))){
                char c=e.keyDown.text[0];
                if(c==' '){markAtCursor();drawView();clearEvent(e);return;}
                if(c=='q'||c=='w'){editMarks(true,c=='w'?25:0,0,0);clearEvent(e);return;}
                if(c=='+'||c=='-'){editMarks(false,0,0,c=='+'?5:-5);clearEvent(e);return;}
                if(c=='c'){clearMarks();status="Selection cleared";drawView();clearEvent(e);return;}
                if(c=='m'){TEvent ev{};ev.what=evCommand;ev.message.command=cSelectNotes;putEvent(ev);clearEvent(e);return;}
            }
            if(k==kbCtrlLeft||k==kbCtrlRight)transform(k==kbCtrlLeft?-1:1,0,0,0);
            else if(k==kbCtrlUp||k==kbCtrlDown)transform(0,k==kbCtrlUp?1:-1,0,0);
            else if(k==kbLeft||k==kbRight){
                if(mods&kbShift)transform(0,0,k==kbLeft?-1:1,0);
                else cursorMove(k==kbLeft?-1:1,0);
            }else if(k==kbUp||k==kbDown)cursorMove(0,k==kbUp?1:-1);
            else if(k==kbPgUp||k==kbPgDn)cursorMove(0,k==kbPgUp?12:-12);
            else if(k==kbHome)tick=0;
            else if(k==kbEnd){if(part())tick=part()->length-1;}
            else if(k==kbIns)add(false);
            else if(k==kbDel)remove();
            else if(e.keyDown.textLength==1&&e.keyDown.text[0]==' '&&!(mods&(kbCtrlShift|kbAltShift)))add(true);
            else if(e.keyDown.textLength==1&&e.keyDown.text[0]=='+'&&!(mods&(kbCtrlShift|kbAltShift)))transform(0,0,0,8);
            else if(e.keyDown.textLength==1&&e.keyDown.text[0]=='-'&&!(mods&(kbCtrlShift|kbAltShift)))transform(0,0,0,-8);
            else{TView::handleEvent(e);return;}
            ensure();drawView();clearEvent(e);return;
        }
        TView::handleEvent(e);
    }
};
