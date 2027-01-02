# Office engine roadmap

Arderius is a lightweight C office suite, not a port or a visual clone of
AbiWord or Gnumeric. Keep one document/worksheet model for Turbo Vision,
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
- Study behavior and architecture; write original implementations and
  regression cases. AbiWord and Gnumeric are GPL projects. Do not import
  their GPL code into the Apache-2.0 core, or change the repository license.
  Existing optional libraries keep their own licenses.

## Implementation order (small useful releases)

| Revision | Engine work | User-visible acceptance |
| --- | --- | --- |
| R1 (implemented, candidate) | CSV/TXT/SQL identifiers, BOM, explicit text marker, MOD semantics | Codes and long IDs survive import, native save, export, PDF and Lua. |
| R2 (implemented in candidate) | String-valued formulas, quoted literals, concatenation, text comparisons, lazy string-aware IF, quoted-reference-safe fill | Stock and customer codes can be calculated, selected, copied and exported without numeric coercion. |
| R3 | Explicit Boolean type and small parsed expression tree (AST); typed function signatures; parse once per changed formula | TRUE/FALSE behave consistently; syntax errors are diagnosed also in inactive branches without evaluating them; existing numerical and string tests still pass. |
| R4 | Reverse dependency index for cells and sparse ranges; dirty propagation, cycle handling, transaction-based edits | Changing one cell recalculates affected formulas only; insert/delete, paste, undo/redo and changing ranges never leave stale results. |
| R5 | Workbook model with stable sheet IDs, multiple sheets, named ranges, cross-sheet references, date/number format separation | Users can maintain linked sheets with names, totals, dates and identifiers; native save/load maintains links. |
| R6 | Word/DTP incremental editing: piece table or equivalent segmented story representation, stable rich-text spans, shared edit transactions | Long documents can be edited in the middle without losing formatting or duplicating entire documents in undo. |
| R7 | Paragraph layout cache, incremental pagination and font metrics; common page geometry, print and PDF | Editing a paragraph reflows only affected layout; page breaks and font selection match PDF output. |
| R8 | Interchange and user workflows: CSV column typing and locale settings, ODT/RTF and XLSX import/export in separately testable adapters | Documents round-trip supported text, styles, formulas and page settings; unsupported content is reported rather than silently lost. |

R3/R4 are next, not completed. Word and DTP can share R6/R7 work without
waiting for advanced spreadsheet interchange. Favor practical user feedback
(imported inventory, invoices and long multi-page documents); avoid
time-consuming repetitive benchmarking. Establish a baseline and remeasure
at significant release milestones. Keep existing optional Pango/Cairo
typography and LAPACK math backends; no GTK/Qt dependency in the core.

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
  collation; text and numbers are distinct. Logical results remain numeric
  until R3.
- Formulas are stored as before in ARP. Computed strings are owned by cell
  caches and discarded when worksheet input changes; formula results have
  a 1 MiB limit, with a 4 MiB temporary allocation budget per expression.
  All cache invalidation is still global, with lazy evaluation; R4 will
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
