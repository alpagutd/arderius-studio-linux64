# Shared Job Server (Linux64, phase 3)

Arderius IDE and Office can share a small persistent queue instead of running
independent background service frameworks. The broker uses the existing
dynamically loaded SQLite adapter; the Office worker uses the same ARP
document reader, spreadsheet calculation, page renderer and PDF exporter
as the desktop and terminal workspaces. No graphical session is needed.

## Local or SSH session

Build the existing IDE (including its Lua CLI), the account launcher and the
optional Job Server:

```sh
bash platform/linux64/ide-build.sh --headless
bash platform/linux64/team-build.sh
bash platform/linux64/job-build.sh
S="$PWD/build/linux64/arderius-session"
J="$PWD/build/linux64/arderius-job"
$S init
$S create example
# Save a real main.c, script.lua or document.arp in
# ~/.arderius/workspaces/example/ before submission.
$J serve "$HOME/.arderius/state/queue" --slots 2 --per-user 1
```

In another shell with the same variable definitions:

```sh
$J submit example c-test main.c
$J submit example lua-test script.lua
$J submit example office-pdf document.arp
$J work --once
$J list
$J status 1
$J work
```

The last command runs a foreground worker until stopped. Job submissions
return IDs immediately. Run `work --once` to claim a single available job
and return, or `work` to process subsequent jobs. The worker's exit status
describes whether it could communicate with the broker, not the submitted
program's exit code; use the JSON status for that. `list BEFORE_ID` paginates.
`cancel ID` cancels queued jobs immediately and asks running workers to stop.

Kinds: `c-build`, `c-test`, `pascal-build`, `pascal-test`, `lua-check`,
`lua-test`, `office-pdf`. The C/Pascal kinds compile a single source
file (normal includes/units may be used). Test jobs run the produced program
and capture stderr, stdout and exit status. The tools are normal system
`cc` and `fpc`, plus the adjacent `arderius-lua` and
`arderius-office-job` binaries. Missing tools fail the job, not the queue.
Debug types `c-debug`, `pascal-debug`, `lua-debug` take an optional initial
source line, then provide actual interactive control through [Debug Server](DEBUG-SERVER.md).
Office exports all three saved ARP workspaces to PDF without overwriting
existing documents. Media rendering can later use this protocol as well.

## Multi-account operation

A non-root service account owns the queue database directory (0700).
An administrator can create a separate socket directory owned by that
account and assigned to the approved group (2750), e.g.
`/srv/arderius/socket`. Start the broker as that account using
`arderius-job --socket /srv/arderius/socket/queue.sock serve /path/to/private/state`.
Authorized users specify the same absolute socket using `--socket` or
`ARDERIUS_JOB_SOCKET`. Each starts their own worker in their own account,
possibly via a user service; the broker does not impersonate users or need
root. Group inheritance gives the socket 0660 access; the kernel supplies
the UID via SO_PEERCRED rather than trusting a submitted username.
Each user can see, claim and cancel only their own jobs. The broker operator
can administer/inspect its database. Users remain responsible for workspace
ownership and their compiler configuration. Use a trusted group.

The worker's root is the same private workspace root as `arderius-session`.
Results are private `~/.arderius/jobs/<result_dir>/`: `output.log`,
`program` for compiled jobs, and `document.pdf` for Office exports.
The application and its dependencies need access to saved workspace files;
jobs currently consume files at execution time, not immutable Git snapshots.
Do not edit inputs during a build. No source document is overwritten by
the worker; the programs run by test jobs are ordinary programs and can
change files as permitted by their account.

## Scheduling, resource policy and API

- Global and per-account concurrent-job limits; FIFO per account/root.
- SQLite persistent queue, transactional claim, per-claim random lease.
- Lease heartbeats and cancellation; an expired worker lease marks an
  unknown outcome `lost` rather than silently repeating an operation.
- Default wall time 900 s, logs 16 MiB per job, no arbitrary address-space
  or CPU cap unless enabled. Set `--wall SEC --cpu SEC --mem-mib MiB
  --log-mib MiB` when needed. CPU and address-space limits are **per-process**
  via kernel rlimits, not whole-job aggregate limits. Wall limit applies
  across compile and run; RSS is the largest child RSS reported by wait4
  and CPU time is the sum of the reaped command CPU times.
- Normal process-group cancellation is best effort; a program deliberately
  escaping its process group or a hostile account can bypass it. This is
  not an untrusted-code sandbox or an aggregate cgroup quota. A privileged
  administrator may separately use systemd/cgroups and OS isolation.
  Do not execute untrusted LLM-generated code in a privileged or sensitive
  account.
- JSON schema 1 for submit/list/status/cancel/ping, including state
  (queued/running/done/failed/cancelled/lost), exit code, timestamps, metrics
  and the log truncation flag. No remote arbitrary shell command. The local
  binary protocol is versioned and intended for matching builds (v2, with
  automatic SQLite schema migration from v1).
- Job queue and Office adapter are headless CLI services in this increment.
  X11/Tvision buttons, shared report publication, aggregate cgroup policies,
  media render worker is a later increment. The optional [LLM Bridge](LLM-BRIDGE.md) exposes the queue and debugger as JSON Lines. The
  [Debug Server](DEBUG-SERVER.md) now uses these same services.

Run `bash platform/linux64/job-build.sh --test-core` for the SQLite
dispatch and real subprocess core, or `--test` for actual Unix socket
integration too. The latter exercises PDFs for all three Office modes,
native compilation, cancellation, resource limits, logs and persistence;
Free Pascal is tested only if installed. CI additionally exercises two
real SSH accounts using the same broker.
