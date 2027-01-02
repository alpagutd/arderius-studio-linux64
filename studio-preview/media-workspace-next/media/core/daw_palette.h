#ifndef AR_DAW_PALETTE_H
#define AR_DAW_PALETTE_H
/* Original shared action vocabulary. Presentation and command dispatch are
 * frontend adapters; labels/availability and musical edits are common. */
#include <stddef.h>
typedef enum {
 AR_DAW_ADD=1, AR_DAW_EDIT, AR_DAW_DUP, AR_DAW_DELETE, AR_DAW_MIXER,
 AR_DAW_UNDO, AR_DAW_REDO, AR_DAW_QUANTIZE, AR_DAW_PITCH_UP,
 AR_DAW_PITCH_DOWN, AR_DAW_VEL_UP, AR_DAW_VEL_DOWN, AR_DAW_ARRANGE,
 AR_DAW_IMPORT, AR_DAW_PLAY, AR_DAW_ZOOM_IN, AR_DAW_ZOOM_OUT,
 AR_DAW_TEMPO_UP, AR_DAW_TEMPO_DOWN, AR_DAW_TEMPO_REMOVE, AR_DAW_METER_CYCLE, AR_DAW_METER_REMOVE, AR_DAW_STEPS, AR_DAW_LINK_COPY, AR_DAW_UNLINK, AR_DAW_MULTI_SELECT, AR_DAW_CLEAR_SELECTION, AR_DAW_SEL_QUANTIZE, AR_DAW_SEL_SWING, AR_DAW_SEL_VEL_UP, AR_DAW_SEL_VEL_DOWN, AR_DAW_SEL_PITCH_UP, AR_DAW_SEL_PITCH_DOWN
} ArDawAction;
typedef struct {ArDawAction id; const char *label; unsigned needs;} ArDawTool;
enum { AR_DAW_HAS_PART=1, AR_DAW_HAS_NOTES=2, AR_DAW_CAN_UNDO=4,
       AR_DAW_CAN_REDO=8, AR_DAW_MIDI_LANE=16, AR_DAW_AUDIO_LANE=32,
       AR_DAW_CAN_PLAY=64, AR_DAW_CAN_EDIT=128, AR_DAW_TEMPO_POINT=256, AR_DAW_METER_POINT=512, AR_DAW_LINKED=1024, AR_DAW_HAS_SELECTION=2048 };
