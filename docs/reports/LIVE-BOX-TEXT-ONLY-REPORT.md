# LIVE BOX TEXT-ONLY — Report (2026-11-15)

**Candidate `185ce45f`** — built on the bisect probe tip `3c9814eb`, which it
**SUPERSEDES as the probe to boot**. `3c9814eb`'s box-off test never ran; this
text-only test replaces it and isolates the RECT.

- **NRO:** `~/workspace/lspdnx-185ce45f.nro` — **1,253,376 B** (SAME SIZE as
  `3c9814eb` — verify by hash), SHA-256
  `185ce45fcbe73dd8fbb92627a483916a86cc89e18a73922a3a9686a01564b504`,
  ModuleId `e81cf5c7d0299f1b7a98461a966f81440055aeb5`
- **Source ZIP:** `~/workspace/lspdnx-src-185ce45f.zip` — 75 files,
  SHA-256 `e814eb2fafe81bffcdbf1f9325782a18f2fd8835150874a0e158eb2c9ef6be63`,
  verified byte-identical to the built tree (all 75 files)
- **Base verified:** the tree reproduced `3c9814eb` byte-for-byte before editing
  (fingerprint 5/5, signature PASS, post-checks PASS on the base build)

## The one change

StarkillerVv's order (2026-11-15 15:37): *"radar is much simple now, it's only
text on the screen. What we had with the draw of the callout was a box with text
over it. Maybe just removing the box keep simple text would be better."*

The **live callout box** (the "On scene: ..." panel) now draws **TEXT ONLY** —
no background box/rect. The three text rows (DISPATCH / call name / objective
line), their position, and the box's lifetime are unchanged; only the
background rectangle (`ToolsPanelRect`) is removed, so the display matches the
radar's text-only shape (the Tools/radar panel draws text with no box).

Mechanism: `DrawDispatchBox` (the shared dispatch-box construction) gained a
`bool rect` parameter. The live box passes `false`; every other caller passes
`true`. Per-frame draw count for the live box drops from 26 calls (rect 2 +
3 text rows × 8) to 24 (text only).

This sharpens the bisect. The `3c9814eb` probe tested rect+text together (both
off); this build isolates the RECT:

- **No crash** → the rect (or rect+text together) was the trigger, and
  text-only is safe — text-only stands as the design.
- **Crash again** → the rect is acquitted; the text (or something else in the
  per-frame load) is the trigger, and the hunt points at the rest of the load
  the draw census names.

## Probe identification

- stations.txt now carries the one-time line **`live box text-only (bisect
  probe)`** (verified in the binary; the old `live box off (bisect probe)`
  line is gone), so a crash/no-crash session is attributable to THIS build,
  not to `3c9814eb`.
- The drawables snapshot's `box=` field now distinguishes the form:
  **2 = text-only live (rect off), 1 = full box (rect+text), 0 = not drawn.**
  It no longer reads 0 while the text is live.

## Files changed (4)

- `src/callouts.cpp` — `DrawDispatchBox` gains the `rect` flag (rect drawn
  only when set); the probe flag `kCalloutLiveBoxOff` becomes
  `kCalloutLiveBoxTextOnly`; the live-box call site draws text-only; the
  snapshot's `box=` reads 2/1/0 as above; comments updated.
- `src/core.h` — `DrawDispatchBox` declaration gains the `rect` parameter.
- `src/backup_pursuit.cpp` — pursuit call site passes `rect=true` (behaviour
  unchanged).
- `src/duty.cpp` — stations build marker updated to
  `live box text-only (bisect probe)`.

## What did NOT change

- **The A/B offer box** — untouched (separate draw; still draws its rect).
- **The pursuit box** — untouched (still draws its rect via the shared
  function, `rect=true`).
- **Everything from `3c9814eb` is kept exactly:** the whole-mod draw census
  (tools mask, dls, pbox, hint, blips), the entity-watch distance fix, the
  abandon snap-back fix, the dead help-probe cleanup.
- Locker cycle fix, callout crash instrumentation, mission-entity calls,
  manager-spawn logging, abandon arming, A/B box lift, red-dot blip, 5-tone
  cycle, L3 hold, welcome screen, heartbeat/watchdog instrumentation,
  pullover en-route block, ID-card display, v0.9.5 badge — all untouched.

## Gates

- Fingerprint audit 5/5 · signature audit PASS · post-checks PASS
- Clean == incremental **byte-identical** (cmp, both `185ce45f`)
- Self-test census **129 held** · host suite **182/0 held** (nothing removed
  or weakened)

## Hardware rows for StarkillerVv

1. Boot this build; confirm stations.txt carries
   `live box text-only (bisect probe)`.
2. Run callouts as usual — the on-scene text shows with **NO box behind it**.
3. **No crash** across the session → the rect was the trigger; text-only
   stands as the design.
4. **Crash again** → send the Atmosphere log + callout-phase.txt +
   stations.txt; the rect is acquitted and the text/load is next.
