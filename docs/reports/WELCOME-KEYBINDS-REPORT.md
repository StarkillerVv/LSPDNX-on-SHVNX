# Welcome Keybinds Update — Report

Candidate **`72f0354f`** — 1,216,512 B, SHA-256
`72f0354fecf45561cab682eb5b6b35d36f11ff9e9ef20d1782c960668b14455f`,
ModuleId `11f89c5f…`. ⚠ **Same size as base `b3139b24` — verify by hash
before booting.**

Base `b3139b24` reproduced byte-for-byte before editing (fingerprint
5/5, signature PASS, post-checks PASS). Clean build fingerprint 5/5,
signature PASS, post-checks PASS; incremental byte-identical;
self-test census **129 held**; host suite **164/0**.

## Order

StarkillerVv, 2026-11-15 07:31, answering the proposed list: build the
update WITHOUT the horn row.

## Changes — exactly two, in one file (`src/core.cpp`)

1. Siren stages row, verbatim:
   - Before: `{"Siren stages", "D-pad Left", "(cycle 0-3)"}`
   - After: `{"Siren stages", "D-pad Left", "(tap: on + next, hold: off)"}`
   - "(cycle 0-3)" was the stale pre-Phase 4 wording. The current
     control: tap D-pad Left turns the siren on and advances the
     declared stages 1→x (entering Stage 1 from off, wrapping at
     last); hold Left turns it off.
2. One row added, verbatim, directly under Siren stages:
   - `{"Siren tones", "D-pad Down", "(tap: next tone, hold: mute)"}`
   - The current control: tap D-pad Down cycles
     Wail → Yelp → Priority → Wail; hold Down toggles mute.

## Layout check — adjustment required, made and stated

The panel goes from 7 rows to 8. A plain added row does NOT fit:
rows start at y 0.330 with step 0.055, so an 8th row would land at
0.715 — past the duty line at 0.694. Adjustment:
`kWelcomeRowStep` 0.055 → **0.047**, so the last row stays at
0.659 (today's last row sat at 0.660) and the clearance to the duty
line is unchanged. Row-to-row spacing (0.047) is still far above the
0.36-scale text height, so adjacent rows cannot touch. The icon pass
reads the same constants, so the D-pad glyphs track the rows, and
"D-pad Down" parses like the existing "D-pad Left"/"D-pad Up" binds.
Item count: 32 → 35 of the 36 max. No other layout value moved —
panel, hero, version chip, duty line, skip line and bar are untouched.

One further pin had to move with the row count: `WelcomeSelfTest`'s
hard check `kWelcomeRowCount == 7` → `== 8`. The self-test's
per-row label/bind census is count-driven, so the new row is covered
automatically (its label and its "D-pad Down" bind must both appear
in the built panel or the boot self-test fails). Census total holds
at 129 — this changes an existing pin's expected value, it adds no
Check2 pin.

## What did NOT change

- **No horn row anywhere on the welcome screen** — his explicit
  order. No horn, L3, or tone-behaviour code was touched at all.
- All other rows verbatim: Open menu, Backup menu, CompuTeLink,
  Speak / interact, Vehicle options, Tackle.
- Version chip placement from `b3139b24` (title line, right end),
  chip text "v0.9.5", and every other welcome line.
- Welcome lifetime (30 s), dismiss rule, and gate.
- No new native.

## Hardware row

Boot → welcome screen shows the updated Siren stages row
"(tap: on + next, hold: off)" and the new Siren tones row
"(tap: next tone, hold: mute)", with no horn row. One screenshot
confirms it. `selftest.txt` still reads `passed=8`, `census=129`.
