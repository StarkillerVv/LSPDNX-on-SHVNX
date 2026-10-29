# v0.7 source snapshot

This branch (`release/v0.7`) holds the source state of build
`5fafac50` (2026-10-25) — the last build before the `main.cpp`
split: the whole mod in one 45,056-line `src/main.cpp`, with the
DLS stage 0–2 lag fix as its final change.

The snapshot was reconstructed from the split campaign's own
preserved materials: `src/main.cpp` is the campaign's verbatim
pre-split copy, the table headers and table generators are the
pre-dedup originals the split/dedup campaigns archived, and the
build script's unit list and audit paths are restored to their
pre-split form (both audits read `src/main.cpp`), with the repo's
comment-only scrub applied. Building this branch reproduces the
release binary exactly:

- 892,928 B, SHA-256
  `5fafac50d8aa00b121711172e9e42185fe33d7c310aa2e6a00110020fc4a7e0d`
- ModuleId `a6d65a8d5ab0d54d8562210879509373ec69d503`

The remaining files (README, FEATURES.md, docs) are carried over
from `main` for context. Development continues on `main`; the
`release/v0.8` branch holds the post-split state.
