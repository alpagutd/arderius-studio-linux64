# Optional Magiblot Turbo Vision frontend (Linux64)
   
Arderius has one set of C engines and two independent interface targets.
The existing X11 default is unchanged; terminal users build a separate
executable instead of pulling C++ or ncurses into the existing binaries.
   
```sh
# Debian/Ubuntu: build-essential cmake git curl pkg-config libncurses-dev
# Arch-family: base-devel cmake git curl ncurses
bash platform/linux64/tvision-build.sh --test
build/linux64/arderius-ide-tui path/to/main.lua
# Or open the same SQLite project as the X11 IDE:
build/linux64/arderius-ide-tui path/to/project.db
```
   
The Tvision build alone creates the existing Lua/verification helpers and
IDE assets without requiring X11 or Cairo headers. It does not build the X11
RAD library; generated graphical programs still need that runtime and X11.
The build uses actual Magiblot Tvision, pinned to
`a098e9a7b97254bb9f7a36f7b2b4e697561ba27a` (2026-12-25).
The optional first build fetches that commit, not a moving branch.
For a pre-provisioned clean checkout set `ARDERIUS_TVISION_SOURCE`.
Use `--test-core` for editor/host integration tests without Tvision SDK.
   
## Measured terminal executable sizes

The Linux64 development preview
[`35137e9`](https://github.com/alpagutd/arderius-studio-linux64/commit/35137e9a5603bdf97f00c7b54683bd91dc06dcab)
was actually built on GitHub Actions:
IDE **531.3 KiB**, Office **675.2 KiB**, and DAW **623.1 KiB** after stripping.
All three TUI executables total **1,829.6 KiB**; the separate PDF/DRM preview
helper is **26.2 KiB**. Turbo Vision is statically linked. These are executable
file sizes, not total installed size or RAM usage. See the
[exact bytes and CI measurement](README.md#measured-binary-footprint).

## Initial IDE workspace
- Native Turbo Vision menus, status line, keyboard and path dialogs,
  resize-aware source/debug split, mouse positioning and breakpoint gutter.
- Shared C editor, dynamic buffer, undo/redo, file transactions and backups;
  dirty-document guard, file switching only when stopped.
- C/Pascal/Lua compiler and isolated runner, GDB and Lua breakpoint engine,
  step/next/finish, watches, stack, trace, native memory/register/thread views.
- Shared runtime checks, coverage, profiles, benchmark, TSV regression runner,
  local exportable debug report. Availability follows installed toolchains.
- F2 Save, F3 Open, F4 Project Explorer, F5 breakpoint, F6 cycle panel, F7 Step Into, F8 Step Over,
  F9 Debug/Continue, F10 menu, Ctrl-Tab source/panel, Alt-X exit.
- Source and diagnostics remain local. No AI or network service in the IDE.
   
## Phase 2: Project Explorer and SQLite projects
- Project menu: new/open/save/save as/close, register source, select main, remove reference.
- F4 opens the Project Explorer pane; use arrows and Enter, or double-click a row.
  Ctrl-F4 saves the project; F2 still saves only source. The project database stores
  source references, so no source contents are copied or deleted by project actions.
- Mixed Pascal, C and Lua files; Build, Run, Debug and Verify target the chosen main
  while a different file can remain open in the editor.
- On a breakpoint stop the debugger navigates into another registered source when
  needed (read-only until the process ends). Watches and breakpoints persist.
- Source and project unsaved guards are separate. Loaded X11 RAD forms and events
  are retained unchanged in the same SQLite schema and save transaction.
- Relative source references prefer the project directory, then the legacy working
  directory when present. Saved references are resolved to absolute paths to keep
  their meaning on Save As. Missing files remain registered.
- One editable source buffer; switching source prompts for unsaved text and resets
  that buffer's undo history.

## Boundaries
This is a terminal debugger and source-project workbench, not full X11 feature
parity. Visual RAD editing, syntax palette, clipboard, advanced editor assistance,
DAW and Video terminal workspaces remain separate future phases. The terminal displays UTF-8 with Tvision and
keeps cursor movement/deletion on code-point boundaries; full grapheme-aware
editing, tab alignment and clipboard support are not yet implemented.
The existing language-specific debugger limits still apply.
Linux-console GPM integration is off for the first build; terminal emulator
mouse support does not require it.
   
Tests: the core test runs real Lua and C programs; the terminal test drives the
actual Tvision executable through a PTY with X11/Wayland removed. These are
additional tests, not replacements for the existing X11 acceptance workflow.
No bundled Turbo Vision library or release binary is published by this commit.


## Phase 3: Word Processor
```sh
bash platform/linux64/tvision-office-build.sh --test
build/linux64/arderius-office-tui document.arp
```
This separate executable uses the existing Office PageDoc, ARP files, history
deltas, rich-text runs and PDF renderer. The Document menu and native Tvision
dialogs support new/open/save/save as with unsaved guards and backups.
Select with Shift+arrow or Ctrl+A, then apply bold/italic/underline, font family,
point size, alignment or clear formatting. F8 / Page > Paper Size selects
A3, A4, A5, A6, Letter, Legal or Custom (100–1000 mm per side, 0.1 mm
precision). Page > Portrait/Landscape sets orientation. Word also has margins.
The physical page size is written to the shared ARP document and all exported
PDF pages. New non-default papers use ARDPG09; old A4 documents still load.
DTP uses one paper setup for the entire document, and rejects a smaller page
when existing object rectangles do not fit. The report/catalog wizard still
requires its original A4 landscape template. Ctrl+F9 exports through the existing PDF engine. F9 opens live console preview.
Pango/Cairo are optional dynamically loaded runtime libraries; rich PDF requires
them, but the terminal editor itself has no graphical link dependency.
The terminal uses fixed-width screen cells, so stored typeface/size and precise
print layout are displayed in PDF, not simulated in the terminal. This first
workspace does not yet support clipboard, on-screen proportional glyph layout,
spelling dialog or DOCX/ODT import. Opening a DTP file switches to the DTP workspace.

## Phase 4: Spreadsheet (same Office executable)

```sh
bash platform/linux64/tvision-office-build.sh --test
build/linux64/arderius-office-tui --sheet
build/linux64/arderius-office-tui budget.arp
```

File > New Spreadsheet / New Word Document selects a workspace; opening
an ARP detects its document mode and switches views. Saving, history, dirty
guards and PDF remain shared. Only one document model is active at a time.

- Type to replace a cell, F4 to edit existing text/formula. Enter or Tab
  commits, Escape cancels. Arrows, Shift+arrows, mouse and Ctrl+G navigate and
  select; scrolling uses the existing sparse million-row worksheet, not a
  full allocated grid. The formula bar shows input, cells show calculated values.
- Sheet menu: copy/cut/paste, clear, fill down/right, CSV import/export.
  Range commands share the X11 formula translation and atomic cell history.
  CSV opens a new, unsaved worksheet rather than overwriting the source CSV.
- Data menu: open/create/close SQLite, F6 execute one statement, F7 import a
  complete query result, F8 build a grouped/cross-tab Pivot. Choose an empty
  target range; both X11 and terminal use one protected import implementation.
  SQL/Pivot preview size follows the existing shared bounded query workbench;
  incomplete or truncated results are rejected rather than silently imported.
- Mathematical, statistical and matrix functions use the existing sheet engine.
  Small calculations run internally; advanced matrices lazily load system
  LAPACK. Without it, advanced matrix functions return #N/A; basic formulas work.
  SQLite is likewise loaded only when requested.
- F2 saves ARP with numbered backups; Ctrl+F9 exports PDF; F9 opens live console preview. No graphical library is
  linked directly into the terminal executable. Rich print libraries are optional.
- Internal spreadsheet clipboard is per active document. Multiple worksheets,
  rich cell styles and graphical charts are not yet exposed by the Spreadsheet view.

Acceptance tests verify the same ARP model, sparse cells and translations,
real SQLite SELECT/Pivot, non-overwrite and undo, optional LAPACK, and real PTY
formula entry, range copy/paste, database import, PDF and workspace switch.


## Phase 5: Direct Linux console print preview

The optional preview helper shares the Office PDF output pipeline. It rasterizes
only the selected PDF page with Poppler and fits it to the active display.
There is no X11 or Wayland requirement for the direct console presenter.

- F9 previews the current in-memory document without saving it; Ctrl+F9 exports
  a permanent PDF. The temporary PDF is private and removed when the helper exits.
- On a physical active Linux virtual terminal, the helper uses the kernel's DRM/KMS
  driver and a dumb scanout buffer, not vendor-specific graphics code.
  Use N/P (or Page Down/Page Up) to browse pages, +/− for 25–400% zoom
  relative to the fitted page, F to fit page, W to fit width, arrow keys to pan,
  and Esc or Q to return. The raster is bounded to 4096 pixels on its long edge.
  The terminal editor itself remains a fixed-cell view.
- Ordinary terminal emulators, SSH PTYs, inactive consoles and unavailable DRM
  devices are rejected without modifying the document. The initial KMS backend
  supports an active single-connector display only. It does not change the
  system's display resolution or install a GPU driver.
- Build with `libdrm-dev` (Debian/Ubuntu) or `libdrm` (Arch); Poppler command
  line utilities (`poppler-utils` or `poppler`) are required for rasterization.
  Pango/Cairo runtime libraries are required for rich PDF output. If the DRM
  SDK is missing, the build still provides the PDF page-count/raster helper,
  but not physical-console presentation. No root execution is requested.
- The presenter saves the console state and attempts to restore it on normal
  exit, VT switches and handled signals. Forced termination, driver failure
  and hardware-specific modesetting/permissions remain hardware test cases.

`bash platform/linux64/tvision-office-build.sh --test-core` exercises real
multipage DTP PDF rendering through Poppler and the scanout pixel conversion
without a graphics device. Physical DRM/VT switching still needs an actual
console acceptance test. This phase provides the common preview engine for all three terminal Office workspaces.


## Phase 6: DTP layout workspace

`build/linux64/arderius-office-tui --dtp` or File > New DTP Document opens a
blank page; opening an existing ARP selects its Word, Sheet or DTP mode.
The terminal uses the canonical page geometry and object IDs, not a separate
document format. The canvas is a **cell-based wireframe**, with rulers, guides,
object bounds, text lines, table values and image/chart labels. Real font
shapes, vector and raster image output remain in the common PDF engine.

- Tab / Shift+Tab selects objects; click an object or its list entry.
- Arrows move, Shift+arrows resize in 8 logical units. Mouse dragging moves
  selected frames; Shift-drag or the lower-right corner resizes. Geometry
  dialog sets exact coordinates, dimensions, rotation and flip.
- Ctrl+T inserts a text frame; F4 enters the shared rich story editor and
  F4/Esc returns to layout. The Layout menu inserts additional frame types,
  imports BMP and optionally PNG/JPEG, binds the shared sparse worksheet,
  edits cell formulas and links text frames by ID across pages.
- F5 inserts a page; Page Up/Down navigates; page and object ID dialogs provide
  direct navigation. The object list represents actual back-to-front order,
  and Move Forward/Backward changes that order. It is not yet a named layer
  collection with per-layer locking and master pages.
- F2 saves and Ctrl+F9 exports PDF; F9 uses the shared physical-console
  preview. Existing ARP files and images remain interchangeable with X11.
- Text, data and transform edits use shared delta history. Structural changes
  (add/delete/link/reorder/page and binding/color) clear the existing undo
  history, consistent with the shared DTP engine's current history contract.

This is the initial terminal designer, not full desktop DTP parity. It has
no proportional live canvas, named layers or master pages yet. The first
TUI Video Maker will have a disabled video-preview rectangle rather than
live preview; that media workspace is not part of this Office revision.

## DAW: mixed Arrangement (phase 1)

```sh
bash platform/linux64/tvision-daw-build.sh --test
build/linux64/arderius-daw-tui path/to/session.arm
```

- One ordered list of the existing 8 audio/media and 16 MIDI slots, with permanent
  IDs independent of display order. Asset positions, note routing, mute and solo
  are unaffected by moving a row.
- Up/Down selects; Ctrl+Up/Down or dragging a track name moves it. F6 renames;
  Ctrl+Z/Y restores a track-layout change. Left/Right scrolls, View changes zoom.
- F2 saves the shared session, F3 opens it. Save uses the existing checked file
  transaction; unsaved edits prompt before replacing or closing a project.
- ARDMED02 adds track order and names to the shared ARM session. ARDMED01 is
  read with default interleaved order and names. Older readers cannot open v2;
  standalone ATL/AMS files retain their original formats and do not store layout.
- X11 preserves the layout through ARM save/open but still paints its original
  separate lanes. Terminal arrangement is the first view of the mixed order.
- Track creation/removal beyond the existing slots and live
  playback are follow-up stages. Video is a placeholder without
  frame preview. No X11 or graphical runtime dependency is introduced.

## DAW phase 2: MIDI parts and Piano Roll

- Arrangement now uses musical ticks for its ruler; audio clips are projected
  into the same musical ruler without changing their sample positions.
- Up/Down selects tracks; Left/Right moves the musical cursor. Insert creates
  a one-bar MIDI part where it fits, Tab selects the next part, Ctrl+Left/Right
  moves a part and Shift+Left/Right resizes it. Part menu duplicates/deletes.
- F4, Enter or double-click on a MIDI part opens Piano Roll. Esc or F4 returns.
  All 128 pitches are accessible by scrolling; PgUp/PgDn moves an octave.
  Arrow keys navigate, Insert/Space adds notes, Delete removes, Ctrl+arrows moves
  notes, Shift+Left/Right changes duration, +/- adjusts velocity. The Note menu
  offers grid 1/4, 1/8, 1/16 and 1/32 plus quantize. Mouse double-click toggles.
- Shared MIDI engine rejects overlaps on the same pitch and invalid bounds.
  One chronological journal covers timeline/track edits and MIDI changes;
  undo/redo swaps retained snapshots without allocating during restoration.
- The same versioned ARM session retains the edited notes and existing audio.
  Time signature is 4/4 in this ruler; tempo/time-signature editing,
  live playback and recording are not part of this phase.

## DAW phase 3: Audio Editor and VST3 discovery

- Select an Audio track and use Insert or Audio > Import WAV. The shared
  native PCM reader accepts 48 kHz 16-bit mono/stereo WAV; other formats
  require conversion. Tab selects a clip, F4/Enter/double-click opens Audio Editor.
- The source waveform is a bounded sampled preview, not an exact peak scan.
  Zoom and seek reuse its cache until geometry or source range changes.
- Left/Right seeks, Shift+arrows moves in single samples, I/O marks a range,
  T trims, S splits, +/- adjusts gain, F/G set fades, Ctrl+Left/Right moves
  a clip by 100 ms; Audio > Clip Controls edits gain/pan/fades numerically.
  All changes are non-destructive and use the same session journal.
- Audio > Find VST3 Plug-ins discovers native ELF64 modules in Steinberg's
  Linux directories and optional chosen directory. It deduplicates paths
  and avoids symlink cycles. It does not load code in the DAW.
- Optional official MIT VST3 SDK 3.8+ factory inspector:
  ```sh
  ARDERIUS_VST3_SDK=/path/to/vst3sdk bash platform/linux64/vst3-build.sh
  timeout 15s build/linux64/arderius-vst3-probe /path/to/Plugin.vst3/Contents/x86_64-linux/Plugin.so
  ```
  A candidate is not a validated plug-in. Inspect only trusted installed
  modules; the probe process executes native third-party code. SDK and
  plugin are not required for ordinary editing. DSP processing/instruments,
  parameter UI, automation and state persistence remain to be implemented
  and verified with native effects in phase 6 below.

## DAW phase 4: shared mixer

- F7 opens the Mixer; Esc/F4 returns to Arrangement. Audio and MIDI strips
  follow the common track order; AUX RETURN and MASTER stay visible at the
  right (or at the bottom of a narrow terminal). Channel type, mute/solo,
  gain, pan and send use explicit text as well as color.
- Left/Right selects; Up/Down changes gain by 5%, Shift by 1%. Enter opens
  numeric controls. M/S toggles mute/solo, [/] adjusts pan, J/K adjusts send,
  Ctrl+Left/Right reorders tracks, Home/End selects first track/master.
  Mouse dragging adjusts faders; undo/redo covers mixer edits.
- F8 measures one real 1024-frame PCM block at the arrangement cursor.
  Separate L/R meters are post-fader with dBFS values and clip indicators.
  This is an offline measurement, not animated live playback.
- Shared C engine mixes Audio and MIDI into one stereo output, including a
  global solo group, post-fader send, clean auxiliary return and master gain/pan.
  Mixer > Export Mix WAV renders that same engine; X11 session output shares it.
  A native pre-fader processing callback is available for future plug-in
  hosting; see phase 6 for stereo VST3 effects. Instruments remain pending.
- ARM now writes ARDMED03 with mixer controls. v1/v2 sessions open with unity
  faders, centered pan and zero send; older applications cannot read v3.
  Standalone ATL/AMS do not store this layout/mixer. X11's existing separate
  lane UI preserves the shared controls but does not expose this mixer.
- The regression checks real PCM samples, MIDI/audio solo, bus processing,
  migration, and terminal screen contents at 80x25 and 132x43 (pyte is a
  test-only dependency). Live sound-device playback is introduced in phase 5.

## DAW phase 5: ALSA playback and measured queue latency

- F5 (Transport > Play / Stop) starts asynchronous playback from the
  arrangement cursor; pressing again requests stop. Transport > Audio Device
  configures the ALSA name and requested buffer time (10–500 ms, default 40).
  Optional overrides: `ARDERIUS_AUDIO_DEVICE` and
  `ARDERIUS_AUDIO_LATENCY_MS`. No graphical runtime or JACK server required.
- `libasound.so.2` is loaded only on playback. Missing library or an unusable
  PCM device produces an error in the terminal rather than terminating the
  editor. The worker owns an independent project snapshot and source handles.
  The renderer is shared with WAV export; gain, pan, send and mute/solo
  changes are copied to the worker each block. Arrangement/note edits apply
  when playback restarts. No recording or loop playback yet; see phase 6 for VST3.
- The transport displays elapsed/estimated audible position, measured ALSA
  queue delay (or unknown), negotiated buffer time and XRUN count. These are
  not a physical round-trip latency measurement. The mixer shows measured
  post-fader peaks of submitted PCM blocks while playing; stopped meters
  return to idle and F8 still gives a one-block snapshot. Audio is rendered
  and queued by the worker, not inside a hard realtime callback.
- The test opens the real ALSA file PCM with its null slave and compares every
  frame to the shared renderer, checks missing-device handling and stop, and
  drives F5 through a real terminal. Physical soundcard, JACK and X11 transport
  integration need separate verification. The X11 application's shared mix
  and offline benchmark remain unchanged.

## DAW phase 6: native VST3 effect inserts

- Optional MIT SDK interface-only build (not a mandatory DAW dependency):
  ```sh
  ARDERIUS_VST3_SDK=/path/to/vst3sdk bash platform/linux64/vst3-build.sh --test
  ```
  The adjacent `arderius-vst3-worker` executable is launched only for selected,
  enabled effects. CI uses the official pluginterfaces revision
  `4f547e8e102b47de4a8b8aaf343c73b700786372` with its MIT license.
- Select an Audio/MIDI channel, AUX RETURN or MASTER in the Mixer.
  Inserts > Add VST3 Effect selects an installed candidate or a native
  module path. Optional class ID selects a class in a multi-class module.
  The Inserts menu lists the chain in signal order, moves/removes entries,
  toggles host bypass, and edits normalized parameters (0–1, stepped values
  are quantized). FX counts appear on the mixer strips.
- True SDK processing: initialize component and optional edit controller,
  activate stereo buses, setup 48 kHz float processing, send parameter
  queues, render stereo PCM. Each enabled insert has its own process;
  a crash, timeout or invalid result bypasses that insert for playback.
  WAV export fails transactionally rather than silently exporting a
  degraded mix. Worker isolation is **not a security sandbox**: only use
  trusted native plug-ins. Missing SDK/helper does not disable DAW editing.
- Rack configuration saves separately as `.avr` (Inserts > Save/Load Rack),
  retaining channel assignments, order, bypass, parameter overrides and
  class IDs. Loading does not execute native code until playback/measure
  or export; the user is warned. Project changes prompt for unsaved rack
  settings. Rack edits take effect on the next playback/export. ARM project
  format stays at v3; automatic project-linked rack recall is future work.
- Current host scope: one stereo input/output, float32, generic text
  parameter controls. Multiple audio buses, VST3 instruments, MIDI events
  to plug-ins, plug-in GUI, automation, opaque state/presets, plug-in delay
  compensation, tails, and JACK are not implemented. Nonzero reported
  plug-in latency is visible but uncompensated. F8 and export initialize
  fresh instances, without pre-roll.
- Tests compile an original native VST3 gain fixture against official
  headers, verify parameter queues and sample values through chained
  effects, bypass, rack roundtrip, crash/timeout isolation, fail-closed
  export and actual ALSA file PCM. Terminal CI tests rack loading and
  verifies the audible-path PCM samples; physical device and a broad
  third-party compatibility matrix still require testing.
