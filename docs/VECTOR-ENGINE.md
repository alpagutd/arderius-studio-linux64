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

V1 is implemented with initial V2 rendering; V3–V6 and the remaining V2 style
controls are proposals. Review the Xara LX-inspired [layer study](DTP-LAYER-STUDY.md) and
[engineering study](CAD-ENGINE-STUDY.md) for patterns; write an original
Apache-2.0 implementation, not a port of another program.

Development order: path storage and tests before pen UI; PDF/SVG backends
before expanding edit commands; then migrate DTP objects incrementally.
Keep the [Unified Engine](UNIFIED-ENGINE-PROJECT.md) as the transaction,
constraint, dependency and resource foundation.
