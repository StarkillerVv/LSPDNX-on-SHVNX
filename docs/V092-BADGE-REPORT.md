# v0.9.2 welcome-badge — build report (2026-10-29)

**Order:** StarkillerVv — the accumulated line is designated **0.9.2**
(2026-10-29), and the welcome-screen badge follows the designation, as the
v0.9.1 badge build did for 0.9.1.

## What changed — src/core.cpp ONLY

1. `kWelcomeVersion`: `"v0.9.1"` → **`"v0.9.2"`** (core.cpp:1361).
   Nothing else: the chrome-blue badge chip (fill (32,98,170), light-blue
   hairline (140,200,255), centred white text at scale 0.42, chip
   0.110 × 0.042 at centre y 0.285) is byte-for-byte the v0.9.1 build's —
   "v0.9.2" has the same character width as "v0.9.1", so the chip geometry
   and the audited text width are unchanged. Panel item count, controls
   table, duty line, skip line, timer bar, dismiss census and swallow tail
   are untouched; `WelcomeSelfTest`'s shape is preserved by construction.
2. The 48-file src/ manifest before/after proves **core.cpp alone changed**.

## Build gates

- Baseline: ID-card candidate
  `b851d67513357abb9a14c0b2d57c2454a319bd76fca6c04d138e41c248ff5cbf`
  (966,656 B) — this candidate stacks on top of it. FEATURES.md is NOT
  re-pinned (still 71984a4b); the weekend acceptance sheet still belongs
  to frozen 9a992f69.
- Incremental build: exactly **1 unit recompiled (core.cpp)**, relink;
  fingerprint audit 5/5, signature audit PASS, post-checks PASS.
- Clean `./build.sh`: **byte-identical** to the incremental build (`cmp`);
  fingerprint 5/5, signature PASS, post-checks PASS.
- Self-test census unchanged: **172** (Check 9 / Check1 10 / Check2 153);
  boot headline passed=8 expected unchanged.
- Binary sanity: `"v0.9.2"` present; `"v0.9.1"` count **0**;
  `"v0.1 Preview"` still absent; `TASK_ARREST_PED` census **0**.
- The build/tests NRO (`82d2bda5…`) wiped by build.sh was restored and
  re-verified.

## Candidate

- NRO: **966,656 B**, SHA-256
  `b599a078416435b142e9d2d86ec9a02a2d3f9cbd931c274e87bbc83a6352fa2b`,
  ModuleId `112afc0ec2562bde93af48f27cf91a4dea907489`.
- Delivered as `~/workspace/lspdnx-b599a078.nro` (unique hash filename,
  verified on disk) + source `~/workspace/lspdnx-src-b599a078.zip`
  (src/ + tools/ + build.sh/build-inc.sh/build-inc.py, integrity-tested;
  its core.cpp verified to carry `"v0.9.2"`).

## Status

Delivered as the badge step of the v0.9.2 release order. Note the size is
again 966,656 B, the same as the ID-card candidate b851d675: verify the
SHA-256 (`b599a078…`) before copying to SD. The only hardware check this
change needs is visual: boot, the welcome screen shows the blue **v0.9.2**
badge under "Welcome to LSPDNX".
