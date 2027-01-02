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

## D2.1: variable tempo map
- Sparse, ordered tempo changes at project ticks; exact accumulated musical time
  across segments drives the same sample conversion, MIDI synth, WAV export,
  session playback worker and silent X11 preview. Existing 4/4 meter retained.
- The X11 BPM buttons change the tempo at the playhead; the right dock and
  Tvision transport menu expose tempo adjustment/removal (tick 0 sets initial BPM).
  Changes are undoable; Tvision edits require stopping playback first.
- Old ARDMID01 songs load unchanged. Songs with tempo points use ARDMID02 inside
  the existing .arm wrapper, with strict point order/range/count validation.
  Format 0 MIDI round-trips tempo meta-events; SMF1, CC, program, bend and meter
  changes remain D2 follow-up, not claimed as implemented.

## D2.2: time signatures
- Sparse time-signature events preserve numerator, denominator exponent and
  both MIDI metronome metadata bytes. A mid-bar imported change starts a new
  measure; the preceding partial measure is counted once. Beat subdivisions
  must be exact at the project's PPQN (denominators 1 through 32).
- Both interfaces show active meter and bar/beat; the arrangement rulers,
  new part length and bar navigation/snap use the shared meter calculation.
  Palette Next meter cycles common metres at the current bar start, with
  remove and undo. Tvision additionally has explicit N/D input.
- ARDMID03 stores meter points and any tempo points within the same .arm
  wrapper, preserving v1/v2 compatibility. SMF0 notes/tempo/signature
  events round-trip; time signatures do not alter sample timing.
- SMF1 and general MIDI CC/program/pitch-bend remain subsequent work.

## D2.3: Standard MIDI File format 1
- Import format 0 and synchronous format 1 with bounded track parsing, fresh
  running status and note pairing per track; merge unambiguous notes by
  MIDI channel. Conflicting conductor metadata, ambiguous overlapping
  pitches and unsupported performance events reject transactionally.
- Format 1 export uses one tempo/signature conductor track and one note track
  per active channel. SMF0 remains a compatibility export. Original arbitrary
  track divisions/names are not reconstructed; 16-channel model remains intact.
- X11 MIDI out defaults to SMF1; explicit SMF0 in MIDI menu. Tvision File menu
  imports/exports both. Export reflects current audible channels; import
  replaces MIDI arrangement with Undo, retaining audio/video tracks.
- General CC/program/pitch-bend and format 2 remain unsupported until the
  next event-model milestone; no silent loss of performance events.

## D2.4: MIDI channel control events
- Ordered CC, Program Change and 14-bit Pitch Bend are channel/tick events
  in the song model, SMF0/1, and backward-compatible ARDMID04. Same-tick
  controller order is retained. Control-only MIDI channels are exported.
- X11 CC dialog and Tvision Track menu allow CC/PC/BEND entry or deletion
  at the selected channel and cursor, with one undo transaction.
- The built-in sine synth now renders CC7 volume, CC10 pan, CC11 expression
  and pitch bend (+/- 2 semitones) through prepared sample-timed state.
  Offline/PCM mixing share this calculation, including phase across blocks.
- Program change, other CC (including sustain), and bank select retain MIDI
  data for external instruments; the internal synth does not yet implement
  GM patches, sustain or arbitrary controller mapping. MIDI hardware device
  output and recording remain later stages.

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

### D3.1 — Step Editor / Drum Grid candidate

Both frontends edit the selected part's original MIDI notes via the common C engine, not a second pattern file. The default grid is 16 evenly divided cells across the selected part (one bar for a normal newly inserted part); uneven tick lengths are partitioned without gaps. An exact cell note toggles off; an overlapping freeform note is marked X and protected. Eight GM drum-note labels share the same table. They are MIDI labels only, not an integrated sampled drum kit. Every successful toggle is one Undo/Redo action and uses the existing project/MIDI export format. X11: Piano Roll toolbar Steps, click cells or arrows/Enter. Tvision: Note > Step Editor / Piano Roll, arrows and Space/Enter or mouse, +/- default velocity. The shared right tool palette switches context. Linked/independent patterns and richer step pages are later D3 work. Native CI is required before declaring acceptance.

### D3.2 — Linked vs independent pattern candidates

Every MIDI part now owns a reference to a single pattern allocation, which contains the original relative MIDI notes. Linked copies retain the same allocation and pattern ID; moving or routing an instance affects only that instance. Piano Roll, Step Editor, quantize, and Lua note changes affect all linked instances. An independent copy clones the note data; Make independent explicitly detaches an existing linked instance. Resize requires detaching first while multiple instances share the pattern so step divisions stay equal. History clones each unique pattern exactly once per snapshot and counts its memory once. Deleting the original part cannot delete a pattern that still has instances. ARDMID05 stores each unique pattern's notes once and references it by ID in subsequent parts. The reader still accepts ARDMID01–04 and the writer uses the older formats when the project contains only original independent patterns. MIDI export emits normal per-instance channel/tick events. X11 and Tvision offer shared Linked copy / Make independent commands and arrangement link indicators. There is no new dependency.

