/* Shared Office menu behavior, media-specific actions. Native Linux64 only
 * until the additional top bar has been accepted on the smaller 32-bit UI. */
#include "../../core/dropmenu.h"
#include <time.h>
enum {
    MM_NEW=1,MM_OPEN,MM_SAVE,MM_EXIT,MM_IMPORT_AUDIO,MM_IMPORT_VIDEO,MM_IMPORT_MIDI,
    MM_WAV,MM_AVI,MM_EXPORT_MIDI,MM_MIDI_WAV,
    MM_UNDO,MM_REDO,MM_DELETE,MM_SPLIT,MM_EARLIER,MM_LATER,MM_TRIM_L,MM_TRIM_R,MM_TRACK_UP,MM_TRACK_DOWN,
    MM_AUDIO,MM_VIDEO,MM_MIDI,MM_KIT,MM_MIXER,MM_ZOOM_IN,MM_ZOOM_OUT,
    MM_PLAY,MM_STOP,MM_START,MM_END,MM_BACK_FRAME,MM_NEXT_FRAME,MM_LOOP,
    MM_GAIN_UP,MM_GAIN_DOWN,MM_PAN_LEFT,MM_PAN_RIGHT,MM_FADE,MM_MUTE,MM_SOLO,
    MM_ADD_PART,MM_PIANO,MM_DUP_PART,MM_QUANTIZE,MM_VEL_UP,MM_VEL_DOWN,
    MM_INSPECT,MM_RANGE_A,MM_RANGE_B,MM_RANGE_ALL,MM_SOURCE_OUT,MM_GRAY,MM_BRIGHT,MM_CONTRAST,MM_INVERT,MM_FLIP,MM_UNDO_FX,MM_CLEAR_FX,
    MM_DELETE_CLIP,MM_BENCH,MM_SOUNDFONTS,MM_LUA_MACRO,MM_EXPORT_SMF0,MM_MIDI_CONTROL,MM_LINK_COPY,MM_UNLINK,MM_MULTI_SELECT,MM_AUDIO_DEVICE,MM_LOOP_ASSET,MM_LOOP_WHOLE,MM_LOOP_A,MM_LOOP_B,MM_LOOP_OFF,MM_AUTO_POINT,MM_AUTO_CURSOR,MM_UNAVAILABLE
};
#define MM_ITEM(s,c) {s,MM_##c}
#define MM_SEP {NULL,0}
#define MM_GROUP(s,a) {s,a,sizeof(a)/sizeof((a)[0])}
static const ArMenuItem mm_file[]={
    MM_ITEM("New project",NEW),MM_ITEM("Open project...",OPEN),MM_ITEM("Save project...",SAVE),MM_SEP,
    MM_ITEM("Import audio...",IMPORT_AUDIO),MM_ITEM("Import video...",IMPORT_VIDEO),MM_ITEM("Import MIDI...",IMPORT_MIDI),MM_SEP,
    MM_ITEM("Export WAV mix...",WAV),MM_ITEM("Export AVI video...",AVI),MM_ITEM("Export MIDI SMF1...",EXPORT_MIDI),MM_SEP,MM_ITEM("Exit",EXIT)
};
static const ArMenuItem mm_edit[]={
    MM_ITEM("Undo   F7",UNDO),MM_ITEM("Redo   F8",REDO),MM_SEP,MM_ITEM("Delete selection   Del",DELETE),
    MM_ITEM("Split at playhead",SPLIT),MM_ITEM("Move earlier",EARLIER),MM_ITEM("Move later",LATER)
};
static const ArMenuItem mm_view[]={
    MM_ITEM("Audio / DAW",AUDIO),MM_ITEM("Video Maker",VIDEO),MM_ITEM("MIDI arrangement",MIDI),MM_ITEM("Media Kit",KIT),MM_ITEM("Mixer",MIXER),MM_SEP,
    MM_ITEM("Zoom in",ZOOM_IN),MM_ITEM("Zoom out",ZOOM_OUT)
};
static const ArMenuItem mm_transport[]={
    MM_ITEM("Play / pause   Space",PLAY),MM_ITEM("Stop",STOP),MM_SEP,
    MM_ITEM("Go to start",START),MM_ITEM("Go to end",END),MM_ITEM("Previous frame",BACK_FRAME),MM_ITEM("Next frame",NEXT_FRAME),
    MM_ITEM("Loop MIDI part / song",LOOP),MM_SEP,MM_ITEM("Loop selected part / clip",LOOP_ASSET),MM_ITEM("Loop whole session",LOOP_WHOLE),MM_ITEM("Set loop A at cursor",LOOP_A),MM_ITEM("Set loop B at cursor",LOOP_B),MM_ITEM("Loop off",LOOP_OFF)
};
static const ArMenuItem mm_clip[]={
    MM_ITEM("Split at playhead",SPLIT),MM_ITEM("Trim left",TRIM_L),MM_ITEM("Trim right",TRIM_R),MM_SEP,
    MM_ITEM("Move earlier",EARLIER),MM_ITEM("Move later",LATER),MM_ITEM("Move to track above",TRACK_UP),MM_ITEM("Move to track below",TRACK_DOWN),
    MM_ITEM("Delete clip",DELETE_CLIP),MM_ITEM("Inspect source",INSPECT)
};
static const ArMenuItem mm_audio[]={
    MM_ITEM("Open mixer",MIXER),MM_ITEM("Import audio...",IMPORT_AUDIO),MM_ITEM("Export WAV mix...",WAV),MM_SEP,
    MM_ITEM("Increase clip gain",GAIN_UP),MM_ITEM("Decrease clip gain",GAIN_DOWN),MM_ITEM("Pan clip left",PAN_LEFT),MM_ITEM("Pan clip right",PAN_RIGHT),MM_ITEM("Toggle clip fades",FADE),MM_SEP,
    MM_ITEM("Mute selected track",MUTE),MM_ITEM("Solo selected track",SOLO),MM_ITEM("Audio device settings",AUDIO_DEVICE),MM_ITEM("Automation point (Mixer)",AUTO_POINT),MM_ITEM("Automation cursor sample...",AUTO_CURSOR),MM_ITEM("VST3 plug-ins",UNAVAILABLE)
};
static const ArMenuItem mm_video[]={
    MM_ITEM("Import video...",IMPORT_VIDEO),MM_ITEM("Export AVI...",AVI),MM_SEP,MM_ITEM("Inspect selected source",INSPECT),
    MM_ITEM("Source grayscale",GRAY),MM_ITEM("Source brightness",BRIGHT),MM_ITEM("Source contrast",CONTRAST),
    MM_ITEM("Source invert",INVERT),MM_ITEM("Source flip horizontal",FLIP),MM_ITEM("Undo source filter",UNDO_FX),MM_ITEM("Clear source filters",CLEAR_FX),MM_SEP,
    MM_ITEM("Frame server settings",UNAVAILABLE),
#ifdef ARD_LINUX_LUA
    MM_ITEM("Run Lua Macro...",LUA_MACRO),
#else
    MM_ITEM("Edit Lua effects",UNAVAILABLE),
#endif
    MM_ITEM("Per-clip effect chain",UNAVAILABLE)
};
static const ArMenuItem mm_midi[]={
    MM_ITEM("MIDI arrangement",MIDI),MM_ITEM("Open Piano Roll",PIANO),MM_ITEM("Import MIDI SMF0/1...",IMPORT_MIDI),MM_ITEM("Export MIDI SMF1...",EXPORT_MIDI),MM_ITEM("Export MIDI SMF0...",EXPORT_SMF0),
    MM_ITEM("Render MIDI to WAV...",MIDI_WAV),MM_ITEM("Control event at playhead...",MIDI_CONTROL),MM_SEP,MM_ITEM("Insert MIDI part",ADD_PART),MM_ITEM("Duplicate MIDI part",DUP_PART),
    MM_ITEM("Quantize notes",QUANTIZE),MM_ITEM("Increase note velocity",VEL_UP),MM_ITEM("Decrease note velocity",VEL_DOWN),MM_SEP,
    MM_ITEM("Find system SoundFonts",SOUNDFONTS),MM_ITEM("MIDI ports / instruments",UNAVAILABLE),MM_SEP,MM_ITEM("Linked pattern copy",LINK_COPY),MM_ITEM("Make pattern independent",UNLINK),MM_ITEM("Select notes / Done",MULTI_SELECT)
};
static const ArMenuItem mm_tools[]={
    MM_ITEM("Media Kit",KIT),MM_ITEM("Inspect selected source",INSPECT),MM_SEP,
    MM_ITEM("Mark source A",RANGE_A),MM_ITEM("Mark source B",RANGE_B),MM_ITEM("Select entire source",RANGE_ALL),
    MM_ITEM("Export source range...",SOURCE_OUT),MM_SEP,MM_ITEM("Performance benchmark",BENCH),MM_ITEM("JACK connections",UNAVAILABLE),
#ifdef ARD_LINUX_LUA
    MM_ITEM("Run Lua Macro...",LUA_MACRO),
#else
    MM_ITEM("Lua macro editor",UNAVAILABLE),
#endif
    
    MM_ITEM("Media format settings",UNAVAILABLE)
};
static const ArMenuGroup media_groups[]={
    MM_GROUP("File",mm_file),MM_GROUP("Edit",mm_edit),MM_GROUP("View",mm_view),
    MM_GROUP("Transport",mm_transport),MM_GROUP("Clip",mm_clip),MM_GROUP("Audio",mm_audio),
    MM_GROUP("Video",mm_video),MM_GROUP("MIDI",mm_midi),MM_GROUP("Tools",mm_tools)
};
#undef MM_ITEM
#undef MM_SEP
#undef MM_GROUP

