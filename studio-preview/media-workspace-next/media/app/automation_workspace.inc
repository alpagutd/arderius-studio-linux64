/* Shared automation engine, native graphical adapter. */
static unsigned auto_strip=AR_MIX_MASTER;
static void automation_open(unsigned id){
    if(!id||id>AR_MIX_STRIPS)return;pcm_stop();auto_strip=id;modal=18;
    double gain=ar_auto_value(&tl.automation,id,AR_AUTO_GAIN,cursor,tl.mixer.strip[id-1].gain);
    snprintf(input,sizeof input,"G %u L",(unsigned)(gain+.5));msg("Set point at cursor. G/P/S value L or S; DEL G; CLEAR G.");
}
static void automation_cursor_open(void){
    pcm_stop();modal=19;snprintf(input,sizeof input,"%llu",(unsigned long long)cursor);msg("Enter absolute PCM sample at 48 kHz.");
}
static void automation_draw(void){
    char b[150];rect(50,90,700,410,INK);rect(52,92,696,406,WHITE);rect(52,92,696,25,PANEL);
    if(modal==19){txt(63,96,INK,"AUTOMATION CURSOR");txt(62,127,MUTED,"Absolute PCM sample (48000 = 1 second).");}
    else{
        const char *name=auto_strip==AR_MIX_MASTER?"MASTER":auto_strip==AR_MIX_RETURN?"AUX RETURN":tl.layout.names[auto_strip-1];
        snprintf(b,sizeof b,"AUTOMATION | %.64s | sample %llu",name,(unsigned long long)cursor);txt(63,96,INK,b);
        txt(62,127,MUTED,"G 100 L = gain linear | P -40 S = pan step | S 25 L = send");
        txt(62,149,MUTED,"L = linear to next point; S = hold. DEL G removes here; CLEAR G clears lane.");
        ArMixStrip c=tl.mixer.strip[auto_strip-1];
        snprintf(b,sizeof b,"Effective: gain %.1f%% / pan %.1f / send %.1f%%",
            ar_auto_value(&tl.automation,auto_strip,AR_AUTO_GAIN,cursor,c.gain),
            ar_auto_value(&tl.automation,auto_strip,AR_AUTO_PAN,cursor,c.pan),
            ar_auto_value(&tl.automation,auto_strip,AR_AUTO_SEND,cursor,c.send));txt(62,177,INK,b);
        size_t count=0;int y=210;
        for(size_t i=0;i<tl.automation.count;i++){ArAutoPoint p=tl.automation.points[i];if(p.strip!=auto_strip)continue;count++;
            if(y<350){snprintf(b,sizeof b,"%llu | %s %d %s",(unsigned long long)p.at,p.param==AR_AUTO_GAIN?"GAIN":p.param==AR_AUTO_PAN?"PAN":"SEND",p.value,p.mode==AR_AUTO_LINEAR?"LINEAR":"STEP");txt(65,y,p.at==cursor?ACCENT:INK,b);y+=18;}}
        snprintf(b,sizeof b,"%zu points on selected strip | manual before first point",count);txt(62,359,MUTED,b);
    }
    rect(62,383,676,30,PANEL);text(70,389,INK,input,82);
    button(62,442,110,"Apply",1);button(178,442,100,"Cancel",0);text(66,476,WARNING,status,83);
}
static void automation_apply(void){
    if(modal==19){uint64_t at;if(!ar_auto_parse_sample(input,&at)||at>session_end()){msg("Sample outside session.");return;}
        cursor=at;mcursor=ar_session_tick(&song,at);reveal();modal=0;msg("Automation cursor set.");return;}
    if(cursor>session_end()){msg("Automation cursor outside session.");return;}
    ArTimeline b;if(!snapshot(&b))return;
    if(!ar_auto_edit_text(&tl.automation,auto_strip,cursor,input)){ar_timeline_free(&b);msg("Invalid point or nothing to remove.");return;}
    done(&b,1,"Automation updated (Undo available).");modal=0;
}
static size_t automation_points(unsigned id){
    return ar_auto_count(&tl.automation,id,AR_AUTO_GAIN)+ar_auto_count(&tl.automation,id,AR_AUTO_PAN)+ar_auto_count(&tl.automation,id,AR_AUTO_SEND);
}