Lua macros can use midi.copy_part(id, channel, start, linked) and midi.make_independent(id), and midi.parts() reports pattern and instance counts.

### D3.3 — Piano Roll marked notes

Select notes switches the shared palette to non-destructive multi-mark mode: only existing notes are selected, not inserted or erased. X11 clicks mark/unmark and the toolbar controls marked quantize, swing, and velocity; Tvision uses Space or mouse, Q/W and +/- velocity, M to leave, C to clear. Selection is a sparse sorted index set, cleared when undo/redo restores a snapshot or a structural edit changes the note set. Quantize rounds to the current grid; swing advances odd subdivisions by 25% of one grid interval after nearest-grid rounding (62.5/37.5 swing). Lengths and unmarked notes remain unchanged; edits reject collisions and boundary violations atomically. Pitch and velocity marked actions use the existing batch transformation engine. Linked patterns retain shared semantics, and each successful edit creates one Undo entry. Original part/project format is unchanged.

### D4.1 — Common audible PCM transport

Linux64 native X11 now uses the same optional dynamically resolved ALSA PCM worker as Tvision; Audio/DAW, MIDI/Piano Roll, Video and Mixer can hear the combined session and switch between its playback views without starting a second worker. Media Kit, performance benchmark, file/modal operations, project reset and shutdown stop and join playback. The worker owns a cloned session, file handles, synth and PCM device; arrangement edits apply on restart, routing/mixer controls are copied per block. Tempo/history changes stop the worker to avoid a mismatched playhead. Playback status uses the worker's submitted samples minus negotiated delay where known, and renders measured master levels, buffer size and XRUNs. Device settings accept an ALSA PCM name and 10–500 ms requested latency, or environment defaults `ARDERIUS_AUDIO_DEVICE` and `ARDERIUS_AUDIO_LATENCY_MS`. No ALSA development headers, GTK/Qt or hardware timing claim.

A half-open sample range supports playback starting inside the range and exact loop wrap to the range beginning; X11 MIDI Loop uses the selected part or whole MIDI arrangement. Position accounts for queued samples across the loop boundary. Tvision's existing full-session playback uses the same worker; exposing its loop selector is a following step. Portable Kolibri/host-mock builds retain silent timeline previews.

The synth now computes phase directly from voice age and prepared bend segments. This removes block-size-dependent one-LSB deviations at zero crossings, so offline and actual PCM render byte-for-byte on the same platform. Tests exercise genuine ALSA file output versus an independent shared-render reference, exact loop repeats, range rejection, clean completion, missing device and stop, plus X11 real pointer transport acceptance.

### D4.2 — Shared loop planning and range-aware inserts

A portable session range planner resolves a selected MIDI part or audio/video clip by stable ID, whole session, MIDI arrangement, or custom A/B PCM sample range. Empty, reversed, out-of-session and stale-ID ranges reject without replacing the previous valid loop. The start cursor is clamped to the half-open range; the worker wraps at the exclusive end. Transport preferences stay UI-local and reset on successful project replacement, not in ARDMED files. X11 exposes loop commands in Transport and uses the selected MIDI part for the existing Loop button; both X11 timeline rulers mark loop bounds. Tvision Transport exposes selected asset, whole session, A/B at cursor, and loop off, with bracket marks and range in the arrangement title. The active editor's own cursor supplies the start. A/B requests in audio editor preserve sample coordinates; MIDI cursors use the tempo map. Tvision requires stopping playback before changing the loop; X11 stops the current worker before applying a new range.

The new range-aware insert API prepares a VST3 context once for the worker and keeps it alive across wraps, including effects with tails (no arbitrary reinitialization). Measured queue-adjusted repeat count and monotonic written-frame count are published; no claim of hardware latency verification. Native tests check repeated PCM through a retained insert callback, actual Tvision and X11 loops, plus the optional MIT VST3 test effect on CI. The pinned interface SDK is test-only, not a mandatory runtime dependency.

### D4.3 — Bounded render-ahead and PCM source cache