static ArMenu media_menu;
static int media_menu_ready;
static void media_menu_init(void){
    if(!media_menu_ready){ar_menu_init(&media_menu,media_groups,sizeof media_groups/sizeof media_groups[0]);media_menu_ready=1;}
}
static int timeline_view(void){return unified_mode==0||unified_mode==1;}
static int source_view(void){return unified_mode==3&&ar_clip(&tl,kit_selected)!=NULL;}
static int media_menu_enabled(int action){
    ArClip *c=sel();ArPart *p=ar_part(&song,mpart);int tv=timeline_view(),mv=unified_mode==2;
    int video_source=source_view()&&kit_info.kind==AR_VIDEO;
    switch(action){
    case MM_UNAVAILABLE:return 0;
    case MM_AUDIO_DEVICE:return pcm_supported();
    case MM_AUTO_POINT:case MM_AUTO_CURSOR:return unified_mode==4;
#ifdef ARD_LINUX_LUA
    case MM_LUA_MACRO:return tv||mv||unified_mode==4||video_source;
#endif
    case MM_SOUNDFONTS:
#ifdef AR_LINUX_SOUNDFONTS
        return 1;
#else
        return 0;
#endif
    case MM_UNDO:return mv?mh.cursor>0:(tv||unified_mode==4)&&history.cursor>0;
    case MM_REDO:return mv?mh.cursor<mh.count:(tv||unified_mode==4)&&history.cursor<history.count;
    case MM_DELETE:return mv?(p&&(!piano||mnote<p->pattern->notes.count)):tv&&c;
    case MM_DELETE_CLIP:return tv&&c;
    case MM_SPLIT:return tv&&c&&cursor>c->start&&cursor-c->start<c->len;
    case MM_TRIM_L:case MM_TRIM_R:return tv&&c&&c->len>AR_VSTEP;
    case MM_EARLIER:case MM_LATER:return tv&&c;
    case MM_TRACK_UP:return tv&&c&&c->track>0;
    case MM_TRACK_DOWN:return tv&&c&&c->track+1<AR_TRACKS;
    case MM_GAIN_UP:case MM_GAIN_DOWN:case MM_PAN_LEFT:case MM_PAN_RIGHT:case MM_FADE:
        return tv&&c&&c->kind==AR_AUDIO;
    case MM_ZOOM_IN:case MM_ZOOM_OUT:return tv||(mv&&!piano);
    case MM_PLAY:return pcm_active()||(mv?(pcm_supported()?session_end()>0:ar_song_duration(&song)>0):(tv||unified_mode==4)&&session_end()>0);
    case MM_STOP:return pcm_active()||playing||midi_playing;
    case MM_START:case MM_END:return tv||mv||unified_mode==4;
    case MM_BACK_FRAME:case MM_NEXT_FRAME:return tv;
    case MM_LOOP:return mv;
    case MM_LOOP_ASSET:return pcm_supported()&&((mv&&p)||(tv&&c));
    case MM_LOOP_WHOLE:case MM_LOOP_A:case MM_LOOP_B:return pcm_supported()&&(tv||mv||unified_mode==4);
    case MM_LOOP_OFF:return pcm_supported()&&midi_loop;
    case MM_WAV:case MM_AVI:return session_end()>0;
    case MM_EXPORT_MIDI:case MM_EXPORT_SMF0:return song.count>0||song.controls.count>0;
    case MM_MIDI_WAV:return song.count>0;
    case MM_MIDI_CONTROL:return mv;
    case MM_ADD_PART:return mv&&!piano;
    case MM_PIANO:case MM_DUP_PART:case MM_LINK_COPY:return mv&&p&&!piano;
    case MM_UNLINK:return mv&&p&&!piano&&p->pattern->refs>1;
    case MM_MULTI_SELECT:return mv&&p&&(piano==1||piano==3)&&p->pattern->notes.count;
    case MM_QUANTIZE:return mv&&p&&(piano!=3||mselection.count);
    case MM_VEL_UP:case MM_VEL_DOWN:return mv&&piano&&p&&(piano==3?mselection.count>0:mnote<p->pattern->notes.count);
    case MM_MUTE:case MM_SOLO:return tv||mv;
    case MM_INSPECT:return tv&&c;
    case MM_RANGE_A:return source_view()&&kit_cursor<kit_b;
    case MM_RANGE_B:return source_view()&&kit_cursor>kit_a;
    case MM_RANGE_ALL:return source_view();
    case MM_SOURCE_OUT:return source_view()&&kit_b>kit_a;
    case MM_GRAY:case MM_BRIGHT:case MM_CONTRAST:case MM_INVERT:case MM_FLIP:return video_source&&kit_fx.count<AR_FX_LIMIT;
    case MM_UNDO_FX:case MM_CLEAR_FX:return video_source&&kit_fx.count>0;
    default:return 1;
    }
}
static void media_menu_draw(void){
    media_menu_init();
    rect(0,28-YOFF,800,21,PANEL);
    for(size_t i=0;i<media_menu.count;i++){
        ArRect r=ar_menu_head(&media_menu,i);int active=media_menu.open==(int)i;
        if(active)rect(r.x,r.y-YOFF,r.w,r.h,ACCENT);
        txt(r.x+10,r.y+4-YOFF,active?WHITE:INK,media_groups[i].label);
    }
    if(media_menu.open<0||modal){if(!modal){if(media_display.open)ar_display_popup(rect,text,&media_display,668,8,23);else ar_tool_tip(rect,text,800);}return;}
    ArRect p=ar_menu_panel(&media_menu,800);
    rect(p.x+3,p.y+3-YOFF,p.w,p.h,EDGE);
    rect(p.x,p.y-YOFF,p.w,p.h,INK);
    rect(p.x+1,p.y+1-YOFF,p.w-2,p.h-2,WHITE);
    const ArMenuGroup *g=&media_groups[media_menu.open];
    for(size_t i=0;i<g->count;i++){
        ArRect r=ar_menu_row(&media_menu,800,i);
        const ArMenuItem *item=&g->items[i];
        if(!item->command){rect(r.x+8,r.y+11-YOFF,r.w-16,1,EDGE);continue;}
        int enabled=media_menu_enabled(item->command),active=enabled&&media_menu.hover==(int)i;
        if(active)rect(r.x,r.y-YOFF,r.w,r.h,ACCENT);
        text(r.x+8,r.y+4-YOFF,active?WHITE:enabled?INK:0x929EA4,item->label,(size_t)(r.w-12)/8);
    }
}
static void media_route(int solo,int midi,unsigned channel){
    if(midi){ArSong b;if(mshot(&b)){if(solo)song.solo^=1u<<channel;else song.mute^=1u<<channel;mdone(&b,1,"MIDI channel routing changed.");}}
    else {ArTimeline b;if(snapshot(&b)){if(solo)tl.solo^=1u<<channel;else tl.mute^=1u<<channel;done(&b,1,"Audio/video track routing changed.");}}
}
static void benchmark_open(void);
#ifdef AR_LINUX_SOUNDFONTS
static void soundfonts_open(void);
#endif
static void media_menu_action(int a){
    if(!media_menu_enabled(a))return;
    switch(a){
    case MM_NEW:session_new();break;
    case MM_OPEN:session_open();break;
    case MM_SAVE:prompt(13,session_path);break;
    case MM_EXIT:exit_action();break;
    case MM_IMPORT_AUDIO:if(midi_mode||unified_mode==4)session_cursor(0);prompt(1,"");break;
    case MM_IMPORT_VIDEO:if(unified_mode!=1&&unified_mode!=3)session_cursor(1);prompt(2,"");break;
    case MM_IMPORT_MIDI:if(unified_mode!=2)session_cursor(2);mopen(1);break;
    case MM_WAV:prompt(5,"mix.wav");break;
    case MM_AVI:prompt(6,"video.avi");break;
    case MM_EXPORT_MIDI:mexport_prompt(1);break;
    case MM_EXPORT_SMF0:mexport_prompt(0);break;
    case MM_MIDI_WAV:prompt(11,"song.wav");break;
    case MM_MIDI_CONTROL:mcontrol_open();break;
    case MM_UNDO:if(midi_mode)mhistory(0);else undo(0);break;
    case MM_REDO:if(midi_mode)mhistory(1);else undo(1);break;
    case MM_DELETE:if(midi_mode){if(piano)mnote_edit(2);else mpart_op(3);}else change(2);break;
    case MM_DELETE_CLIP:change(2);break;
    case MM_SPLIT:change(1);break;
    case MM_EARLIER:change(10);break;
    case MM_LATER:change(11);break;
    case MM_TRIM_L:change(8);break;
    case MM_TRIM_R:change(9);break;
    case MM_TRACK_UP:change(12);break;
    case MM_TRACK_DOWN:change(13);break;
    case MM_AUDIO:session_cursor(0);break;
    case MM_VIDEO:session_cursor(1);break;
    case MM_MIDI:session_cursor(2);break;
    case MM_KIT:session_cursor(3);break;
    case MM_MIXER:session_cursor(4);break;
    case MM_BENCH:benchmark_open();break;
#ifdef ARD_LINUX_LUA
    case MM_LUA_MACRO:prompt(15,"");break;
#endif
#ifdef AR_LINUX_SOUNDFONTS
    case MM_SOUNDFONTS:soundfonts_open();break;
#endif
    case MM_ZOOM_IN:if(midi_mode){if(mstep>1)mstep/=2;}else zoom(1);break;
    case MM_ZOOM_OUT:if(midi_mode){if(mstep<96)mstep*=2;}else zoom(0);break;
    case MM_PLAY:if(midi_mode)mtransport();else transport();break;
    case MM_STOP:pcm_stop();msg("Playback stopped.");break;
    case MM_AUDIO_DEVICE:pcm_config_open();break;
    case MM_AUTO_POINT:automation_open(auto_strip);break;case MM_AUTO_CURSOR:automation_cursor_open();break;
    case MM_START:if(pcm_active())pcm_stop();if(midi_mode)mcursor=mscroll=0;else cursor=scroll=0;break;
    case MM_END:if(pcm_active())pcm_stop();if(midi_mode){mcursor=ar_song_duration(&song);mscroll=(uint32_t)ar_timeview_reveal(mview(0),mcursor);}else{cursor=session_end();reveal();}break;
    case MM_BACK_FRAME:cursor=cursor>=AR_VSTEP?cursor-AR_VSTEP:0;reveal();break;
    case MM_NEXT_FRAME:if(cursor<=UINT64_MAX-AR_VSTEP)cursor+=AR_VSTEP;reveal();break;
    case MM_LOOP:pcm_loop_command(PCM_LOOP_MIDI_TOGGLE);break;
    case MM_LOOP_ASSET:pcm_loop_command(PCM_LOOP_ASSET);break;
    case MM_LOOP_WHOLE:pcm_loop_command(PCM_LOOP_WHOLE);break;
    case MM_LOOP_A:pcm_loop_command(PCM_LOOP_A);break;
    case MM_LOOP_B:pcm_loop_command(PCM_LOOP_B);break;
    case MM_LOOP_OFF:pcm_loop_command(PCM_LOOP_OFF);break;
    case MM_GAIN_UP:change(4);break;
    case MM_GAIN_DOWN:change(3);break;
    case MM_PAN_LEFT:change(5);break;
    case MM_PAN_RIGHT:change(6);break;
    case MM_FADE:change(7);break;
    case MM_MUTE:media_route(0,midi_mode,midi_mode?mtrack:track);break;
    case MM_SOLO:media_route(1,midi_mode,midi_mode?mtrack:track);break;
    case MM_ADD_PART:mpart_op(1);break;
    case MM_PIANO:mpiano();break;
    case MM_DUP_PART:mpart_op(2);break;
    case MM_LINK_COPY:mpart_op(8);break;
    case MM_UNLINK:mpart_op(9);break;
    case MM_MULTI_SELECT:mselect_toggle();break;
    case MM_QUANTIZE:mnote_edit(1);break;
    case MM_VEL_UP:mnote_edit(3);break;
    case MM_VEL_DOWN:mnote_edit(4);break;
    case MM_INSPECT:{uint32_t id=selected;session_cursor(3);kit_pick(id);break;}
    case MM_RANGE_A:kit_a=kit_cursor;break;
    case MM_RANGE_B:kit_b=kit_cursor;break;
    case MM_RANGE_ALL:kit_a=0;kit_b=kit_info.ticks;break;
    case MM_SOURCE_OUT:prompt(14,kit_info.kind==AR_VIDEO?"source.avi":"source.wav");break;
    case MM_GRAY:ar_fx_add(&kit_fx,AR_FX_GRAY,0);break;
    case MM_BRIGHT:ar_fx_add(&kit_fx,AR_FX_BRIGHTNESS,30);break;
    case MM_CONTRAST:ar_fx_add(&kit_fx,AR_FX_CONTRAST,130);break;
    case MM_INVERT:ar_fx_add(&kit_fx,AR_FX_INVERT,0);break;
    case MM_FLIP:ar_fx_add(&kit_fx,AR_FX_FLIP_X,0);break;
    case MM_UNDO_FX:kit_fx.count--;break;
    case MM_CLEAR_FX:kit_fx.count=0;break;
    }
}

