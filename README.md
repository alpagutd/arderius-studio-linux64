# Arderius Studio — Linux64

Compact native productivity and creative software for Linux x86-64, developed
from the lightweight Arderius Studio architecture. C, X11 and Cairo form the
current desktop foundation; no Electron, Qt or GTK runtime is required.

**Development preview — not a stable release.** Feedback, native testing and
code contributions are very welcome.

## What's included

- **Office:** word processing, spreadsheets, DTP pages, tables, simple charts,
  vector/raster objects, document history, find/replace, PDF and text/CSV export. Linux64 Spreadsheet also has a Database palette, SQL result import and bounded Pivot Table summaries.
- **Media Workspace:** Audio/DAW, MIDI arrangement and Piano Roll, Video Maker
  and Media Kit share one editor and editable project. Offline WAV/AVI rendering through system FFmpeg on Linux64, basic frame filters, nine dropdown groups, shared audio/MIDI mixer routing, a measured offline processing benchmark, and system SoundFont discovery.
- **IDE:** editor, Pascal/C/Lua RAD and Wizard/SQL core source and acceptance
  fixtures. Native Linux64 IDE menu preview connects the existing editor, RAD, project, Wizard and GCC/Free Pascal/Lua workflows. A Database palette and catalog-driven C/SQLite data-app generator are included. Not all planned features are available.
- **Optional Job Server:** persistent SQLite queue for native C/Pascal/Lua build/test and headless Office PDF export, with Linux account permissions and resource policy. See [Job Server](platform/linux64/JOBS.md). The [Debug Server](platform/linux64/DEBUG-SERVER.md) shares this queue for private GDB/Pascal/C and Lua interactive sessions with JSON status and diagnostic reports. The optional [LLM Bridge](platform/linux64/LLM-BRIDGE.md) exposes the existing job/debug APIs as JSON Lines over local stdio or SSH.
- **Media CLI:** inspection, scanning, trimming and basic conversion/render.
- The shared source modules and Linux adapter are compiled directly, with
  bounded data structures and platform-specific code kept separate.

The Linux64 UI uses native X11/Cairo and the portable shared core. Live audio
and MIDI I/O, wider codecs, full rich text and Unicode keyboard/input, advanced
DTP layers, and a persistent per-clip 2D/Lua effects graph remain development
targets. The media preview is currently silent and audio is rendered offline.
See [current Linux platform notes](platform/linux64/README.md) for details.

## Build

On Debian/Ubuntu:

```sh
sudo apt-get update
sudo apt-get install build-essential pkg-config libx11-dev libcairo2-dev fonts-dejavu-core curl fp-compiler python3 ffmpeg
bash platform/linux64/build.sh
```

On Arch/Velox:

```sh
sudo pacman -S --needed gcc make pkgconf libx11 cairo ttf-dejavu lua fpc python ffmpeg
bash platform/linux64/build.sh
```

Optional Office services (Arch/Velox):
```sh
sudo pacman -S --needed gdk-pixbuf2 enchant hunspell-en_us pango
```
Debian/Ubuntu: `libgdk-pixbuf-2.0-0 libenchant-2-2 hunspell-en-us libpangocairo-1.0-0`.
For advanced matrix formulas install optional `lapack` (Arch/Velox) or
`liblapack3` (Debian/Ubuntu). Daily spreadsheet calculations, statistics,
small matrices and standard distributions remain in the portable formula
engine and system libm; only larger matrix operations load LAPACK/BLAS.

With these distribution libraries, DTP imports PNG/JPEG in addition to BMP,
and Word Processor > Tools checks spelling and applies a selected suggestion
with undo. The optional shared Pango/Cairo typography service supplies proportional
Word/DTP rich text with mixed font families and sizes, measured caret/selection,
paragraph alignment/indent/spacing, linked story flow, spreadsheet cell rendering
and Unicode vector PDF. Word and DTP story editing share the same formatting
model and undo history. Font > Find Font searches installed font families, and Import Font File / Folder
adds user font libraries without root. ARDPG07 preserves custom font names;
ARDPG06 and earlier document versions remain readable. Missing optional packages leave
basic rendering and editing available. See the platform notes for limitations.

Run `build/linux64/arderius-office` or `build/linux64/arderius-media`
from a suitable working directory. CLI: `build/linux64/ardmedia`.
Native IDE preview: `build/linux64/arderius-ide`. The remaining menu items are deliberately disabled until implemented; Pascal GUI code generation still needs a Linux adapter.

## Test

```sh
bash platform/linux64/build.sh --test
xvfb-run -a -s "-screen 0 1280x800x24" bash platform/linux64/build.sh --smoke
xvfb-run -a -s "-screen 0 1280x800x24" bash platform/linux64/acceptance/run.sh
```

