# Native toolbar design

The X11 IDE, Office workspaces, DAW, Video Maker, MIDI/Piano, Mixer and Media
Kit share an original native 16-pixel icon vocabulary. The toolbar is a
thin C drawing layer: commands continue to use the existing document,
history, build, debugger and media dispatchers. Compact buttons use icons;
hover over a toolbar action for the command name. Disabled IDE debugger
actions are visually muted and retain the menu's availability checks.

- **IDE:** New/Open/Save, Undo/Redo, Build, Run, Find, Database, Breakpoint,
  Run to Cursor, Step Over and End Debug. Display font and point size are
  selectable; fixed-grid UI sizes are limited to 8–11 pt.
- **Word and DTP story editor:** the actual system font catalogue and preview
  are accessible from the toolbar; choose a font and 4–144 pt size with real
  rich formatting, plus bold, italic, underline, alignment, clipboard,
  find/replace and existing PDF export. Format selected text or the current
  paragraph. In DTP page mode select a text frame, then Font or Size to
  open its linked story.
- **Spreadsheet:** existing worksheet, calculation, chart, PDF and database
  commands, with font family and 6–24 pt formatting of the selected cell or range.
  Styles use sparse range overlays, support Undo/Redo, are saved in ARDPG08
  and are applied to the Pango PDF export. Older native files still open;
  older versions cannot open newly styled ARDPG08 files. Clipboard currently
  copies values/formulas, not range styles.
- **Media Workspace:** shared native icons for project I/O, clip and
  arrangement commands, recording-free preview/export, MIDI and mixer
  workspace navigation, plus a common display-font/point selector.
- **Word / DTP story in the terminal:** two compact clickable toolbar rows
  reuse the native menu commands, including Font and Point Size (F6 / F7).
  Choose an installed family by name from the shared font catalogue and
  4–144 pt. Selected text is formatted directly; with no selection, the
  next insertion adopts the chosen typography. Font family and size are
  saved in the document and rendered by the exact same PDF engine as X11.
  F9 displays the actual PDF on a physical Linux console (DRM/KMS and
  Poppler). On remote or pseudoterminal sessions, Ctrl+F9 saves that PDF
  for viewing separately. The fixed-cell editing screen itself cannot
  show different typefaces or sizes; terminal emulator settings apply to
  that screen. Other terminal workspaces still use their existing menus.

The font catalogue and document point-size selector use the optional
Linux Pango/Cairo typography backend. UI font settings are process-local;
they do not change source code or media content.

The design is original, with conventional desktop action groups rather
than a reproduction of another application.

See [shared Toolbox, Palette and Window management](WORKSPACE-MANAGEMENT.md) for the common workspace architecture and integration roadmap.
