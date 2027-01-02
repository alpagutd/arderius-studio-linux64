// Readable, resize-aware mixer. Faders and measured PCM peaks are distinct.
class MixerView : public TView {
    Session &s;
    uint32_t tick;uint64_t autoSample=0;bool exactSample=false;
    unsigned first=0;
    ArMixMeters meters{};
    bool measured=false,live=false;
    static constexpr int sw=12;
    bool wide()const{return size.x>=72&&size.y>=18;}
    unsigned slots()const{return wide()?static_cast<unsigned>((size.x-2)/sw-2):static_cast<unsigned>(std::max(1,size.y-7));}
    int position()const{return id>AR_LANES?static_cast<int>(id-1):ar_track_position(&s.timeline.layout,id);}
    unsigned at(unsigned p)const{return p<AR_LANES?s.timeline.layout.order[p]:p+1;}
    void ensure(){
        int p=position();if(p<0){id=s.timeline.layout.order[0];p=0;}
        if(p<AR_LANES){if(static_cast<unsigned>(p)<first)first=p;else if(static_cast<unsigned>(p)>=first+slots())first=static_cast<unsigned>(p)-slots()+1;}
        first=std::min(first,static_cast<unsigned>(AR_LANES)-std::min(slots(),static_cast<unsigned>(AR_LANES)));
    }
    std::string name(unsigned n)const{
        if(n==AR_MIX_MASTER)return "MASTER";
        if(n==AR_MIX_RETURN)return "AUX RETURN";
        return safe(s.timeline.layout.names[n-1]);
    }
    const char *kind(unsigned n)const{return n==AR_MIX_MASTER?"MASTER":n==AR_MIX_RETURN?"RETURN":n<=AR_TRACKS?"AUDIO":"MIDI";}
    TColorAttr channelColor(unsigned n)const{return n==id?selected:n>AR_LANES?bar:n<=AR_TRACKS?audio:midi;}
    unsigned mask(unsigned n,bool solo)const{
        if(n>AR_LANES)return 0;
        return n<=AR_TRACKS?(solo?s.timeline.solo:s.timeline.mute)&(1u<<(n-1)):(solo?s.song.solo:s.song.mute)&(1u<<(n-AR_TRACKS-1));
    }
    std::string flags(unsigned n)const{
        if(n>AR_LANES)return "BUS";
        if(mask(n,false)&&mask(n,true))return "MUTE SOLO";
        if(mask(n,false))return "MUTE";
        if(mask(n,true))return "SOLO";
        return "ON";
    }
    const ArMixStrip &strip(unsigned n)const{return s.timeline.mixer.strip[n-1];}
    uint64_t automationAt()const{uint64_t pos=0;if(exactSample)return autoSample;ar_session_sample(&s.song,tick,&pos);return pos;}
    size_t pointCount(unsigned n)const{return ar_auto_count(&s.timeline.automation,n,AR_AUTO_GAIN)+ar_auto_count(&s.timeline.automation,n,AR_AUTO_PAN)+ar_auto_count(&s.timeline.automation,n,AR_AUTO_SEND);}
    ArMixStrip shown(unsigned n)const{
        ArMixStrip c=strip(n);uint64_t at=s.transportActive?s.transportSample:automationAt();const auto *a=&s.timeline.automation;
        c.gain=(uint8_t)std::lround(ar_auto_value(a,n,AR_AUTO_GAIN,at,c.gain));
        c.pan=(int8_t)std::lround(ar_auto_value(a,n,AR_AUTO_PAN,at,c.pan));
        c.send=(uint8_t)std::lround(ar_auto_value(a,n,AR_AUTO_SEND,at,c.send));return c;
    }
    static std::string panLabel(int pan){return pan==0?"C":std::string(pan<0?"L":"R")+std::to_string(std::abs(pan));}
    double peak(unsigned n,unsigned ch)const{return meters.peak[n-1][ch];}
    static double db(double p){return p>0?20*std::log10(p/32768.0):-120;}
    std::string peakLabel(unsigned n)const{
        if(!measured)return "-- dB";
        double v=std::max(peak(n,0),peak(n,1));if(v>=32768)return "CLIP!";
        if(v<=0)return "-inf dB";
        char buf[20];std::snprintf(buf,sizeof buf,"%+.0f dB",db(v));return buf;
    }
    void line(int y,const std::string &str,TColorAttr color){
        if(size.x<=0||y<0||y>=size.y)return;
        TDrawBuffer b;b.moveChar(0,' ',color,size.x);b.moveStr(0,tv(str),color,size.x);writeLine(0,y,size.x,1,b);
    }
    void changes(int gain,int pan,int send){
        ArMixStrip old=strip(id);
        if(gain==old.gain&&pan==old.pan&&send==old.send)return;
        bool ok=s.editTimeline([&]{return ar_mixer_set(&s.timeline.mixer,id,gain,pan,send)!=0;});
        if(ok){measured=false;status=pointCount(id)?"Manual controls updated; automation overrides active lanes":"Channel controls updated; F8 refreshes measured peaks";}
        else status="Invalid mixer controls";
        drawView();
    }
    void choose(int delta){
        int p=std::max(0,std::min(AR_MIX_STRIPS-1,position()+delta));id=at(static_cast<unsigned>(p));ensure();
    }
    void gainTo(int value){ArMixStrip c=strip(id);changes(std::max(0,std::min(200,value)),c.pan,c.send);}
    void drawStrips(){
        unsigned count=std::min(slots(),static_cast<unsigned>(AR_LANES)-first);
        int right=size.x-sw*2-1;
        int ftop=6,fbottom=size.y-8,fh=std::max(1,fbottom-ftop);
        ArMixStrip effective[AR_MIX_STRIPS];for(unsigned lane=1;lane<=AR_MIX_STRIPS;lane++)effective[lane-1]=shown(lane);
        for(int y=2;y<size.y-3;y++){
            TDrawBuffer b;b.moveChar(0,' ',field,size.x);
            for(unsigned k=0;k<count+2;k++){
                unsigned lane=k<count?at(first+k):k==count?AR_MIX_RETURN:AR_MIX_MASTER;
                int x=k<count?1+static_cast<int>(k)*sw:right+static_cast<int>(k-count)*sw;
                if(x<0||x+sw>size.x)continue;
                auto c=effective[lane-1];auto color=channelColor(lane);char buf[32]={};
                if(y==2){b.moveChar(x,' ',color,sw-1);b.moveStr(x,tv(name(lane)),color,sw-1);}
                else if(y==3){unsigned count=0;for(const auto &fx:s.rack.slots)if(fx.bus==lane&&!fx.bypass)count++;if(count)std::snprintf(buf,sizeof buf,"%s FX%u%s",kind(lane),count,pointCount(lane)?" A":"");else std::snprintf(buf,sizeof buf,"%s%s",kind(lane),pointCount(lane)?" A":"");b.moveStr(x,tv(buf),color,sw-1);}
                else if(y==4){b.moveStr(x,tv(flags(lane)),mask(lane,false)?muted:color,sw-1);}
                else if(y==5)b.moveStr(x,tv(" F  L R"),field,sw-1);
                else if(y>=ftop&&y<=fbottom){
                    int knob=fbottom-static_cast<int>((c.gain*fh+100)/200);
                    b.moveChar(x+1,y==knob?'=':'|',color,2);
                    if(y==ftop)b.moveChar(x+3,'+',field,1);
                    if(y==fbottom)b.moveChar(x+3,'0',field,1);
                    for(unsigned ch=0;ch<2;ch++){
                        double p=peak(lane,ch),level=db(p);
                        int filled=static_cast<int>(std::max(0.0,std::min(1.0,(level+60.0)/60.0))*(fh+1)+.5);
                        bool lit=measured&&fbottom-y<filled;
                        TColorAttr a=lit?(p>=32768&&y==ftop?TColorAttr(0x0C):y<=ftop+fh/6?TColorAttr(0x0E):midi):muted;
                        b.moveChar(x+4+static_cast<int>(ch)*2,lit?(p>=32768&&y==ftop?'!':'#'):'.',a,1);
                    }
                }else if(y==fbottom+1){std::snprintf(buf,sizeof buf,"Gain %3u%%",c.gain);b.moveStr(x,tv(buf),color,sw-1);}
                else if(y==fbottom+2){std::snprintf(buf,sizeof buf,"Pan %s",panLabel(c.pan).c_str());b.moveStr(x,tv(buf),color,sw-1);}
                else if(y==fbottom+3&&lane<=AR_LANES){std::snprintf(buf,sizeof buf,"Send %3u%%",c.send);b.moveStr(x,tv(buf),color,sw-1);}
                else if(y==fbottom+4)b.moveStr(x,tv(peakLabel(lane)),measured&&std::max(peak(lane,0),peak(lane,1))>=32768?TColorAttr(0x0C):field,sw-1);
                b.moveChar(x+sw-1,'|',muted,1);
            }
            writeLine(0,y,size.x,1,b);
        }
    }
    void drawList(){
        unsigned count=std::min(slots(),static_cast<unsigned>(AR_LANES)-first);
        for(int y=2;y<size.y-3;y++){
            unsigned row=static_cast<unsigned>(y-2),lane=row<count?at(first+row):row==count?AR_MIX_RETURN:row==count+1?AR_MIX_MASTER:0;
            if(!lane){line(y,"",field);continue;}
            const auto c=shown(lane);char buf[128];
            std::snprintf(buf,sizeof buf,"%c%c %-11.11s %3u%% %4s %3u %4s %s",lane==id?'>':' ',lane==AR_MIX_MASTER?'X':lane==AR_MIX_RETURN?'R':lane<=AR_TRACKS?'A':'M',name(lane).c_str(),c.gain,panLabel(c.pan).c_str(),c.send,flags(lane).c_str(),peakLabel(lane).c_str());
            line(y,buf,channelColor(lane));
        }
    }
public:
    unsigned id;
    std::string status="Left/Right select | Up/Down gain | Enter controls | F8 measure";
    MixerView(const TRect &r,Session &ss,unsigned lane,uint32_t atTick):TView(r),s(ss),tick(atTick),id(lane){
        options|=ofSelectable;growMode=gfGrowHiX|gfGrowHiY;eventMask|=evMouseDown;ensure();
    }
    void liveTransport(const ArMixMeters &m){meters=m;measured=true;live=true;}
    void endTransport(){live=false;measured=false;}
    void invalidate(){measured=false;ensure();drawView();}
    void automationCursor(){
        if(s.transportActive){status="Stop playback before editing automation";drawView();return;}
        char value[32];std::snprintf(value,sizeof value,"%llu",(unsigned long long)automationAt());
        if(!ask("Automation cursor","Absolute sample at 48 kHz",value,sizeof value))return;
        uint64_t at;if(!ar_auto_parse_sample(value,&at)||at>ar_session_duration(&s.timeline,&s.song)){status="Automation cursor outside session";drawView();return;}
        exactSample=true;autoSample=at;status="Automation cursor set";drawView();
    }
    void automationEdit(){
        if(s.transportActive){status="Stop playback before editing automation";drawView();return;}
        uint64_t at=automationAt();if(at>ar_session_duration(&s.timeline,&s.song)){status="Automation cursor outside session";drawView();return;}
        auto c=shown(id);char input[80],title[100];std::snprintf(input,sizeof input,"G %u L",c.gain);
        std::snprintf(title,sizeof title,"Automation %s @ %llu",name(id).c_str(),(unsigned long long)at);
        if(!ask(title,"G/P/S value L(linear)/S(step) | DEL G | CLEAR G",input,sizeof input))return;
        bool ok=s.editTimeline([&]{return ar_auto_edit_text(&s.timeline.automation,id,at,input)!=0;});
        if(ok){measured=false;status="Automation updated (Undo available)";}else status="Invalid automation point / nothing to remove";
        drawView();
    }
    void stockEdit(){
        if(s.transportActive){status="Stop playback before editing stock DSP";drawView();return;}
        ArStockFx c=s.timeline.stock.strip[id-1];char input[80],title[100];
        std::snprintf(input,sizeof input,"%u %u %u %u %u %u",c.hp,c.lp,c.threshold,c.ratio,c.attack,c.release);
        std::snprintf(title,sizeof title,"Stock DSP %s (%s)",name(id).c_str(),c.bypass?"bypassed":ar_stock_active(c)?"active":"off");
        if(!ask(title,"HP Hz LP Hz -dB Ratio Attack Release | ON/BYPASS/OFF",input,sizeof input))return;
        bool ok=s.editTimeline([&]{return ar_stock_edit(&s.timeline.stock,id,input)!=0;});
        if(ok){measured=false;status="Stock DSP updated (Undo available)";}else status="Invalid stock DSP settings";
        drawView();
    }
    void controls(){
        auto c=strip(id);char text[80];std::snprintf(text,sizeof text,"%u %d %u",c.gain,c.pan,c.send);
        if(!ask("Mixer channel","Gain 0..200 % | Pan -100..100 | Send 0..100 %",text,sizeof text))return;
        int g,p,a;char other;
        if(std::sscanf(text,"%d %d %d %c",&g,&p,&a,&other)!=3){status="Enter three integer values";drawView();return;}
        changes(g,p,a);
    }
    void toggle(bool solo){
        if(id>AR_LANES){status="Mute/Solo applies to source channels";drawView();return;}
        bool ok;
        if(id<=AR_TRACKS){unsigned bit=1u<<(id-1);ok=s.editTimeline([&]{(solo?s.timeline.solo:s.timeline.mute)^=bit;return true;});}
        else{unsigned bit=1u<<(id-AR_TRACKS-1);ok=s.editSong([&]{(solo?s.song.solo:s.song.mute)^=bit;return true;});}
        if(ok){measured=false;status=solo?"Solo updated (shared audio/MIDI solo group)":"Mute updated";}else status="History allocation failed";
        drawView();
    }
    void adjustPan(int delta){auto c=strip(id);changes(c.gain,std::max(-100,std::min(100,c.pan+delta)),c.send);}
    void adjustSend(int delta){if(id>AR_LANES){status="Send is available on source channels";drawView();return;}auto c=strip(id);changes(c.gain,c.pan,std::max(0,std::min(100,c.send+delta)));}
    void reorder(int delta){
        int p=position()+delta;if(id>AR_LANES||p<0||p>=AR_LANES)return;
        if(s.editTimeline([&]{return ar_track_reorder(&s.timeline.layout,id,static_cast<unsigned>(p))!=0;}))status="Shared track order updated";
        ensure();drawView();
    }
    void measure(){
        ArMedia media{};ArSynth synth;ar_synth_init(&synth);uint64_t atSample=0;int16_t pcm[AR_BLOCK*2];
        atSample=automationAt();bool ok=ar_session_media_audio(&media,&synth,&s.timeline,&s.song);
        ard_vst3::Runtime inserts(s.rack);if(ok){inserts.prepare();ar_media_insert(&media,&inserts,ard_vst3::Runtime::insert);ok=ar_mix_levels(&media,atSample,AR_BLOCK,pcm,&meters);}
        ar_media_close(&media);ar_synth_free(&synth);measured=ok;
        status=ok?"Measured one PCM block at arrangement cursor (not live playback)":"Cannot measure: check audio sources";if(inserts.faults())status="Measured PCM | failed VST3 inserts bypassed";drawView();
    }
    void exportWav(){
        char path[4096]="mix.wav";if(!ask("Export Mix","Output WAV (new file)",path,sizeof path)||!path[0])return;
        ArMedia media{};ArSynth synth;ar_synth_init(&synth);
        bool ok=ar_session_media_audio(&media,&synth,&s.timeline,&s.song);
        ard_vst3::Runtime inserts(s.rack,true);if(ok){inserts.prepare();ar_media_insert(&media,&inserts,ard_vst3::Runtime::insert);ok=!inserts.faults()&&ar_export_wav(&media,path);}
        ar_media_close(&media);ar_synth_free(&synth);status=ok?"Mixed WAV exported":inserts.faults()?"Export cancelled: VST3 insert failed":"Export failed; check sources/output path";drawView();
    }
    void draw()override{
        if(size.x<36||size.y<10){line(0,"Enlarge terminal for Mixer",bar);return;}
        ensure();line(0,"Arderius DAW | Mixer | "+name(id)+(s.dirty?" *":"")+" | Tick "+std::to_string(tick)+(measured?(live?" | LIVE peaks":" | PCM snapshot"):" | meters idle"),bar);
        line(1,wide()?"F = gain fader | L/R = measured peak | AUX and MASTER pinned":"Channel (A=Audio M=MIDI) | Gain Pan Send State Peak",field);
        if(wide())drawStrips();else drawList();
        char summary[128];auto c=shown(id);std::snprintf(summary,sizeof summary,"%s | Gain %u%% | Pan %s | Send %u%% | %s",kind(id),c.gain,panLabel(c.pan).c_str(),c.send,flags(id).c_str());
        unsigned total=0,on=0;for(const auto &fx:s.rack.slots)if(fx.bus==id){total++;if(!fx.bypass)on++;}
        line(size.y-3,std::string(summary)+" | FX "+std::to_string(on)+"/"+std::to_string(total)+(ar_stock_active(s.timeline.stock.strip[id-1])?" | DSP ON":s.timeline.stock.strip[id-1].bypass?" | DSP BYPASS":" | DSP OFF")+" | A "+std::to_string(pointCount(id))+" @"+std::to_string(automationAt()),bar);line(size.y-2,"M mute S solo [/] pan J/K send A auto C cursor D DSP F8 peak",field);line(size.y-1,s.transportActive?s.transport:status,bar);
    }
    void handleEvent(TEvent &e)override{
        if(e.what==evMouseDown){
            TPoint p=makeLocal(e.mouse.where);
            if(wide()){
                int r=size.x-sw*2-1;
                int local=-1;
                if(p.x>=r&&p.x<r+sw*2){id=p.x<r+sw?AR_MIX_RETURN:AR_MIX_MASTER;local=(p.x-r)%sw;}
                else if(p.x>=1&&p.x<r){unsigned k=static_cast<unsigned>((p.x-1)/sw);if(k<slots()&&first+k<AR_LANES){id=at(first+k);local=(p.x-1)%sw;}}
                if(local>=1&&local<=2&&p.y>=6&&p.y<=size.y-8){
                    int bottom=size.y-8,h=std::max(1,bottom-6);int value=(bottom-p.y)*200/h;
                    while(mouseEvent(e,evMouseMove)){TPoint q=makeLocal(e.mouse.where);value=(bottom-std::max(6,std::min(bottom,q.y)))*200/h;}
                    gainTo(value);
                }
            }else if(p.y>=2&&p.y<size.y-3){unsigned row=static_cast<unsigned>(p.y-2),count=std::min(slots(),static_cast<unsigned>(AR_LANES)-first);if(row<count)id=at(first+row);else if(row<count+2)id=row==count?AR_MIX_RETURN:AR_MIX_MASTER;}
            ensure();drawView();clearEvent(e);return;
        }
        if(e.what==evKeyDown){
            auto k=e.keyDown.keyCode;auto mods=e.keyDown.controlKeyState;
            if(k==kbLeft||k==kbRight)choose(k==kbLeft?-1:1);
            else if(k==kbCtrlLeft||k==kbCtrlRight)reorder(k==kbCtrlLeft?-1:1);
            else if(k==kbUp||k==kbDown)gainTo(static_cast<int>(strip(id).gain)+(k==kbUp?1:-1)*(mods&kbShift?1:5));
            else if(k==kbHome)id=at(0);else if(k==kbEnd)id=AR_MIX_MASTER;
            else if(k==kbEnter)controls();
            else if(e.keyDown.textLength==1&&!(mods&(kbCtrlShift|kbAltShift))){
                switch(e.keyDown.text[0]){
                case 'm':case 'M':toggle(false);break;case 's':case 'S':toggle(true);break;
                case '[':adjustPan(-10);break;case ']':adjustPan(10);break;
                case 'j':case 'J':adjustSend(-5);break;case 'k':case 'K':adjustSend(5);break;case 'a':case 'A':automationEdit();break;case 'c':case 'C':automationCursor();break;case 'd':case 'D':stockEdit();break;
                default:TView::handleEvent(e);return;
                }
            }else{TView::handleEvent(e);return;}
            ensure();drawView();clearEvent(e);return;
        }
        TView::handleEvent(e);
    }
};
