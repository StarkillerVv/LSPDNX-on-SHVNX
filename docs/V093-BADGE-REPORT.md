# v0.9.3 welcome-badge — build report (2026-10-30)

**Order:** StarkillerVv — "Now v0.9.3" (2026-10-30). The accumulated line
through the post-v0.9 audit programme's three correction scopes is
designated **0.9.3**, and the welcome-screen badge follows the designation,
as the v0.9.2 badge build did for 0.9.2. This report covers Phase A (the
badge build) of the v0.9.3 release procedure; the repo sync and GitHub
release are Phase B/C of the same order.

## What changed — src/core.cpp ONLY

1. `kWelcomeVersion`: `"v0.9.2"` → **`"v0.9.3"`** (core.cpp:1361).
   Nothing else: the chrome-blue badge chip (fill (32,98,170), light-blue
   hairline (140,200,255), centred white text at scale 0.42, chip
   0.110 × 0.042 at centre y 0.285) is byte-for-byte the v0.9.2 build's —
   "v0.9.3" has the same character width as "v0.9.2", so the chip geometry
   and the audited text width are unchanged. Panel item count, controls
   table, duty line, skip line, timer bar, dismiss census and swallow tail
   are untouched; `WelcomeSelfTest`'s shape is preserved by construction.
2. The 48-file src/ manifest before/after proves **core.cpp alone changed**.

## Build gates

- Baseline: Scope 3 candidate
  `70701284e465fd9f2cc86b12e8c4b9c8e3b7ac0ea29be282d78c34d9e89b0595`
  (987,136 B; Scope 3 source-review GO, 2026-10-30) — this candidate stacks
  on top of it. FEATURES.md is NOT re-pinned (still 71984a4b); the weekend
  acceptance sheet still belongs to frozen 9a992f69.
- Incremental build: exactly **1 unit recompiled (core.cpp)**, relink;
  fingerprint audit 5/5, signature audit PASS, post-checks PASS.
- Clean `./build.sh`: **byte-identical** to the incremental build (`cmp`);
  fingerprint 5/5, signature PASS, post-checks PASS.
- Self-test census unchanged: **181** (Check 9 / Check1 10 / Check2 162);
  boot headline passed=8 expected unchanged.
- Binary sanity: `"v0.9.3"` present; `"v0.9.2"` count **0**;
  `TASK_ARREST_PED` census **0**.
- The preserved tests NRO (`.campaign/lspdnx-drawsoff-cr03.nro`,
  `82d2bda5…`) re-verified intact after both builds.

## Candidate

- NRO: **987,136 B**, SHA-256
  `748260fb457522122997f50a28dfd4c419aaded37fd8463e12da077f3760de7f`,
  ModuleId `5346449a1a2b961885e57879fbf97a96560b591c`.
- Lineage: `70701284` (Scope 3 GO) → **`748260fb`** (this badge build).
- Delivered as `~/workspace/lspdnx-748260fb.nro` (unique hash filename,
  verified on disk) + source `~/workspace/lspdnx-src-748260fb.zip`
  (66 entries, src/ + tools/ + build.sh/build-inc.sh/build-inc.py,
  integrity-tested; its core.cpp verified to carry `"v0.9.3"`).

## Status

Delivered as the badge step of the v0.9.3 release order. Note the size is
again 987,136 B, the same as the Scope 3 candidate 70701284 (and several
earlier candidates in this line): verify the SHA-256 (`748260fb…`) before
copying to SD. The only hardware check this change itself needs is visual:
boot, the welcome screen shows the blue **v0.9.3** badge under "Welcome to
LSPDNX". Everything the badge rides on remains **hardware NOT TESTED** —
cumulative hardware acceptance is HOLD.
