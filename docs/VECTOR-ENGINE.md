# Arderius Vector Engine (AVE)

## Purpose and boundaries

One reusable vector engine, two clients: **Vector Drawing** for illustration
and **DTP** for publication composition. Office has four workspaces:
Word Processor, Spreadsheet, DTP and Vector Drawing. The fourth workspace is
implemented now, not a new executable. Native X11 and Turbo Vision share the
same C model. No CAD application, AI dependency, GTK/Qt or new graphics toolkit.

## V0: implemented fourth workspace

- Independent ARP mode (4), single artboard, existing paper sizes and zoom.
  The first supported objects are filled rectangles and ellipses; a vector
  document rejects text frames, live charts, tables, images and worksheet data.
- Existing logical coordinates, stable IDs, layers, selection, affine transform
  representation, constraint rules and prepared Arrange transactions are reused.
  Fill-color changes are reversible; structural creation and deletion still
  clear history under the inherited model contract.
- X11 home card and Workspace menu, shape-specific tool buttons, default visible
  toolbox, Object/Layer/Arrange panels and separately retained in-session layout.
  TUI File > New Vector Drawing or `arderius-office-tui --vector`, existing
  object commands and real vector-document save/reopen.
- Portable PDF output and real SVG rectangle/ellipse export. SVG follows
  printable layer order and physical page dimensions. The SVG canvas is
  transparent; PDF paints its usual white page. No SVG import in V0.
- Existing Word/Sheet/DTP ARP formats remain readable. The new document mode
  is rejected by older versions rather than silently loaded as DTP.

## Architecture

```text
Vector Drawing toolbox / DTP object commands / TUI
              | AUE typed actions
              v
        Object + path model (AVE)
       geometry / style / transform
              |
      Constraints + prepared history
              |
  bounds / hit test / dirty region / flatten
        |            |            |
    X11 preview     PDF          SVG
```

Store original path geometry independently of render approximations. A
DTP vector object should use the same path type, not a bitmap pasted from
Vector Drawing. Prefer a small portable C API under the existing shared
`core/` tree with domain-specific UI adapters.

## Implementation milestones

| Stage | Deliverable | Acceptance |
| --- | --- | --- |
| V1 — Path kernel | Compact move/line/cubic/close segments, subpaths, winding rule, bounded path builder, transform and analytic bounds; convert rectangle/ellipse primitives without storing raster pixels | Exact endpoints, valid closed/open and degenerate cases; bounded allocations; save/load tests including malformed input |
| V2 — Rendering | Shared adaptive curve tessellation for preview, fill and hit testing; native cubic PDF and SVG serialization; stroke width/cap/join | Same geometry at every zoom; reference output comparison, no approximation in stored path or vector export |
| V3 — Editing | Pen, polyline and node tools; select/move multiple nodes, handle editing; reversible path deltas and common action metadata | One gesture equals one Undo; cancellation/locked object rejection and X11/TUI interoperability |
| V4 — Composition | Grouping, compound paths, Boolean union/intersection/difference; snapping, stroke/fill style and gradients/opacity | Topology tests for holes, coincident edges, winding, disjoint geometry and invalid operations; no silent data loss |
| V5 — Interchange | Bounded SVG import (external resources and scripts disabled), SVG export, reusable editable vector objects in DTP | Geometry roundtrip for supported subset; explicit unsupported-element report; existing DTP/PDF fidelity maintained |
| V6 — Optimization | Dirty bounds, spatial index only if benchmarks justify it, generation-keyed tessellation cache and resource profiles | Compare single-object edits against full rendering; low/high profiles preserve saved geometry and export; report stripped ELF sizes and peak RSS |

## V1 implementation and initial V2 rendering

- `core/vector_path.c` owns the bounded immutable path representation: up to
  128 normalized segments per object (0–10000). Move, line, cubic Bézier and
  close commands; multiple contours and even-odd fill. Geometry is separate
  from its display approximation and supports object transforms/flips.
- Analytic cubic extrema; adaptive subdivision with a 0.25 logical-unit
  tolerance and a maximum of 8192 edges; clip-aware scanline fill and a fixed
  2-unit round stroke. Selection tests actual path geometry rather than a
  rectangular bounding box. Arrange and handles still use the transform box.
