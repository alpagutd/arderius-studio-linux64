# Arderius DAW: incremental development

Engineering inspiration: Ardour's region/playlist and processor-chain architecture,
and LMMS's pattern workflow and Piano Roll. Our original small C modules remain
Apache-2.0; no upstream GPL code is copied. X11/Cairo and Tvision remain adapters.

## D1 candidate
- Shared DAW tool vocabulary and context availability, using Studio's workspace
  layout state and original toolbar. MIDI arrangement and Piano Roll have
  context-sensitive tool docks. Tvision hides the dock on narrow terminals.
- Atomic note subset/all-note transformations; whole-part pitch and velocity
  controls are available in both interfaces. Invalid pitch, length, collision,
  duplicate indices or allocation leaves the source untouched. One undo entry.
- Current project format and all existing editing functions remain unchanged.

## D1 verification
Run 53278553600 passed shared C, X11 command-dispatch, actual Tvision tool
palettes, save/readback, existing audio/MIDI editor and ALSA tests. X11
executables compiled and started normally. The unrelated full Studio smoke
stopped at the inherited Spreadsheet SQL/Pivot CSV UI test (no
sql-pivot.csv was created); do not misrepresent the whole suite as green.
The dedicated native X11 DAW test now exercises actual pointer actions,
batch edits, Undo/Redo, dock visibility and independent .arm readback.
The full Studio smoke is retained as a separate step.

## Next implementation milestones
- D1 continued: persistent per-view layout preferences; audio/arrangement multi-
  selection, consistent selection/edit commands and one history across X11 modes.
- D2: tempo/time-signature map and checked tick/sample conversions, SMF1 and
  CC/program/bend events; preserve old .arm projects.
- D3: pattern model (shared vs independent copies), step sequencer, selected-note
  quantize/swing/velocity lanes and ghost notes.
- D4: common ALSA playback service for X11 and TUI, event scheduler and prepared
  audio snapshots, preallocated processing buffers, bounded file read-ahead,
  accurate loop boundaries and XRUN counters.
- D5: parameter automation, safe routing graph, stock DSP, VST3 state/preset and
  latency compensation, offline/live render consistency.
- D6: MIDI and PCM capture, monitoring, punch/overdub, freeze/bounce/stems and
  crash-safe project recovery. No claims of real-time fidelity until hardware
  tests.

Sources:
- https://github.com/Ardour/ardour/blob/master/libs/ardour/ardour/region.h
- https://github.com/Ardour/ardour/blob/master/libs/ardour/session_process.cc
- https://github.com/Ardour/ardour/blob/master/libs/ardour/route.cc
- https://github.com/LMMS/lmms/blob/master/src/core/AudioEngine.cpp
- https://github.com/LMMS/lmms/blob/master/src/core/PatternStore.cpp
- https://github.com/LMMS/lmms/blob/master/src/gui/editors/PianoRoll.cpp
- https://github.com/LMMS/lmms/blob/master/src/core/AutomationClip.cpp