/* Shared mixer routing view: audio/video tracks and MIDI channels are edited
 * in the same session. Current solo semantics are local to each bus.
 * The master meter reads the same mixed PCM as WAV/AVI export. */
static void mixer_draw(void){
    button(12,37,85,playing?"Stop":pcm_supported()?"Play":"Preview",playing);
    button(104,37,100,"Export WAV",1);button(211,37,105,"Save project",0);
    button(324,37,118,"Benchmark",0);button(447,37,112,"Auto cursor",0);button(564,37,110,"Automation",0);
    txt(12,74,INK,"AUDIO / VIDEO TRACKS");
    for(unsigned i=0;i<AR_TRACKS;i++){
        int x=12+(int)i*97,y=94;char b[32];unsigned clips=0;
        for(size_t j=0;j<tl.count;j++)if(tl.clips[j].track==i)clips++;
        rect(x,y,93,89,i==track?0xD5E6E4:WHITE);
        snprintf(b,sizeof b,"T%u",i+1);txt(x+5,y+5,INK,b);
        snprintf(b,sizeof b,"%u clips",clips);txt(x+5,y+24,MUTED,b);button(x+64,y+22,25,"A",automation_points(i+1)>0);button(x+57,y,32,"DSP",ar_stock_active(tl.stock.strip[i]));
        button(x+4,y+53,39,"M",!!(tl.mute&(1u<<i)));
        button(x+48,y+53,39,"S",!!(tl.solo&(1u<<i)));
    }
    txt(12,198,INK,"MIDI CHANNELS | click channel name to open arrangement");
    for(unsigned i=0;i<AR_MIDI_TRACKS;i++){
        int x=12+(int)(i%8)*97,y=218+(int)(i/8)*86;char b[32];unsigned parts=0;
        for(size_t j=0;j<song.count;j++)if(song.parts[j].track==i)parts++;
        rect(x,y,93,82,i==mtrack?0xD5E6E4:WHITE);
        snprintf(b,sizeof b,"CH%02u",i+1);txt(x+5,y+5,INK,b);
        snprintf(b,sizeof b,"%u parts",parts);txt(x+5,y+23,MUTED,b);button(x+64,y+22,25,"A",automation_points(AR_TRACKS+i+1)>0);button(x+57,y,32,"DSP",ar_stock_active(tl.stock.strip[AR_TRACKS+i]));
        button(x+4,y+48,39,"M",!!(song.mute&(1u<<i)));
        button(x+48,y+48,39,"S",!!(song.solo&(1u<<i)));
    }
    txt(12,399,INK,"MASTER OUTPUT");button(390,395,100,"AUX DSP",ar_stock_active(tl.stock.strip[AR_MIX_RETURN-1]));button(495,395,100,"Master DSP",ar_stock_active(tl.stock.strip[AR_MIX_MASTER-1]));button(600,395,90,"AUX auto",automation_points(AR_MIX_RETURN)>0);button(694,395,90,"Master A",automation_points(AR_MIX_MASTER)>0);
    ArAudioStats stats;ar_audio_stats_init(&stats);ArMedia m;
    if(!pcm_peaks(stats.peak)&&open_combined(&m)){int16_t samples[AR_BLOCK*2];if(ar_mix(&m,cursor,AR_BLOCK,samples))ar_audio_stats_push(&stats,samples,AR_BLOCK);ar_media_close(&m);}
    for(unsigned i=0;i<2;i++){int y=423+(int)i*22;txt(12,y,INK,i?"R":"L");rect(32,y,520,16,PANEL);rect(32,y,(int)(stats.peak[i]*520u/32768u),16,stats.peak[i]>=32767?WARNING:ACCENT);}
    char b[64];posstr(b,sizeof b,cursor);txt(578,423,INK,b);
    txt(12,488,MUTED,"M mute | S solo | A automation | DSP stock effects | F7/F8 Undo/Redo");
    rect(12,526,775,1,EDGE);text(14,534,WARNING,status,86);
    if(dirty||midi_dirty)txt(713,534,WARNING,"Modified");
}
static int mixer_mouse(int x,int y,int press){
    if(!press)return 0;
    if(y>=37&&y<60){
        if(x>=12&&x<97)transport();
        else if(x>=104&&x<204&&session_end())prompt(5,"mix.wav");
        else if(x>=211&&x<316)prompt(13,session_path);
        else if(x>=324&&x<442)benchmark_open();
        else if(x>=447&&x<559)automation_cursor_open();else if(x>=564&&x<674)automation_open(auto_strip);
        return 1;
    }
    if(y>=395&&y<418){if(x>=390&&x<490)stock_open(AR_MIX_RETURN);else if(x>=495&&x<595)stock_open(AR_MIX_MASTER);else if(x>=600&&x<690)automation_open(AR_MIX_RETURN);else if(x>=694&&x<784)automation_open(AR_MIX_MASTER);return 1;}
    if(x<12||x>=788)return 0;
    unsigned col=(unsigned)(x-12)/97;int local=(x-12)%97;
    if(col>=8||local>=93)return 0;
    if(y>=94&&y<183){
        if(y>=147&&y<170){if(local>=4&&local<43)media_route(0,0,col);else if(local>=48&&local<87)media_route(1,0,col);}
        else if(y<116&&local>=57&&local<89)stock_open(col+1);
        else if(y>=116&&y<139&&local>=64&&local<89)automation_open(col+1);
        else{session_cursor(0);track=col;}
        return 1;
    }
    if(y>=218&&y<386){
        unsigned row=(unsigned)(y-218)/86,ch=row*8+col;int local_y=(y-218)%86;
        if(ch>=AR_MIDI_TRACKS||local_y>=82)return 0;
        if(local_y>=48&&local_y<71){if(local>=4&&local<43)media_route(0,1,ch);else if(local>=48&&local<87)media_route(1,1,ch);}
        else if(local_y<22&&local>=57&&local<89)stock_open(AR_TRACKS+ch+1);
        else if(local_y>=22&&local_y<45&&local>=64&&local<89)automation_open(AR_TRACKS+ch+1);
        else{session_cursor(2);mtrack=ch;track_top=ch>=MROWS?ch-MROWS+1:0;mpart=0;piano=0;ar_note_selection_clear(&mselection);mnote=SIZE_MAX;
            for(size_t i=0;i<song.count;i++)if(song.parts[i].track==ch){mpart=song.parts[i].id;mpiano();break;}}
        return 1;
    }
    return 0;
}

