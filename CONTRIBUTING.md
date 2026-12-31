# Contributing to Arderius Studio Linux64

Thank you for considering a contribution! This is an early native Linux
desktop project. We welcome tests, bug reports, focused patches, clear
technical proposals and documentation.

## Getting started

1. Read the [README](README.md) and [Linux notes](platform/linux64/README.md).
2. Build and run the regression suite on your distribution.
3. For a bug, open an issue with distribution/kernel/window manager,
   build revision, reproduction steps, expected and actual behavior, and
   a small non-sensitive log or fixture if possible.
4. For a new feature, discuss its design and test plan in an issue first.
   Open a focused pull request against main.

## Engineering principles

- Prefer portable, readable C with bounded memory use. Keep system-specific
  calls in platform adapters; use the existing shared modules rather than
  copying them into each product.
- Preserve user documents, use non-destructive editing and explicit error
  paths; introduce tests with changes.
- Avoid unnecessary runtime dependencies. Use system libraries where
  practical. Don't add third-party assets or code without documenting their
  origin and redistribution rights.
- Keep Lua/SQL, blocking I/O and dynamic allocation outside real-time audio
  callbacks. The Wizard uses deterministic rules rather than a runtime LLM.
- Disclose significant AI assistance and verify generated changes. We review
  contributions on behavior and tests, not their authoring method.

By contributing, you agree that your original contributions can be
distributed under Apache-2.0. Preserve existing third-party notices and
license terms. Do not submit credentials, private documents or media you
do not have rights to distribute.

See the [issue tracker](https://github.com/alpagutd/arderius-studio-linux64/issues).
