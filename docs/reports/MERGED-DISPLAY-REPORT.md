# MERGED DISPLAY — live callout box + pursuit panel as one block

Candidate **f5fa285d** · base **ae0a584b** (reproduced byte-for-byte
before the first edit) · 2026-11-15

His order (Drawing audit chat, 2026-11-15 ~20:24 EST): "instead of
having callout and pursuit, when they show at the same time just mix
them together as one."

## The change

When a pursuit is live AND a callout is active — the callout-born
pursuit case, where the pursuit panel used to stack above the live
callout box — the two surfaces now draw as **one merged text block**
at the live box's anchor (`kDispatchBoxBottom`). Five rows, in
order, no information dropped:

1. `DISPATCH` (the live box's header row)
2. the call name (`g_co.panelTitle`, with the spot name when present)
3. the objective line (`g_co.panelLine` — the callout's own
   countdowns, e.g. the crew/dwell clocks, ride this line as before)
4. the pursuit suspects line (`PURSUIT - model + plate`, the
   panel's title row)
5. the pursuit TIME status line (`TIME m:ss - PHASE - LV - UNITS -
   PIT`, the panel's second row — the pursuit's elapsed clock,
   distinct from the callout's, kept)

Mechanics:

- `CalloutPursuitMerged()` (callouts.cpp, declared in callouts.h) is
  the single merge test: the live box's own gates (callout ACTIVE,
  scene used, menu down) plus the panel's standing test
  (`PursuitPanelStanding()` — pursuit active with its title built;
  new accessors in backup_pursuit.h/.cpp expose the panel's rows so
  the callout side can draw them).
- In `CalloutsTick`, the merged state draws the 5-row block via the
  shared `DrawDispatchBox` at width 0.300 (the pursuit panel's width
  — its status line is the widest row in the block), rect off.
- `PursuitDrawPanel` stands down while merged (early return); the
  old stacking offset (`bottom -= 0.081 + 0.006`) is removed with
  the stack — past the stand-down, this function only ever draws
  the solo panel, always at the anchor.
- Solo forms are byte-for-byte the old draws: stop-born pursuit =
  the panel alone at the anchor; callout with no pursuit = the
  3-row live box at 0.238. When the pursuit ends mid-callout, the
  next frame reverts to the plain callout box; when the callout
  ends mid-pursuit, the panel drops to its solo anchor as before.
- **Text-only throughout** — both parents were already rect-free
  (live box since 185ce45f, pursuit panel since 7ee9e86e); no rect
  comes back. Draw cost: the merged block is 5 rows × 8 = **40
  calls/frame — the same total the stacked pair cost (24 + 16)**;
  the win is one block at one position, not fewer calls.
- NOT built: drawing-audit candidate B-24 (drop the callout box to
  2 rows at stage 20) — the merge supersedes it. The A/B offer box
  is untouched. Everything in ae0a584b stands (all 32 resolution-
  programme builds).

## Census convention

The phase snapshot's `pbox=` leg now reads:

- **3 = merged** — the pursuit panel's rows are being drawn inside
  the live callout box (`CalloutPursuitMerged()` holds) and the
  panel itself draws nothing;
- 2 = text-only standalone (unchanged);
- 0 = not drawn (unchanged).

`box=` is unchanged (2 = the live box text is live — the merged
block is that box). stations.txt identifies this build with
**"live box + pursuit merged text-only (bisect probe)"** (verified
in the binary; the 7ee9e86e line is gone).

Files changed (5, diffed against the base ZIP): `src/callouts.cpp`,
`src/callouts.h`, `src/backup_pursuit.cpp`, `src/backup_pursuit.h`,
`src/duty.cpp`.

## Gates

- Base `ae0a584b` reproduced byte-for-byte first (SHA-256
  `ae0a584b…`, ModuleId `13bc46e3…`).
- Fingerprint **5/5** · signature audit **PASS** · post-build
  checks **PASS**.
- Clean == incremental **byte-identical** (cmp).
- Self-test census **129 held** (src/selftest.cpp untouched — no
  Check sites added or removed).
- Host suite **182/0 held**.

## Deliverables (verified on disk)

- NRO: `~/workspace/lspdnx-f5fa285d.nro` — 1,261,568 B,
  SHA-256 `f5fa285d7cc4138167f66cbddb294f6ab8321502292504e308f00fc54042ac84`,
  ModuleId `96c96bb7e0012833f535d8ae738d0fb6e3fecfd8`.
  ⚠️ **Size collision**: 1,261,568 B is the same size as the base
  `ae0a584b` and many programme builds — SHA-256 is the only
  distinguisher.
- Source ZIP: `~/workspace/lspdnx-src-f5fa285d.zip` — 75 files,
  file list identical to the base ZIP's layout, every file
  byte-identical to the built tree,
  SHA-256 `2fee75cd384e4daa987bf38f825823b4d35c24aeac7ff7d431ec8ce21d95eb53`.

## Hardware rows

1. Boot; stations.txt shows "live box + pursuit merged text-only
   (bisect probe)".
2. Start a callout that turns into a pursuit (a fleeing suspect):
   **one** text block at the usual spot carrying all five lines —
   DISPATCH / call name / objective / PURSUIT - model + plate /
   TIME line — no second block stacked above it.
3. End the pursuit mid-callout (suspect arrested/lost): the block
   reverts to the plain 3-row callout text on the next frame.
4. A stop-born pursuit (pull over a car, it flees, no callout):
   the pursuit panel alone at the anchor, exactly as before.
5. A callout with no pursuit: the plain 3-row live box, as before.
6. Crash check (the bisect continues): any render-thread crash —
   send the Atmosphere log + callout-phase.txt + stations.txt;
   the phase file's `pbox=3` will name the merged state if it was
   on screen.
