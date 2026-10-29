# v0.9.1 welcome-badge — build report (2026-10-29)

**Order:** StarkillerVv — "Add v0.9.1 on the homepage of the mod, make it pretty."
The homepage is the welcome screen (core.cpp's Welcome section, his "front door"):
the full-screen panel shown once per session at load.

## What changed — src/core.cpp ONLY

1. `kWelcomeVersion`: `"v0.1 Preview"` → **`"v0.9.1"`** (his designation of
   2026-10-29: v0.9 = the frozen candidate; this next update is 0.9.1).
   The old string occurs nowhere in the new binary (grep count 0); the new
   string is present.
2. The version's presentation: the old small dim line (scale 0.30,
   148,166,184, left under the hero) is replaced by a **chrome-blue badge chip**
   under the "Welcome to LSPDNX" hero:
   - chip fill (32,98,170) — the title band's own blue — with the band's
     light-blue hairline (140,200,255) under it;
   - left edge aligned with the hero and the controls labels (`labelX`);
   - the version centred in the chip in white at scale 0.42.
   Geometry: chip centre y 0.285, 0.110 × 0.042 (spans y 0.264–0.306, clear
   of the first controls row at 0.330); version worst-case audited width
   0.039 (MenuTextEm 2.724 em × kMenuK 0.034 × 0.42) against the 0.110 chip —
   even padding both sides; text y follows the tree's chip calibration
   (corner-hint bar / bumper chips). Panel item count 30 → 32 of the
   36-item cap. Nothing else on the panel moves: controls table, duty line,
   skip line, timer bar, dismiss census and the swallow tail are untouched,
   and `WelcomeSelfTest`'s shape (one timer fill, verbatim duty/skip lines,
   version present) is preserved by construction.

## Build gates

- Baseline: frozen candidate `9a992f69df794c474da83b3b0cbc8df7b6e704c837e2afc1943ebe759af1effe`
  (937,984 B) — this candidate is built on top of it as the designated
  0.9.1 update. FEATURES.md is NOT re-pinned (still 71984a4b); the weekend
  acceptance sheet still belongs to 9a992f69.
- Incremental build: exactly **1 unit recompiled (core.cpp)**, relink;
  fingerprint audit 5/5, signature audit PASS, post-checks PASS.
- Clean `./build.sh`: **byte-identical** to the incremental build (`cmp`).
- Self-test census unchanged: **169** (Check 9 / Check1 10 / Check2 150);
  boot headline passed=8 expected unchanged.
- The build/tests NRO (`82d2bda5…`) wiped by build.sh was restored.

## Candidate

- NRO: **937,984 B**, SHA-256
  `2a8411bbfb4a2f1231252d9728b8fd8b1c50e7070e6e5e740b25a41def80bcd5`,
  ModuleId `594febce36d9e44aac7440d16bba1da4e30d60e9`.
- Delivered as `~/workspace/lspdnx-2a8411bb.nro` (unique hash filename,
  verified on disk) + source `~/workspace/lspdnx-src-2a8411bb.zip`
  (src/ + tools/ + build.sh/build-inc.sh/build-inc.py, integrity-tested;
  its core.cpp verified to carry the badge change).

## Status

Delivered, **awaiting his source review / hardware look** — it does not join
the accepted stack on delivery. Note the size is again 937,984 B, the same
as 9a992f69 and dc2eb6f0: verify the SHA-256 (`2a8411bb…`) before copying
to SD. The only hardware check this change needs is visual: boot, the
welcome screen shows the blue **v0.9.1** badge under "Welcome to LSPDNX".
