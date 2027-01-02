# Layer management: Scribus and Xara LX

Architectural study for Arderius DTP, not a port. All implementations remain
original under the repository's Apache-2.0 scope. No source, icons, or
proprietary interface layout is copied.

## Source-grounded comparison

- [Scribus ScLayer and ScLayers declarations (1.6.7)](https://fossies.org/dox/scribus-1.6.7/sclayer_8h_source.html)
  and [implementation](https://fossies.org/dox/scribus-1.6.7/sclayer_8cpp_source.html):
  stable identity and stacking level; independent display, printing, editing,
  selection, text-wrap, outline, marker, opacity and blend settings.
- [Scribus bundled layer manual](https://fossies.org/linux/scribus/doc/en/layers.html):
  document-wide layers, move objects, duplicate with content, and safe
  removal with a choice to preserve objects on the default layer. Printing
  and screen visibility are independent; hidden printable items can appear
  in output. Layered PDF is optional.
- [Xara LX layer declaration](https://fossies.org/linux/XaraLX/Kernel/layer.h):
  the active layer belongs to a spread; visibility, protection, printing,
  background, outline and guide roles are represented separately.
- [Xara LX gallery implementation](https://fossies.org/linux/XaraLX/Kernel/sglayer.cpp):
  layer interaction and selection cleanup after undo/redo.
- [Xara LX bundled hiding guide](https://fossies.org/linux/xaralx/share/xaralx/doc/en/xarax/IDH_How_Hiding_Layers.htm)
  and [locking guide](https://fossies.org/linux/misc/old/xaralx0.7_rev1785.tar.gz/xaralx/share/xaralx/doc/en/xarax/IDH_How_Locking_a_Layer.htm):
  temporary all-visible/all-editable overrides without losing individual
  flags; clicking a protected object passes through to an editable object.
- [Xara LX bundled layer reordering guide](https://fossies.org/linux/xaralx/share/xaralx/doc/en/xarax/IDH_How_Re_ordering_Layers.htm):
  direct stack reordering and nonprinting guides/background sections.

## Adaptation priorities

| Priority | Feature | Arderius policy |
| --- | --- | --- |
| D2a (implemented) | Document-wide layer IDs, order, names, visibility, lock, print | Shared PageDoc; one render order for hit testing, TUI/X11 and PDF. |
| D2b-1 | Active layer, new objects go here | Choose visible unlocked layer; deterministic fallback if active layer is hidden or locked. |
| D2b-1 | Dedicated layer control with status indicators, keyboard shortcuts and direct selection | Compact TUI/X11 presentation; shared command dispatcher, optional IDs for scripts. |
| D2b-1 | Selectable vs locked, pass through locked items | Do not allow selection of protected objects via canvas; search underlying eligible objects. Validate after undo/redo. |
| D2b-1 | Visibility and print flags | Keep independent flags, but default export to visible AND printable; warn before any explicit include-hidden export mode. F9 matches PDF. |
| D2b-2 | Delete/move contents to another layer, duplicate, select all on one layer | Validate complete changes, retain object order, stable new IDs, preserve linked story references; grouped undo. |
| D2b-2 | Isolate layer, show all / restore and outline mode | Nonpersistent view overrides; never change saved layer flags or PDF content. |
| D2c | Guide layer, marker color, snapping | Special nonprinting guide role; do not create printable guide rectangles. |
| D2c | Object tree and nested groups | Parent IDs / child order with cycle/depth checks; group and layer remain different concepts. |
| D5 | Layer-aware text wrap | Extend paragraph layout with exclusion geometry; verify PDF and linked text overflow before claiming support. |
| D4/D6 | Opacity, blend modes, optional PDF layers | Defer until shared painting/compositing supports output correctly; no approximate PDF export. |

## Why document-wide layers first?

Scribus's document-wide structure is a better default for publication:
one change controls branding, translations, artwork or proofs across all pages.
Keep the registry global, with separate page membership on frames. Xara's
spread-local workflow is useful for a later current-page filter; it does not
require duplicating the layer registry. Keep the active editing layer a UI
session choice, not an implicit print-mode override.

The first D2a implementation intentionally uses a small model and a command
dialog; it does not yet support the full direct-control palette, active-layer
insertion, pass-through selection, layer deletion/duplication or nested groups.
Do not promise those as current features. No new runtime library is needed
for these metadata operations.