See the [CI workflow](.github/workflows/linux64.yml) for all test tool
dependencies, including Xvfb, FFmpeg, Free Pascal, Lua, SQLite, eSpeak NG
and Poppler. CI results are the validation gate for this public snapshot.

## Contributors wanted

We would welcome practical help from C, X11/Cairo, Linux desktop, audio/MIDI,
DTP and compiler developers, as well as users who can reproduce bugs and
test real workflows. High-impact opportunities:

- Native Linux IDE (clipboard, compiler processes, SQL and GUI adapter).
- Professional word processing/spreadsheet/DTP features with a compact core.
- ALSA device/timing, MIDI and audio export interoperability.
- Demand-driven video frame server, 2D effects and optional Lua scripting.
- Tests on different distributions, window managers, HiDPI and accessibility.

Start with [CONTRIBUTING.md](CONTRIBUTING.md), open an issue with a small
reproduction or proposal, or send a focused pull request. Contributions
should be portable, testable, economical and preserve copyright notices.
No runtime LLM is required.

## License and transparency

Original Arderius source in this repository is distributed under
[Apache License 2.0](LICENSE), copyright 2026 Alpagut Develioglu.
See [NOTICE](NOTICE), [licensing scope](LICENSE-SCOPE.md) and
[third-party components](THIRD_PARTY_LICENSES.md). Independent dependencies
retain their own terms. No bundled external toolchains, user data, private
development history or separately licensed KolibriOS distribution.

Development has received substantial LLM assistance, including ChatGPT,
for architecture, code, debugging, tests and documentation. The maintainer
directs design and release decisions. Generated code is reviewed and tested;
the applications and rule-based Wizard are designed to run locally without
an external LLM.

### Shared Database palette (Linux64 source preview)

The Database toolbar button opens a right-hand palette in the IDE and
Spreadsheet. Use a separate SQLite user database, not the IDE project or
Wizard catalog. Create/open databases, inspect tables/fields, edit and
explicitly execute a single SQL statement; query previews are bounded.
Spreadsheet can import complete results into an empty cell range in a
single Undo operation, or build a grouped/cross-tab Pivot Table from a
table, row/column/value fields, optional filter, and SUM/COUNT/AVG/MIN/MAX.
The first version imports a snapshot, not a saved auto-refresh connection.

The IDE Wizard's Data toggle combines a database schema, category, palette,
layout, two/all fields and CRUD/Add/Browse operation modes. Eleven catalog
categories contain typed profiles. It generates a real editable C source
application using a shared parameterized SQLite model and GUI runtime.
The generated application can add, update, find, list and confirm deletion
according to its selected mode. Native C is the initial data-bound GUI
backend; Pascal/Lua retain their existing compile/run and normal Wizard
features. See [Database details](platform/linux64/DATABASE.md).


### Lua 5.5 and Studio automation

Linux64 prefers the installed Lua 5.5 SDK; if unavailable, the build downloads
the verified upstream Lua 5.5.1 release and builds one shared local runtime.
For older distributions explicitly set `ARDERIUS_LUA_SERIES=5.4` and install
the Lua 5.4 development package. `build/linux64/arderius-lua --version` shows
the actual selected runtime. Office and Media expose native Lua macro actions.
See [Studio Lua guide](platform/linux64/LUA.md) for APIs, examples and limits.

### Optional terminal IDE (Magiblot Turbo Vision)

`bash platform/linux64/tvision-build.sh --test` builds the initial terminal
debugger workbench as `build/linux64/arderius-ide-tui`. The existing X11
suite remains the default. See [terminal build and controls](platform/linux64/TVISION.md).

The optional [SSH multi-user and Git Team Project launcher](platform/linux64/TEAM.md) uses ordinary
Linux accounts, private Git clones, branches, explicit stage/commit/sync/merge and
read-only Git views in X11 and Tvision, without a custom authentication daemon.


Terminal Office includes Word Processor, Spreadsheet and an initial DTP wireframe designer using the same ARP
documents, calculation engine, SQLite/Pivot and PDF pipeline as X11: `bash platform/linux64/tvision-office-build.sh --test` builds
`build/linux64/arderius-office-tui`. Pango/Cairo runtime packages enable rich PDF.

Launch the Spreadsheet directly with `build/linux64/arderius-office-tui --sheet`.

The optional terminal Office print preview uses F9 on a physical active Linux
TTY, with Poppler and a separate libdrm/KMS presenter; Ctrl+F9 exports PDF.
No desktop server is required. Install `libdrm-dev poppler-utils` on Debian/Ubuntu
(`libdrm poppler` on Arch) to build and use the optional presenter.
See [console requirements and limitations](platform/linux64/TVISION.md#phase-5-direct-linux-console-print-preview).
Physical GPU/console acceptance testing is still pending.

Start DTP with `build/linux64/arderius-office-tui --dtp`; the same ARP document opens in both frontends. See the Tvision guide for editing controls and limits.
