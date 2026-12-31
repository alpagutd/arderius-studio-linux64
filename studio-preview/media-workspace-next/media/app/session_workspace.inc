/* Unified workspace UI shell. Same session and asset links across modes;
   independently reusable legacy workspaces retain their own commands. */
#include "../core/session.h"
#include "../core/kit.h"
static char session_path[AR_PATH]="media.arm";
static int session_bound,session_confirm;
static ArSynth session_synth;
static ArFrameFx kit_fx;
static unsigned kit_first;
static uint32_t kit_selected;
static int kit_wave[320],kit_wave_ok;
static ArKitInfo kit_info;
static uint64_t kit_cursor,kit_a,kit_b;
static void session_cursor(int next){
 playing=midi_playing=0;drag=mdrag=0;confirm=midi_confirm=session_confirm=0;
 if(midi_mode){uint64_t sample;if(ar_session_sample(&song,mcursor,&sample))cursor=sample;}
 if(next==2){mcursor=ar_session_tick(&song,cursor);uint64_t q=ar_timeview_reveal(mview(0),mcursor);mscroll=q>UINT32_MAX?UINT32_MAX:(uint32_t)q;}
 unified_mode=next;midi_mode=next==2;reveal();msg(next==0?"Audio | shared project":next==1?"Video | shared project":next==2?"MIDI | shared project":next==4?"Mixer | shared audio and MIDI routing":next==5?"Performance | measured offline render":next==6?"SoundFonts | system discovery":"Media Kit | project assets");
}
static void session_reset(void){
 reset();midi_reset();session_synth_stale=1;session_bound=session_confirm=0;kit_selected=0;kit_first=0;kit_wave_ok=0;kit_info.kind=0;kit_fx.count=0;snprintf(session_path,sizeof session_path,"media.arm");
}
static void session_new(void){if((dirty||midi_dirty)&&session_confirm!=1){session_confirm=1;msg("Unsaved shared project. New again discards; Save preserves all modes.");return;}session_reset();msg("New shared media project.");}
static void session_open(void){if((dirty||midi_dirty)&&session_confirm!=2){session_confirm=2;msg("Unsaved shared project. Open again discards; Save preserves all modes.");return;}prompt(12,"");}
static int session_file(int action,const char *path){
 if(action==12){
  if(!ar_session_load(&tl,&song,path)){msg(ar_io_error());return 0;}
  ar_history_clear(&history);ar_history_clear(&mh);dirty=midi_dirty=confirm=midi_confirm=session_confirm=0;selected=mpart=0;cursor=scroll=mcursor=mscroll=mroll_scroll=0;mtrack=track=track_top=0;piano=wave_ok=0;mnote=SIZE_MAX;session_synth_stale=1;
  kit_selected=0;kit_first=0;kit_info.kind=0;kit_wave_ok=0;kit_fx.count=0;
  snprintf(session_path,sizeof session_path,"%s",path);session_bound=1;msg("Shared project loaded: audio, video and MIDI.");return 1;
 }
 if(action==13){
  int exists=ar_fs_exists(path);if(exists&&(!session_bound||strcmp(session_path,path))&&strcmp(approved,path)){snprintf(approved,sizeof approved,"%s",path);msg("File exists. Confirm Save again to replace with backup.");return 0;}
  if(!ar_session_save(&tl,&song,path,exists)){msg(ar_io_error());return 0;}snprintf(session_path,sizeof session_path,"%s",path);session_bound=1;dirty=midi_dirty=confirm=midi_confirm=session_confirm=0;msg("Shared media project saved (.arm).");return 1;
 }
 if(action==14){ArClip *c=ar_clip(&tl,kit_selected);if(!c||!ar_kit_export(c->path,path,c->kind,kit_a,kit_b,c->kind==AR_VIDEO?&kit_fx:NULL)){msg("Source export rejected: range, output exists or disk error.");return 0;}msg("Source range exported; project untouched.");return 1;}
 return 0;
}
static int session_mix(void *ctx,uint64_t at,unsigned n,double *out){return ar_synth_mix(ctx,at,n,out);}
static int open_combined(ArMedia *m){
 if(!ar_media_open(m,&tl))return 0;
 if(!AR_UNIFIED)return 1;
 if(session_synth_stale){AmMidi notes;am_midi_init(&notes);int ok=ar_song_flatten(&notes,&song)&&ar_synth_prepare(&session_synth,&notes,AR_RATE);am_midi_free(&notes);if(!ok){ar_media_close(m);return 0;}session_synth_stale=0;}
 ar_media_extra(m,&session_synth,session_mix,ar_session_duration(&tl,&song));return 1;
}
static uint64_t session_end(void){return AR_UNIFIED?ar_session_duration(&tl,&song):ar_duration(&tl);}
static void kit_pick(uint32_t id){
 ArClip *c=ar_clip(&tl,id);kit_selected=0;kit_info.kind=0;kit_fx.count=0;kit_wave_ok=0;kit_cursor=kit_a=kit_b=0;if(!c)return;
 if(!ar_kit_info(c->path,&kit_info)){msg("Cannot inspect missing or unsupported source.");return;}
 kit_selected=id;kit_a=c->in;kit_cursor=kit_a;kit_b=c->in+c->len;if(c->kind==AR_VIDEO){kit_a=kit_a/AR_VSTEP*AR_VSTEP;kit_b=kit_b/AR_VSTEP*AR_VSTEP;if(kit_b<=kit_a)kit_b=kit_info.ticks;kit_cursor=kit_a;}
 if(c->kind==AR_AUDIO){ArSource src;if(ar_source_open(&src,AR_AUDIO,c->path)){kit_wave_ok=ar_audio_wave(&src,0,src.ticks,320,128,kit_wave);ar_source_close(&src);}}msg("Clip source inspected; A/B selection is source-relative.");
}
static void kit_draw(void){
 char b[140];button(12,37,54,"New",0);button(70,37,54,"Open",0);button(128,37,54,"Save",0);button(186,37,70,"Audio+",0);button(260,37,70,"Video+",0);button(334,37,93,"Export src",1);button(431,37,60,"Mark A",0);button(495,37,60,"Mark B",0);button(559,37,55,"All",0);button(618,37,75,"Prev",0);button(697,37,90,"Next",0);
 rect(12,70,352,203,0x16262C);rect(376,70,411,203,WHITE);txt(386,78,INK,"PROJECT CLIP SOURCES");
 for(size_t r=0;r<7&&kit_first+r<tl.count;r++){ArClip *c=tl.clips+kit_first+r;const char *p=strrchr(c->path,'/');p=p?p+1:c->path;snprintf(b,sizeof b,"#%lu %s %.100s",(unsigned long)c->id,c->kind==AR_AUDIO?"WAV":"ARV",p);rect(383,99+(int)r*23,397,22,c->id==kit_selected?0xD5E6E4:PANEL);text(389,101+(int)r*23,INK,b,48);}
 if(!ar_clip(&tl,kit_selected)){txt(20,155,WHITE,"Select a clip in the pool");}
 else{ArClip *c=ar_clip(&tl,kit_selected);if(kit_info.kind==AR_AUDIO&&kit_wave_ok){rect(25,176,320,1,MUTED);for(int i=0;i<320;i++){int p=kit_wave[i]*77/32768;rect(25+i,176-p,1,2*p+1,0x78CABB);}txt(20,78,WHITE,"Source waveform");}
  else if(kit_info.kind==AR_VIDEO){ArSource s;if(ar_source_open(&s,AR_VIDEO,c->path)){uint64_t q=kit_cursor>=s.ticks?s.ticks-AR_VSTEP:kit_cursor;if(ar_source_video(&s,q,frame)&&ar_fx_apply(&kit_fx,frame,AR_VW,AR_VH,sizeof frame)){ArImage im={AR_VW,AR_VH,frame};ar_raster_image(&im,(ArTransform){{28,83,320,180},0,0},(ArRect){28,83,320,180},picrun,NULL);}ar_source_close(&s);}}
 }
 rect(12,285,775,26,PANEL);snprintf(b,sizeof b,"%zu clip refs | %zu MIDI parts | source range (not project playhead)",tl.count,song.count);text(19,291,INK,b,87);
 rect(12,318,775,42,PANEL);
 if(kit_info.ticks&&ar_clip(&tl,kit_selected)){int a=12+(int)(kit_a*775/kit_info.ticks),z=12+(int)(kit_b*775/kit_info.ticks),x=12+(int)(kit_cursor*775/kit_info.ticks);rect(a,322,z-a,34,0x9CCAC0);rect(x>=787?786:x,318,2,42,WARNING);}
 char a[32],z[32],q[32];posstr(a,sizeof a,kit_a);posstr(z,sizeof z,kit_b);posstr(q,sizeof q,kit_cursor);snprintf(b,sizeof b,"A %s B %s Cursor %s",a,z,q);txt(12,369,INK,b);
 txt(12,399,INK,"Source 2D filters (export / preview only; not project clip effects)");
 button(12,426,80,"Gray",0);button(96,426,80,"Bright",0);button(180,426,85,"Contrast",0);button(269,426,80,"Invert",0);button(353,426,80,"Flip X",0);button(437,426,100,"Undo FX",0);button(541,426,90,"Clear",0);
 snprintf(b,sizeof b,"%u filters | Source-level operation | No extra media files during preview",kit_fx.count);txt(12,466,MUTED,b);
 rect(12,526,775,1,EDGE);text(14,534,WARNING,status,86);
}
static int kit_mouse(int x,int y,int press){
 if(!press)return 0;ArClip *c=ar_clip(&tl,kit_selected);
 if(y>=37&&y<60){
  if(x>=186&&x<256)prompt(1,"");else if(x>=260&&x<330)prompt(2,"");else if(c&&x>=334&&x<427)prompt(14,c->kind==AR_VIDEO?"source.avi":"source.wav");
  else if(c&&x>=431&&x<491&&kit_cursor<kit_b)kit_a=kit_cursor;else if(c&&x>=495&&x<555&&kit_cursor>kit_a)kit_b=kit_cursor;
  else if(c&&x>=559&&x<614){kit_a=0;kit_b=kit_info.ticks;}
  else if(x>=618&&x<693)kit_first=kit_first>7?kit_first-7:0;else if(x>=697&&x<787&&kit_first+7<tl.count)kit_first+=7;return 1;
 }
 if(x>=383&&x<780&&y>=99&&y<260){size_t i=kit_first+(unsigned)(y-99)/23;if(i<tl.count)kit_pick(tl.clips[i].id);return 1;}
 if(c&&y>=318&&y<360&&x>=12&&x<=787){kit_cursor=kit_info.ticks*(unsigned)(x-12)/775;if(c->kind==AR_VIDEO)kit_cursor=kit_cursor/AR_VSTEP*AR_VSTEP;return 1;}
 if(c&&c->kind==AR_VIDEO&&y>=426&&y<449){if(x>=12&&x<92)ar_fx_add(&kit_fx,AR_FX_GRAY,0);else if(x>=96&&x<176)ar_fx_add(&kit_fx,AR_FX_BRIGHTNESS,30);else if(x>=180&&x<265)ar_fx_add(&kit_fx,AR_FX_CONTRAST,130);else if(x>=269&&x<349)ar_fx_add(&kit_fx,AR_FX_INVERT,0);else if(x>=353&&x<433)ar_fx_add(&kit_fx,AR_FX_FLIP_X,0);else if(x>=437&&x<537&&kit_fx.count)kit_fx.count--;else if(x>=541&&x<631)kit_fx.count=0;return 1;}
 return 0;
}
