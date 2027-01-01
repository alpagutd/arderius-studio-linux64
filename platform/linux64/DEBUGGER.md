# Linux64 source debugger

The IDE uses one dynamic debugger model and a four-tab source panel for two
backends: GDB/MI for native C and Free Pascal, and Lua's own debug hooks in the
separate Lua runner. No debugger engine is loaded into Office or Media.
GDB is discovered on PATH; Lua debugging uses the built Studio runner.

## Workflow

1. Save the current source. Click the narrow left source gutter or choose
   Build > Debugger > Toggle Breakpoint at the cursor.
2. Choose Run with Breakpoints or Run to Cursor. Native compilation uses
   debug information and disables optimization; Lua executes the saved script.
3. The paused source line is highlighted in the current saved file. Select
   Locals, Watches, Call Stack or Breakpoints in the lower panel.
4. Add Watch... accepts a GDB expression for C/Pascal or a local/upvalue/global
   identifier with optional dotted raw table fields for Lua. Watches are
   refreshed at each stop and when the selected stack frame changes.
5. Click a stack frame to select it and navigate to its source, or click a
   breakpoint row to navigate. Unsaved changes are protected.
6. Continue (F5), Step Out (F6), Step Into (F7), Step Over (F8), Locals (F9),
   Call Stack (F10), Pause and End Session control the actual running process.
   Build > Stop forcibly stops the current IDE-owned process group.
7. For native C/Pascal, Breakpoint Condition... sets a GDB condition at the
   cursor. Use an empty condition to remove it. Conditional breakpoints are
   not yet supported in Lua. Lua runtime errors pause before stack unwinding.

The panel pages dynamically allocated lists; it does not truncate the number
of breakpoints, watches, locals or stack frames to the on-screen row count.
Session breakpoints and watches persist between runs but not across IDE
restarts. Breakpoints are edited between sessions. Lua values are summarized
for display; complex values are not recursively expanded. Lua watch lookup
does not run expressions or table metamethods. GDB function calls during
expression evaluation are disabled.

Lua debugging currently follows the main Lua thread and cooperatively pauses
on line/instruction hooks; native calls that do not return and coroutine
execution are not fully observable. Interactive stdin is not implemented.
GDB output is available in Compiler Messages. Native multi-file build projects,
thread/register/memory views, persistent workspace breakpoints, profiling,
attach/remote debugging and a graphical variable tree remain future work.
The runner uses normal user privileges, so only execute trusted source.

## Verification

Run `bash platform/linux64/ide-build.sh --test`. The host tests drive the
actual IDE menu callbacks and real child processes: C compilation/execution,
conditional GDB breakpoint and watch, Free Pascal DWARF source breakpoint,
Lua stepping, stack-frame selection, runtime error inspection, pause and
session exit. GDB and Free Pascal are required in CI, but may be absent on a
local development machine. Native X11 smoke and acceptance tests are separate
from the menu-dispatch tests.
