# Common core — verified extraction gate

The established nine library families remain. Do not count overlapping
candidates as finished libraries. The concrete shared modules have the
following state in this branch:

| Boundary | Evidence / owner | Next gate |
|---|---|---|
| FileIO / FileBrowse | Exact shared-fileio and palettes source uses function 70 adapter and host backend; Office and Media tests pass | User's canonical shared/arderius-file is the only production copy; native Save/Open/Cancel, read-only/full drive and recovery checks in all products including IDE and Media Kit |
| Geometry, viewport, raster, render/history | Existing Office/media portable modules; unchanged in candidate | Native second consumer and no duplicated production implementation |
| TimeView | New integer-based zoom/scroll/pixel/snap library used by MIDI arranger, Piano Roll and existing Audio and Video views; host tests pass | Native GUI and long-session edge cases; keep music ticks, samples and frames explicit |
| MIDI note/SMF + synth | Product-neutral media library on shared sequential ArFile streams; WAV playable in existing 48 kHz audio source adapter | Import/export interoperability, SMF1 and controller/tempo events, then native backend |
| Song/part | DAW-owned project model; shared history and FileIO, validated .ams serializer | Event-list/drum workspace share same model; cross-domain project sync not yet |
| UI dialog/commands | Common browser and filename resolution; actual buttons exercised by new host tests | Extract a product-neutral modal keyboard/mouse/draw adapter and command registry one consumer at a time |

### Design principles

1. Product code supplies schemas and tool lists; the core supplies stable,
   testable primitives. An IDE form, Office figure, MIDI part and video clip
   can use common selection/resize/history functions without a single large
   schema or a generic megaclass.
2. Use declarative workspace profiles for contextual horizontal palettes,
   vertical inspectors and menu commands; current Office workspaces are
   useful test consumers. A command can be invoked by menu, toolbar,
   keyboard, a validated Wizard plan, or optional Lua with the same
   validation; long exports become cancellable jobs later.
3. Share an action envelope (command ID, selected stable IDs, argument
   validation, history boundary, capability gate). Clipboard contents
   are typed and versioned, never interpreted as executable commands.
4. Preview transformations before commit. File operations return explicit
   success, cancellation and failure; a cancelled/failed save must not
   discard the current project. Project serializers and native platform
   backend remain separate.
5. Keep transport clock and event delivery out of UI; keep SQL, Lua, I/O,
   memory allocation and planning out of real-time callbacks. New silent
   MIDI clock is a host-testable prototype, not a measured native engine.
6. Stay lightweight: source modules/static linkable units first, lazy
   assets/caches, don't force every application to load every library.
   Native ABI stable only after KolibriOS/Win32 cross-validation.

Current DAW expansion is an isolated candidate because native integration
and the newest IDE/Office source are still being tested. Never overwrite
the original installed Studio apps or the central file subsystem.

### Media Kit 0.02 checkpoint
The new analysis.c code is called by both Audio/Video workspace meter and
Media Kit's waveform. framefx.c provides the native 2D filter chain applied
to single frames and the shared AVI export path. kit.c joins the same stream,
timeline, MIDI and render primitives into standalone operations. The new
inspector and host terminal commands are not separate codec implementations.
See MEDIA-KIT-README.md for the next portable/native integration boundaries.

### Unified Media Workspace 0.03 checkpoint
See MEDIA-WORKSPACE.md. The audio/video timeline and editable MIDI song are
serialized to a single .arm stream with one staged validation/commit. The
Audio, Video, MIDI/Piano, and Media Kit tabs share the session, clip references,
sample clock mapping, and render/mix engine. In-process block synth uses
the same oscillator as standalone MIDI export; no intermediate WAV file.
The two independent undo histories and temporary source filter recipes are
not claimed to be one universal history/filter project format yet.
