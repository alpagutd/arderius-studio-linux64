# Arderius Studio Linux64 port — phase 1

Linux x86-64 is a parallel development and test target. The KolibriOS 32-bit
installation and native build scripts are unchanged. Win32 is deferred.
The initial Linux port builds Office and the unified Audio/Video/MIDI/Media Kit
workspace straight from `studio-preview/media-workspace-next` at the current
repository revision. No duplicated Office or media engine source is maintained.

## Build on Velox/Arch x86-64

Install the development dependencies using the distribution package manager:

```sh
sudo pacman -S --needed gcc make pkgconf libx11 cairo ttf-dejavu
bash platform/linux64/build.sh
```

Debian/Ubuntu dependencies: build-essential, pkg-config, libx11-dev,
libcairo2-dev, fonts-dejavu-core. For real display tests also install Xvfb/xauth.
The build creates `build/linux64/arderius-office`,
`build/linux64/arderius-media` and `build/linux64/ardmedia` (native ELF64).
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

The first command runs the platform-independent input contract test and the
existing full Studio host regression suite. The second builds actual X11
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
- IDE is not built in phase 1: its direct `int 0x40` clipboard, filesystem,
  compiler and SQL paths need migration, rather than unsafe 32-bit pointer
  adaptation to 64-bit. This port does not alter compiler behavior.
- ALSA realtime sound, MIDI ports, per-clip Lua/frame-server and dynamic media
  format features are later stages. Existing media preview remains silent.
- A production Linux FileIO backend still needs durable writes, atomic
  no-replace rename and wider path/file support. Retain backup safeguards.
- No memory or speed claims until measured on the native build.

Next: run the X11 acceptance gate, split the UI contract into platform-neutral
functions, port the IDE (including Linux process/SQLite/clipboard), integrate
ALSA and native MIDI, then share adaptive media viewport and Lua frame graph
development with KolibriOS. Maintain a single authoritative source per module.
