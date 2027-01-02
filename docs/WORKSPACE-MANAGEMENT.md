# Shared Toolbox, Palette and Window management

Arderius targets native X11 and Turbo Vision terminals without requiring GTK or
Qt. This study describes mechanisms to adapt, not other applications' UI layouts
or source to copy. The implementation is original and Apache-2.0 compatible.

## Reference mechanisms

| Reference | Mechanism worth adapting |
| --- | --- |
| [Scribus README](https://fossies.org/linux/scribus/README) | Left/right dockable, context-sensitive properties; independent persistent palettes. |
| [Xara LX Tool class](https://downloads.xara.com/opensource/doxygen/html/classTool.html) | A registered active tool has activation/deactivation state, separate from one-shot commands. The selected tool determines the relevant properties and pointer behavior. |
| [Gnumeric action definitions](https://mail.gnome.org/archives/commits-list/2015-December/msg01393.html) | Central action metadata binds names, icons, keyboard shortcuts and command callbacks; derive enabled and checked state from the current selection. |
| [AbiWord toolbar manual](https://globec.whoi.edu/data/usr-share/AbiSuite-2.0/AbiWord/help/en-US/interface/toolbarstandard.html) | Disable impossible save/undo/redo operations; keep active document state and toolbar synchronized. |
| [Turbo Vision nonmodal views](https://github.com/magiblot/tvision/discussions/119) | Insert a modeless window or dialog in the desktop; reserve modal execution for decisions that block the document. |

Xara LX is an incomplete historical Linux port; its original tool and bar
architecture is a design reference, not a guarantee that all original desktop
behaviors work in that port. See also the [layer study](DTP-LAYER-STUDY.md).

## Phase WM1: view state and real commands

- Shared `core/workspace.h` stores visible pane bits, preferred and default
  sizes, and a temporary focus override. It has no dependency on the UI toolkit
  or document files. Size constraints always reserve working space; small
  terminals can automatically suppress panels without forgetting preferences.
- X11/native Office: Word and story editor, Sheet, and DTP each have independent
  workspace state. Window menu toggles the right pane, provides Focus Mode and
  Reset Workspace. The DTP left Toolbox is opt-in and uses the existing select,
  frame placement and image import commands. Hiding a pane returns its space
  to the document; clipping and mouse mapping use the same geometry.
- Terminal IDE: the Window menu hides/shows or resizes the bottom pane, provides
  Focus Mode and reset. Explicit pane selection via View/F6 restores the pane.
- Terminal DTP: the Window menu toggles, resizes and resets the existing object
  palette. Terminal DAW arrangement: compact track IDs and mute/solo indicators
  remain visible even when the track names pane is compacted.
- View state is in-session only for this phase. Focus mode is not a document
  modification, does not edit layers, and does not change exported content.

## Next integration stages

| Stage | Target |
| --- | --- |
| WM2 | One action registry (stable command ID, label, icon, key, callback, enabled/checked predicates); reuse through menus, toolbars, toolboxes and Lua bridge. |
| WM3 | Dock manager for left/right/bottom, splitter drag and keyboard sizing, stacked tabs; migrate existing IDE RAD inspector, Media/Video and remaining Office terminal workspaces. |
| WM4 | Tool mode manager and context inspector: begin/finish/cancel gestures, selection-aware properties, multi-selection common values; layer and object tree as independent panels. |
| WM5 | Persist per-application user workspace layout and named presets; validate sizes and restore safe defaults on invalid data. Do not store layout in document files. |
| WM6 | Real modeless utility windows, document windows, activation order, close/minimize/maximize, tile/cascade and keyboard switching. Use Turbo Vision desktop views or native X11 windows, not toolkit emulation. |

Recommended presets: IDE (Project, Editor, Properties, Debug/Output);
Word (Document, Navigation, Styles); Sheet (Grid, Formula, SQL/Pivot/Chart);
DTP (Toolbox, Canvas, Layers, Object Properties); DAW (Tracks, Arrangement,
Mixer, Effects); Video (Media Bin, Preview, Timeline, Properties).

## Phase WM3a: live native Office dock splitters

Word, Spreadsheet and DTP right palettes now share a live 4-pixel splitter
and a bounded preferred width (222–420 pixels). Drag the separator or choose
Window > Wider Palette / Narrower Palette. Escape reverts an in-progress
drag. The dock layout maps control geometry and inverse mouse coordinates
from the same design grid; the canvas is constrained independently. Text
remains at the normal font size. Focus mode and reset preserve/restore the
appropriate workspace preference. The three applications keep independent
in-session widths. No document or PDF content is affected by these controls.

Terminal panel sizing remains through the Window menu; dock repositioning,
floating window support, additional tab stacks, per-user persistence and native IDE/media
panel migration are still planned. Terminal acceptance tests now interpret
ANSI differential updates using `pyte` (install python3-pyte for these tests).

Related reference: [Engineering lessons from CadZinho](CAD-ENGINE-STUDY.md) for improving existing Studio engines. No CAD product is planned.

The command registry (WM2) and tool/property integration belong to the [Unified Engine project](UNIFIED-ENGINE-PROJECT.md); existing panel work continues in parallel.


## Phase WM3b: DTP Arrange palette

Native DTP now provides **Layers**, **Object**, and **Arrange** inspector
tabs. Window > Arrange Palette restores the pane from Focus Mode.
The Arrange tab has a paged list of objects, checkboxes, All/None,
six alignment actions, two distributions and Snap Grid. Click rows or
canvas objects to select them. The engine rejects hidden or locked objects
and group moves that would exceed the page. With one frame, alignment is
relative to the page; with multiple frames it is relative to the group.
A group action creates one reversible history record; repeating an already
satisfied operation creates none.

Terminal DTP (84+ columns): Alt+W, A opens the Arrange palette. Tab selects
a candidate; Space toggles it, A selects all eligible objects, N clears,
1–9 invokes the listed operations, and Esc returns to the Object palette.
The cap is 128 editable frames on one page; All rejects a larger set
without silently truncating it. A disabled command does not alter the
document. Existing text command dialogs remain available.

This is a real shared engine integration, not a mockup. Other tool modes,
dock repositioning, floating utility windows, and persistent named workspace
presets remain separate roadmap work.


## Fourth Office workspace

Vector Drawing (native X11 / Turbo Vision) shares the graphics model, constraints,
layers, Arrange operations and history with DTP while keeping its own panel
preferences. It defaults to a single artboard and a visible native toolbox.
Publication stories, tables and charts are DTP-only; shapes and native SVG
export belong to Vector Drawing. See [Vector Engine](VECTOR-ENGINE.md).
