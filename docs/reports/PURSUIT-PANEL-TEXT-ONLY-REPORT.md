# PURSUIT PANEL TEXT-ONLY — Report (2026-11-15)

**Candidate `7ee9e86e`** — built on `185ce45f` (the live-box text-only probe
tip), which it **SUPERSEDES as the probe to boot**. The pursuit panel now gets
the same text-only fix the live callout box got in `185ce45f`.

- **NRO:** `~/workspace/lspdnx-7ee9e86e.nro` — **1,253,376 B** (SAME SIZE as
  `3c9814eb` and `185ce45f` — verify by hash), SHA-256
  `7ee9e86ea1effaa7d0dc90273a2e6cf6e7c8cfe594882ebea46b39e54f1908e1`,
  ModuleId `1e31c371992f4e9ad6a20d094b0c48a005a8807a`
- **Source ZIP:** `~/workspace/lspdnx-src-7ee9e86e.zip` — 75 files,
  SHA-256 `892c8308a10b10d0d55d422bcd209c9c0dd64164a636e1b66636febaef779a18`,
  verified byte-identical to the built tree (all 75 files)
- **Base verified:** the tree reproduced `185ce45f` byte-for-byte before
  editing (fingerprint 5/5, signature PASS, post-checks PASS on the base
  build)

## The one change

StarkillerVv's order (2026-11-15 ~16:15, Drawing audit chat): *"pursuit panel
should be fixed as callouts is."*

The **pursuit panel** (the PURSUIT title row + the TIME/PHASE/LV/UNITS/PIT
status line, drawn by `PursuitDrawPanel` for the whole pursuit) now draws
**TEXT ONLY** — no background panel rect. Both text lines, their position,
and the panel's lifetime are unchanged; only the background rectangle is
removed, exactly mirroring what `185ce45f` did to the live callout box.

Mechanism: `PursuitDrawPanel` (`src/backup_pursuit.cpp`) passes `rect=false`
to the shared `DrawDispatchBox` construction (the flag `185ce45f` added), so
the `ToolsPanelRect` background call is skipped. Per-frame draw count for
the pursuit panel drops from 18 calls (rect 2 + 2 text rows × 8) to 16
(text only). Stacked with the callout's box during a callout-born pursuit,
the pair now totals 24 + 16 = 40 calls/frame (both text-only).

## Probe identification

- stations.txt now carries the one-time line **`live box + pursuit panel
  text-only (bisect probe)`** (verified in the binary; the old
  `live box text-only (bisect probe)` line is gone), so a crash/no-crash
  session is attributable to THIS build, not to `185ce45f`.
- The drawables snapshot's `pbox=` field now mirrors the `box=` convention:
  **2 = text-only live, 0 = not drawn** (it read 1 in the earlier probe
  stages, when the pursuit panel still drew its full box).

## Files changed (3)

- `src/backup_pursuit.cpp` — `PursuitDrawPanel` passes `rect=false` to
  `DrawDispatchBox`; comments updated (draw count 18 → 16, stacked total,
  text-only note with his order).
- `src/duty.cpp` — stations build marker updated to
  `live box + pursuit panel text-only (bisect probe)`.
- `src/callouts.cpp` — the snapshot's `pbox=` reads 2/0 as above; comment
  updated. (Census otherwise identical.)

## What did NOT change

- **The A/B offer box** — untouched (separate draw; still draws its rect).
  He did not name it.
- **The live callout box** — untouched (already text-only since `185ce45f`).
- **The ID-card display** — untouched.
- **Everything from `185ce45f` is kept exactly:** the whole-mod draw census
  (tools mask, dls, pbox, hint, blips), the entity-watch distance fix, the
  abandon snap-back fix, the dead help-probe cleanup.
- Locker cycle fix, L3 hold, 5-tone cycle, welcome screen, heartbeat/watchdog
  instrumentation, pullover en-route block, v0.9.5 badge — all untouched.

## Gates

- Base `185ce45f` reproduced byte-for-byte before editing
- Fingerprint audit 5/5 · signature audit PASS · post-checks PASS
- Clean == incremental **byte-identical** (cmp, both `7ee9e86e`; the
  incremental build recompiled exactly the 3 edited units)
- Self-test census **129 held** (selftest sources untouched; PHASE string
  set identical to the base NRO) · host suite **182/0 held**

## Hardware rows for StarkillerVv

1. Boot this build; confirm stations.txt carries
   `live box + pursuit panel text-only (bisect probe)`.
2. Run a pursuit — the panel shows the suspects line + TIME row with
   **NO box behind it**.
3. **No crash** across the session → the second rect is acquitted-by-removal;
   both per-frame panels are now text-only.
4. **Crash again** → send the Atmosphere log + callout-phase.txt +
   stations.txt; the remaining per-frame load the draw census names is next.
