#include "../studio_lua.h"
#include "../office_lua.h"
#include "../media_lua.h"
#include "../midi_lua.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const char *file="macro.lua";
static void script(const char *s){FILE *f=fopen(file,"wb");assert(f);assert(fwrite(s,1,strlen(s),f)==strlen(s));assert(!fclose(f));}
int main(void){
 char out[512];int changed;printf("Testing %s\n",ar_lua_version());
 script("assert(io==nil and os==nil and package==nil and debug==nil and pcall==nil); print(math.sqrt(81),utf8.len('hello'))");assert(ar_lua_run_file(file,NULL,NULL,100,out,sizeof out));assert(strstr(out,"9"));
 script("while true do end");assert(!ar_lua_run_file(file,NULL,NULL,20,out,sizeof out));assert(strstr(out,"time budget"));
 script("not valid lua");assert(!ar_lua_run_file(file,NULL,NULL,100,out,sizeof out));puts("PASS: real Lua, restricted macro libraries, diagnostics and runaway guard");
 PageDoc d;page_init(&d);ArHistory h;ar_history_init(&h,1024*1024);assert(page_new(&d,AR_MODE_SHEET));
 assert(sheet_set(&d.data.sheet,0,0,"5"));assert(sheet_set(&d.data.sheet,3,0,"'00123"));script("assert(office.mode()=='sheet'); assert(office.cell(4,1)=='00123'); office.set_cell(4,2,'=A4&\"-X\"'); assert(office.cell(4,2)=='00123-X'); office.set_cell(5,1,true); assert(office.cell(5,1)==true); office.set_cell(5,2,'=NOT(A5)'); assert(office.cell(5,2)==false); office.set_cell(1,2,7); office.set_cell(1,3,'=A1+B1'); assert(office.cell(1,3)==12)");
 assert(ar_office_macro(&d,&h,0,file,out,sizeof out,&changed)&&changed);assert(sheet_value(&d.data.sheet,0,2).number==12);assert(!strcmp(sheet_text_value(&d.data.sheet,3,1),"00123-X"));assert(sheet_value(&d.data.sheet,4,0).type==SV_BOOL&&sheet_value(&d.data.sheet,4,0).number==1);assert(ar_history_undo(&h,&d));assert(!*sheet_input(&d.data.sheet,0,2)&&!*sheet_input(&d.data.sheet,3,1));assert(ar_history_redo(&h,&d));assert(sheet_value(&d.data.sheet,0,2).number==12);assert(!strcmp(sheet_text_value(&d.data.sheet,3,1),"00123-X"));
 script("office.set_cell(1,1,99); error('rollback')");assert(!ar_office_macro(&d,&h,0,file,out,sizeof out,&changed));assert(sheet_value(&d.data.sheet,0,0).number==5);
 ar_history_clear(&h);assert(page_new(&d,AR_MODE_WORD));Frame *f=page_word(&d);assert(f);assert(page_set_text(&d,f->id,"Original"));
 assert(ar_rich_apply(&f->rich,0,8,(ArFormat){.mask=AR_R_BOLD,.bold=1},0));
 script("assert(office.text()=='Original'); office.append(' report'); office.replace(0,1,'o')");assert(ar_office_macro(&d,&h,0,file,out,sizeof out,&changed)&&changed);assert(!strcmp(frame_text(f),"original report"));assert(ar_rich_at(&f->rich,2).bold);assert(ar_history_undo(&h,&d));assert(!strcmp(frame_text(f),"Original"));assert(ar_history_redo(&h,&d));assert(!strcmp(frame_text(f),"original report"));
 ar_history_clear(&h);page_free(&d);puts("PASS: worksheet formula macros, rich text, transaction rollback and undo/redo");
 ArTimeline t;ar_timeline_init(&t);uint32_t id=ar_add(&t,AR_AUDIO,0,0,48000,"asset.wav");assert(id);
 script("local id=media.selected(); assert(media.rate==48000); media.gain(id,125); media.pan(id,-30); local second=media.split(id,24000); media.move(second,2,26000); media.mute(2,true); assert(#media.clips()==2)");
 assert(ar_media_macro(&t,&h,NULL,id,0,file,out,sizeof out,&changed)&&changed);assert(t.count==2&&t.clips[0].gain==125&&t.clips[1].start==26000&&t.mute==2);assert(ar_history_undo(&h,&t));assert(t.count==1&&t.clips[0].gain==100);assert(ar_history_redo(&h,&t));assert(t.count==2);
 script("media.gain(media.selected(),50); error('rollback')");assert(!ar_media_macro(&t,&h,NULL,id,0,file,out,sizeof out,&changed));assert(t.clips[0].gain==125);
 ArFrameFx fx={0};script("media.effect('gray'); media.effect('invert')");assert(ar_media_macro(&t,&h,&fx,id,0,file,out,sizeof out,&changed)&&changed);assert(fx.count==2);unsigned char px[]={10,20,30};assert(ar_fx_apply(&fx,px,1,1,sizeof px));assert(px[0]==px[1]&&px[1]==px[2]);script("media.clear_effects(); error('rollback')");assert(!ar_media_macro(&t,&h,&fx,id,0,file,out,sizeof out,&changed));assert(fx.count==2);
 ar_history_clear(&h);ar_timeline_free(&t);puts("PASS: media timeline macro transactions, undo/redo and rendered effect recipes");
 ArSong song;ar_song_init(&song);uint32_t part=ar_song_add(&song,0,0,960);assert(part);
 assert(ar_song_note(&song,part,(AmNote){.start=12,.length=96,.key=60,.velocity=70,.channel=0}));
 script("local p=midi.selected(); midi.transpose(p,12); midi.velocity(p,100); midi.add_note(p,240,96,67,90,1); assert(#midi.notes(p)==2)");
 assert(ar_midi_macro(&song,&h,part,file,out,sizeof out,&changed)&&changed);assert(song.parts[0].pattern->notes.count==2&&song.parts[0].pattern->notes.notes[0].key==72&&song.parts[0].pattern->notes.notes[0].velocity==100);
 assert(ar_history_undo(&h,&song)&&song.parts[0].pattern->notes.count==1&&song.parts[0].pattern->notes.notes[0].key==60);
 script("midi.transpose(midi.selected(),127)");assert(!ar_midi_macro(&song,&h,part,file,out,sizeof out,&changed));assert(song.parts[0].pattern->notes.notes[0].key==60);
 script("local p=midi.selected(); local q=midi.copy_part(p,1,960,true); midi.transpose(q,2); assert(midi.notes(p)[1].key==62); assert(midi.parts()[1].pattern==midi.parts()[2].pattern); midi.make_independent(q); midi.transpose(q,1); assert(midi.notes(p)[1].key==62)");
 assert(ar_midi_macro(&song,&h,part,file,out,sizeof out,&changed)&&changed);
 assert(song.count==2&&song.parts[0].pattern!=song.parts[1].pattern&&song.parts[0].pattern->notes.notes[0].key==62&&song.parts[1].pattern->notes.notes[0].key==63);
 assert(ar_history_undo(&h,&song)&&song.count==1&&song.parts[0].pattern->notes.notes[0].key==60);
 ar_history_clear(&h);ar_song_free(&song);remove(file);puts("PASS: MIDI note macros, undo and rollback");return 0;
}
