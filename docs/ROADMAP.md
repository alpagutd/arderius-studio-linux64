# Developer Preview roadmap

This is a working source preview, not a stable release. The project's goal is a
small, useful native Linux workbench for code, Office documents and media
projects, with portable shared C engines and optional X11 or terminal interfaces.
Milestones are direction, not release dates or claims of finished functionality.

## Available in the public Linux64 preview

- Native X11 IDE, Office and Media Workspace.
- Optional Turbo Vision IDE, Office and DAW frontends.
- C, Free Pascal and Lua development workflows.
- Shared SQLite project and database services, Office calculation and PDF export.
- Private Linux-account workspaces, SSH launcher and Git team-project workflow.
- Persistent SQLite Job Server for compiler/test and Office PDF jobs.

See the [Linux64 technical notes](../platform/linux64/README.md) and
[terminal documentation](../platform/linux64/TVISION.md) for the actual supported
features, dependencies and restrictions.

## In development

- [Arderius Unified Engine research and implementation plan](UNIFIED-ENGINE-PROJECT.md): semantic commands, deterministic internal macros, change-driven computation, local constraints and resource budgets. Begin with a DTP Arrange vertical slice; the proposal is not implemented as a unified engine yet.

- Improve terminal navigation, keyboard handling, visual clarity and accessibility.
- Job Server debugger and model-neutral JSON Lines bridge
  ([development PR #2](https://github.com/alpagutd/arderius-studio-linux64/pull/2)).
- More independent regression fixtures and actual distribution/hardware tests.
- Deeper Office file interoperability and document/layout work.
- DAW device interoperability, MIDI/audio workflow and measured latency; the
  preview is not a claim of professional realtime performance.
- Media/video timeline, effects and preview improvements.

## Later feasibility

- ARM64 build and ABI audit, then verification on actual hardware.
- Additional import/export compatibility, packaging and release automation.
- Native shared services where they reduce duplicate code.

## Start contributing

Choose an open [good first issue](https://github.com/alpagutd/arderius-studio-linux64/issues?q=is%3Aopen+label%3A%22good+first+issue%22)
and comment before taking on a large change. Reproducible bug reports, tests and
small documentation corrections are valuable contributions.
See [CONTRIBUTING.md](../CONTRIBUTING.md). Don't publish private workspaces,
credentials, media or test data.
