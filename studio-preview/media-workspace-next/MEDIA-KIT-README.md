# Arderius Media Kit 0.02 — common media source candidate

This is a private development snapshot derived from the latest palette/FileIO
revision and isolated DAW MIDI arranger. It is not a public or native-verified release.

## Actual shared modules

- The sole media source/stream reader, mixer, timeline and WAV/AVI exporter
  are the existing portable media.c/timeline.c. The new inspector and cutting
  tool use these directly. FileIO and browser are the exact Studio canonical
  revision. DAW and Video both use the new bounded waveform/PCM meters.
- analysis.c: bounded overview bins, stereo block peak/full-scale counters,
  exact streamed RMS and peak scan on demand. No retained PCM file in RAM.
- framefx.c: validated fixed-size recipe (16 operations), BGR24 gray,
  brightness, contrast, invert, horizontal flip. Same filter function
  for Media Kit preview and the shared AVI renderer. No Lua in pixel loop.
  It is deliberately independent of a GUI and a project format.
- kit.c: content-based identification of supported PCM WAV, ARV, SMF0;
  range export through the timeline/mix/frame API and note-only MIDI render
  via the same synth function as the DAW. No music bundled.
- DAW owns song/parts/MIDI editing; Video Maker owns editable clip ordering,
  future filter/parameter graph and script panel; Media Kit owns its inspector
  and utilities. Media Kit is a standalone program as well as a library source
  boundary, not a process that each application must launch.

## Try it

On KolibriOS: open media-next.kex. Open WAV/ARV/MID. Inspect the waveform,
ARV frame or MIDI note metadata. Click the bar and Mark A/Mark B to set an
end-exclusive range (ARV snaps to frame boundaries). All resets selection.
Gray/Bright+/Contrast/Invert/Flip X compose in order; Undo FX removes the
last operation, Clear FX resets. Export writes a new stereo WAV or AVI;
note-only MIDI renders mono WAV at 48 kHz using the existing simple oscillator.
Original files are untouched and output collision is rejected. Native device
playback is not implemented. AVI files are output only; external WAV other than
48 kHz PCM16 mono/stereo and generic video codecs are not yet supported in
this branch; ARV is fixed 160x90/10 fps. The panel does not claim real-time FPS.
The WAV overview is approximate; host CLI "scan" provides exact full-stream
statistics. MIDI is SMF0 single initial tempo, no CC/program-change import.

Host CLI (built by build-host.sh): ardmedia info FILE, scan WAV, cut INPUT
OUTPUT FROM TO, gray INPUT.arv OUTPUT.avi FROM TO, midi-wav INPUT OUTPUT.
Tick unit 1/48000 second, frame aligned for ARV. Real audio processing on
user-supplied notes only; no music assets bundled.

## Next integration gates

1. Verify independently on native KolibriOS; shared FileIO uses deployed
   source only after exact checks. Build includes integration DAW/Video
   candidates but installs only media-next.kex. Do not replace other apps.
2. Factor codecs into typed source adapters with explicit sample format,
   frame dimensions/stride/rational rate and checked random frame requests.
   ARV v1/WAV paths are kept compatible; generic frame server should not
   inherit 160x90 or 10 fps. Reusable bounded frame cache, export cancel.
3. Move ordered per-clip frame recipe into Video Maker project/versioned
   actions and expose same validated API to embedded Lua panel (not a separate
   script editor app). Preview and export use the same graph; unsupported Lua
   cannot arbitrarily mutate saved projects, no Lua inside per-pixel processing.
   2D only: layers, alpha and existing geometry/raster, keyframes; no 3D.
4. Shared automation curves, timing conversions, DSP effects and block
   processing to serve DAW and video; native audio/MIDI I/O separately measured.
   SQL/Lua/file I/O stay outside native real-time callbacks.
5. Move reusable source into canonical static/source libraries after two
   real native consumers pass; no forced loading or copying of all modules.
   KolibriOS first, Win32 next; FreeDOS excludes video.

LLM-assisted development is disclosed; no runtime LLM dependency.
