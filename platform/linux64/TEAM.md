# Team IDE: phases 1–2 — Linux accounts, workspaces and Git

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

## Team Project: Git

Git 2.23 or later is an optional command-line dependency. The account must
have access to a trusted Git remote. This can be a conventional SSH or HTTPS
Git server or a local bare repository whose owner/group permissions the
administrator already configured. Set your Git author and email using the
account's normal `git config --global` settings. SSH uses the existing keys,
agent, trusted host keys and SSH configuration, without prompting inside the
launcher. HTTPS uses configured Git credentials; do not put tokens in URLs.

Create independent private clones from the same project, for example:

```sh
S=build/linux64/arderius-session
$S init
$S clone accounting ssh://git@example.org/team/accounting.git
$S git accounting status
$S git accounting branch feature/invoice
$S git accounting switch feature/invoice
$S enter accounting main.c
# After saving and closing the editor:
$S git accounting diff
$S git accounting stage main.c
$S git accounting staged-diff
$S git accounting commit "Add invoice validation"
$S git accounting push
$S git accounting fetch
$S git accounting history
```

From a graphical Linux session use `$S enter-x11 accounting`; both frontends
then start in the selected workspace. Tvision's **Team** menu and X11's
**Project > Team / Git** submenu display Git status, branches, working and
staged diffs and history, with scrolling and a compact human-readable status. These views read **saved files**
only. Changes to Git's index, branches, history and remote remain explicit
CLI operations; close editors using that workspace before switch, pull or
merge to avoid stale buffers. The UI does not yet edit or resolve Git hunks.

The CLI also offers `unstage PATH`, `branches`, `pull` (fast-forward only),
`merge BRANCH`, and `abort-merge`. Merge conflicts are left intact for
manual resolution and staging, or explicit abort. No force push, implicit
commit, destructive reset, clean, or automatic conflict resolution is
performed. Paths are literal, not shell commands or wildcards. Use
`stage .` only if you deliberately intend to stage all changes.

Repository configuration and history remain in each clone's Git metadata.
Existing Arderius SQLite project documents, source registry and RAD files
continue working inside these workspaces; prefer relative source paths when
sharing projects. A binary SQLite project document is not automatically
three-way merged. Keep local build artifacts, temporary files and unwanted
recovery backups out of version control with a project-specific .gitignore.

Clone is staged privately and published only when Git succeeds, with no
replacement of an existing workspace. Repository and workspace ownership
and privacy are checked; external linked .git directories are rejected.
Git commands inherit the normal user identity, not root. The operator
must trust the remote and local Git configuration (including hooks and
credentials). They are not an execution sandbox. Remote permissions,
branch protection/review and authentication belong to the Git server; the
launcher does not invent or grant repository permissions.

All Git operations return a JSON object containing schema, workspace,
operation, exit, truncated and output. Exit status is also the process
exit status. Output contains Git's text (status uses porcelain v2); large
output is explicitly marked truncated at 2 MiB, and invalid UTF-8 bytes are
JSON-escaped. Full diffs can be inspected with regular Git if necessary.
The graphical/terminal views clip long lines to their visible width.
Use separate clones for concurrent contributors; the launcher does not
lock editing sessions within a single account.

## Planned increments

| Phase | Scope |
| --- | --- |
| 1 | Account-specific sessions, CLI and Tvision launch (implemented here) |
| 2 | Common Git remote, private clones/branches, status/diff/history, explicit stage/commit/fetch/pull/push/merge; Git server permissions (implemented here) |
| 3 | Shared persistent Job Server for IDE build/test and Office PDF, bounded parallelism and per-process limits ([Job Server](JOBS.md)) |
| 4 | Account-private queued GDB/MI and Lua sessions, JSON commands and reviewable reports ([Debug Server](DEBUG-SERVER.md)) |
| 5 | Versioned JSON CLI/API for external LLMs; explicit capabilities, job IDs, reviewed execution and no implicit shell commands |

The optional [Job Server](JOBS.md) stores job results in the private
`jobs` directory. CLI access works from both frontends and SSH; graphical
queue controls remain future work. [Debug Server](DEBUG-SERVER.md) uses the same
queue and debugger model; CLI sessions are implemented. Whole-job cgroup
quotas and stronger execution sandboxing remain future work.

## Tests

`team-build.sh --test` exercises ownership, path validation, JSON and private
directories. The terminal CI also launches the actual IDE in a PTY and
checks account separation via two disposable, key-authenticated SSH accounts
with a separate loopback sshd. The SSH test is intentionally opt-in and
requires a disposable runner with sudo; it must not be run on a production host.
Phase 2 adds actual two-clone Git workflow tests and extends the SSH fixture
with a group-owned bare remote, independent user commits, merge and push.
Native X11 launcher and Tvision Team menu acceptance are also covered in CI.
