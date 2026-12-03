# Welcome version on the title line — build report

**Candidate:** `b3139b24` — 1,216,512 B, SHA-256
`b3139b24746046b4b378b413ce33d1eaf607bcdef43b3c19933524cd40c34811`,
ModuleId `6eca451a…`
**Base:** `5b102f46` (locker-fix tip) — reproduced byte-for-byte before
editing.
⚠ **Same size as the base — verify by hash before booting.**

## Order

StarkillerVv, 2026-11-15 05:49 (with photo): "Place version number on
the same line of welcome to lspdnx but place it at the end of the
line."

## Files changed

Exactly one: `src/core.cpp` (`WelcomeBuildPanel`, the version-badge
block only). Verified by tree-vs-base-ZIP diff.

## The draw change

The version chip leaves its old line under the hero and moves onto
the hero's own line, at the end of it:

- **Chip centre** `(0.741, 0.2385)` — was `(0.259, 0.285)`.
  - x: right-aligned to the panel's right inset (0.796 = `x0 + w -
    0.014`, mirroring `labelX` on the left), minus half the chip
    width (0.055). Chip spans 0.686–0.796.
  - y: vertically centred on the hero — hero top 0.214 + 0.034 ×
    0.72 = 0.2385 (the tree's chip calibration: a text's visual
    centre sits at its y + 0.034 × scale). Chip spans
    0.2175–0.2595.
- **Hairline** at y 0.2595 (= centre + 0.021), same width, same
  centre x.
- **Version text** centred at (0.741, 0.224) — 0.2385 − 0.034 ×
  0.42, per the same calibration.
- **Chip recipe unchanged:** band blue (32,98,170), light-blue
  (140,200,255) hairline, white text at scale 0.42, same 0.110 ×
  0.042 size. No resize was needed: the hero
  ("Welcome to LSPDNX" = 9.613 em × kMenuK 0.034 × 0.72) ends at
  x 0.439, so the chip's left edge (0.686) clears it by 0.247.
  The chip also clears the title band's hairline (0.1995) above
  and the first controls row (0.330) below.
- **Item count unchanged** (same 3 items: chip, hairline, text) —
  the self-test's `sawVersion` check and the 30→32 census are
  unaffected.

## What did NOT change

- The chip's text (`kWelcomeVersion`, still "v0.9.5"), colour,
  and size.
- The "(cycle 0-3)" siren-stages note (stale wording — his call,
  untouched) and every other welcome line.
- The welcome screen's lifetime, dismiss rule, and gate.
- No new native, no other file touched.

## Gates

- Base `5b102f46` reproduced byte-for-byte before editing.
- Clean build: fingerprint 5/5, signature PASS, post-checks PASS.
- Incremental build byte-identical to clean (same SHA-256).
- Self-test census **129 held**.
- Host suite **164/0**.

## Hardware row

Boot → welcome screen: the version chip sits on the "Welcome to
LSPDNX" line, at its right end. One screenshot confirms it.