- In X11, Vector Drawing's left toolbox and Draw menu include Line and Curve;
  DTP has the same tools via Insert and the toolbox. Drag endpoints for a
  straight line or preset cubic; use Path commands to supply arbitrary
  normalized contours, e.g. `fill M 0 0 C 0 10000 10000 10000 10000 0 Z`.
  Object > Convert to Path converts rectangles exactly and ellipses to
  four cubic approximations. TUI Layout has Add Line, Add Bezier, Path
  Commands, Convert to Path; the terminal draws a coarse cell preview.
- Portable and Cairo PDF backends preserve cubic commands and even-odd fill;
  Vector Drawing SVG exports use native M/L/C/Z rather than flattening.
  Existing shape exports remain unchanged. Path-containing DTP and Vector
  documents use ARDPG11; documents without paths retain their previous version.
- Structural creation and conversion use the existing history barrier; movement,
  resize, rotation, and color use the existing Undo mechanism. Full interactive
  node editing, reversible path deltas, variable stroke width, simultaneous
  fill/stroke, Boolean operations, gradients and general SVG import remain
  future stages. No new toolkit or graphics library dependency was added.

V1 and initial V2 rendering were implemented in the first path revision.
The V2/V3a extension below implements variable stroke width, Pen and independent
node/control editing; advanced V2–V6 features remain staged. Review the Xara LX-inspired [layer study](DTP-LAYER-STUDY.md) and
[engineering study](CAD-ENGINE-STUDY.md) for patterns; write an original
Apache-2.0 implementation, not a port of another program.

Development order: path storage and tests before pen UI; PDF/SVG backends
before expanding edit commands; then migrate DTP objects incrementally.
Keep the [Unified Engine](UNIFIED-ENGINE-PROJECT.md) as the transaction,
constraint, dependency and resource foundation.

## V2/V3a — integrated Pen, Node and stroke controls

The architectural reference is deliberately hybrid: Xara LX's operation and
temporary-edit separation, and Inkscape's geometry/interaction separation.
Keep the original Apache-2.0 C implementation rather than importing either
application, their UI, or a new mandatory geometry toolkit.

Reference material:

