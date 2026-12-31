# Arderius DAW — MIDI Arranger candidate 0.01

Based on the actual 31 December 2026 latest shared-fileio/Office palettes
delivery (arderius-studio-ide-palettes.sh). This isolated candidate does
not roll back that revision or replace any installed DAW binary.

## New functionality

- Default MIDI arrangement with 16 channels, nine visible rows and
  vertical track browsing; bar ruler, zoom, scroll, mute/solo.
- Select a location and Add part (one bar). Move and resize parts by
  dragging or buttons; copy and delete, and grouped undo/redo.
- Double-click a part (or Piano button) for Piano Roll: add/select notes,
  drag to move/resize, arrow-key pitch/time adjustment, velocity and note
  length, quantize, delete, and velocity display.
- Tempo, loop, silent transport based on integer tick conversion.
- Editable .ams project retains channel, part, note, tempo and routing.
  Note-only format-0 MIDI import/export, one initial tempo, no controller
  or program change support yet; unsupported files are rejected.
- Offline original simple sine synthesis to 48 kHz mono WAV, compatible
  with the existing Audio montage. User supplies notes; no copyrighted
  music, bank or sample data in package.
- Audio button switches to the prior audio montage and MIDI button
  returns, preserving both workspaces in memory. They are separate
  project models for now, not a synchronized audio+MIDI arrangement.
- All file dialogs use the same existing picker and canonical FileIO;
  .ams uses staged save plus reopen verification. MIDI writes precompute
  chunk lengths to keep the common writer sequential. Existing output
  files are protected; project replacement requires explicit approval
  for an unbound filename and creates recovery backups.

## Shared core maturity

New portable core/timeview.c/h maps timeline origin, zoom, pixel↔position,
snap and reveal with checked 64-bit integer arithmetic. Both the existing
audio/video timeline UI and the new MIDI editors use it in host tests.
The canonical shared FileIO/FileBrowse sources are byte-identical to the
latest palettes revision; no new duplicate production source is installed.
History/geometry/raster and audio/video stream code are reused rather than
rewritten. Musical song/part/note schema is domain-specific. Application
UI and timebase units remain distinct. Media Kit synth/MIDI core is
reusable without linking visual DAW.

Next shared extraction order: generic file-dialog widget (existing model
already common; rendering/dispatch still needs wider extraction), markup/
toolbar and inspector command registry, selection/grid and clipboard
commands, typed timeline/event/parameter lanes, playback scheduler after
native capability tests. Keep SQL/Lua out of realtime callbacks; no
runtime LLM or monolithic DLL. Two real consumers plus host and KolibriOS
native regression before marking a module stable.

## Validation

Linux host regression runs the upstream Office and FileIO suite, actual
mock Audio/Video UI actions and new song/DAW UI tests. Native GCC/QEMU
execution and real audio/MIDI device access remain unverified. Play is a
silent transport; audio synthesis is offline export. Next: event list,
drum grid, tempo map, CC/program/pitch controllers, integrated playback,
SoundFont, audio/MIDI synchronized projects. No claim of full Cubase
compatibility, stable ABI or real-time performance.

## Install

Use the self-extracting candidate script with --host-test or --install.
For native build, the current project must have the latest shared-fileio
/ palettes revision installed with matching canonical FileIO sources.
The installer writes only daw-midi.kex into a staged share.img copy
and preserves original image backup. No IDE, Office, Video, Media Kit
or existing daw.kex source/binary is modified. Native installation must
be performed with QEMU shut down. Private development until stable.
