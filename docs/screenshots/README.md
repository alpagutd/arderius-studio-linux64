# Linux64 Developer Preview — screenshot gallery

These are unmodified screen captures of Arderius Studio running on Linux in
[GitHub Actions](https://github.com/alpagutd/arderius-studio-linux64/actions/runs/53175117802).
The capture branch is
[`4f98f3f`](https://github.com/alpagutd/arderius-studio-linux64/commit/4f98f3f148b159c67374b72eb0554cd69464d529),
based on public source commit
[`f163b88`](https://github.com/alpagutd/arderius-studio-linux64/commit/f163b8843dc4b4362a4dc3910e9dd34d7ce337eb).
The inventory examples and audio test signal are fictional test fixtures;
no private data or copyrighted recordings are used.

The [capture procedure](https://github.com/alpagutd/arderius-studio-linux64/tree/4f98f3f148b159c67374b72eb0554cd69464d529/tools/preview)
builds the applications, exercises the native UI and captures actual X11
windows and terminal output. Other terminal captures showed display artifacts
in the capture environment and were excluded from this gallery.

## Measured footprint

A later Linux64 development preview
([`35137e9`](https://github.com/alpagutd/arderius-studio-linux64/commit/35137e9a5603bdf97f00c7b54683bd91dc06dcab))
measured **893.1 KiB** for the three stripped X11 application binaries and
**3.03 MiB** for 13 stripped executables across X11, TUI and helpers.
These are executable-file sizes, excluding system libraries and assets, not
the installation size of the screenshot revision. See the
[full measurement and methodology](../../platform/linux64/README.md#measured-binary-footprint).

## IDE — native X11

The C editor shows an example program and its successful execution result.

![C source editor and successful execution](ide-x11.png)

## IDE — terminal

The Lua debugger is paused at a breakpoint with local variables visible.

![Terminal IDE and paused Lua debugger](ide-tui.png)

## Office — spreadsheet

A sample inventory sheet displays calculated values.

![Spreadsheet with inventory values](spreadsheet-x11.png)

## Office — word processor

A sample multi-page inspection report.

![Word processor with inspection report](word-x11.png)

## Office — DTP

A sample page with a table, bar chart, text objects and layer controls.

![DTP page with table and bar chart](dtp-x11.png)

## Media Workspace

A five-second synthetic audio test signal loaded into the native timeline.

![Media waveform and timeline](media-x11.png)
