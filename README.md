# Arderius Studio — Linux64

**A compact, native Linux workbench for code, documents and media.**

Arderius brings an IDE, Office tools, and a media/DAW workspace together through
portable C engines and optional desktop and terminal frontends. It is designed
for lightweight Linux systems, developers who enjoy native applications, and
practical local automation — without requiring Electron, Qt or GTK as its UI
framework.

**Measured footprint:** the three native X11 applications total **893.1 KiB**
after stripping; all 13 measured X11/TUI executables and helpers total
**3.03 MiB**. [See the reproducible measurements](#measured-binary-footprint).

[![Linux64 port](https://github.com/alpagutd/arderius-studio-linux64/actions/workflows/linux64.yml/badge.svg)](https://github.com/alpagutd/arderius-studio-linux64/actions/workflows/linux64.yml)
[![Linux64 terminal](https://github.com/alpagutd/arderius-studio-linux64/actions/workflows/tvision.yml/badge.svg)](https://github.com/alpagutd/arderius-studio-linux64/actions/workflows/tvision.yml)
[![License: Apache 2.0](https://img.shields.io/badge/license-Apache%202.0-blue)](LICENSE)

**0.01 Developer Preview · Linux x86-64 · Source build**

This is an early development preview, not a stable release or a replacement
for established professional suites. Contributions and independent testing are
very welcome.

[Binary footprint](#measured-binary-footprint) · [Quick start](#quick-start) · [Screenshots](#screenshots) ·
[Roadmap](docs/ROADMAP.md) · [Workspace management](docs/WORKSPACE-MANAGEMENT.md) · [Contributor guide](CONTRIBUTING.md) ·
[Good first issues](https://github.com/alpagutd/arderius-studio-linux64/issues?q=is%3Aopen+label%3A%22good+first+issue%22)

## Measured binary footprint

These are actual x86-64 ELF file sizes from a successful
[GitHub Actions measurement run](https://github.com/alpagutd/arderius-studio-linux64/actions/runs/53186432791)
on Ubuntu, using the existing build scripts. The measured source is development
preview commit [`35137e9`](https://github.com/alpagutd/arderius-studio-linux64/commit/35137e9a5603bdf97f00c7b54683bd91dc06dcab)
on `unified-icon-toolbar`; these are not release or default-branch size
guarantees.

| Application | X11 normal | X11 stripped | TUI normal | TUI stripped |
| --- | ---: | ---: | ---: | ---: |
| IDE | 346.7 KiB | **314.9 KiB** | 623.6 KiB | **531.3 KiB** |
| Office (Word, Spreadsheet, DTP) | 399.2 KiB | **367.0 KiB** | 779.2 KiB | **675.2 KiB** |
| Media / DAW (X11 unified Media, TUI DAW) | 232.8 KiB | **211.1 KiB** | 727.5 KiB | **623.1 KiB** |
| **Three application binaries** | **978.8 KiB** | **893.1 KiB** | **2,130.4 KiB** | **1,829.6 KiB** |

The 13 unique measured executables, including both frontends and their
measured utilities, total **3,180,736 bytes (3.03 MiB)** stripped.
The measured snapshot has Word, Spreadsheet and DTP in one Office executable; the X11 media
workspace shares one Audio/MIDI/Video/Media Kit executable.

KiB = 1,024 bytes; MiB = 1,048,576 bytes. Stripped sizes use
`strip --strip-unneeded` on copies of the original build artifacts.
These are **executable-file sizes only**, not an installed-package size,
RAM footprint or benchmark. Shared libraries, fonts, dictionaries, IDE assets,
plugin SDKs, sound banks, external compilers and media tools are not included.
TUI binaries statically link Turbo Vision; the executable-only measurements
do not imply feature parity. For exact byte counts, helpers and measurement
commands, see the [Linux64 footprint details](platform/linux64/README.md#measured-binary-footprint).

## Office workspaces

The development branch adds a fourth workspace, **Vector Drawing**, alongside
Word Processor, Spreadsheet and DTP. All four use one native Office executable
and one optional terminal executable, rather than four separate engines.
Vector Drawing starts with an independent single-artboard document, real
rectangle/ellipse tools, straight and cubic Bézier paths, shared layers and
Arrange operations, color and transform editing, native ARP save/reopen, PDF
and editable SVG export. The path core is shared with DTP, including Pen and Node tools,
undoable control-point editing and variable stroke width. Both graphics workspaces now share a Precision palette with smart object/page/grid snapping and four polygon Boolean operations (Union, Intersection, Difference and XOR). The Node Tool supports persistent Corner/Smooth/Symmetric constraints, multi-anchor movement, midpoint Bézier splitting and node deletion in both interfaces. The shared Fill & Stroke palette adds independent opaque RGB fill/stroke, width, dash, cap and join with undoable edits and native vector PDF/SVG output. Exact cubic Boolean geometry, external-frame node rebasing, gradients and opacity remain staged in the
[Arderius Vector Engine plan](docs/VECTOR-ENGINE.md). The earlier binary
measurements above predate this workspace; no new footprint is claimed.
DTP and Vector share the [Selection & Group Engine](docs/SELECTION-GROUP-ENGINE.md), with scoped multi-selection, nested groups, reversible transforms and native/SVG persistence.

## Screenshots

Real screenshots of the running Linux64 applications, captured with fictional
test projects in GitHub Actions.

| Native X11 IDE — compiled C example | Terminal IDE — paused Lua debugger |
| --- | --- |
| ![X11 IDE running an inventory example](docs/screenshots/ide-x11.png) | ![Turbo Vision IDE at a Lua breakpoint](docs/screenshots/ide-tui.png) |
| **DTP — table and chart layout** | **Media — waveform and timeline** |
| ![Office DTP page with table and chart](docs/screenshots/dtp-x11.png) | ![Media Workspace with an audio test signal](docs/screenshots/media-x11.png) |

[View all six screenshots, including the spreadsheet and word processor](docs/screenshots/README.md).

## What can you do with it?

| Workspace | Current preview |
| --- | --- |
| **IDE** | C, Pascal and Lua source editing, compile/run, debugger, RAD and database-backed Wizard; X11 and Turbo Vision terminal frontend. |
| **Office** | Word processing, spreadsheets, DTP, shared ARP documents, formulas, SQLite/Pivot workflows and PDF export. |
| **Media** | X11 Audio/MIDI/Video/Media Kit workspace and optional terminal DAW, with shared project, timeline and mixer engines. |
| **Team development** | Linux account workspaces, SSH terminal launcher, Git collaboration and a persistent SQLite Job Server. |
| **Automation** | Lua scripting and deterministic Wizard workflows; the applications do not require an LLM. |

The headless Debug Server and model-neutral LLM Bridge are being developed
in [PR #2](https://github.com/alpagutd/arderius-studio-linux64/pull/2), separate
from the current default branch. ARM64 remains a portability target, not a
supported release platform. See the [roadmap](docs/ROADMAP.md) and
[technical overview](docs/TECHNICAL-OVERVIEW.md) for limitations.

**Integrated Office engine R4 / W2 / D2a (candidate):** selective formula dependency invalidation and atomic sparse-cell edits; a shared Word/DTP piece table; persistent named DTP layers (visibility, lock, print and order), undo/redo and PDF filtering. Retains parsed formulas, rich-text presets, arrangement and reliable CSV/SQL identifiers. [Engine roadmap](docs/OFFICE-ENGINE-ROADMAP.md) · [Scribus and Xara LX layer study](docs/DTP-LAYER-STUDY.md).

## Quick start

### Desktop (X11)

Debian/Ubuntu:

```sh
sudo apt-get update
sudo apt-get install build-essential git curl pkg-config python3 libx11-dev libcairo2-dev fonts-dejavu-core
git clone https://github.com/alpagutd/arderius-studio-linux64.git
cd arderius-studio-linux64
bash platform/linux64/build.sh
```

Arch/Velox:

```sh
sudo pacman -S --needed gcc make git curl pkgconf libx11 cairo ttf-dejavu python
git clone https://github.com/alpagutd/arderius-studio-linux64.git
cd arderius-studio-linux64
bash platform/linux64/build.sh
```

Run the application of your choice from the repository:

```sh
build/linux64/arderius-ide
build/linux64/arderius-office
build/linux64/arderius-media
```

For compiler/debugger, Office typography, math and media features, install the
relevant optional system packages in the
[technical overview](docs/TECHNICAL-OVERVIEW.md). The build prefers a compatible
installed Lua SDK or builds a verified upstream Lua 5.5 runtime.

### Terminal (no X11 display required)

On Debian/Ubuntu, install the optional native SDK:

```sh
sudo apt-get install build-essential cmake git curl pkg-config python3 libncurses-dev libdrm-dev
bash platform/linux64/tvision-build.sh
bash platform/linux64/tvision-office-build.sh
bash platform/linux64/tvision-daw-build.sh
```

```sh
build/linux64/arderius-ide-tui
build/linux64/arderius-office-tui --sheet
build/linux64/arderius-daw-tui
```

The terminal build fetches a pinned upstream Turbo Vision revision.
See the [terminal guide](platform/linux64/TVISION.md) for requirements,
shortcuts and console preview restrictions. For private SSH projects, see
[Team Project](platform/linux64/TEAM.md) and [Job Server](platform/linux64/JOBS.md).

## Contributors wanted

We are looking for C, Pascal, Lua, terminal UI, Linux desktop, document,
database and audio/MIDI developers — including people new to open source.

- Choose a [good first issue](https://github.com/alpagutd/arderius-studio-linux64/issues?q=is%3Aopen+label%3A%22good+first+issue%22).
- Test a real workflow on your Linux distribution or window manager.
- Send a focused patch, reproducible bug report, test fixture or improvement to
  the documentation.

Start with [CONTRIBUTING.md](CONTRIBUTING.md). Stay within the scope of a
small, testable change. To run local regression tests:

```sh
bash platform/linux64/build.sh --test
bash platform/linux64/team-build.sh --test
bash platform/linux64/tvision-build.sh --test
```

The [CI workflows](.github/workflows) exercise actual X11 and terminal
applications, compiler/debugger integration and real document/media fixtures.
See the [roadmap](docs/ROADMAP.md) for work in progress and future directions.

## Technical documentation

- [Linux64 platform and dependencies](platform/linux64/README.md)
- [Terminal frontend](platform/linux64/TVISION.md)
- [Lua and Studio macros](platform/linux64/LUA.md)
- [IDE debugger](platform/linux64/DEBUGGER.md)
- [SQLite and Office data](platform/linux64/DATABASE.md)
- [SSH team projects](platform/linux64/TEAM.md) · [Job Server](platform/linux64/JOBS.md)
- [Detailed technical overview](docs/TECHNICAL-OVERVIEW.md)

## License and transparency

Original source is [Apache-2.0](LICENSE), copyright 2026 Alpagut Develioglu.
See [NOTICE](NOTICE), [license scope](LICENSE-SCOPE.md) and
[third-party licenses](THIRD_PARTY_LICENSES.md). Upstream dependencies retain
their own licenses. No proprietary user files or third-party music are included.

Development has received substantial LLM assistance, including ChatGPT, for
architecture, implementation, debugging, documentation and tests. The
maintainer directs design and release decisions. The applications and
rule-based Wizard run locally without an external LLM.
