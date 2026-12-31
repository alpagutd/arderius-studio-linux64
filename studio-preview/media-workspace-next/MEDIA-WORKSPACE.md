# Arderius Media Workspace 0.03 (isolated source candidate)

The three product roles now share one editor shell, as Office's Word,
Spreadsheet and DTP workspaces do. The source derives from Media Kit 0.02 and
the latest palette/FileIO baseline; existing products are not replaced.

## Workspace

- Audio / DAW: audio timeline, routing, clip gain/pan/fade, trim/split, WAV
  export. MIDI bus lane reflects song note-part timing.
- Video Maker: same timeline, video preview and AVI export. Audio clips and
  MIDI are mixed directly into the exported AVI.
- MIDI / Piano: 16-channel arrangement, piano-roll and velocity, time, loop,
  quantize, undo/redo and note-only SMF0 import/export; WAV export here renders
  only the editable MIDI arrangement, not the whole session.
- Media Kit: shared project's audio/video clip references (a lightweight pool,
  currently lists clip references rather than deduplicated assets), source
  metadata/overview, frame preview, A/B range and non-destructive 2D source
  filter preview/export. Advanced standalone Media Kit 0.02 remains available.
  These filters act on source-range export, not on the clip in the project.

Use the top modes at any time; the shared playhead is converted between
48 kHz sample ticks and MIDI ticks at current fixed tempo. The MIDI mode's
loop is a silent sequencing clock, not a real-time audio engine. Visual
audio/video transport is silent too. Editing a MIDI part updates MIDI in the
shared mix without writing an intermediate PCM file. The integrated mixer
streams audio/video sources, computes a bounded per-block sine synth from
user-provided notes, and combines before output clipping. Synth note state is
cached until an edit. No bundled music, sample banks or runtime LLM.

## Single project

The new .arm format (ARDMED01) sequentially embeds the existing ARDTL01
audio/video timeline and ARDMID01 MIDI song. Serializers are reused in both
standalone and combined project wrappers. All four tabs' New/Open/Save work on
the same file; canceled or failed load/save preserves both models, writes are
staged and re-opened before commit. Existing .atl and .ams standalone formats
continue to pass tests. Direct import of old .atl/.ams into .arm is not exposed
in this first integrated GUI (MIDI SMF0 import is available). External media
paths remain references, not duplicated assets. The project retains MIDI and
audio/video edits; per-workspace history is independent, and Media Kit source
filter and inspection state is temporary. Changing tabs does not discard
the project. Tabs are not separate executable processes.

## Acceptance and platform

Run the script with --host-test for Linux regression. With the exact latest
canonical FileIO/palettes shared revision installed, close QEMU and run
--install; it builds and stages only media-work.kex, verifies the FAT image
readback, and saves a backup. If canonical FileIO differs or the native SDK
is unavailable, stop with a diagnostic without touching other products.
Open media-work.kex in KolibriOS, add a MIDI part and note, go to Audio for
WAV input, then Video for ARV, inspect via Media Kit, save/reopen .arm and
export mixed WAV and AVI. Native KolibriOS/QEMU is not verified here.

Host tests include original Office/DAW/Video/Media Kit regressions, actual
mock input across all four tabs, combined project save, corrupt input rejection,
round-trip of both models, direct MIDI+PCM mix and MIDI mute, source-file
preservation, and FFmpeg decode of mixed AVI. The existing format limits
stand: 48 kHz PCM16 mono/stereo input, ARV 160x90/10 fps, AVI output only,
constant-tempo note-only SMF0. No real-time native audio or MIDI control yet.

## Next development

1. Validate native. Real-time transport and platform device timing only
   after the native drivers and buffer sizes are verified.
2. Canonical typed asset registry, source adapter with variable dimensions
   and rational FPS, common playhead/rate conversion and parameter curves.
3. Shared per-clip 2D filter recipe as versioned project data, editable in
   one integrated optional Lua/visual panel, frame demand and bounded cache.
   Use native C for the per-pixel work, Lua only for authoring the graph.
4. One common command/action history boundary across modes, preserving
   standalone core model APIs; add a shared waveform cache and cancellation.
5. KolibriOS first, then Windows 7/Win32; FreeDOS excludes Video Maker.
   Keep optional modules explicit, no monolithic dynamic DLL dependency.

LLM-assisted development is disclosed; runtime works offline without LLM.
