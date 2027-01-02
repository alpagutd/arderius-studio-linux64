# Office engine roadmap

Arderius is a lightweight C office suite, not a port or a visual clone of
AbiWord, Gnumeric or Xara LX. Keep one document/worksheet model for Turbo Vision,
X11, Lua, and exports. Improve user-visible correctness before broadening
the interface or adding dependencies.

## Upstream lessons

- [Gnumeric value model](https://github.com/GNOME/gnumeric/blob/master/src/value.h):
  distinguish numbers, strings, booleans, empty values and errors rather
  than interpreting displayed strings as calculations.
- [Gnumeric expression model](https://github.com/GNOME/gnumeric/blob/master/src/expr.h)
  and [dependency engine](https://github.com/GNOME/gnumeric/blob/master/src/dependent.h):
  parse expressions separately from evaluation; track references and dirty
  dependents. Range dependencies must not allocate every empty coordinate.
- [Gnumeric functions and help](https://gnumeric.org/): function-specific
  coercion, error handling, and lazy conditional evaluation matter more
  than a long function list.
- [AbiWord piece table and layout](https://github.com/AbiWord/abiword/tree/master/src/text):
  preserve text/structure separately from visual layout and rendering;
  edit small portions without copying a whole document, then reflow only
  affected paragraphs/pages. Use the same text core for Word and DTP.
- [Xara LX document nodes](https://fossies.org/linux/XaraLX/Kernel/node.h),
  [graphics attributes](https://fossies.org/linux/XaraLX/Kernel/nodeattr.h),
  [paths](https://fossies.org/linux/XaraLX/Kernel/nodepath.h),
  [clipping](https://fossies.org/linux/XaraLX/Kernel/nodeclip.h) and
  [undoable operations](https://fossies.org/linux/XaraLX/Kernel/ops.h):
  separate vector geometry, object/attribute hierarchy, render traversal
  and reversible editing. Adapt those architectural ideas to DTP's
  existing C document model and shared painter, rather than porting Xara.
- Study behavior and architecture; write original implementations and
  regression cases. AbiWord and Gnumeric are GPL projects; the studied
  Xara LX source release is GPL-2.0 with additional permissions in its
  notices. Do not import their GPL code into the Apache-2.0 core, or
  change the repository license.
  Existing optional libraries keep their own licenses.

## Implementation order (small useful releases)

| Revision | Engine work | User-visible acceptance |
| --- | --- | --- |
| R1 (implemented, candidate) | CSV/TXT/SQL identifiers, BOM, explicit text marker, MOD semantics | Codes and long IDs survive import, native save, export, PDF and Lua. |
| R2 (implemented in candidate) | String-valued formulas, quoted literals, concatenation, text comparisons, lazy string-aware IF, quoted-reference-safe fill | Stock and customer codes can be calculated, selected, copied and exported without numeric coercion. |
| R3 (implemented in candidate) | Explicit Boolean type, parsed expression tree (AST) and typed evaluation; parse once per changed formula | TRUE/FALSE behave consistently; syntax errors are diagnosed also in inactive branches without evaluating them; existing numerical and string tests still pass. |
| R4 (implemented in candidate) | Reverse dependency index for cells and sparse ranges; dirty propagation, cycle handling, transaction-based edits | Changing one cell recalculates affected formulas only; insert/delete, paste, undo/redo and changing ranges never leave stale results. |
| R5 | Workbook model with stable sheet IDs, multiple sheets, named ranges, cross-sheet references, date/number format separation | Users can maintain linked sheets with names, totals, dates and identifiers; native save/load maintains links. |
| R6 (W2 storage implemented; incremental layout pending) | Word/DTP incremental editing: piece table or equivalent segmented story representation, stable rich-text spans, shared edit transactions | Long documents can be edited in the middle without losing formatting or duplicating entire documents in undo. |
| R7 | Paragraph layout cache, incremental pagination and font metrics; common page geometry, print and PDF | Editing a paragraph reflows only affected layout; page breaks and font selection match PDF output. |
| R8 | Interchange and user workflows: CSV column typing and locale settings, ODT/RTF and XLSX import/export in separately testable adapters | Documents round-trip supported text, styles, formulas and page settings; unsupported content is reported rather than silently lost. |

R4 is implemented in the candidate; R5 is next. Word and DTP share the first
paragraph-style and object-arrangement release now, without waiting for
advanced spreadsheet interchange. Favor practical user feedback
(imported inventory, invoices and long multi-page documents); avoid
time-consuming repetitive benchmarking. Establish a baseline and remeasure
at significant release milestones. Keep existing optional Pango/Cairo
typography and LAPACK math backends; no GTK/Qt dependency in the core.

## DTP track — document graphics inspired by Xara LX

Pair the AbiWord-inspired story/layout engine with an original Xara LX-inspired
vector and object engine. DTP remains page-oriented: linked text frames,
live worksheet tables/charts, graphics, and print output share one document.
Do not reproduce Xara's UI or depend on its drawing binaries.

### Existing foundation

- `app/page.h` / `app/page.c`: stable frame IDs, ordered flat frame list,
  page geometry, linked text stories, editable tables/charts, images,
  rectangles and ellipses; current layer commands reorder frames.
- `core/geometry.c`: rectangle-based transforms, rotation/flip and hit tests.
- `app/render_page.c` / `core/render.h`: shared painter for page output
  (basic fills, text, images, rectangle/ellipse shapes); PDF and X11 use
  the same page model. Native text metrics are optional.
- `app/changes.c` / `core/history.c`: existing undo operations.
  `app/pagefile.c`: versioned ARP reader/writer.

### Small development increments

| DTP revision | Proposed engine work | Acceptance |
| --- | --- | --- |
| D1 (implemented in candidate) | Shape-aware ellipse hit testing, exact cardinal-angle bounds, alignment/distribution, 10-unit snapping and reversible multi-object positioning | Select the visible object rather than its empty bounding box; align a selection precisely; undo restores all objects. |
| D2a (named layers implemented; D2b groups pending) | Explicit named layers (order, visible, locked, printable), stable parent/group IDs and nested groups without a heavy C++ hierarchy | Group/ungroup, move a layer, hide or lock objects, save/reopen, undo/redo; hidden/nonprintable items do not leak into PDF. Existing ARP frames migrate to a default layer. |
| D3 | A compact path model (move, line, cubic Bézier, close), editable control points, fill rules, stroke width/color/join/cap, affine transforms | Create and edit arbitrary paths and reproduce them as vectors in PDF/X11, with matching hit tests and undo. |
| D4 | Reusable fill/stroke attributes, linear/radial gradients, opacity, clipping and bounded dirty-region rendering | Reuse styles across objects; clipped or transparent graphics print correctly; edits invalidate affected regions only. Add each painter capability with backend tests rather than silently approximating it. |
| D5 | Shared Word/DTP story styles and paragraph cache (R6/R7), linked and multi-column frames, text wrapping around graphics, overflow reporting | Edit text across pages with live reflow around objects; no hidden overflow; preserve fonts, styles and physical page dimensions. |
| D6 | Master pages and guides, reusable objects, page numbering, bleed/crop marks; SVG/PDF interchange and preflight (font/image integrity). Study CMYK/ICC and PDF/X as a separate later increment. | Build a brochure/catalog with consistent pages and vector graphics; explicitly report unsupported interchange and print features. |

### Architecture and constraints

- Keep existing `PageDoc` and stable IDs as the authority; extend it
  incrementally. A group references child IDs instead of duplicating frame
  contents. Validate parent links, ownership, cycle/depth limits, and layer
  ordering. Store geometry, drawing attributes and the text story separately.
- Keep physical page geometry independent of display zoom and use the same
  affine math and clipping rules for hit testing, preview and export.
  Prefer simple C arrays and optional payloads to per-object framework
  overhead. Reuse existing optional Pango/Cairo where suitable; retain a
  portable backend with explicit capability reporting.
- The existing painter and edit history are the extension points; no
  independent TUI and X11 document engines. The terminal provides precise
  keyboard/property editing and access to F9/PDF preview, not a promise of
  pixel-exact vector drawing in a character grid. X11 supplies graphical
  path and selection controls.
- Extend the file format only for new persisted features; preserve legacy
  ARP loading and refuse unsupported versions instead of corrupting data.
  Test old and new round trips, nested group transforms, selection,
  undo/redo, clipping, page scaling/zoom, and exported PDF geometry.
- Start with D1 alongside the next Spreadsheet/Word revision. D5 shares
  R6/R7; do not wait for R8 to improve DTP. No Xara-derived code is copied,
  and no new runtime dependency is implied by this roadmap.

D1 and D2a are implemented for the present shape set; D2b and D3–D6 remain proposed. The
source inspection is architectural (public headers and operation interfaces),
not a complete port or a claim of Xara feature parity.

## Prior integrated revision R3 / W1 / D1

Three independently useful changes share the existing file, rendering, history
and frontend infrastructure. There is no new file format or library dependency.

| Track | Implemented | Next |
| --- | --- | --- |
| Spreadsheet R3 | Per-formula cached AST + logical values, lazy conditional evaluation, type predicates | R4 selective dependency graph, then R5 workbook model |
| Word W1 (also DTP stories) | Six built-in paragraph presets, shared rich-text changes and history | Named editable style definitions, segmented story storage, incremental layout |
| DTP D1 | Shape-aware selection, exact cardinal-angle bounds, atomic align/distribute/snap | D2 named layers and groups, D3 paths |

### Spreadsheet

- Parse all syntax before evaluating values, including both IF branches,
  but evaluate only the selected IF branch. A changed dependency invalidates
  the **value**, not the unchanged formula's syntax tree. Editing the formula
  frees its tree. No AST is persisted in ARP; it is rebuilt on first use.
- TRUE/FALSE (including TRUE()/FALSE()), comparisons and logical functions
  return Boolean values. Arithmetic coerces them to 1/0; comparisons with
  numbers still use 1/0 for backward compatibility. Aggregate range/reference
  inputs ignore logical cells, while explicit logical arguments may coerce.
  ISTEXT, ISNUMBER, ISLOGICAL, ISBLANK and ISERROR expose the type. Cycles and
  depth failures cannot be hidden by ISERROR. Type predicates and comparisons
  also work in an embedded DTP worksheet.
- Display and PDF use TRUE/FALSE; Lua returns actual Lua booleans and accepts
  boolean values in office.set_cell. CSV exports TRUE/FALSE as values, not
  executable formulas, and may re-import them as text. Native ARP preserves
  formulas and their types. Plain TRUE/FALSE input remains text, to avoid
  changing import semantics; use =TRUE or =FALSE for typed cells.
- The syntax arena is capped at 8192 nodes; parse/evaluation nesting and
  reference recursion retain a bounded depth (128). Very long left-associated
  expressions may require grouping or splitting across cells. All value-cache
  invalidation was global in R3; R4 now tracks reverse dependencies. The existing numerical/matrix backend
  is reused rather than duplicated.

### Word and DTP stories

- **Body, Title, Heading 1, Heading 2, Quote, Caption** apply size, bold/italic,
  alignment, first-line indent, line gap and paragraph gap to whole
  paragraphs. The selected font family, color and underline are preserved.
  One operation is one undo step; linked DTP frames edit their shared root
  story. The saved format is the existing ARP rich-text runs, not named
  style definitions. Presets require nonempty text and native typography
  in the interactive frontends.
- X11: Paragraph menu (Font's legacy heading/body entries use the same
  presets). TUI: Format menu, also available when editing a DTP story.
  Both use the same patch and PDF typography; no second rendering model.

### DTP objects

- X11: Object > Arrange Objects. TUI: Layout > Arrange Objects.
  Enter an operation and explicit IDs from the page's object list, e.g.
  `left 1 2 3`, `distribute-x 1 2 3`, or `snap 2 3`.
- `left`, `hcenter`, `right`, `top`, `vcenter`, `bottom`
  align one object to the page or multiple objects to the selection bounds.
  `distribute-x` / `distribute-y` need at least three objects and create
  equal gaps (integer logical units); `snap` rounds positions to a
  10-unit grid. Only distinct objects on the current page are accepted,
  up to 128 IDs. Moves that cannot fit are rejected atomically.
- Bounds include rotation; filled ellipse hit tests match raster geometry
  rather than selecting the empty corners. Multi-object moves record only
  transforms and preserve object IDs, linked stories and live tables.
  The current UI uses explicit IDs rather than graphical multi-selection;
  arbitrary path geometry, named layers and persistent groups are future work.

## Revision 2 details and boundaries

- A formula can return a string: with A2 containing the explicit text
  identifier `'000123`, `=A2` yields `000123`,
  `="SKU-"&A2` yields `SKU-000123`, and
  `=IF(A2="000123","Match","Other")` yields `Match`.
- Double quotes inside string literals are doubled. Arithmetic does not
  implicitly convert strings to numbers; a reference to an empty cell in
  a stored formula still returns zero, as in R1. Concatenation uses empty
  unpopulated references as empty strings, and numbers use 15 significant
  digits. Comparisons ignore ASCII letter case but do not perform Unicode
  collation; text and numbers are distinct. Logical results were numeric in R2; R3 adds a distinct Boolean type.
- Formulas are stored as before in ARP. Computed strings are owned by cell
  caches and discarded when worksheet input changes; formula results have
  a 1 MiB limit, with a 4 MiB temporary allocation budget per expression.
  R3 used global cache invalidation, with lazy evaluation; R4 now
  introduce selective invalidation.
- CSV continues to export **values**, not formulas. CSV cannot guarantee
  preservation of all types (e.g. empty string vs blank or ordinary
  numeric-looking text); native ARP preserves the original formulas.
- Copy/fill moves actual references, never characters inside string
  literals. TUI, X11, PDF and Lua read the same core values. R2 adds no
  external runtime dependency or new file version.

## Verification policy

Every release uses the shared host regressions, Office SQL/math/Lua tests,
the actual terminal acceptance suite, then native X11/PDF smoke tests.
New regressions cover successful operations, malformed input, undo/redo,
cache invalidation, cycles, memory bounds and file compatibility where
relevant. Keep changes on the candidate branch until acceptance succeeds.
See [R1](OFFICE-ENGINE-R1.md) for its data-interchange rules.


## Integrated revision R4 / W2 / D2a

| Track | Implemented in this candidate | Next |
| --- | --- | --- |
| Spreadsheet R4 | Reverse indexes for exact references and sparse range rectangles, conservative IF dependencies, transitive dirty queue, reusable unrelated formula caches, prepared multi-cell transactions | R5 workbook model; interval index when practical workloads justify it |
| Word W2 / DTP stories | Shared original/add-buffer piece table, coalesced adjacent spans, lazy flat text view, existing rich spans and text-delta history | Paragraph-local layout and pagination, editable named styles |
| DTP D2a | Stable document-wide layer IDs, names, stack ordering, visibility/lock/print flags, atomic metadata/assignment history, ARP10 and shared renderer filtering | Active layer, visual controls, safe delete/duplicate, then D2b nested groups |

The spreadsheet index is built lazily when formulas evaluate. It does not
expand range references into cells; range rectangles are checked linearly
during dirty propagation. Allocation failure falls back to safe global
invalidation. No dependency cache is serialized. Paste, range import, and
undo/redo preserve unrelated cached results rather than replacing the sheet.

The piece table is the authoritative story storage for Word and DTP. Original
and append-only buffers are addressed by coalesced byte segments; the flat
view is materialized on demand for typography, legacy layout and ARP writing.
This is **not** an incremental paragraph-layout engine: layout still reads
the flat view. The ARP text payload remains unchanged and rich byte spans
continue to track edits.

DTP has one always-editable, visible, printable Default layer for new frames.
Explicit layers are limited to 64 including Default. X11 uses Object >
Named Layers; TUI uses Layout > Named Layers. Commands: `add Artwork`,
`assign 1 3 4`, `flags 1 1 0 1` (visible, locked, printable),
`rename 1 Background Art`, `up 1`, `down 1`.
IDs are stable; order is bottom to top. Hidden or nonprintable layers are
omitted from PDF/F9 output; protected layers cannot be directly edited.
Default is the implicit layer in old files. Documents with explicit layers
write ARDPG10, while old no-layer documents retain their existing format.
Deletion, duplication, current-layer insertion, object groups and layer
opacity are not implemented in this revision. See [layer study](DTP-LAYER-STUDY.md).

Focused tests cover selective evaluation, full-column sparse dependencies,
cycles, blank-to-populated cells, deleted cells, undo/redo, fallback and
roundtrip; random piece-table edits and alias-safe insertion; layer order,
visibility, locking, PDF filtering, native format and atomic history.