/* Real measurements of existing PCM render cost, not a fabricated device
 * round-trip latency. Until realtime I/O exists, endpoint metrics are absent. */
typedef struct {
    unsigned blocks;
    uint64_t samples;
    double total_ms, max_ms, budget_ms;
    ArAudioStats stats;
} MediaBench;
static MediaBench media_bench;
static int bench_ready;
static void benchmark_open(void){
    bench_ready=0;session_cursor(5);
}
static double elapsed_ms(struct timespec a,struct timespec b){
    return ((double)b.tv_sec-(double)a.tv_sec)*1000.0+
           ((double)b.tv_nsec-(double)a.tv_nsec)/1000000.0;
}
static void benchmark_run(void){
    MediaBench b={0};bench_ready=0;
    uint64_t end=session_end(),at=cursor<end?cursor:0;
    if(!end){msg("Import audio or MIDI before running the benchmark.");return;}
    ArMedia m;if(!open_combined(&m)){msg("Benchmark failed: media source unavailable.");return;}
    int ok=1;int16_t pcm[AR_BLOCK*2];ar_audio_stats_init(&b.stats);
    while(at<end&&b.blocks<32){
        unsigned n=end-at>AR_BLOCK?AR_BLOCK:(unsigned)(end-at);
        struct timespec start,stop;
        if(clock_gettime(CLOCK_MONOTONIC,&start)||!ar_mix(&m,at,n,pcm)||clock_gettime(CLOCK_MONOTONIC,&stop)){ok=0;break;}
        double ms=elapsed_ms(start,stop);
        if(ms<0){ok=0;break;}
        b.total_ms+=ms;if(ms>b.max_ms)b.max_ms=ms;
        b.blocks++;b.samples+=n;b.budget_ms+=(double)n*1000.0/AR_RATE;
        ar_audio_stats_push(&b.stats,pcm,n);at+=n;
    }
    ar_media_close(&m);
    if(!ok||!b.blocks||!b.samples){msg("Benchmark did not complete.");return;}
    media_bench=b;bench_ready=1;msg("Measured mixed PCM render; device latency is not measured.");
}
static void benchmark_draw(void){
    button(12,37,138,"Run benchmark",1);button(157,37,105,"Back to mixer",0);
    txt(12,78,INK,"PERFORMANCE / LATENCY");
    rect(12,104,775,190,WHITE);txt(24,116,MUTED,"MIX PROCESSING (monotonic wall clock)");
    char s[100];snprintf(s,sizeof s,"Sample rate: %u Hz   Block: %u samples   Budget: %.3f ms",AR_RATE,AR_BLOCK,(double)AR_BLOCK*1000/AR_RATE);txt(24,143,INK,s);
    if(bench_ready){
        const MediaBench *b=&media_bench;
        snprintf(s,sizeof s,"Last run: %u blocks, %llu frames, %.3f ms render time",b->blocks,(unsigned long long)b->samples,b->total_ms);txt(24,169,INK,s);
        snprintf(s,sizeof s,"Average block: %.3f ms   Slowest block: %.3f ms",b->total_ms/b->blocks,b->max_ms);txt(24,194,INK,s);
        double load=b->total_ms*100.0/b->budget_ms;
        snprintf(s,sizeof s,"Timeline time %.3f ms   Processing budget used: %.2f%%",b->budget_ms,load);txt(24,220,load>100?WARNING:ACCENT,s);
        rect(24,245,500,15,PANEL);rect(24,245,(int)(load>=100?500:load*5),15,load>100?WARNING:ACCENT);
        snprintf(s,sizeof s,"Peak L/R: %u / %u   Clipped samples: %llu / %llu",b->stats.peak[0],b->stats.peak[1],(unsigned long long)b->stats.clipped[0],(unsigned long long)b->stats.clipped[1]);txt(24,272,INK,s);
    }else txt(24,183,MUTED,"Run a benchmark on the current project to obtain actual timings.");
    rect(12,310,775,152,WHITE);txt(24,320,INK,"AUDIO DEVICE / JACK");
    txt(24,350,MUTED,"Backend: offline only");
    txt(24,376,MUTED,"Device input / output / round-trip latency: not measured");
    txt(24,402,MUTED,"Device sample rate / callback buffer / xruns: unavailable");
    txt(24,428,MUTED,"Nominal block budget is not hardware latency.");
    rect(12,526,775,1,EDGE);text(14,534,WARNING,status,86);
}
static int benchmark_mouse(int x,int y,int press){
    if(!press||y<37||y>=60)return 0;
    if(x>=12&&x<150)benchmark_run();else if(x>=157&&x<262)session_cursor(4);
    return 1;
}

