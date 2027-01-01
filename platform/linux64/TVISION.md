# Optional Magiblot Turbo Vision frontend (Linux64)
   
Arderius has one set of C engines and two independent interface targets.
The existing X11 default is unchanged; terminal users build a separate
executable instead of pulling C++ or ncurses into the existing binaries.
   
```sh
# Debian/Ubuntu: build-essential cmake git curl pkg-config libncurses-dev
# Arch-family: base-devel cmake git curl ncurses
bash platform/linux64/tvision-build.sh --test
build/linux64/arderius-ide-tui path/to/main.lua
```
   
The Tvision build alone creates the existing Lua/verification helpers and
IDE assets without requiring X11 or Cairo headers. It does not build the X11
RAD library; generated graphical programs still need that runtime and X11.
The build uses actual Magiblot Tvision, pinned to
`a098e9a7b97254bb9f7a36f7b2b4e697561ba27a` (2026-12-25).
The optional first build fetches that commit, not a moving branch.
For a pre-provisioned clean checkout set `ARDERIUS_TVISION_SOURCE`.
Use `--test-core` for editor/host integration tests without Tvision SDK.
   
## Initial IDE workspace
- Native Turbo Vision menus, status line, keyboard and path dialogs,
  resize-aware source/debug split, mouse positioning and breakpoint gutter.
- Shared C editor, dynamic buffer, undo/redo, file transactions and backups;
  dirty-document guard, file switching only when stopped.
- C/Pascal/Lua compiler and isolated runner, GDB and Lua breakpoint engine,
  step/next/finish, watches, stack, trace, native memory/register/thread views.
- Shared runtime checks, coverage, profiles, benchmark, TSV regression runner,
  local exportable debug report. Availability follows installed toolchains.
- F2 Save, F3 Open, F5 breakpoint, F6 cycle panel, F7 Step Into, F8 Step Over,
  F9 Debug/Continue, F10 menu, Ctrl-Tab source/panel, Alt-X exit.
- Source and diagnostics remain local. No AI or network service in the IDE.
   
## Boundaries of phase 1
This is a single-source terminal debugger workbench, not full X11 feature
parity. Project tree and project database UI, RAD design, syntax palette,
clipboard, advanced editor assistance, Office, DAW and Video terminal workspaces
remain separate future phases. The terminal displays UTF-8 with Tvision and
keeps cursor movement/deletion on code-point boundaries; full grapheme-aware
editing, tab alignment and clipboard support are not yet implemented.
The existing language-specific debugger limits still apply.
Linux-console GPM integration is off for the first build; terminal emulator
mouse support does not require it.
   
Tests: the core test runs real Lua and C programs; the terminal test drives the
actual Tvision executable through a PTY with X11/Wayland removed. These are
additional tests, not replacements for the existing X11 acceptance workflow.
No bundled Turbo Vision library or release binary is published by this commit.
