# Headless Debug Server — Linux64 (phase 4)

A debug session is a real Job Server job, not another debugger
implementation. The worker launches the existing IDE's GDB/MI or
Lua-hook backend and its shared debugger model in a dedicated process.
No X11, Tvision, desktop session or network-facing debugger port is needed.

```text
SSH user / CLI
    |
    +-- arderius-job submit [initial line] -> SQLite queue -> account worker
    |                                                       |
    |                                                       v
    +-- arderius-debug RESULT_DIR commands ------> private debug session
                                      typed FIFO / status.json
                                               GDB/MI or Lua hooks
                                               report.txt
```

## Build and use

Build the IDE's Lua runner and assets, account launcher and queue:

```sh
bash platform/linux64/ide-build.sh --headless
bash platform/linux64/team-build.sh
bash platform/linux64/job-build.sh
```

Install system GCC/GDB for C, and Free Pascal/GDB for Pascal. Lua uses the
existing Studio runner. The queue now includes the optional
`arderius-debug` executable; its standalone build is `debug-build.sh`.
Missing tools fail visibly. For native RAD projects, build the full IDE to
supply the existing RAD runtime and assets.

Initialize an account/workspace and start a broker and worker in separate
shells as described in [JOBS.md](JOBS.md). For example, with the saved
`main.c` inside workspace `example`:

```sh
J="$PWD/build/linux64/arderius-job"
D="$PWD/build/linux64/arderius-debug"
$J submit example c-debug main.c 4
$J status 1
```

Use the job ID returned by submit, not necessarily 1. The optional final
argument sets the starting source breakpoint (default 1); specify a known
executable line for native code. The worker claims the job, compiles native
code with debug symbols and optimization disabled, or starts a Lua debug
session. While the worker runs, status gives a private, randomly suffixed
`result_dir`. With that identifier in `R`:

```sh
$D "$R" status
$D "$R" watch total
$D "$R" break 12
$D "$R" next
$D "$R" status
$D "$R" stack
$D "$R" frame 1
$D "$R" report
$D "$R" continue
```

The result is an asynchronous debugger interaction: command JSON
`accepted:true` means the typed request was accepted by the frontend,
**not that the debugger has reached the requested state or confirmed a
breakpoint**. Poll the observed state/stop revision before continuing.
A backend error is visible in the status message. Source breakpoints are
requested in the job's main saved source; other existing project files are
not exposed as arbitrary path arguments. `break LINE CONDITION` is native
GDB only; Lua rejects conditions. Initial breakpoint uses the existing
run-to-cursor behavior. Breakpoint removal, persistent editing across
sessions and graphical queue controls remain future work.

Available commands:

| Command | Operation |
| --- | --- |
| status | Observed running/paused/exited/compiling/resuming state, line, stop reason and JSON inspection model |
| step, next, finish, continue | Into, over, out, resume |
| pause | Interrupt active execution (Lua at cooperative hook) |
| locals, stack, frame N | Inspect variables and call stack, select a frame |
| watch EXPR | Native GDB expression or Lua raw identifier/table.field; no Lua expression evaluation |
| break LINE [CONDITION] | Request source breakpoint while paused |
| registers, threads, memory EXPR | Native GDB inspection (64-byte memory request) |
| report | Save a fresh diagnostic text report; return its filename |
| end | Stop the session deliberately (exit 130, not a successful program execution) |

After natural exit, the helper captures the **debuggee** exit code rather
than treating GDB's own exit as a successful program. An unknown outcome
fails explicitly. GDB is closed and final `status.json` and `report.txt`
remain in the job result directory. `arderius-job cancel ID` cancels an
active or queued session; the worker first allows the helper to close and
save evidence, then enforces its best-effort process group cleanup.
Reports may include private paths, local values, output and addresses.
Review before sharing; no automatic transmission occurs.

## Isolation and data

The same normal Linux account owns the result directory (0700), private
FIFO/lock and reports (0600). The central broker authenticates Job Server
requests via OS UID. The debug client validates the private root and
result directory, uses a single-client lock, and sends only typed commands
with bounded entries through the per-session FIFO. No arbitrary shell,
raw MI, PID attach or remote GDB target is exposed. Disconnected SSH clients
can reconnect with the same account while the worker is alive. Requests
without an acknowledgment have an unknown outcome; inspect status rather
than retrying blindly. The worker enforces its existing wall/CPU/address
space policies. An interactive pause counts toward wall time (adjust
`--wall` to fit the session). Both UI and server share the existing
debugger parser/model. For native queued sessions the inferior's terminal
output is captured separately from MI records to avoid treating program
output as debugger responses.

These are account-level and process-lifecycle controls, **not a sandbox
for untrusted code or a malicious same-UID user**. Source and executables
run with the user's normal permissions; GDB expressions may have side
effects even with function calls disabled. Process groups, parent-death
signals and graceful cleanup handle ordinary exits, not deliberately
detached or malicious descendants. No aggregate cgroup quota or dynamic
capability restriction is claimed. Lua hooks remain main-thread and
cooperative. Interactive debuggee stdin is not supported. A status snapshot
is a bounded preview (128 rows/list and 1024 bytes per displayed field,
with counts/truncation flag); the full report contains the shared model and
bounded process logs. The session is not automatically resumed after a
worker or broker failure. The last snapshot may then be stale; the queue
state is authoritative for job lifetime.

The queue database migrates its version-1 schema transactionally to version
2, preserving existing jobs and adding `start_line`. The binary job
protocol version is now 2: update broker, clients and workers together and
restart the broker after draining/stopping active jobs. The JSON status
format remains schema 1 with additive fields.

## Verification

`bash platform/linux64/job-build.sh --test-core` checks true Lua debug
interaction, live command/result files, private reports, the SQLite schema
migration and actual worker dispatch. `--test` additionally checks live
broker transport, cancellation and the real Office/native compiler jobs.
`debug-build.sh --test` checks C/Pascal via GDB when installed; native
debugging is required in X11 CI via `ARDERIUS_REQUIRE_NATIVE_DEBUG=1`.
The terminal workflow also connects two distinct SSH users to the same
broker, executes a Lua debugger job and tests denial of cross-account
inspection/control. Existing IDE menu tests continue to exercise the
same engine; the CLI does not replace them.
