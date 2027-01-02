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

V1–V6 are proposals, not implemented features. In particular, Bézier editing,
strokes, Boolean operations, gradients and general SVG import are not present
in V0. Review the Xara LX-inspired [layer study](DTP-LAYER-STUDY.md) and
[engineering study](CAD-ENGINE-STUDY.md) for patterns; write an original
Apache-2.0 implementation, not a port of another program.

Development order: path storage and tests before pen UI; PDF/SVG backends
before expanding edit commands; then migrate DTP objects incrementally.
Keep the [Unified Engine](UNIFIED-ENGINE-PROJECT.md) as the transaction,
constraint, dependency and resource foundation.
