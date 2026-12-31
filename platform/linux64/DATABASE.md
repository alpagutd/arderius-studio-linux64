# Arderius shared SQLite workspace — Linux64

**IDE and Spreadsheet use one SQL engine.** This is a development preview
and deliberately keeps user databases separate from IDE project/catalog
databases. The Linux-only user-query extension of the existing SQLite
adapter is dynamically loaded; no new bundled SQLite distribution or LLM.

## IDE

Click **Database** in the upper palette (or Database > Database Palette).
The right palette has New/Open/Close, Tables/Views, Table Fields, an SQL
editor, Execute, and Create/Insert/Select/Update/Delete starter statements.
Enter in the SQL dialog stores a statement; **Execute SQL** runs it.
Inspect the bounded result grid and use Next Columns for wider results.
The IDE will not replace its own currently open project DB or Wizard catalog.

In Application Wizard select a category (Accounting, Inventory, Sales,
Invoicing, CRM, Personnel, Library, Education, Data Editor, Reporting or
General Application) and enable **Data off**. The Data mode uses C because
this native data-bound GUI generator is presently C-only. Select palette,
layout, CRUD/Add/List/Browse mode and all/core fields, then Generate a new
`.c` source. No original source is overwritten. The SQL catalog owns typed
database recipes, not the generated data; the source is editable.

Build > Run compiles and opens the C data application, using the same small
X11 adapter and `db_model` / `db_app` library. Add, choose a row to update,
search, paginate and confirm deletion, depending on the operation preset.
The application persists records in its own local SQLite DB (default
`<table>.db`, or `--db path`). Existing databases must match the expected
schema. CLI operations are also available with `--db path add ...`, `list`,
`search text`, `update id ...`, and `delete id`. Inputs are parameterized,
integer fields are validated, and example monetary fields are integer
minor units, not floating-point balances or a double-entry accounting system.

## Spreadsheet

Click **Database** in the upper spreadsheet palette. Its right palette
provides the same connection/schema/editor/execute controls, plus Import
Result, Pivot Table and Import Pivot. Select an empty destination cell.
An import is one grouped Undo operation and refuses to overwrite a cell.
External text that looks like a formula is escaped rather than evaluated.

For Pivot Table enter a table, row field, optional column field, value field,
optional equality filter field/value, and choose SUM, COUNT, AVG, MIN or MAX
(click the aggregate field or press Space). COUNT counts matching rows.
**Build Pivot** performs the grouping in SQLite; **Import Pivot** creates
a cross-tab (or one-dimensional grouped summary) in the worksheet. The
current database connection and pivot specification are session-only;
the imported cells can be saved normally. Rebuild to refresh. There is
no claimed persistent live query connection or full spreadsheet pivot engine.

## Boundaries

- Query previews are limited to 14 rows, 8 columns and bounded cell text.
  Truncated results cannot be imported as complete tables or pivots.
  Use a narrower filter or SQL LIMIT. Long-running queries have a VM budget.
- Execute accepts one SQL statement, not scripts, cross-database attachment,
  extension loading or transaction control. User database edits are explicit
  actions; worksheet Undo only undoes worksheet imports, not SQL writes.
- Source/database creation protects existing files; generated CRUD uses
  prepared statements. The GUI is presently a simple ASCII input and
  bounded data grid. The catalog fields and operations can be customized in
  generated C; arbitrary visual schema editing and multi-table relations
  remain future refinements.
- KolibriOS / Win32 adapters have not been changed. No system clipboard or
  full Pascal/Lua database form generator is implied.

## Validation

`bash platform/linux64/build.sh --test` runs the original shared regression
suite, the real IDE menu dispatch, user schema/CRUD/query isolation,
and Spreadsheet palette result and pivot import tests. Native CI also
drives the generated GUI C app and Spreadsheet with X11 events and
verifies real SQLite and CSV contents.
