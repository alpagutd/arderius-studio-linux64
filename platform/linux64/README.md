# Arderius Studio Linux64 port — phase 1

Linux x86-64 is a parallel development and test target. The KolibriOS 32-bit
installation and native build scripts are unchanged. Win32 is deferred.
The initial Linux port builds Office and the unified Audio/Video/MIDI/Media Kit
workspace straight from `studio-preview/media-workspace-next` at the current
repository revision. No duplicated Office or media engine source is maintained.

## Build on Velox/Arch x86-64

Install the development dependencies using the distribution package manager:

```sh
sudo pacman -S --needed gcc make pkgconf libx11 cairo ttf-dejavu lua fpc python ffmpeg
bash platform/linux64/build.sh
```

Debian/Ubuntu dependencies: build-essential, pkg-config, libx11-dev,
libcairo2-dev, fonts-dejavu-core, liblua5.4-dev, fp-compiler, python3, ffmpeg. For real display tests also install Xvfb/xauth.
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
- Office is resizable. Media uses its existing fixed 800x590 layout; the
  fixed-size window hint avoids pretending that the media layout is adaptive.
- Cairo's monospace text path preserves the current 8x14 byte-cell layout.
  FreeType/fontconfig are used through the usual Linux Cairo font backend;
  a complete Unicode/HarfBuzz/IME text pipeline is not yet implemented.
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

The native editor now links this shared source-storage implementation. RAD form saves and picker rendering still require further commonization; the same POSIX backend limitations apply.


## Native IDE menu preview

Run `build/linux64/arderius-ide` from your project directory. The executable
loads the generated SQLite/offline Wizard catalog, templates and Pascal lexer
assets from its sibling `ide-assets/` folder. C and Pascal compile natively
via GCC and Free Pascal (PATH), and Run builds and launches the program with
bounded captured output; Stop terminates only the active IDE child process
group. Lua uses the embedded 5.4 runtime. Compile and Run are asynchronous,
and the message panel reads the actual process log. Menu entries for features
not implemented are disabled, not success placeholders. The open/save, edit,
form, project and Wizard handlers continue to use the existing common models.

Newly functional: Delete, Replace All (literal, case-sensitive, one undo),
Go to Line, indent/unindent current line, line numbers, syntax colors and
Compiler Messages/Stop. Existing source editing and internal copy/cut/paste
work; a system clipboard adapter, richer settings dialog, multi-line
selection indentation, and full compiler option profiles remain later work.
Pascal command-line programs build as Linux executables; Pascal RAD form
templates still target the original KolibriOS API and need a Linux GUI
generator adapter. C RAD templates use the existing Linux compatibility
bridge when building graphical forms. No claim of full native widget or IDE
application compatibility.

Tests: `bash platform/linux64/ide-build.sh --test` exercises actual menu
dispatch, source file protection and history, native C compilation and
execution, form save/generation, SQL project reopen and Wizard. CI requires
Free Pascal and embedded Lua tests as well, and runs real X11 Open/Run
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

## Database palette and Data Wizard

See [DATABASE.md](DATABASE.md) for the shared SQLite workspace, Data Wizard
profile combinations, generated native C application and Spreadsheet query
result/pivot import. The IDE and Office use the same bounded user-query
adapter and catalog/model rather than separate SQL engines.
