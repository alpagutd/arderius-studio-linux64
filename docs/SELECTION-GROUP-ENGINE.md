# Shared Selection & Group Engine — DTP / Vector
     
Architecture research: Xara LX [SelRange](https://downloads.xara.com/opensource/doxygen/html/classSelRange.html) and [RangeControl](https://downloads.xara.com/opensource/doxygen/html/structRangeControl.html) separate selection scope from nodes; [OpGroup](https://downloads.xara.com/opensource/doxygen/html/classOpGroup.html) uses structural operations. Inkscape's [Grouping Objects](https://inkscape-manuals.readthedocs.io/en/latest/grouping.html) demonstrates nested containers. Arderius uses independently written C and keeps flat leaf paint order rather than importing GPL code.
     
- One typed, transient selection set stores up to 128 object/group IDs and a current parent scope. A hit promotes the leaf to the direct child of that scope. Hidden/locked layers are not selectable; selector hit testing passes through protected objects.
- Directional marquee uses logical transformed bounds: left-to-right containment, right-to-left intersection. Similar selects siblings of the same kind (or groups). Cycle walks overlapping eligible objects front-to-back.
- Persistent group records share the monotonically increasing frame ID namespace. Parent references are checked for cycles, bounded to 16 levels / 1024 groups, same page/layer and contiguous leaf intervals. Rejected edits do not reorder or mutate the document. The storage is only ID/parent metadata; no duplicate assets.
- Group/ungroup, translation, uniform scale, rotation and Arrange share atomic history entries. Transforms are rejected outside the printable logical canvas instead of individually clamping children. Rotation of text/table/chart frames is unsupported and rejected for mixed groups; resizing text frames changes their layout bounds, not font sizes. Uniform geometry scale does not alter stroke widths. Native ARDPG13 saves groups; readers still accept older ARP versions. SVG exports actual nested g elements; PDF uses unchanged leaf painting.
     
## Controls
     
| Action | X11 | Terminal |
|---|---|---|
| Select | Click | Click / Tab |
| Toggle multiple | Shift-click or Arrange rows | Arrange palette Space/click |
| Marquee | Drag empty canvas | Drag empty canvas |
| Cycle overlapping | Alt-click | Alt-click (terminal support required) |
| Select all / similar | Ctrl+A / Ctrl+Shift+A | Arrange A / S |
| Group / Ungroup | Ctrl+G / Ctrl+Shift+G, Object menu, Arrange buttons | Layout menu, Arrange G / U |
| Enter / leave scope | Double-click or Ctrl-click group, Enter, Esc, palette | Enter / Esc, Ctrl-click where terminal supports it |
| Transform selection | Arrows, +/-, R; group drag | Arrange arrows, +/-, R; group drag outside Arrange |
     
Groups are listed as collapsible-by-scope entries using the existing Objects/Layers and Arrange palettes. The group scope can be entered without flattening or deleting its contents; choose Object (X11) or exit Arrange mode (terminal) for individual member editing.
     
## Scope limits
     
Grouping non-contiguous siblings or objects from different layers/pages is rejected to preserve visible draw order. Parent groups retain at least two direct children. Move to layer, delete and reorder of group members that would break this structure are rejected until ungrouped; whole-group structural deletion/reordering and cross-layer grouping remain future work. Selection box tests transformed bounds, not precise path/ellipse intersections. Group commands are shared C APIs; Lua macro staging for group topology is not yet provided.
     
Regression: test_groups.c checks directional selection, hierarchy, protection, atomic group/ungroup/transform, save/load and SVG/PDF; test_group_ui.c drives the X11-style syscall mock. Terminal tests exercise shared sessions, and real Tvision PTY assertions are included in the SDK-enabled suite.