enum {AR_DAW_STEP_COLUMNS=16,AR_DAW_STEP_ROWS=8};
typedef struct {unsigned key;const char *label;} ArDawDrum;
static inline const ArDawDrum *ar_daw_drums(void){
 static const ArDawDrum drums[]={{36,"Kick"},{38,"Snare"},{42,"Closed HH"},{46,"Open HH"},{41,"Low Tom"},{45,"Mid Tom"},{49,"Crash"},{51,"Ride"}};
 return drums;
}
static inline const ArDawTool *ar_daw_tools(int piano,size_t *count){
 static const ArDawTool arrange[]={
  {AR_DAW_ADD,"Add part",AR_DAW_MIDI_LANE},{AR_DAW_EDIT,"Open editor",AR_DAW_CAN_EDIT},
  {AR_DAW_DUP,"Copy part",AR_DAW_HAS_PART},{AR_DAW_DELETE,"Delete part",AR_DAW_HAS_PART},
  {AR_DAW_IMPORT,"Import audio",AR_DAW_AUDIO_LANE},{AR_DAW_MIXER,"Mixer",0},
  {AR_DAW_PLAY,"Play / Stop",AR_DAW_CAN_PLAY},{AR_DAW_UNDO,"Undo",AR_DAW_CAN_UNDO},
  {AR_DAW_REDO,"Redo",AR_DAW_CAN_REDO},{AR_DAW_ZOOM_IN,"Zoom+",0},{AR_DAW_ZOOM_OUT,"Zoom-",0},
  {AR_DAW_TEMPO_UP,"BPM+ at cursor",0},{AR_DAW_TEMPO_DOWN,"BPM- at cursor",0},{AR_DAW_TEMPO_REMOVE,"Remove tempo",AR_DAW_TEMPO_POINT},
  {AR_DAW_METER_CYCLE,"Next meter",0},{AR_DAW_METER_REMOVE,"Remove meter",AR_DAW_METER_POINT},
  {AR_DAW_LINK_COPY,"Linked copy",AR_DAW_HAS_PART},{AR_DAW_UNLINK,"Make independent",AR_DAW_LINKED}};
 static const ArDawTool roll[]={
  {AR_DAW_ARRANGE,"Arrangement",0},{AR_DAW_QUANTIZE,"Quantize",AR_DAW_HAS_NOTES},
  {AR_DAW_PITCH_UP,"All pitch +1",AR_DAW_HAS_NOTES},{AR_DAW_PITCH_DOWN,"All pitch -1",AR_DAW_HAS_NOTES},
  {AR_DAW_VEL_UP,"All velocity+",AR_DAW_HAS_NOTES},{AR_DAW_VEL_DOWN,"All velocity-",AR_DAW_HAS_NOTES},
  {AR_DAW_MIXER,"Mixer",0},{AR_DAW_PLAY,"Play / Stop",AR_DAW_CAN_PLAY},
  {AR_DAW_UNDO,"Undo",AR_DAW_CAN_UNDO},{AR_DAW_REDO,"Redo",AR_DAW_CAN_REDO},
  {AR_DAW_STEPS,"Step editor",AR_DAW_HAS_PART},{AR_DAW_MULTI_SELECT,"Select notes",AR_DAW_HAS_NOTES}};
 static const ArDawTool selection[]={
  {AR_DAW_MULTI_SELECT,"Done selecting",0},{AR_DAW_CLEAR_SELECTION,"Clear selection",AR_DAW_HAS_SELECTION},
  {AR_DAW_SEL_QUANTIZE,"Quantize marked",AR_DAW_HAS_SELECTION},{AR_DAW_SEL_SWING,"Swing marked",AR_DAW_HAS_SELECTION},
  {AR_DAW_SEL_VEL_UP,"Marked velocity+",AR_DAW_HAS_SELECTION},{AR_DAW_SEL_VEL_DOWN,"Marked velocity-",AR_DAW_HAS_SELECTION},
  {AR_DAW_SEL_PITCH_UP,"Marked pitch+1",AR_DAW_HAS_SELECTION},{AR_DAW_SEL_PITCH_DOWN,"Marked pitch-1",AR_DAW_HAS_SELECTION},
  {AR_DAW_UNDO,"Undo",AR_DAW_CAN_UNDO},{AR_DAW_REDO,"Redo",AR_DAW_CAN_REDO},{AR_DAW_ARRANGE,"Arrangement",0}};
 static const ArDawTool steps[]={
  {AR_DAW_STEPS,"Piano Roll",AR_DAW_HAS_PART},{AR_DAW_ARRANGE,"Arrangement",0},
  {AR_DAW_PLAY,"Play / Stop",AR_DAW_CAN_PLAY},{AR_DAW_UNDO,"Undo",AR_DAW_CAN_UNDO},
  {AR_DAW_REDO,"Redo",AR_DAW_CAN_REDO},{AR_DAW_MIXER,"Mixer",0}};
 if(piano==3){*count=sizeof selection/sizeof *selection;return selection;}
 if(piano==2){*count=sizeof steps/sizeof *steps;return steps;}
 if(piano){*count=sizeof roll/sizeof *roll;return roll;}
 *count=sizeof arrange/sizeof *arrange;return arrange;
}
static inline int ar_daw_tool_enabled(const ArDawTool *t,unsigned flags){
 return (t->needs&flags)==t->needs;
}
#endif