#ifdef AR_LINUX_SOUNDFONTS
#include "soundfonts.h"
static ArSoundFonts system_fonts;
static size_t font_first,font_selected=SIZE_MAX;
static void soundfonts_rescan(void){
    font_first=0;font_selected=SIZE_MAX;
    if(!ar_soundfonts_scan(&system_fonts)){msg("SoundFont search failed.");return;}
    char s[96];snprintf(s,sizeof s,"%zu readable SoundFont candidates found; not loaded.",system_fonts.count);msg(s);
}
static void soundfonts_open(void){session_cursor(6);soundfonts_rescan();}
static void soundfonts_draw(void){
    button(12,37,96,"Rescan",1);button(115,37,135,"Back to MIDI",0);
    button(650,37,65,"Prev",0);button(722,37,65,"Next",0);
    rect(12,75,775,350,WHITE);txt(24,84,INK,"SYSTEM SOUNDFONTS (.SF2 / .SF3)");
    if(!system_fonts.count)txt(24,117,MUTED,"No SoundFonts found. Install a system font or set ARDERIUS_SOUNDFONT_PATH.");
    for(size_t row=0;row<12&&font_first+row<system_fonts.count;row++){
        size_t i=font_first+row;const char *path=system_fonts.paths[i];
        const char *base=strrchr(path,'/');base=base?base+1:path;
        int y=110+(int)row*24;rect(20,y,759,23,i==font_selected?0xD5E6E4:PANEL);text(28,y+4,INK,base,91);
    }
    if(font_selected<system_fonts.count){txt(12,437,INK,"Location");text(12,459,MUTED,system_fonts.paths[font_selected],94);}
    txt(12,485,MUTED,"Discovery only. SoundFont synthesis requires the optional instrument backend.");
    rect(12,526,775,1,EDGE);text(14,534,WARNING,status,86);
}
static int soundfonts_mouse(int x,int y,int press){
    if(!press)return 0;
    if(y>=37&&y<60){
        if(x>=12&&x<108)soundfonts_rescan();
        else if(x>=115&&x<250)session_cursor(2);
        else if(x>=650&&x<715)font_first=font_first>12?font_first-12:0;
        else if(x>=722&&x<787&&font_first+12<system_fonts.count)font_first+=12;
        return 1;
    }
    if(x>=20&&x<779&&y>=110&&y<398){
        size_t n=font_first+(unsigned)(y-110)/24;
        if(n<system_fonts.count)font_selected=n;
        return 1;
    }
    return 0;
}
#endif
