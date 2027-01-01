# LLM Bridge — Linux64 (phase 5)

A model-neutral JSON Lines API for saved Arderius workspaces. External LLMs,
CLI tools and automation can submit builds/tests, inspect actual outcomes,
drive a live debugger, and read bounded diagnostic evidence. The bridge is
optional: it requires Python 3's standard library, no inference runtime,
no model API key, no third-party Python packages, no HTTP listener and no
new queue. The native IDE, broker, compiler and debugger remain unchanged.

## Setup

```sh
bash platform/linux64/ide-build.sh --headless
bash platform/linux64/team-build.sh
bash platform/linux64/job-build.sh
bash platform/linux64/llm-bridge-build.sh
```

Initialize the workspace and start a Job Server and a worker as documented
in [JOBS.md](JOBS.md). Save your source files in a private workspace.
Start the bridge as the ordinary Linux account:

```sh
build/linux64/arderius-llm
```

For a shared broker, pass `--socket /srv/arderius/socket/queue.sock`;
optional `--root /absolute/private/root` chooses the workspace root at
process startup. The same API works over an ordinary authenticated SSH
session (use the installed absolute path on the server):

```sh
ssh -T developer@studio /opt/arderius/arderius-llm
```

The application does not open or authenticate SSH itself, expose an HTTP
port, send evidence to any AI provider, or manage models. The calling
client handles SSH keys and any external model account. Run one long-lived
bridge process per client; each newline is an independent request and
response. Responses are delivered in request order.

## Protocol (schema 1)

Standard input accepts a UTF-8 JSON object per line. Standard output
contains one response object per request, including rejected requests.
A request has exactly four fields: integer `schema: 1`, a nonempty string
`id` (up to 128 bytes), string `method` and object `params`. Duplicate
keys, malformed JSON, oversized lines, unsupported methods and unexpected
parameters are rejected. Maximum request line size is 65,536 bytes.

```json
{"schema":1,"id":"1","method":"capabilities","params":{}}
{"schema":1,"id":"2","method":"job.submit","params":{"workspace":"example","kind":"c-test","input":"main.c"}}
{"schema":1,"id":"3","method":"job.status","params":{"job_id":1}}
{"schema":1,"id":"4","method":"evidence.read","params":{"job_id":1,"artifact":"log","offset":0,"limit":4096}}
```

The server echoes the supplied ID and returns either
`{"schema":1,"id":"...","ok":true,"result":...}` or
`{"schema":1,"id":"...","ok":false,"error":{"code":"...","message":"..."}}`.
Validation errors may have null IDs. Backend errors may include backend
JSON. Do not equate API success with successful execution: submission
only enqueues, a worker must claim the job, and a real final state and exit
code must be inspected. IDs correlate responses, not deduplicate
submissions. After ambiguous delivery or timeout, inspect the queue before
retrying.

| Method | Required parameters | Optional parameters |
| --- | --- | --- |
| capabilities | none | none |
| workspace.list | none | none |
| job.ping | none | none |
| job.submit | workspace, kind, input | start_line (debug only) |
| job.list | none | before (pagination cursor) |
| job.status, job.cancel | job_id | none |
| debug.status | job_id | none |
| debug.command | job_id, action | number, expression (action-specific) |
| evidence.read | job_id, artifact | offset, limit, report_name |

The job kinds are discovered through capabilities: C/Pascal build/test,
Lua check/test, Office PDF, plus C/Pascal/Lua debug jobs. All operate on
existing saved workspace files, using the established job validation,
worker policy and account-level access controls. Job list pages may be
empty after root filtering; follow `next_before` until zero.

## Debug and evidence

Submit a debug job with the starting source line. Poll job.status and
debug.status until the debugger reports a paused state. Example (use the
actual returned job ID):

```json
{"schema":1,"id":"5","method":"job.submit","params":{"workspace":"example","kind":"lua-debug","input":"script.lua","start_line":2}}
{"schema":1,"id":"6","method":"debug.status","params":{"job_id":2}}
{"schema":1,"id":"7","method":"debug.command","params":{"job_id":2,"action":"watch","expression":"total"}}
{"schema":1,"id":"8","method":"debug.command","params":{"job_id":2,"action":"next"}}
{"schema":1,"id":"9","method":"debug.command","params":{"job_id":2,"action":"report"}}
{"schema":1,"id":"10","method":"debug.command","params":{"job_id":2,"action":"continue"}}
```

See [Debug Server](DEBUG-SERVER.md) for actions and asynchronous semantics.
`frame` uses number (zero-based); `break` uses number (line, one-based)
and optional expression; `watch` and `memory` use expression. Other
actions accept no argument. A command's acknowledged state is not proof
that the debugger completed the action: poll the snapshot and its stop
revision. Debug jobs can also be cancelled through the queue.

Evidence supports only the job's private `output.log` and diagnostic
`report.txt` (artifact values log and report). For an intermediate report,
pass the exact report_name returned by debug.command report. File names and
roots cannot be set arbitrarily. Reads are byte-paginated (offset, limit,
default and maximum 32,768 bytes). Use next_offset and eof; text decodes
UTF-8 with replacement for malformed bytes or multibyte boundaries.
A running job can append more data after eof. The result includes the
current job state and log truncation flag. Final report contents may include
private paths, runtime values and program output: review before sending to
any model or external service.

## Security and verification

There is no generic shell, raw GDB MI, arbitrary filesystem read/write,
user impersonation, network listener or source upload endpoint. The
configured root must be private and account-owned; job results are scoped
to that root and the broker's kernel-authenticated UID. Artifact reads
open the fixed files relative to private directory descriptors, reject
symlinks, non-regular files, hard links and non-private permissions. Paths
and debug actions are passed as typed arguments, never shell strings.
This is not a malicious same-UID or untrusted-code sandbox. Jobs execute
user programs using the existing worker/account permissions. Use a
dedicated restricted Linux account for generated code.

Run `bash platform/linux64/llm-bridge-build.sh --test` after the preceding
native builds. The test invokes the actual JSONL executable, C compiler,
SQLite broker, worker, Lua debugger and diagnostic file reads. CI also
exercises JSON through the separate SSH accounts. For environments without
Unix socket support, `python3 platform/linux64/llm-bridge/test_bridge.py
build/linux64 --unit` exercises only input validation and the local
workspace CLI.
