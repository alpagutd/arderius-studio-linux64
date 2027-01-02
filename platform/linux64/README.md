# Arderius Studio Linux64 port — phase 1

Linux x86-64 is a parallel development and test target. The KolibriOS 32-bit
installation and native build scripts are unchanged. Win32 is deferred.
The initial Linux port builds Office and the unified Audio/Video/MIDI/Media Kit
workspace straight from `studio-preview/media-workspace-next` at the current
repository revision. No duplicated Office or media engine source is maintained.

## Measured binary footprint

Measured on 2027-01-01 by the successful
[Binary size report, GitHub Actions #1](https://github.com/alpagutd/arderius-studio-linux64/actions/runs/53186432791),
using the Linux x86-64 development preview
[`35137e9`](https://github.com/alpagutd/arderius-studio-linux64/commit/35137e9a5603bdf97f00c7b54683bd91dc06dcab)
(`unified-icon-toolbar`). The [measurement workflow](https://github.com/alpagutd/arderius-studio-linux64/blob/9fbc67f416392b615e1b42464728cc63ddeeae0e/.github/workflows/binary-size-report.yml)
adds only a CI measurement step to that source revision. These figures describe
that development snapshot; future builds and the default branch may differ.

| Executable | Normal bytes | Stripped bytes | Stripped KiB |
| --- | ---: | ---: | ---: |
| `arderius-ide` (X11) | 355,032 | 322,488 | 314.9 |
| `arderius-office` (X11, Word/Spreadsheet/DTP) | 408,800 | 375,848 | 367.0 |
| `arderius-media` (X11, Audio/MIDI/Video/Media Kit) | 238,424 | 216,160 | 211.1 |
| `arderius-ide-tui` | 638,616 | 544,088 | 531.3 |
| `arderius-office-tui` | 797,880 | 691,384 | 675.2 |
| `arderius-daw-tui` | 744,984 | 638,072 | 623.1 |
| `arderius-job` (Job Server) | 54,776 | 47,312 | 46.2 |
| `arderius-office-job` (PDF worker) | 146,656 | 133,408 | 130.3 |
| `arderius-session` (SSH workspace launcher) | 40,064 | 35,024 | 34.2 |
| `arderius-preview` (PDF/DRM preview) | 31,632 | 26,832 | 26.2 |
| `arderius-lua` | 45,024 | 39,120 | 38.2 |
| `arderius-verify` | 21,936 | 18,560 | 18.1 |
| `ardmedia` (Media Kit CLI) | 104,800 | 92,440 | 90.3 |
| **Total (unique executables)** | **3,628,624** | **3,180,736** | **3,106.2** |

The native X11 trio is **914,496 bytes (893.1 KiB)** stripped; the three TUI
applications total **1,873,544 bytes (1,829.6 KiB)** stripped.
All 13 measured binaries together occupy **3.03 MiB** after stripping
(**3.46 MiB** before stripping). Turbo Vision is statically linked in TUI
applications; both interfaces reuse the existing C engine sources.

### Reproduce the measurement

Build the desired targets with the documented native and terminal build
scripts plus `team-build.sh` and `job-build.sh`. From the repository root:

```sh
tmp=$(mktemp -d)
for f in build/linux64/arderius-* build/linux64/ardmedia; do
    [ -f "$f" ] && [ -x "$f" ] && file "$f" | grep -q ELF || continue
    strip --strip-unneeded -o "$tmp/measured" "$f"
    printf '%s: %s bytes (normal), %s bytes (stripped)\n' \
        "$(basename "$f")" "$(stat -c%s "$f")" "$(stat -c%s "$tmp/measured")"
done
rm -rf "$tmp"
```

KiB = 1,024 bytes, MiB = 1,048,576 bytes. The original binaries are not
modified. The measurement excludes other assets, shared libraries, font
files, dictionaries, Lua or compiler SDK files, VST3 plugins, sound banks,
external compilers and FFmpeg/Poppler. These are not installed-package sizes,
memory measurements, performance benchmarks, or assertions of feature parity
with another suite. An optional dependency may add to the installed footprint.

## Build on Velox/Arch x86-64

Install the development dependencies using the distribution package manager:

```sh
sudo pacman -S --needed gcc make pkgconf libx11 cairo ttf-dejavu lua fpc python ffmpeg
bash platform/linux64/build.sh
```

Debian/Ubuntu dependencies: build-essential, pkg-config, libx11-dev,
libcairo2-dev, fonts-dejavu-core, curl, fp-compiler, python3, ffmpeg. For real display tests also install Xvfb/xauth.
The build creates `build/linux64/arderius-office`,
`build/linux64/arderius-media` `build/linux64/ardmedia` and `build/linux64/arderius-ide` (native ELF64).
Run from the folder containing your documents so the shared picker starts there:

```sh
/path/to/arderius-ide/build/linux64/arderius-office
/path/to/arderius-ide/build/linux64/arderius-media
```

## Validation

```sh
bash platform/linux64/build.sh --test
xvfb-run -a -s "-screen 0 1280x800x24" bash platform/linux64/build.sh --smoke
```

The first command runs the platform-independent input contract test, the
shared IDE/Office file-storage regression, and the existing full Studio host
regression suite. The second builds actual X11
executables, validates real Cairo painting (including BGR images and text into
the DTP page buffer), event translation, resize, close, and launches/closes both
applications. GitHub Actions defines these two gates. Neither Qt, GTK,
Electron nor an emulator participates in Linux runtime.

## Architecture and limits

- `include/kolibrios/syscall.h` is a **private, temporary source compatibility
  bridge**, only for the currently used UI calls. It is not a KolibriOS binary
  emulator or general syscall implementation; unsupported calls fail loudly.
- `x11.c`: one native X11 window, Cairo RGB24 backbuffer, clipped rectangles,
  length-bounded text, BGR24 scanline transfer, X11 resize/expose, timed event
  wait, mouse press/release/double click, ASCII key + PC scan codes, WM close
  delivered through each app's existing unsaved-document handler.
- `input.c`: display-independent, tested pointer/key translation.
- Reuse the existing POSIX FileIO/file picker selected by AR_HOST_TEST; this
  build links real X11, not the UI test mocks. Rename the selector when the
  canonical filesystem platform layer is extracted. The current shared file
  format/size constraints remain unchanged, including the FAT-sized writer.
- Office is resizable. Media uses a fixed 800x614 layout; the
  fixed-size window hint avoids pretending that the media layout is adaptive.
- Menus, source editor, formula input and other fixed-cell controls retain the
  original 8x14 geometry. Office document content uses the optional shared
  Pango/Cairo typography service described below. Full IME/Unicode input
  and rich text runs are not yet implemented.
- IDE uses the same X11/Cairo window and native input bridge, with its existing editor, RAD, project, menu and Wizard model; direct 32-bit clipboard and process syscalls are replaced by a Linux adapter. Clipboard is IDE-local in this preview.
- Linux64 exports WAV and AVI via installed FFmpeg; shared timeline still supplies the edited PCM and frames. Standard compressed media import, realtime ALSA sound, MIDI ports and per-clip Lua/frame-server remain later stages. Existing media preview remains silent.
- A production Linux FileIO backend still needs durable writes, atomic
  no-replace rename and wider path/file support. Retain backup safeguards.
- No memory or speed claims until measured on the native build.

Next: run the X11 acceptance gate, split the UI contract into platform-neutral
functions, port the IDE (including Linux process/SQLite/clipboard), integrate
ALSA and native MIDI, then share adaptive media viewport and Lua frame graph
development with KolibriOS. Maintain a single authoritative source per module.


## Studio-first IDE integration

The Linux64 IDE source-buffer acceptance target now links the same
`core/fileio.c` used by Office and Media (`ARDERIUS_SHARED_FILEIO`).
The source adapter retains text normalization and binary/size guards;
the common engine owns staging, backups and recovery. The standalone
Kolibri build remains unchanged. Test independently with:

```sh
bash platform/linux64/tests/shared-ide-fileio.sh
```

Architecture direction: share FileIO, file picker, dialogs, native input,
menu interaction, geometry/rendering primitives and history where the
contracts fit. The IDE should retain its own text editor, syntax analysis,
RAD form/component/event data, Pascal/C/Lua code generators and compiler
integration. SQLite project and catalog schemas retain their own domain
models; no need to load Office document engines or all language libraries
when opening the IDE. No duplication of Office engines just for appearance.

The native editor now links shared source storage, file-browser enumeration, and shared history for RAD document changes. Source/form/project/database path dialogs support Browse, directory navigation, file selection and mouse-operated confirm/cancel. RAD form serialization still has its own backup writer.


## Native IDE menu preview

Run `build/linux64/arderius-ide` from your project directory. The executable
loads the generated SQLite/offline Wizard catalog, templates and Pascal lexer
assets from its sibling `ide-assets/` folder. C and Pascal compile natively
via GCC and Free Pascal (PATH), and Run builds and launches the program with
bounded captured output; Stop terminates only the active IDE child process
group. Lua 5.5 runs in a separate stoppable process; Compile checks Lua syntax. Compile and Run are asynchronous,
and the message panel reads the actual process log. Menu entries for features
not implemented are disabled, not success placeholders. The open/save, edit,
form, project and Wizard handlers continue to use the existing common models.

Newly functional:
- Source editing: Delete, Replace All, Go to Line, current-line indent,
  lexical Code Completion (Ctrl+Space), Document Symbols (lexical outline),
  line numbers and syntax colors. Completion combines current document identifiers
  and language keywords, skips comments/strings, and inserts with one undo.
- Form Designer: mouse drag/move, bottom-right resize, grid snap, keyboard
  movement/resize, component list, duplicate/delete, z-order, alignment to
  form edges/centers, object colors and event editing, shared form undo/redo.
- Native generated C and Free Pascal GUI source links sibling
  `ide-assets/libardrad.so`, shared nine-widget runtime with editable text,
  choices, check/radio, focus, click, key-down and change events. Use Form >
  Generate Source, then File > Save and Build > Run. Source is not overwritten.
  Existing portable generators remain available; Lua templates retain their
  portable event-based form model. The native widgets are lightweight, not an
  implementation of desktop toolkit parity.
- Build > Build Profile provides Release and Debug compiler flags for C and
  Pascal. Build > Debugger runs the saved source with GDB/MI for C/Pascal,
  or the isolated Lua runner for Lua. The debugger panel shows Locals,
  Watches, Call Stack and Breakpoints, with source-line marking, frame
  selection, stepping, pause and resume. See [DEBUGGER.md](DEBUGGER.md).
  GDB remains optional on user machines; Lua debugging does not require it.
- Build > Verify provides real run benchmarks, optional Valgrind, GCC
  sanitizers, gcov and gprof, Pascal runtime checks, Lua analysis and line
  trace, exact-output regression suites with timeout, and local LLM-ready
  diagnostic reports. Breakpoint/watch settings are saved in project SQLite
  transactions. See [DEBUGGER.md](DEBUGGER.md) for language-specific limits.
- The SQLite palette and catalog-driven C data application wizard remain available.
  System clipboard, language-wide semantic completion, richer multi-file
  build configuration, Lua native GUI, Pascal/Lua database bindings and a
  multi-form project model remain further development areas.

Tests: `bash platform/linux64/ide-build.sh --test` exercises actual menu
dispatch, source file protection and history, native C compilation and
execution, form geometry/history, native widget event dispatch, file-browser clicks, native template generation, SQL project reopen and Wizard. CI requires
Free Pascal and native Lua tests as well, and runs real X11 Open/Run
receipts from both languages. Locally absent optional toolchains are reported
as skipped, never counted as passing.


## System media and CPU policy

Linux64 uses the distribution's FFmpeg for codec/container work. The first
integration replaces the native GUI/CLI timeline WAV and AVI writers with
FFmpeg, retaining the same format and existing timeline semantics. No FFmpeg
code or binaries are bundled. Export stages raw PCM and (when video is
requested) BGR frames in a private directory on the target filesystem, then
runs FFmpeg without a shell. A successful, nonempty output is published
without replacing existing files. Staging uses disk rather than whole-project
RAM; the present implementation is synchronous and needs temporary free space.
The shared acceptance test decodes the resulting AVI and checks its frames and
PCM against the originals:

```sh
bash platform/linux64/tests/media-ffmpeg.sh
```

Next integration: FFmpeg demux/decode, resampling, frame seeking and standard
formats; system ALSA PCM/Sequencer (or distribution audio routing) for
realtime audio and MIDI device I/O; optional system FluidSynth + user/system
SoundFont for MIDI instruments. Preserve the existing editable notes, clips,
undo, effects graph and project model. Do not implement a competing codec,
device driver, MIDI sequencer service or synthesizer for Linux. Keep portable
Kolibri code as the fallback for that target; MIDI audio and device connectivity
are not implemented by this export change.

**CPU policy.** Linux64 baseline is x86-64/SSE2, not host-specific
`-march=native`; allow the installed FFmpeg and other system libraries to
dispatch SIMD kernels at runtime (SSSE3, SSE4, AVX, AVX2, FMA and newer where
available). New shared numeric kernels should initially use ordinary float/
double operations and compiler optimization. Optional ISA-specific kernels must
be guarded by runtime feature detection, tested against baseline results, and
benchmarked before enabling. Never require AVX2/AVX-512 globally. For a future
32-bit Kolibri build, retain Pentium II/x87 as the minimum target; SSE is not a
Pentium II requirement. Do not apply 32-bit compiler flags to Linux64.
No speedup is claimed until measured.

## Media menus, mixed mixer and benchmark

The Linux64 unified media workspace now reuses the Office dropdown engine:
File, Edit, View, Transport, Clip, Audio, Video, MIDI and Tools. Use F10 and
arrow keys, Enter to activate, Escape to dismiss, or click the headings and
rows. Actions are enabled only where they have a working implementation and
the appropriate selection. Planned frame-server, audio device, JACK,
VST3 and per-clip effects commands are visibly disabled. Lua macros are available through Tools and Video.

Mixer is a shared view of the eight audio/video tracks and sixteen MIDI
channels in the current `.arm` project. Mute/solo is stored in the existing
project model and undo history; solo is local to its bus. Clicking a channel
label opens its arrangement/Piano Roll; clicking an audio track opens the
timeline. The master meter reads the same PCM mix used by export. Audio clip
gain/pan remain in the clip inspector. Per-channel faders, cross-bus solo,
drag-and-drop channel reordering/patching, routing to physical devices and
realtime sound are not yet implemented.

The Mixer Benchmark button (also Tools > Performance benchmark) measures up
to 32 actual mixed-source PCM blocks with a monotonic clock. It reports
average and maximum block processing time, nominal sample-time budget,
processing-budget utilization, stream peak and clipping. This is a measured
offline-render benchmark, not CPU utilization or hardware loopback latency.
Device latency, sample rate, callback buffer and xruns are explicitly
unavailable until a realtime backend provides them. No invented metrics.

```sh
bash platform/linux64/tests/media-menu.sh
```

## Optional professional audio and scripting interfaces

JACK is an optional client backend, never required to start the Studio,
edit projects or export. Keep ALSA as a device-level fallback and allow the
system's PipeWire routing. Use JACK/PipeWire JACK compatibility when requested:
audio and MIDI ports, connection graph (patching), sample-clock/buffer data,
transport start/stop/locate synchronization and real reported latency/xruns.
Do not launch a JACK server automatically or implement a competing system-wide
audio server. A missing library/server must leave standalone editing,
rendering and non-JACK backends available. Realtime callbacks must not perform
disk IO, blocking work, allocations or Lua execution; prepare decoded buffers
and events outside the callback. Buffer size / sample rate yields nominal
buffer time, not actual round-trip latency; a real loopback measurement and
separate reported device latency are needed when supported.

Provide optional native Linux VST3 audio effects and instruments (plus other
native plugin APIs where useful), discovered by an isolated helper and loaded
only when selected, with per-project plugin state and bypass/missing-plugin
recovery. No mandatory VST SDK/runtime or Windows compatibility layer.
Actual plugin hosting, parameter automation and device patching require
implementation and native acceptance; the menu entries do not simulate them.

Reuse the Lua runtime for editable video filter graphs and Office/IDE/Media
macros. Lua should declare filter parameters, build effects chains and automate
editing; FFmpeg/system/native plugins perform heavy pixel/sample processing.
Keep deterministic and bounded script execution out of realtime callbacks;
validate parameter changes and commit project edits through undoable
transactions. Lua should be optional; projects without scripts still open.

### System SoundFont discovery

MIDI > Find system SoundFonts opens a rescan-able list of readable
`.sf2` and `.sf3` candidates; select a row to inspect its location.
The CLI also exposes `build/linux64/ardmedia soundfonts`.
Search is limited to standard XDG data roots (`soundfonts`, `sounds/sf2`,
`sounds/sf3`, `sounds/soundfonts`), the user's `~/.soundfonts`, and optional
absolute directories in the colon-separated `ARDERIUS_SOUNDFONT_PATH`.
`ARDERIUS_SOUNDFONT` may name a specific file. Paths are canonicalized and
duplicates removed; RIFF/sfbk headers are checked. This discovers instrument
files; full validation, loading and selection belong to the optional synthesis
backend, not the discovery dialog. No SoundFont is bundled.

```sh
bash platform/linux64/tests/soundfonts.sh
```

## Database palette and Data Wizard

See [DATABASE.md](DATABASE.md) for the shared SQLite workspace, Data Wizard
profile combinations, generated native C application and Spreadsheet query
result/pivot import. The IDE and Office use the same bounded user-query
adapter and catalog/model rather than separate SQL engines.

## Optional Office library services

The Linux64 Office binary loads distribution-provided GdkPixbuf and Enchant 2
only on the first requested operation; no GTK window toolkit, bundled codecs,
or dictionary is linked. Missing libraries/providers leave the native BMP
and text editing functions intact. Successfully opened library handles stay
resident; decoded temporary buffers, brokers, dictionaries and suggestions
are freed after each operation.

- DTP: Insert > Picture (BMP/PNG/JPEG), with the matching file-picker filter.
  PNG/JPEG are decoded using the system library; JPEG EXIF orientation is
  applied, PNG alpha is composited over white to preserve the current opaque
  image model. Geometry, scaling, transformations and native embedded storage
  continue to use the common engine. Invalid imports preserve existing data.
- Word Processor: Tools > Check Next Spelling selects the next misspelled
  ASCII word from the caret; Tools > Use First Suggestion explicitly replaces
  the selection with the first available ASCII suggestion as a single undoable
  change. Default dictionary: en_US. Set ARDERIUS_SPELL_LANGUAGE to an installed
  dictionary code. Non-ASCII tokens are skipped until the Unicode layout and
  editing pipeline is implemented; there is no automatic mutation.
- Test with `bash platform/linux64/tests/office-libraries.sh`. Real system libs
  decode generated PNG/JPEG and check words; a host UI-dispatch test exercises
  selection, replacement, undo/redo, image embedding and reopen. CI requires
  both libraries and the English dictionary; local absence is reported as
  skipped, not counted as success.

Dependency policy: reuse system libraries for codecs, typography, spelling,
database services and established interchange formats. Keep the document,
formula dependency graph, object/layer, history, and workflow models owned by
Studio. Optional capabilities must have an explicit unavailable state; keep
KolibriOS's portable paths independent. Prefer one capable library per task
over multiple overlapping runtimes. Full rich text and print layout still
require a shared document model and coherent layout/hit-test/export contract;
do not replace only the drawing call and claim typographic parity.

## Adaptive spreadsheet mathematics

No external engine is loaded for ordinary formulas, single-pass statistics,
or matrices up to 3x3. The shared sparse sheet and recalculation cache remain
authoritative, with no external copies of the workbook. For matrices 4x4 or
larger, Linux64 loads the distribution LP64 `liblapack.so.3` on the first
valid request. LAPACK delegates to the system BLAS; no solver or BLAS is
bundled. Install `lapack` (Arch/Velox), `liblapack3` (Debian/Ubuntu).
Missing optional backend reports #N/A; malformed input, formula errors and
singular inverse requests are distinct. Temporary matrix and pivot buffers are
freed; the library remains loaded after first use.

Implemented examples:
- `=VAR.S(A1:A20)`, `=VAR.P(A1:A20)`, `=STDEV.S(A1:A20)`,
  `=STDEV.P(A1:A20)` (legacy VAR/VARP/STDEV/STDEVP aliases).
- `=SUMPRODUCT(A1:A20,B1:B20)` (two equal-shaped ranges),
  `=CORREL(A1:A20,B1:B20)`, `=PEARSON(A1:A20,B1:B20)`,
  `=COVARIANCE.S(A1:A20,B1:B20)`, `=COVARIANCE.P(A1:A20,B1:B20)`,
  `=SLOPE(B1:B20,A1:A20)`, `=INTERCEPT(B1:B20,A1:A20)`,
  `=RSQ(B1:B20,A1:A20)`, `=FORECAST.LINEAR(25,B1:B20,A1:A20)`.
  Paired functions walk populated cells only; statistics use online central
  moments, not an allocated full coordinate grid. Blank/text pairs are
  skipped; formula errors propagate.
- `=NORM.DIST(1,0,1,TRUE())`, `=NORM.S.DIST(1,FALSE())`,
  GAMMA/GAMMALN, ERF/ERFC, inverse and hyperbolic trig via system libm.
- `=MDETERM(A1:D4)` (complete numeric square range);
  `=INDEX(MINVERSE(A1:D4),2,1)` returns one inverse element without
  constructing the full inverse. `INDEX(A1:D4,2,1)` also indexes a range.
  Full array-return MINVERSE, MMULT and dynamic spill are not implemented.
- Formula menu: sample variance, sample standard deviation and determinant
  use the existing selection-to-result workflow.

Regression: `bash platform/linux64/tests/sheet-math.sh` builds both portable
and Linux64 variants. Tests check sparse ranges, numerical answers, invalid
and singular matrices, dependency updates, and verify that the real LAPACK
library is not loaded before heavy calculations. A separate native fault-injection run blocks dlopen for LAPACK and verifies #N/A while ordinary formulas still work. The Office menu command handlers are also exercised with drawing stubs. CI requires LAPACK; local
missing backend is reported explicitly. The native KolibriOS cross-build
is not part of this Linux64 revision.


## Shared Office typography (Linux64)

Install the distribution Pango 1.50+ runtime (Arch/Velox: `pango`;
Debian/Ubuntu: `libpangocairo-1.0-0`). Cairo, Fontconfig, FreeType and
HarfBuzz supply rendering, system fonts and shaping through Pango. The
shared layout adapter is loaded only when document text is measured or
drawn. It requires no GTK toolkit, bundles no fonts or libraries and uses
the stable Pango/Cairo C APIs. Missing runtime or missing required symbols
leave the existing fixed-cell renderer and portable PDF writer available;
`ARDERIUS_DISABLE_TYPOGRAPHY=1` explicitly selects basic rendering.

- Word: proportional glyphs, system font fallback, Unicode layout and
  wrapping, geometric caret/hit testing and visual selection ranges.
  The logical print width is constant when resizing: the screen scales
  the same line breaks used for PDF, and the page count uses its actual
  line height. Format selected text (or the current paragraph when nothing is selected)
  using Bold, Italic, Underline, text color, point size and the Font menu.
  Paragraph alignment/justification, first-line indent, extra line spacing
  and paragraph-after spacing use the Paragraph and Format menus. UTF-8 code-point movement/delete preserve
  multibyte imported text; keyboard input, word search/statistics and
  complete grapheme/bidi caret navigation still require development.
- DTP: consecutive linked frames consume the same measured story offsets
  during painting and export; text caret and Edit Story dialog use the
  shared engine (F2 opens the full story editor; Esc returns to the page).
  The story editor shares Word formatting commands; linked frames retain the
  same run metadata and reflow independently. Tables/chart labels use the
  proportional fit service.
  Existing style changes are undoable. The raster preview still uses
  logical-page resolution when zoomed.
- Sheet: proportional, clipped/ellipsized displayed cells and PDF cell
  labels share the typography adapter; formula parsing, numeric values,
  editing and grid coordinates are not changed.
- Word, DTP and Spreadsheet PDF export uses Cairo's streaming PDF surface
  when the typography backend is available, including selectable Unicode
  text, system font embedding/subsetting, vector shapes and embedded
  images. Staged file publishing uses the existing no-overwrite FileIO
  service. Export failure does not silently switch to another backend.
- Default font family is Sans; `ARDERIUS_TEXT_FONT` still selects the
  unstyled default. The Font menu includes six quick presets plus a searchable system font
  catalog. Font names are stored in the document; missing fonts fall back through Pango.
  Point sizes range from 4 to 144. Character and paragraph overrides are
  sparse UTF-8 byte ranges, adjacent identical ranges are merged, and
  actual line heights drive screen geometry, print pagination and linked
  DTP frames. Internal rich clipboard retains explicit character runs;
  replace-all and undo restore formatting. No new required runtime.
- Native files with custom family names use ARDPG07; preset-only rich
  documents remain ARDPG06, and unformatted documents remain ARDPG05.
  v2–v6 remain readable; older releases cannot open v7. Missing Pango leaves text editable with style
  data retained; rich PDF export is refused rather than flattening it.
  DTP inline editing remains basic; F2 is the shared rich story editor.
  Select a font in an empty story to apply it to the next insertion.
  Other advanced run formats are applied after text is entered.
  Named/custom styles, full grapheme navigation, editable physical page
  view, headers, footnotes and RTF/ODT/DOCX are still pending.

### Font libraries (Word and DTP story editor)

- **Font > Find Font...** enumerates installed Pango font families on demand.
  Type a name or substring to filter, preview a family, and Apply to selected
  text (or the current paragraph). No fixed catalog-size limit.
- **Font > Import Font File...** and **Import Font Folder...** copy readable
  TTF, OTF, TTC and OTC files into the user's Arderius font library
  (`$XDG_DATA_HOME/arderius/fonts`, normally `~/.local/share/arderius/fonts`).
  Folder import adds supported files at that directory level; existing names
  are not overwritten and invalid files are skipped. No root access is needed.
- **Refresh Font Library** refreshes the private application Fontconfig map,
  without changing system font settings. For externally managed font
  collections set `ARDERIUS_FONT_DIR` to colon-separated absolute folder
  paths; Fontconfig discovers their fonts without copying files.
- Import/refresh requires optional Fontconfig and Pango FT2 runtimes.
  Basic font selection remains available with Pango/Cairo alone; missing
  typography retains the document's font names. Font binaries are not bundled
  or embedded in native documents. PDF export uses the system font backend.

Tests: `bash platform/linux64/tests/typography.sh`. Actual runtime Pango
shaping, proportional metrics, selection/hit-testing, linked stories,
raster paint, embedded images and extractable Unicode PDFs are tested,
as are Word handlers and resize geometry with drawing stubs. Separate
disabled and dlopen-failure runs exercise portable PDF and calculation
fallback. New rich-story coverage verifies per-run layout, formats across
linked stories, corrupt ARDPG06 rejection, undo/redo, text edits, clipboard
and menu actions, and actual PDF font embedding and text extraction. CI installs Pango and runs the real X11 acceptance workflow.
No resource/speed measurement is claimed.

Lua macro APIs, runtime selection and current limitations: [LUA.md](LUA.md).


## Vector Drawing workspace (development branch)

Select **Workspace > Vector Drawing - new** in native Office, or launch the
terminal frontend with `./build/linux64/arderius-office-tui --vector`.
Terminal File > New Vector Drawing also works. Native ARP files retain the
fourth document type, and can be reopened in either frontend. Draw rectangles
and ellipses, drag straight lines and Bézier curves, enter path commands,
convert shapes to paths, edit nodes and stroke width, edit color/position/size/rotation,
arrange objects, manage layers,
and export PDF or SVG. The native toolbox is visible by default; the terminal
uses its Layout and Path menus and object/Arrange palette. SVG files contain editable
vector primitives, not embedded bitmap captures. No new executable or UI
framework is needed. See [Vector Engine](../../docs/VECTOR-ENGINE.md) for
the implemented V1 path kernel and remaining milestones; the binary measurements above apply to
the earlier three-workspace revision.
