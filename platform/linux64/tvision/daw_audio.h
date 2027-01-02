// Non-destructive audio clip editor, using the shared disk-streamed waveform.
class AudioEditor : public TView {
    Session &s;
    uint64_t cursor=0,origin=0,span=0,markIn=0,markOut=0;
    bool markedIn=false,markedOut=false,waveOk=false;
    std::vector<int> peaks;
    std::string cachedPath;
    uint64_t cachedFrom=UINT64_MAX,cachedCount=0;
    int cachedWidth=0;
    int width()const{return std::max(1,std::min(4096,size.x-4));}
    void line(int y,const std::string &str,TColorAttr color){
        if(y<0||y>=size.y||size.x<=0)return;
        TDrawBuffer b;b.moveChar(0,' ',color,size.x);b.moveStr(0,tv(str),color,size.x);writeLine(0,y,size.x,1,b);
    }
    void clampView(){
        ArClip *c=clip();if(!c)return;
        cursor=std::min(cursor,c->len-1);span=std::max<uint64_t>(1,std::min(span?span:c->len,c->len));
        origin=std::min(origin,c->len-span);
        if(cursor<origin)origin=cursor;else if(cursor>=origin+span)origin=cursor-span+1;
        if(markedIn&&markIn>=c->len)markedIn=false;
        if(markedOut&&markOut>c->len)markedOut=false;
    }
    void loadWave(){
        ArClip *c=clip();if(!c)return;
        int n=width();uint64_t from=c->in+origin;
        if(cachedPath==c->path&&cachedFrom==from&&cachedCount==span&&cachedWidth==n)return;
        cachedPath=c->path;cachedFrom=from;cachedCount=span;cachedWidth=n;
        peaks.assign(static_cast<size_t>(n),0);
        ArSource src{};
        waveOk=ar_source_open(&src,AR_AUDIO,c->path)&&ar_audio_wave(&src,from,span,static_cast<unsigned>(n),AR_BLOCK,peaks.data());
        ar_source_close(&src);
    }
    void moveCursor(int dir,bool fine){
        ArClip *c=clip();if(!c)return;
        uint64_t delta=fine?1:std::max<uint64_t>(1,span/10);
        cursor=dir<0?(cursor>delta?cursor-delta:0):std::min(c->len-1,cursor+delta);
    }
public:
    uint32_t id;
    std::string status="Left/Right seek | I/O mark | S split | T trim | Esc arrangement";
    AudioEditor(const TRect &r,Session &ss,uint32_t clipId):TView(r),s(ss),id(clipId){
        options|=ofSelectable;growMode=gfGrowHiX|gfGrowHiY;eventMask|=evMouseDown;clampView();
    }
    ArClip *clip()const{ArClip *c=ar_clip(&s.timeline,id);return c&&c->kind==AR_AUDIO?c:nullptr;}
    uint64_t playCursor()const{ArClip *c=clip();return c?c->start+std::min(cursor,c->len-1):0;}
    void zoom(bool in){ArClip *c=clip();if(!c)return;span=in?std::max<uint64_t>(1,span/2):std::min(c->len,span*2);clampView();drawView();}
    void split(){
        ArClip *c=clip();if(!c||!cursor){status="Choose a split point inside the clip";drawView();return;}
        uint64_t at=c->start+cursor;
        if(s.editTimeline([&]{return ar_split(&s.timeline,id,at)!=0;})){status="Clip split; original audio unchanged";markedIn=markedOut=false;clampView();}
        else status="Split failed";
        drawView();
    }
    void trim(){
        ArClip *c=clip();if(!c)return;
        uint64_t a=markedIn?markIn:0,b=markedOut?markOut:c->len;
        if(a>=b||b>c->len||(a==0&&b==c->len)){status="Mark a smaller valid range (I/O)";drawView();return;}
        if(s.editTimeline([&]{return ar_trim(&s.timeline,id,a,b)!=0;})){status="Clip trimmed; original audio unchanged";cursor=0;origin=0;span=b-a;markedIn=markedOut=false;}
        else status="Trim failed";
        drawView();
    }
    void gain(int direction){
        ArClip *c=clip();if(!c)return;
        int g=std::max(0,std::min(200,c->gain+direction*10)),pan=c->pan;uint64_t fi=c->fadein,fo=c->fadeout;
        if(g==c->gain)return;
        status=s.editTimeline([&]{return ar_clip_audio(&s.timeline,id,g,pan,fi,fo)!=0;})?"Clip gain updated":"Gain failed";drawView();
    }
    void fade(bool in){
        ArClip *c=clip();if(!c)return;
        int g=c->gain,pan=c->pan;uint64_t fi=in?cursor:c->fadein,fo=in?c->fadeout:c->len-cursor;
        status=s.editTimeline([&]{return ar_clip_audio(&s.timeline,id,g,pan,fi,fo)!=0;})?"Fade updated":"Fade failed";drawView();
    }
    void move(int direction){
        ArClip *c=clip();if(!c)return;
        int64_t at=static_cast<int64_t>(c->start)+direction*static_cast<int64_t>(AR_RATE/10);unsigned track=c->track;
        if(at<0){status="Timeline start reached";drawView();return;}
        status=s.editTimeline([&]{return ar_move(&s.timeline,id,track,static_cast<uint64_t>(at))!=0;})?"Clip moved":"Move failed";drawView();
    }
    void controls(){
        ArClip *c=clip();if(!c)return;
        char fields[128];std::snprintf(fields,sizeof fields,"%d %d %llu %llu",c->gain,c->pan,(unsigned long long)(c->fadein*1000/AR_RATE),(unsigned long long)(c->fadeout*1000/AR_RATE));
        if(!ask("Clip controls","Gain % / Pan -100..100 / Fade-in ms / Fade-out ms",fields,sizeof fields))return;
        int g,pan;unsigned long long fi,fo;char extra;
        if(std::sscanf(fields,"%d %d %llu %llu %c",&g,&pan,&fi,&fo,&extra)!=4||fi>c->len*1000/AR_RATE||fo>c->len*1000/AR_RATE){status="Invalid clip controls";drawView();return;}
        status=s.editTimeline([&]{return ar_clip_audio(&s.timeline,id,g,pan,fi*AR_RATE/1000,fo*AR_RATE/1000)!=0;})?"Clip controls updated":"Invalid clip controls";drawView();
    }
    void draw()override{
        if(size.x<30||size.y<8){line(0,"Enlarge terminal",bar);return;}
        ArClip *c=clip();if(!c){line(0,"Audio Editor | Clip unavailable - Esc",bar);return;}
        clampView();loadWave();
        line(0,"Audio Editor"+s.loopText()+" | "+safe(c->path)+(s.dirty?" *":""),bar);
        char msg[160];std::snprintf(msg,sizeof msg,"Track %u | %.3fs / %.3fs | Gain %d%% | Pan %d | Fades %.3fs / %.3fs",c->track+1,double(cursor)/AR_RATE,double(c->len)/AR_RATE,c->gain,c->pan,double(c->fadein)/AR_RATE,double(c->fadeout)/AR_RATE);
        line(1,msg,field);
        int h=size.y-5,mid=h/2,n=width();
        unsigned caret=static_cast<unsigned>((cursor-origin)*static_cast<uint64_t>(n)/span);
        for(int y=0;y<h;y++){
            TDrawBuffer b;b.moveChar(0,' ',field,size.x);
            for(int x=0;x<n;x++){
                uint64_t p=origin+static_cast<uint64_t>(x)*span/n;
                bool range=(markedIn||markedOut)&&p>=(markedIn?markIn:0)&&p<(markedOut?markOut:c->len);
                int amp=waveOk?peaks[x]*mid/32768:0;
                bool wave=waveOk&&std::abs(y-mid)<=amp;
                char ch=x==static_cast<int>(caret)?'|':wave?'#':y==mid?'-':' ';
                b.moveChar(x+2,ch,x==static_cast<int>(caret)||range?selected:wave?audio:field,1);
            }
            writeLine(0,y+2,size.x,1,b);
        }
        if(!waveOk)line(size.y-4,"Waveform unavailable: check PCM WAV path/format",bar);
        line(size.y-3,"View "+std::to_string(double(origin)/AR_RATE)+"s | sampled waveform (non-destructive)",field);
        line(size.y-2,"S split  I/O mark  T trim  +/- gain  F/G fades  Ctrl+Left/Right move  Esc back",field);
        line(size.y-1,s.transportActive?s.transport:status,bar);
    }
    void handleEvent(TEvent &e)override{
        if(e.what==evMouseDown){
            TPoint p=makeLocal(e.mouse.where);ArClip *c=clip();
            if(c&&p.y>=2&&p.y<size.y-3&&p.x>=2&&p.x<2+width())cursor=std::min(c->len-1,origin+static_cast<uint64_t>(p.x-2)*span/width());
            drawView();clearEvent(e);return;
        }
        if(e.what==evKeyDown){
            auto k=e.keyDown.keyCode;
            if(k==kbLeft||k==kbRight)moveCursor(k==kbLeft?-1:1,!!(e.keyDown.controlKeyState&kbShift));
            else if(k==kbCtrlLeft||k==kbCtrlRight)move(k==kbCtrlLeft?-1:1);
            else if(k==kbHome)cursor=0;else if(k==kbEnd){if(clip())cursor=clip()->len-1;}
            else if(e.keyDown.textLength==1&&!(e.keyDown.controlKeyState&(kbCtrlShift|kbAltShift))){
                switch(e.keyDown.text[0]){
                case 's':case 'S':split();break;case 't':case 'T':trim();break;
                case 'i':case 'I':markIn=cursor;markedIn=true;break;
                case 'o':case 'O':markOut=cursor+1;markedOut=true;break;
                case '+':gain(1);break;case '-':gain(-1);break;
                case 'f':case 'F':fade(true);break;case 'g':case 'G':fade(false);break;
                default:TView::handleEvent(e);return;
                }
            }else{TView::handleEvent(e);return;}
            clampView();drawView();clearEvent(e);return;
        }
        TView::handleEvent(e);
    }
};
