# v0.8 source snapshot

This branch (`release/v0.8`) holds the source state of build
`71984a4b` (2026-10-25) — the build FEATURES.md is pinned to:
the `main.cpp` split into 15 units plus the duplicated-table fix,
before the hardening and gameplay-audit campaigns that led to v0.9.

Only `src/`, `tools/` and the build scripts are the v0.8 state;
they are the contents of the `lspdnx-src-71984a4b.zip` source
archive, with the same comment-only scrub applied as on `main`.
Building this branch reproduces the release binary exactly:

- 921,600 B, SHA-256
  `71984a4bb6e444b034ef85d4d8c990c89fb38b8e15c6911caa3817134c1aa45c`
- ModuleId `3220d858e638f4b60eac43175640479922ced22b`

The remaining files (README, FEATURES.md, docs) are carried over
from `main` for context; FEATURES.md is in fact pinned to this
build. Development continues on `main`.
