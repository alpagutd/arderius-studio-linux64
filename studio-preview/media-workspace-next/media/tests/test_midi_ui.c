#include "../core/song.h"
#include "../core/media.h"
#include <kolibrios/syscall.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int media_main(void);
typedef struct {unsigned event,x,y,dbl;unsigned long key;} Ev;
static Ev events[500],cur;static unsigned n,i,draws;
static void click(unsigned x,unsigned y){events[n++]=(Ev){6,x,y,0,0};}
static void dbl(unsigned x,unsigned y){events[n++]=(Ev){6,x,y,1,0};}
static void drag(unsigned x,unsigned y,unsigned xx,unsigned yy){events[n++]=(Ev){6,x,y,2,0};events[n++]=(Ev){6,xx,yy,4,0};}
static void key(unsigned scan,unsigned ch){events[n++]=(Ev){2,0,0,0,(unsigned long)scan<<16|(unsigned long)ch<<8};}
static void type(const char *s){key(60,0);while(*s)key(0,(unsigned char)*s++);click(102,451);}
unsigned long _ksys0(unsigned long call){if(call==SF_WAIT_EVENT){assert(i<n);cur=events[i++];return cur.event;}if(call==SF_GET_KEY)return cur.key;if(call==SF_GET_BUTTON)return 1<<8;return 0;}
unsigned long _ksys1(unsigned long call,unsigned long a){if(call==SF_MOUSE_GET&&a==SSF_WINDOW_POSITION)return cur.x<<16|cur.y;if(call==SF_MOUSE_GET&&a==SSF_BUTTON_EXT)return cur.dbl==4?(1ul<<16):(1ul<<8)|(cur.dbl==1?(1ul<<24):0);if(call==SF_MOUSE_GET&&a==2)return cur.dbl==2?1:0;return 0;}
unsigned long _ksys2(unsigned long call,unsigned long a,unsigned long b){(void)call;(void)a;(void)b;return 0;}
unsigned long _ksys3(unsigned long call,unsigned long a,unsigned long b,unsigned long c){(void)call;(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys4(unsigned long call,unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)call;(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys5(unsigned long call,unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;if(call==SF_CREATE_WINDOW)draws++;return 0;}
int main(void){
    click(32,110);/* Add empty part on CH1. */
    dbl(140,172);/* open Piano via double-click */
    click(130,139);/* one test note */
    drag(130,139,150,152); /* move one grid step and one pitch */
    drag(160,152,180,152); /* resize from right edge */
    click(150,152);click(320,110);/* velocity adjustment */
    click(455,48);click(510,48);/* undo / redo */
    click(30,110);/* back to Arrange */
    click(450,200);click(32,110);/* second part on CH2, bar2 */
    click(100,110);click(130,152);click(30,110);/* second test note */
    click(185,48);type("roundtrip.ams");
    click(140,48);type("roundtrip.ams");/* common dialog Open button works */
    click(313,48);type("roundtrip.mid");click(389,48);type("roundtrip.wav");
    click(25,48);/* Audio workspace */click(250,48);/* MIDI workspace */
    events[n++]=(Ev){3,0,0,0,0};
    assert(!media_main()&&i==n&&draws>20);
    ArSong s;ar_song_init(&s);assert(ar_song_load(&s,"roundtrip.ams")&&s.count==2);
    assert(s.parts[0].track==0&&s.parts[0].pattern->notes.count==1&&s.parts[1].track==1&&s.parts[1].pattern->notes.count==1);
    assert(s.parts[0].pattern->notes.notes[0].start==120&&s.parts[0].pattern->notes.notes[0].length==240&&s.parts[0].pattern->notes.notes[0].key==82);
    AmMidi m;am_midi_init(&m);assert(am_midi_load(&m,"roundtrip.mid")&&m.count==2);ArSource src;assert(ar_source_open(&src,AR_AUDIO,"roundtrip.wav"));ar_source_close(&src);
    am_midi_free(&m);ar_song_free(&s);puts("PASS: actual DAW UI dispatch: two tracks, double-click Piano Roll, note edit, undo/redo, shared Save/Open buttons, MIDI/WAV export and Audio/MIDI switch");return 0;
}