* [Xara LX path change operation](https://downloads.xara.com/opensource/doxygen/html/classObjChangePathEdit.html)
  distinguishes a transient edited path from the committed document node.
* [Xara ModifyElementAction](https://downloads.xara.com/opensource/doxygen/html/classModifyElementAction.html)
  and [ModifyPathAction](https://downloads.xara.com/opensource/doxygen/html/classModifyPathAction.html)
  show the value of granular coordinate undo versus bulk geometry undo.
* [Inkscape Pen Tool](https://inkscape-manuals.readthedocs.io/en/latest/pen-tool.html)
  and [Node types](https://inkscape-manuals.readthedocs.io/en/latest/node-types.html)
  guide click/drag control behavior and later continuity constraints.
* [lib2geom](https://wiki.inkscape.org/wiki/Lib2geom) separates geometry algorithms
  from rendering. AVE retains its compact C kernel for this revision.

Current controls (shared by DTP and Vector Drawing):

* Native Toolbox: **Pen** click places a corner; drag places an outgoing
  tangent. Enter finishes an open stroke, C closes it, F creates a filled
  contour, Backspace removes the last pending node and Esc cancels. Clicking
  the initial node also closes a contour with at least three nodes.
* **Node** shows endpoints and cubic control handles; select a path, drag
  an individual handle, or use Tab and arrows for keyboard nudges.
  Live editing draws a transient wire overlay without editing the stored object.
  The object geometry is updated once, on release; Esc discards the preview.
  Edits currently clamp to the object's normalized transform rectangle.
* Object Inspector exposes **Stroke** width (1–40 logical page units,
  independent of zoom and object resizing), Nodes and Edit Path. Command
  dialogs accept `stroke 7 M 0 0 C 3000 0 7000 10000 10000 10000`.
  Legacy single-color paths use exclusive fill or stroke; the shared explicit style below supports both.
* Terminal **Path** menu (Alt+T): Pen Tool accepts page-coordinate groups
  `open 30 40 30 40 140 80 180 80 220 140 220 140` (anchor x/y,
  outgoing handle x/y; equal coordinates indicate a corner). Prefix
  `close` or `fill` to close the contour. Node Tool uses Tab and arrows,
  marks nodes on the terminal canvas, and Esc returns to object selection.
  Exact path editing and stroke width are available in the same menu.
* Pen insertion uses one structural Undo record with stable object ID.
  Node editing initially stored an index and before/after coordinate pair; the constrained-node stage below uses bounded atomic path snapshots;
  width stores the prior and next scalar; bulk replacement swaps a bounded
  path snapshot. Locked/hidden paths reject changes.
  Ordinary shape creation/conversion and deletion retain the previous
  structural history contract.

Without groups, ARDPG12 is written only for documents that use non-default stroke widths. Documents containing groups use ARDPG13 unless they need persistent node constraints (ARDPG14).
Older ARDPG11 paths load at width 2; files with default widths retain the
previous format. Real vector PDF/SVG output and clipped X11/TUI raster output
all consume the same width. The existing 128-segment limit remains; at most
126 pen anchors leave room for a curved close and CLOSE.

Next: shape-preserving segment split/join/delete, smooth/symmetric and
auto-smooth node constraints, multi-node selection, rebasing the normalized
frame when dragging outside it, simultaneous fill/stroke and style flags,
then exact cubic Boolean operations. These are not implemented in V3a; the bounded polygon Boolean stage is described below.

## Shared Selection and Groups

See [Selection & Group Engine](SELECTION-GROUP-ENGINE.md) for the persistent
container model, selection scopes, controls and staged restrictions.


## Shared Precision engine

Implemented for both **DTP** and **Vector Drawing**, without a new library or
file-format version. Both frontends use the same C geometry and history code.

* X11: the magnet icon in the left toolbox and **Object > Precision Palette**
  open the inspector. **Smart Snap** (Ctrl+M), Object/Page/Grid toggles,
  tolerance (1–20 screen pixels) and grid spacing (5–100 logical units) are
  live controls. During movement, green guides display the matched axes;
  tolerance is converted using current zoom. Snapping defaults to off, with
  all three target types enabled, 6 px tolerance and 10-unit grid.
* Terminal: **Precision** (Alt+R) opens the magnet, independent source switches,
  arrange selection and four Boolean commands. Arrange palette: M toggles
  snapping, B/I/D/X invoke Union/Intersection/Subtract/XOR. Ctrl-drag the
  selected objects; a regular drag moves one object or a selected group
  outside Arrange mode. Guides appear as terminal lines. TUI uses a
  6-logical-unit tolerance and 10-unit grid. Keyboard nudges remain exact.
* The solver chooses the closest edge/center match independently per axis
  using true path extrema, visible objects/groups in the active scope, page
  edges/center and grid. Ties favor objects, then page, then grid. Moving
  members and hidden targets are excluded; visible locked objects can be
  reference guides. Snapping is advisory and never overrides page limits.
* Select exactly two editable filled **root** rectangles, ellipses or closed
  paths on the same page and layer. Click Union, Intersect, Subtract
  (back minus front), or XOR. The result is one editable filled compound
  path, using the back object's identity, paint order and color. Both
  operands return with one Undo; Redo restores the result. Empty, ambiguous,
  excessive-complexity or unsupported results leave the document unchanged.
* Straight contours are split at intersections; even-odd coverage selects
  result boundaries, which are joined into closed contours. Curves are
  approximated with line segments (0.25 logical-unit flattening tolerance
  before native coordinate quantization). The existing 128-command path
  limit remains; this is not exact cubic clipping. Stroked/open paths and
  group Boolean operations are not yet supported. ARP save/reopen, editable
  SVG and vector PDF use the existing path infrastructure.

Regression coverage: `tests/test_precision.c` exercises the actual shared
motor, including holes, overlap, disjoint/touching geometry, rotated ellipses,
undo/redo, persistence and snapping scope. `tests/test_precision_ui.c`
drives real palette events through the mock X11/Kolibri syscall adapter.
The Tvision PTY suite exercises the Precision menu and save/reopen where
the optional SDK is available.


## Node topology and constraints (shared C engine)

- **X11:** select a path and choose the existing Node toolbox icon. The right
  Node Tool inspector now replaces object geometry controls while editing:
  All/Clear, Corner, Smooth, Symmetric, Split Next, Delete Node. Shift-click
  toggles anchors, Tab selects the next handle, Shift-Tab cycles without
  clearing the selection, Space toggles the current anchor, A/N select/clear.
  Drag selected anchors together, or use arrows. C/S/Y set node kind; I or
  Insert splits the next segment; Delete removes the selected node. The
  original width and Edit Path controls remain available.
- **TUI:** Path > Node Tool; the same commands are also exposed through
  the Path menu and real sidebar buttons. Tab/Shift-Tab/Space select; arrows
  nudge, A/N, C/S/Y, I and Delete are connected to the shared transactions.
  The terminal cells identify smooth (s), symmetric (Y), selected (*) and
  active (@) nodes. Delete in Node mode is distinct from deleting the object.
- **Corner** leaves incoming and outgoing controls independent. Smooth
  keeps opposite collinear directions and preserves the other handle length
  during control edits. Symmetric mirrors the control with equal length.
  Straight adjacent segments are promoted to cubic when needed. Constraints
  require two explicit adjacent spans; an open endpoint or implicit closing
  edge is rejected. Explicit closing endpoints share their MOVE anchor.
  Coordinate bounds remain the normalized frame; invalid movement is rejected
  atomically rather than independently clipping tangent handles.
- Midpoint splitting uses De Casteljau for cubics (normalized integer rounding
  only), and a midpoint for lines/implicit closing edges. Adjacent symmetric
  endpoint modes become smooth if splitting shortens one handle. The newly
  split cubic anchor is smooth. Deleting a node joins remaining endpoints
  with outer control handles or a line; deletion is intentionally shape-changing,
  not a curve-fitting operation. Closed contours retain at least three distinct
  anchors and the closed MOVE seam cannot yet be deleted.
- All these commands record one bounded path snapshot per logical edit;
  Undo and Redo swap the exact previous path including node metadata and
  stroke width. No document or raster asset is copied. Selection remains
  transient. Paths have at most 128 commands.
- **ARDPG14** is written only if at least one persistent non-corner node
  exists; previous ARDPG11/12/13 files load with Corner defaults and corner-only
  documents retain their prior versions. Extended path-command text uses
  optional `S` or `Y` after an endpoint; e.g.
  `stroke M 1000 1000 C 2000 3000 4000 4000 5000 5000 Y C 6000 6000 8000 8000 9000 9000`.
  PDF and SVG retain actual cubic geometry; ARP retains editor-specific
  constraints. Older binaries cannot read ARDPG14.
- `test_nodes.c` checks split geometry, constraints, multi-anchor moves,
  closure, rejection, history and ARP/SVG/PDF. `test_node_ui.c` executes
  actual Node palette events in the syscall mock; the optional Tvision PTY
  test exercises terminal controls.


### Shared opaque Fill & Stroke

- DTP and Vector use the same compact seven-field paint record, independent of
  path geometry. Fill-only, stroke-only and combined opaque RGB are supported;
  at least one is enabled. Open contours cannot be filled until closed. Legacy
  shapes and files retain their original color and rendering until explicitly edited.
- **X11:** select a rectangle, ellipse or path; open the Paint tool, Object > Fill
  & Stroke, or the inspector's Fill/Stroke button. Toggle each paint, choose a
  swatch or enter six RGB hex digits, adjust width (1–40 logical units), cycle
  solid/dash/dot, butt/round/square caps and miter/round/bevel joins. Reset restores
  the underlying legacy style. Each edit is one Undo/Redo step.
- **TUI:** Path > Fill & Stroke Palette; F/S toggle fill/stroke, -/+ adjusts
  width, D/C/J cycle dash/cap/join, R restores legacy. Path > Paint Values accepts
  e.g. `both D03020 174AB0 7 dash square bevel` or `legacy`. The canvas
  uses distinct character marks for fill and stroke, not exact RGB preview.
- The software stroker uses bounded flattened contour primitives, cumulative
  dash phase per contour, even-odd filling, round/butt/square caps and
  miter (limit 4)/round/bevel joins. Dash intervals are 3×width on/2×width off;
  dots are 1×width on/2×width off. Hit testing follows painted pixels, including
  gaps. Bounds conservatively include stroke extensions. Zero-length segments
  do not generate a standalone dot in the portable renderer.
- PDF uses native path paint and stroke commands; the optional Cairo backend
  uses matching native stroke settings. Vector SVG uses editable paths and
  style attributes, not raster images. DTP PDF shares the same paint engine.
- ARDPG15 is emitted only when an object uses explicit paint. The reader
  accepts older revisions unchanged; older builds cannot read ARDPG15. No
  new link dependency. Gradients, opacity and blend modes are not implemented
  in this stage.
