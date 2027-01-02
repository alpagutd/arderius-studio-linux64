/* Drive real application command handlers without needing a display. */
#define main media_entry
#include "main.c"
#undef main
#include <assert.h>
#include <unistd.h>
static unsigned long mouse_pos, mouse_event, mouse_buttons;
static unsigned text_count;
unsigned long _ksys0(unsigned long a){(void)a;return 0;}
unsigned long _ksys1(unsigned long a,unsigned long b){
    if(a==SF_MOUSE_GET&&b==SSF_WINDOW_POSITION)return mouse_pos;
    if(a==SF_MOUSE_GET&&b==SSF_BUTTON_EXT)return mouse_event;
    if(a==SF_MOUSE_GET&&b==2)return mouse_buttons;
    return 0;
}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)b;(void)c;(void)d;(void)e;(void)f;if(a==SF_DRAW_TEXT)text_count++;return 0;}
static void click_at(int x,int y){mouse_pos=(unsigned long)(unsigned)x<<16|(unsigned)y;mouse_event=1u<<8;assert(mouse());mouse_event=0;}
static void left_click_at(int x,int y){mouse_pos=(unsigned long)(unsigned)x<<16|(unsigned)y;mouse_event=1u<<8;mouse_buttons=1;assert(mouse());mouse_buttons=0;mouse_event=1u<<16;mouse();mouse_event=0;}
static void command(unsigned group,int act){
    media_menu_init();if(media_menu.open>=0)assert(key(1u<<16));
    ArRect r=ar_menu_head(&media_menu,group);click_at(r.x+r.w/2,r.y+r.h/2);
    assert(media_menu.open==(int)group);
    const ArMenuGroup *g=media_groups+group;
    size_t i=0;while(i<g->count&&g->items[i].command!=act)i++;
    assert(i<g->count);r=ar_menu_row(&media_menu,800,i);
    click_at(r.x+8,r.y+r.h/2);
}
static void fixture_audio(void){
    /* One second of a fixed non-musical sample, PCM16 mono at 48 kHz. */
    unsigned char h[44]={'R','I','F','F',0x24,0x77,0x01,0x00,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0,0x80,0xbb,0,0,0x00,0x77,0x01,0x00,2,0,16,0,'d','a','t','a',0x00,0x77,0x01,0x00};
    FILE *f=fopen("fixture.wav","wb");assert(f);
    assert(fwrite(h,1,sizeof h,f)==sizeof h);
    const unsigned char sample[]={0xe8,0x03};
    for(unsigned i=0;i<48000;i++)assert(fwrite(sample,1,2,f)==2);
    assert(!fclose(f));
}
int main(void){
    fixture_audio();
    ar_timeline_init(&tl);ar_song_init(&song);ar_history_init(&history,1024*1024);
    ar_history_init(&mh,1024*1024);ar_synth_init(&session_synth);ar_file_init(&browser);
    assert(getcwd(home,sizeof home));unified_mode=1;midi_mode=0;
    media_menu_init();assert(media_menu.count==9);
    click_at(690,18+YOFF);assert(media_display.open==1);click_at(690,18+YOFF+23+22);assert(!media_display.open&&media_display.family==1&&!strcmp(getenv("ARDERIUS_UI_FONT"),"Sans"));
    click_at(760,18+YOFF);assert(media_display.open==2);click_at(760,18+YOFF+23+3*22);assert(!media_display.open&&media_display.point==3&&!strcmp(getenv("ARDERIUS_UI_POINT"),"11"));
    /* disabled actions stay open and cannot change the project */
    command(6,MM_UNAVAILABLE);assert(media_menu.open==6&&tl.count==0&&!modal);
    assert(key(1u<<16)&&media_menu.open<0);
    assert(key(68u<<16)&&media_menu.open==0);assert(key(1u<<16)&&media_menu.open<0);
    selected=ar_add(&tl,AR_AUDIO,0,0,48000,"fixture.wav");assert(selected);
    cursor=24000;uint32_t original=selected;
    command(4,MM_SPLIT);assert(tl.count==2&&media_menu.open<0);
    command(1,MM_UNDO);assert(tl.count==1);
    command(1,MM_REDO);assert(tl.count==2);
    selected=original;command(5,MM_GAIN_UP);assert(ar_clip(&tl,original)->gain==110);
    command(2,MM_MIDI);assert(midi_mode&&unified_mode==2);
    /* The arrangement's shared context palette selects the next meter. */
    int pane=midi_dock_start();click_at(pane+30,157+13*22+10+YOFF);
    AmMeterPos mp;assert(ar_song_meter_at(&song,0,&mp)&&mp.numerator==3&&mp.end==1440);
    click_at(455,48+YOFF);assert(!song.meter.count);
    click_at(510,48+YOFF);assert(song.meter.count==1);
    click_at(455,48+YOFF);assert(!song.meter.count);
    command(7,MM_ADD_PART);assert(song.count==1&&mpart);
    command(7,MM_PIANO);assert(piano);
    click_at(130,150+YOFF);assert(ar_part(&song,mpart)->pattern->notes.count==1);
    click_at(650,80+YOFF);assert(modal==16);strcpy(input,"CC 7 80");modal_apply();assert(!modal&&song.controls.count==1&&song.controls.items[0].data2==80);
    click_at(455,48+YOFF);assert(!song.controls.count);click_at(510,48+YOFF);assert(song.controls.count==1);
    click_at(455,48+YOFF);assert(!song.controls.count);
    unsigned original_pitch=ar_part(&song,mpart)->pattern->notes.notes[0].key;
    int dock=midi_dock_start();assert(midi_dock_width()>0);
    click_at(dock+30,157+2*28+10+YOFF);
    assert(ar_part(&song,mpart)->pattern->notes.notes[0].key==original_pitch+1);
    click_at(dock+30,157+8*28+10+YOFF);
    assert(ar_part(&song,mpart)->pattern->notes.notes[0].key==original_pitch);
    click_at(dock+30,157+9*28+10+YOFF);
    assert(ar_part(&song,mpart)->pattern->notes.notes[0].key==original_pitch+1);
    click_at(720,80+YOFF);assert(!midi_dock_width());
    click_at(720,80+YOFF);assert(midi_dock_width()>0);
    mcursor=480;click_at(700,48+YOFF);assert(am_tempo_has(&song.timing,480)&&ar_song_tempo_at(&song,480)==60000000u/119u);
    click_at(455,48+YOFF);assert(!am_tempo_has(&song.timing,480));
    click_at(510,48+YOFF);assert(am_tempo_has(&song.timing,480));
    click_at(455,48+YOFF);assert(!am_tempo_has(&song.timing,480));mcursor=0;
    uint32_t first_id=mpart;
    click_at(40,110+YOFF);assert(!piano);
    click_at(dock+30,494+YOFF);assert(song.count==2&&mpart!=first_id&&ar_part(&song,mpart)->pattern==ar_part(&song,first_id)->pattern);
    uint32_t second_id=mpart;
    click_at(dock+30,512+YOFF);assert(ar_part(&song,second_id)->pattern!=ar_part(&song,first_id)->pattern);
    click_at(455,48+YOFF);assert(ar_part(&song,second_id)->pattern==ar_part(&song,first_id)->pattern);
    click_at(455,48+YOFF);assert(song.count==1);
    mpart=first_id;mcursor=0;mpiano();
    command(2,MM_MIXER);assert(unified_mode==4&&!midi_mode);
    /* route one audio track and one MIDI channel from the common mixer */
    click_at(20,157+YOFF);assert(tl.mute&1);
    click_at(20,270+YOFF);assert(song.mute&1);
    click_at(65,270+YOFF);assert(song.solo&1);
    click_at(20,225+YOFF);assert(unified_mode==2&&piano&&mpart);
    command(2,MM_MIXER);draw();assert(text_count>20);
    /* Restore audibility, then produce a real render benchmark. */
    click_at(20,157+YOFF);assert(!tl.mute);
    click_at(20,270+YOFF);assert(!song.mute);
    /* Shared solo now excludes audio when a MIDI channel is soloed. Restore
       both domains before measuring the non-silent audio fixture. */
    click_at(65,270+YOFF);assert(!song.solo);
    command(8,MM_BENCH);assert(unified_mode==5&&!bench_ready);
    click_at(45,45+YOFF);
    assert(bench_ready&&media_bench.blocks==32&&media_bench.samples>0);
    assert(media_bench.total_ms>=0&&media_bench.max_ms>=0&&media_bench.budget_ms>0);
    assert(media_bench.stats.peak[0]>0);
    click_at(200,45+YOFF);assert(unified_mode==4);
    command(7,MM_SOUNDFONTS);assert(unified_mode==6);draw();
    click_at(200,45+YOFF);assert(unified_mode==2);
    command(2,MM_MIXER);
    click_at(20,157+YOFF);click_at(20,270+YOFF);click_at(65,270+YOFF);
    command(0,MM_SAVE);assert(modal==13);strcpy(input,"menu-mixer.arm");modal_apply();assert(!modal);
    ArTimeline t;ArSong s;ar_timeline_init(&t);ar_song_init(&s);
    assert(ar_session_load(&t,&s,"menu-mixer.arm")&&t.count==2&&s.count==1);
    assert((t.mute&1)&&(s.mute&1)&&(s.solo&1));
    ar_timeline_free(&t);ar_song_free(&s);
    /* Exercise the exact pointer coordinates of native multi-select acceptance. */
    midi_reset();session_cursor(2);pitch_top=83;mpart=ar_song_add(&song,0,0,960);assert(mpart);
    assert(ar_song_note(&song,mpart,(AmNote){113,60,79,80,0})&&ar_song_note(&song,mpart,(AmNote){247,60,81,90,0})&&ar_song_note(&song,mpart,(AmNote){367,60,83,70,0}));
    mpiano();draw();click_at(645,475+YOFF);assert(piano==3);
    left_click_at(145,193+YOFF);left_click_at(167,167+YOFF);assert(mselection.count==2);
    click_at(202,110+YOFF);click_at(273,110+YOFF);click_at(400,110+YOFF);
    AmMidi *marks=&ar_part(&song,mpart)->pattern->notes;
    assert(marks->notes[0].start==150&&marks->notes[1].start==240&&marks->notes[2].start==367);
    assert(marks->notes[0].velocity==85&&marks->notes[1].velocity==95&&marks->notes[2].velocity==70);
    click_at(461,45+YOFF);assert(!mselection.count);click_at(518,45+YOFF);
    assert(ar_part(&song,mpart)->pattern->notes.notes[0].velocity==85);
    ar_note_selection_free(&mselection);
    puts("PASS: marked-note pointer selection, timing, velocity, untouched third note and undo/redo");
#ifdef ARD_LINUX_PCM
    /* Headless X11 event adapter plus the real ALSA file plugin. */
    session_reset();session_cursor(2);pcm_init();
    assert(ar_add(&tl,AR_AUDIO,0,0,24000,"fixture.wav"));
    mpart=ar_song_add(&song,0,0,480);assert(mpart&&ar_song_note(&song,mpart,(AmNote){0,240,69,80,0}));
    FILE *cfg=fopen("alsa-adapter.conf","w");assert(cfg&&fputs("pcm.null { type null }\npcm.capture { type file slave.pcm \"null\" file \"adapter.raw\" format \"raw\" }\n",cfg)>=0&&!fclose(cfg));
    char conf[AR_PATH];assert(snprintf(conf,sizeof conf,"%s/alsa-adapter.conf",home)>0&&!setenv("ALSA_CONFIG_PATH",conf,1));
    command(5,MM_AUDIO_DEVICE);assert(modal==17);
    strcpy(input,"capture 99999999999999999999");modal_apply();assert(modal==17);
    strcpy(input,"capture 40");modal_apply();assert(!modal&&!strcmp(pcm_device,"capture")&&pcm_latency==40);
    cursor=mcursor=0;command(3,MM_PLAY);assert(pcm_active()&&midi_playing);
    session_cursor(4);assert(pcm_active()&&playing&&!midi_playing);
    for(unsigned i=0;i<500&&pcm_active();i++){pcm_poll();const struct timespec ts={0,10000000};nanosleep(&ts,NULL);}
    assert(!pcm_active()&&!playing&&!midi_playing&&cursor==24000&&!strncmp(status,"Playback complete",17));
    FILE *raw=fopen("adapter.raw","rb");assert(raw);
    ArMedia rendered={0};ArSynth sy;ar_synth_init(&sy);assert(ar_session_media_audio(&rendered,&sy,&tl,&song));
    for(unsigned at=0;at<24000;){unsigned n=24000-at<AR_BLOCK?24000-at:AR_BLOCK;int16_t got[AR_BLOCK*2],ref[AR_BLOCK*2];
        assert(ar_mix(&rendered,at,n,ref)&&fread(got,4,n,raw)==n&&!memcmp(got,ref,n*4));at+=n;
    }
    assert(fgetc(raw)==EOF&&!fclose(raw));ar_media_close(&rendered);ar_synth_free(&sy);
    puts("PASS: native PCM workspace adapter, device input, cross-mode playback, exact real ALSA output and completion");
    session_cursor(2);mcursor=120;command(3,MM_LOOP_A);assert(pcm_marked_a&&pcm_loop_a==6000);
    command(3,MM_LOOP_B);assert(!midi_loop&&pcm_marked_a);
    mcursor=360;command(3,MM_LOOP_B);assert(midi_loop&&pcm_loop.kind==AR_LOOP_CUSTOM&&pcm_loop.begin==6000&&pcm_loop.end==18000);
    command(3,MM_LOOP_OFF);assert(!midi_loop&&pcm_loop.kind==AR_LOOP_NONE);
    puts("PASS: X11 shared A/B loop menu and invalid range protection");

#endif
    session_reset();session_cursor(4);assert(ar_add(&tl,AR_AUDIO,0,0,24000,"fixture.wav"));
    click_at(500,45+YOFF);assert(modal==19);strcpy(input,"0");modal_apply();assert(!modal);
    click_at(740,404+YOFF);assert(modal==18&&auto_strip==AR_MIX_MASTER);strcpy(input,"G 0 L");modal_apply();assert(!modal);
    click_at(500,45+YOFF);assert(modal==19);strcpy(input,"12000");modal_apply();assert(!modal&&cursor==12000);
    click_at(740,404+YOFF);assert(modal==18);strcpy(input,"G 100 S");modal_apply();assert(!modal);
    command(1,MM_UNDO);assert(tl.automation.count==1);command(1,MM_REDO);assert(tl.automation.count==2);
    assert(ar_auto_value(&tl.automation,AR_MIX_MASTER,AR_AUTO_GAIN,6000,100)==50);
    command(0,MM_SAVE);strcpy(input,"automation.arm");modal_apply();assert(!modal);
    ar_timeline_init(&t);ar_song_init(&s);assert(ar_session_load(&t,&s,"automation.arm")&&t.automation.count==2);
    ar_timeline_free(&t);ar_song_free(&s);
    puts("PASS: X11 mixer master automation, exact cursor, Undo/Redo and project readback");
    click_at(540,404+YOFF);assert(modal==20&&auto_strip==AR_MIX_MASTER);strcpy(input,"80 12000 18 4 10 100");modal_apply();assert(!modal&&ar_stock_active(tl.stock.strip[AR_MIX_MASTER-1]));
    command(1,MM_UNDO);assert(!ar_stock_active(tl.stock.strip[AR_MIX_MASTER-1]));command(1,MM_REDO);assert(ar_stock_active(tl.stock.strip[AR_MIX_MASTER-1]));
    command(0,MM_SAVE);strcpy(input,"stock.arm");modal_apply();assert(!modal);
    ar_timeline_init(&t);ar_song_init(&s);assert(ar_session_load(&t,&s,"stock.arm")&&t.stock.strip[AR_MIX_MASTER-1].threshold==18&&t.stock.strip[AR_MIX_MASTER-1].lp==12000);
    ar_timeline_free(&t);ar_song_free(&s);
    puts("PASS: X11 stock DSP actual mixer button, Undo/Redo and ARM05 readback");
    ar_soundfonts_free(&system_fonts);ar_file_free(&browser);ar_history_clear(&history);ar_history_clear(&mh);
    ar_timeline_free(&tl);ar_song_free(&song);ar_synth_free(&session_synth);
    puts("PASS: nine shared dropdown groups, disabled items, keyboard, edit dispatch, common mixer routing, Piano Roll, measured benchmark and saved session");
    return 0;
}