The playback pipeline now has a dedicated producer for disk reads, synth/mix and native insert IPC, and a PCM-only consumer. A fixed four-period ring (up to 16 KiB of stereo PCM plus per-block meter metadata) uses a two-block startup prefill; one consumer-local block holds the currently submitted audio. No file reads, mix/effect calls or per-block allocations happen in the PCM consumer. The producer owns its project snapshot and media handles, reads live routing controls at block boundaries, preserves the effect context over loop wraps, and publishes only fully filled slots. Condition variables wake both workers on stop/failure, and the outer playback worker joins the producer before freeing the insert context. File and plugin calls are still ordinary I/O, not a guarantee of hard real-time operation.

The producer optionally allocates a decoded PCM LRU page cache (4096 frames/page, at most two pages per audio source and a shared 256 KiB maximum, normally much less). Sequential reads and loop/seek revisits reuse pages; misses use the canonical FileIO path. No video placeholders are cached. If the cache allocation fails, the original reader still works. Per-playback stats distinguish device XRUNs from render starvation waits, queue capacity/current/peak, max render time, and cache bytes/hits/misses. X11 and Tvision show device delay, render queue, and starvation separately. The cache is only enabled for playback; offline and portable operations keep their existing behavior. Capture tests compare byte-exact PCM including loops, verify cache parity across page boundaries, backwards seek, and clean repeated stop/failure, and exercise the same real native UI transport. Additional render-ahead introduces bounded live-control latency; hardware round-trip latency is not yet measured.

### D5.1 — Common sample-accurate mixer automation

Sparse points use stable mixer strip ID, parameter (gain, pan, post-fader send), absolute 48 kHz sample and outgoing STEP or LINEAR interpolation. Gain is 0–200%, pan -100..100, send 0–100% for source strips only. Before the first point or with an empty lane, the manual mixer value applies; after the final point the value holds. The renderer evaluates each moving value from the absolute sample, with the fast constant-gain path for unautomated lanes. Automation is applied after the existing inserts, on source/aux/master faders and source sends, in playback and offline export. Limit 16,384 sparse points and seven days of sample positions; only actual points allocate memory. Undo/redo charges automation allocations and retains correct deep-snapshot ownership. ARDMED04 adds validated little-endian point records; ARDMED01–03 remain readable and projects without points still save as ARDMED03. Legacy standalone timeline save refuses to silently discard automation.

Native X11 Mixer cards have A buttons (including AUX and Master) and an exact-sample cursor; Tvision Mixer exposes Automation point and cursor menu commands, A/C keyboard commands, shows effective fader values and point counts. Both accept the same short commands: `G 100 L` (gain linear), `P -30 S` (pan step), `S 25 L` (send linear), `DEL G` (remove at cursor), `CLEAR G` (remove gain lane). Each valid edit is one undo; invalid edits leave the previous model intact. Automation edits require stopping playback because the render producer owns a snapshot. Manual controls still apply where automation has no active value. Tests cover unchanged samples across split rendering, gain/pan/send/master values, stable strip reorder, corrupted ARM04 isolation, real ALSA capture, and native X11/Tvision point entry/readback. No new dependencies or physical hardware timing claim.

### D5.2 — Lightweight stock tone filters and dynamics

Every stable audio/MIDI strip, AUX return and Master may enable a high-pass filter, low-pass filter and stereo-linked peak compressor before optional plugin inserts and faders. The tone filters are intentional one-pole filters (not a multiband parametric EQ); the compressor uses independent attack/release envelope smoothing and a bounded threshold and ratio. No external plugin is required. The renderer prepares coefficients and fixed-size per-strip state once; bypass is exact, no per-sample allocation or I/O, no state shared across playback sessions. A discontinuity (including loop wrap, seek, or a resumption after muting) resets the short-memory effects, whereas consecutive blocks preserve state. Offline and live from the same start are byte-identical. DSP edits stop playback so the render worker's immutable project snapshot remains coherent; no actual hardware real-time or mastering-grade claim.

X11 uses compact DSP buttons on source, AUX and Master cards; Tvision Mixer offers D or Stock DSP menu. The shared editor accepts six integer values: HP Hz, LP Hz, threshold in dB below full scale, ratio, attack ms, release ms. Example `80 12000 18 4 10 100`; an all-zero filter/comp field disables it, and `BYPASS` retains settings, `ON` restores, `OFF` clears. Limits: HP 20–12000 Hz, LP 40–20000 Hz, HP below LP if both active, threshold 1–60 dB below full scale, ratio 2–20, attack 1–100 ms, release 5–250 ms. The compressor is disabled with all four dynamics fields zero. Each valid edit participates in history. ARDMED05 adds explicit validated per-strip nine-byte records after the automation table; no-effects projects still use prior versions and standalone timeline save will not silently lose effects. Tests check DC/high-frequency attenuation, linked channel gain, exact bypass, partition and discontinuity parity, corruption isolation, history and real ALSA file capture of stock effects plus automation. Native X11/Tvision entry and readback are included in candidate CI.
