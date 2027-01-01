# Team IDE: phase 1 — Linux accounts and workspaces

This optional Linux64 launcher is independent of X11 and does not add a
network server, authentication database, or desktop dependency. OpenSSH
handles remote authentication and the Linux kernel enforces account permissions.

## Build and local use

```sh
bash platform/linux64/tvision-build.sh
bash platform/linux64/team-build.sh --test
build/linux64/arderius-session init
build/linux64/arderius-session create demo
build/linux64/arderius-session list
build/linux64/arderius-session inspect demo
build/linux64/arderius-session enter demo
```

The native terminal IDE must be installed beside the launcher, with its
normal runtime helpers and assets. A server administrator can install the
build outputs in a root-owned, user-readable directory such as
`/opt/arderius/bin` and provision ordinary Linux accounts and OpenSSH public
keys using the host distribution's standard administration tools.
Do not run the launcher as root or install it setuid.

```sh
ssh dev@server '/opt/arderius/bin/arderius-session init'
ssh dev@server '/opt/arderius/bin/arderius-session create demo'
ssh -t dev@server '/opt/arderius/bin/arderius-session enter demo'
```

To open an existing source file, specify its workspace-relative path after
the workspace name. `enter` requires a terminal. The launcher inherits the
authenticated operating-system identity; the SSH environment field in its
JSON status is informational only, not an authentication token.

## Storage and security

The default root is the account's home directory from the system user
database, under `.arderius`. The launcher creates private directories
with mode 0700 and checks ownership and permissions, including workspaces,
state, jobs and logs. Workspace names and the selected source path are
validated; source traversal and symbolic links are rejected. An optional
`--root /absolute/path` selects another private directory owned by the
same account. Output for successful management commands is schema-versioned
JSON; errors are printed on stderr with a nonzero exit status.

The IDE starts with the chosen workspace as its working directory and
uses a private state directory for temporary files. This is account-level
isolation, **not a process sandbox**: normal Linux access outside the
workspace remains available to programs executed by that account. Two
sessions under the same account can edit the same file concurrently.
The launcher does not change SSH settings or create users on a live host.

## Planned increments

| Phase | Scope |
| --- | --- |
| 1 | Account-specific sessions, CLI and Tvision launch (implemented here) |
| 2 | Common Git remote, private clones/branches, changes, permissions and project metadata |
| 3 | Per-user build/test queue, bounded parallelism, CPU/RAM policy using kernel facilities |
| 4 | Isolated GDB/MI and Lua sessions, logs and shareable test reports |
| 5 | Versioned JSON CLI/API for external LLMs; explicit capabilities, job IDs, reviewed execution and no implicit shell commands |

The `jobs` and `logs` directories are reserved for later phases, not a
running build or debug service. X11 and Tvision should consume the same
future team services rather than duplicate them. Resource limits and
stronger execution sandboxing must apply to actual build/debug subprocesses.

## Tests

`team-build.sh --test` exercises ownership, path validation, JSON and private
directories. The terminal CI also launches the actual IDE in a PTY and
checks account separation via two disposable, key-authenticated SSH accounts
with a separate loopback sshd. The SSH test is intentionally opt-in and
requires a disposable runner with sudo; it must not be run on a production host.
