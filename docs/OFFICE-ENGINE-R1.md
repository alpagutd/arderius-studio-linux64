# Office engine revision 1 — reliable data interchange

Based on the Office development snapshot `6f4c639` (unified-icon-toolbar).
The X11, Turbo Vision and headless PDF frontends keep their existing shared C
worksheet model and ARP format. No new runtime dependency is required.

## Implemented

- CSV and plain-text readers consume an optional UTF-8 BOM.
- CSV and SQL/Pivot imports preserve leading-zero integer identifiers and
  integer strings longer than 15 digits as text. Ordinary numbers remain numeric.
  In a cell's input, a leading apostrophe explicitly selects text; the
  worksheet display, PDF, CSV values and Lua `office.cell` omit the marker.
  `sheet_input` and Lua `office.input` still expose the original editable input.
- CSV import continues to evaluate an unquoted leading-equals formula. A
  quoted leading-equals field is literal text; exporting that literal quotes
  it for re-import by Arderius. This is not a protection guarantee for other
  spreadsheet programs. CSV is a value interchange format, not a typed ARP
  replacement: a forced-text ordinary number may become numeric on re-import.
- CSV writes original numeric literal spelling (e.g. 12.3400). Calculated
  values use 15–17 significant digits as needed for double round-trip;
  large calculated integer values use scientific notation if needed to avoid
  being reclassified as identifiers.
- MOD now follows the divisor's sign for nonzero results, including negative
  operands; zero divisors retain the existing division error.

Existing ARP files and undo/redo remain compatible. CSV formulas are exported
as calculated values, not executable formulas. The native ARP format preserves
the original cells and text marker. SQL's current string result adapter cannot
reliably distinguish every database field's storage type; ambiguous identifiers
are conservatively preserved rather than silently rounded.

## Regression coverage

`studio-preview/media-workspace-next/build-host.sh` exercises CSV/TXT, native
ARP save/load, literal formulas, negative MOD, decimal spelling, SQLite/Pivot
integration via the Linux tests and existing Office workflows. The terminal
core and Lua tests verify the same data semantics, not a separate formula engine.
Full native TUI acceptance remains the responsibility of the corresponding CI.

## Natural next steps

- Improve typed formula values and separate parsing from evaluation before
  installing an incremental dependency graph for exact cells and ranges.
- Add user-controlled CSV column types, separator/decimal conventions and
  explicit formula import choice; extend interoperable ODT/XLSX adapters.
- Improve shared Word/DTP text storage and paragraph-level layout caching.
  Keep Pango/Cairo as the optional existing typography backend.

Architecture study: [AbiWord piece-table and layout documentation](https://github.com/AbiWord/abiword/tree/master/src/text)
and [Gnumeric formula/dependency source](https://github.com/GNOME/gnumeric/tree/master/src).
The implementation is original Arderius C/C++ changes; no GPL source was copied.

See the [Office engine roadmap](OFFICE-ENGINE-ROADMAP.md) for the subsequent revision and design priorities.
