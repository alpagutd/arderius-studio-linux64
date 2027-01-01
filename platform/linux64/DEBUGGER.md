# Linux64 source debugger

The IDE uses one dynamic debugger model and a four-tab source panel for two
backends: GDB/MI for native C and Free Pascal, and Lua's own debug hooks in the
separate Lua runner. No debugger engine is loaded into Office or Media.
GDB is discovered on PATH; Lua debugging uses the built Studio runner.
The [headless Debug Server](DEBUG-SERVER.md) now reuses this backend and model
through the account-specific Job Server, including SSH/JSON control and
private evidence reports.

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
Breakpoints and watches persist between runs and are included in SQLite project saves. Reopen the saved project to restore them. Standalone buffers retain settings until the IDE exits. Breakpoints are edited between sessions. Lua values are summarized
for display; complex values are not recursively expanded. Lua watch lookup
does not run expressions or table metamethods. GDB function calls during
expression evaluation are disabled.

Lua debugging currently follows the main Lua thread and cooperatively pauses
on line/instruction hooks; native calls that do not return and coroutine
execution are not fully observable. Interactive stdin is not implemented.
GDB output is available in Compiler Messages. Native multi-file build projects, thread switching, native continuous/reverse execution recording, attach/remote debugging and a graphical variable tree remain future work. The thread view is inspection-only. The memory view reads 64 bytes per request (enter a new address to advance). Stop Trace records observed debugger stops, not every native instruction.
The runner uses normal user privileges, so only execute trusted source.

## Verification

Run `bash platform/linux64/ide-build.sh --test`. The host tests drive the
actual IDE menu callbacks and real child processes: C compilation/execution,
conditional GDB breakpoint and watch, Free Pascal DWARF source breakpoint,
Lua stepping, stack-frame selection, runtime error inspection, pause and
session exit. GDB and Free Pascal are required in CI, but may be absent on a
local development machine. Native X11 smoke and acceptance tests are separate
from the menu-dispatch tests.

## Verification workbench: AI writes, Arderius verifies

From **Build > Verify**, use the saved C, Pascal or Lua source. Analysis
runs in an IDE-owned child process; optional native utilities are found on
PATH. They are not loaded by Office/Media or needed for normal editing.

| Action | C | Pascal | Lua |
|---|---|---|---|
| Execution Benchmark | wall, CPU, RSS | wall, CPU, RSS | wall, CPU, RSS |
| Runtime Memory Checks | GCC AddressSanitizer + UBSan | FPC heaptrc, range/overflow/I/O checks | not applicable |
| Valgrind Memcheck | optional | optional | optional (native interpreter allocations) |
| Source Coverage | gcov line/branch report | not yet | main-thread line hits, discovered executable lines |
| Function Profile | gprof function call/sample profile | not yet | function calls and Lua instruction samples |
| Lua Line Trace | — | — | explicit line event log, main thread |
| Regression Suite | compiled program | compiled program | script runner |

The compiler and runtime output is preserved through verification phases.
The scrollable message view reads pages from the whole disk log, and clicking
recognized file/line diagnostics or gcov source lines navigates to source.
Home/End jump to start/follow the tail. Runtime crash reports include actual
process signals; **Build > Debugger > Run and Catch Error** pauses on native
signals and Lua runtime errors. Memory checks are not a proof of correctness;
a completed tool invocation is not a guarantee of zero bugs, especially FPC
heaptrc which can report leaks while exiting successfully. Valgrind is
optional and much slower than ordinary execution. GCC sanitizer and coverage
require the matching compiler runtime/tools; missing tools fail visibly.

### Regression suites

Create a template in Verify, or write a UTF-8 TSV file; fields are separated
by actual tab characters. Each case is an independent process with a
chosen timeout in seconds:

    name    expected_exit    stdin_file    expected_combined_output    timeout_seconds
    smoke   0                -             expected.txt                5

The first line above is descriptive, not part of the suite (comment lines
start with `#`). Input and output fixture paths are relative to the suite
file; `-` means empty input or output. The runner validates all cases before
executing, compares exact stdout+stderr bytes and exit status, reports the
first differing byte, and fails a timed-out case. No shell command is parsed.
Run the same suite again after editing to catch regressions. The timeout
terminates the direct case process; Build > Stop terminates the IDE-owned
process group. Programs that deliberately spawn detached services are
outside the harness contract. Fixtures and expected output are never
overwritten by the runner.

### Evidence export

Export LLM Debug Report creates a new local text file with the actual source
path, last result/signal, elapsed wall and CPU time, peak child RSS, current
debugger model, stop history, selected memory/register/thread observations,
and full compiler, program and analysis log. Existing files are protected.
Review this report for private paths, variables and output before sharing
with any LLM. The IDE does not send data over the network or include the
entire source automatically. This is diagnostic evidence, not automatic
AI-generated patches or a proof of correctness.

Wall time includes IDE polling latency; CPU and RSS come from wait4 for
the reaped child (not total concurrent system memory). gprof is an
instrumented sample/call-count report, not a low-overhead system profiler.
Lua samples count hook instruction intervals rather than CPU time; function
entries on the same source line are grouped, and functions never entered
are not included in the coverage denominator. Script coroutine and native
C-extension execution and scripts replacing the hook are not fully covered.
