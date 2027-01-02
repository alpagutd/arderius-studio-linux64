# Engineering lessons from CadZinho for Arderius Studio

**Scope: no new CAD application or CAD format implementation.** CadZinho is
an architectural reference for improving the existing Studio engines: DTP,
IDE Form Designer, Office drawing objects, DAW and Video Maker. Study
[CadZinho](https://github.com/zecruel/CadZinho), a compact C/Lua program,
at pinned source [7d95da3](https://github.com/zecruel/CadZinho/tree/7d95da3826963f38028943208e04764f4d476468).
The source has MIT-licensed components, but third-party dependencies and
bundled assets have separate terms. No upstream code or assets are imported
by this study. LibreCAD is another design reference, not a drop-in dependency.

## Lessons and direct Studio adaptations

| Source-grounded observation | Existing Arderius basis | Adaptation |
| --- | --- | --- |
| [DXF entity and storage](https://github.com/zecruel/CadZinho/blob/7d95da3826963f38028943208e04764f4d476468/src/dxf.h#L93-L141): separate entities, geometry, layer and attributes. | DTP Frame IDs and ArLayer; media track and part IDs. | Shared stable selection references and a typed property contract. Use IDs instead of array positions in inspector and multi-selection. No DXF requirement. |
| [Geometry math](https://github.com/zecruel/CadZinho/blob/7d95da3826963f38028943208e04764f4d476468/src/dxf_math.h): double-precision transforms and geometric tests. | core/geometry.h uses logical integer rectangles; viewport.h handles fit/zoom/pan. | Improve internal transform calculations using double precision and round once at existing document/render boundaries. Numeric X/Y/W/H, rotation, alignment, distribution and proportional sizing. Keep file formats and exact time/sample/cell coordinates unchanged. |
| [Derived render graph](https://github.com/zecruel/CadZinho/blob/7d95da3826963f38028943208e04764f4d476468/src/dxf_graph.c#L4062-L4083): separate derived render data. | Shared page renderer and rasterized preview. | Cache geometry bounds and static preview data keyed by object/content/view generation; invalidate affected objects, not the whole document. PDF stays authoritative for print. |
| [Selection](https://github.com/zecruel/CadZinho/blob/7d95da3826963f38028943208e04764f4d476468/src/dxf_graph.c#L4271-L4373): a linear scan with visibility checks. | page_hit, ar_hit, ar_shape_hit, stable IDs. | Broad bounds filter then exact shape/handle hit test; selected object and locked/hidden policy consistent with layer state and undo. Benchmark before adding a spatial index. |
| [Snap modes](https://github.com/zecruel/CadZinho/blob/7d95da3826963f38028943208e04764f4d476468/src/dxf_attract.h#L10-L27) and [candidate tests](https://github.com/zecruel/CadZinho/blob/7d95da3826963f38028943208e04764f4d476468/src/dxf_attract.c#L2024-L2070): nearby candidates and exact snap checks. | DTP logical viewport and object bounds, RAD form geometry, media time view. | DTP and RAD: grid, guides, edges, centers, smart spacing with zoom-independent screen tolerance and visual guides. DAW/Video: adapt the candidate-selection idea to beat, marker, clip edge and frame boundaries, keeping their domain-specific integer precision. |
| [Grouped changes](https://github.com/zecruel/CadZinho/blob/7d95da3826963f38028943208e04764f4d476468/src/dxf_create.c#L237-L281): old/new records undo in groups. | core/history.h provides bounded command deltas. | Preview drag transiently, commit once, Esc cancels; group align/distribute, resize and multi-object edits into one Undo step. Prevalidate changes and allocate before committing. |

## Priorities for the existing Studio product

1. **Shared snap and alignment:** DTP and IDE Form Designer first. Draft a
   small backend-independent candidate matcher, deterministic tie breaks,
   snap-to-grid/edge/center/guide, screen-space tolerance projected to the
   application coordinate domain. Add focused geometry and zoom tests.
2. **Selection and property inspector:** consistent typed properties,
   single/multiple selection, numeric position/size/rotation, layer-aware
   eligibility, keyboard and mouse parity. Connect to existing command
   dispatch and Lua rather than duplicate tools across palettes.
3. **Transactional pointer gestures:** begin/update/commit/cancel for drawing,
   drag, resize and splitter manipulation; preview before commit and exactly
   one document undo entry for a completed multi-object move.
4. **Incremental render:** cached bounds and selective invalidation for DTP,
   form designer, charts and video preview; benchmark CPU/memory, retain
   canonical PDF/SVG output accuracy.
5. **Timeline reuse:** snap engine concepts and undo discipline for MIDI/audio
   and video editing, not CAD geometry units. Existing sample/tick/frame
   coordinate types remain authoritative.

CadZinho is useful precisely because these mechanisms are not CAD-specific.
Do not add engineering drawing, DXF, dimensioning, CAD blocks or a new CAD
product to the Studio roadmap unless explicitly requested in another task.
