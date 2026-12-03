# L3 hold-contrast — report

**Candidate `3eda9139`** — 1,220,608 B (new unique size, no collision),
SHA-256 `3eda9139636d3af9e4022dd7645b83f05f65b68fb274a8dd74766c7fe0de24b9`,
ModuleId `b32c8614…`. Base `900563dd` reproduced byte-for-byte before editing.
Delivered 2026-11-15 ~09:38 EST.

## The order

StarkillerVv, 2026-11-15 09:27 (tapped "Build it"): the L3 hold plays Yelp,
unless the current tone is Yelp or Yelp 2, in which case it plays Priority.
Release resets to Wail, as today. This build supersedes the mute-dip option —
the mute-dip is closed as not needed, not built.

His symptom, verbatim: "on wail the hold plays Yelp then resets; on the
other tones the hold is silent then resets."

## Hold-pick table

| Current tone | Hold plays | Counter | FAST slot |
|---|---|---|---|
| Wail | Yelp | 1 | EXTRA1 |
| Wail 2 | Yelp | 1 | EXTRA1 |
| Yelp | Priority | 0 | untouched (WARNING child) |
| Yelp 2 | Priority | 0 | untouched (WARNING child) |
| Priority | Yelp | 1 | EXTRA1 |

## Why the old hold behaved that way (game source, build 2699)

Read from the tree before writing anything (`UpdateSiren`,
`vehicleaudioentity.cpp:9971`; `ProcessSirenAndHorn`, `Vehicle.cpp:16184`;
`PlayVehicleHorn`, `vehicleaudioentity.cpp:11051`):

- The child is picked at FAST-loop CREATION only (FAST case: counter == 1
  → FAST child, else WARNING; the counter is then zeroed). A counter write
  while a loop is live does nothing to that loop — the loop must fall first.
- The FAST loop lives exactly while the horn bit is set (FAST case:
  `!IsHornOn()` → stop loop, state SLOW). The bit clear is what kills it.
- While L3 is held ≥ 200 ms, the game calls `PlayVehicleHorn()` EVERY
  frame, which sets the horn bit. So a single bit clear at the hold edge
  would be undone before the fall — the hold's wait must keep the bit
  clear every tick, and keep the hold counter written so any creation in
  the fall reads the hold pick.
- `PlayVehicleHorn` with siren audio on sets the bit and returns early
  while the siren loop is live — the game never sounds a separate horn
  over a siren loop. (That is why the horn itself stays unbuildable and
  the mute-dip was the only horn route; this build does not need it.)
- Note: for the player driver the state machine never reaches WARNING
  (state 3) — the WARNING *sound* plays while the state stays FAST (2).
  The mod's state-3 branches are unreachable for the player, harmless.

## Mechanism built

Pure function `DlsToneHoldTone` (`src/dls.h`, `src/dls_mem.cpp`): Wail /
Wail 2 / Priority → Yelp; Yelp / Yelp 2 → Priority; out-of-range → Yelp.

The hold reuses the tap's own machinery, nothing new:

- **Press edge** (`DlsToneTick`, after validation): capture the hold tone,
  write its FAST-slot value through `DlsToneApplyFastForTone` (the Yelp
  tap's own write — EXTRA1 for Yelp, no write for Priority), arm the
  tap's re-entry (`DlsToneReenterArm`, hold counter, no deadline — the
  hold sustains until release) with a step-release. A tap's entry already
  in flight is RETARGETED (the arm's documented behaviour): newest input
  wins the sound, the selection is untouched. Log: `tone hold tone=<hold>
  from=<selection>`.
- **Wait** (`DlsToneTick` wait block): while the horn is physically held,
  the wait does NOT return early empty-handed — it clears the horn bit
  and holds the pending entry's counter written every tick (see the game
  source above for why). A tap wait with L3 up is untouched: the game
  itself clears the bit via `StopHorn`. Log lines name the hold entry
  (`tone hold reentry sawSlow ms=` / `tone hold reentry timeout`).
- **Entry / active**: the entry and FAST-observed lines name the hold
  tone (`tone hold enter tone=<hold> from=<selection> counter=` /
  `tone hold active tone=<hold> from=<selection> cntNow=`). The hold
  marker drops when FAST is observed — the entry is live.
- **Hold block**: every tick while held and sounding — re-apply the hold
  tone's FAST-slot value (silent; `DlsToneSetFastValue` short-circuits
  when the value is already in place, so this is a read + compare per
  tick and a store only when the slot was clobbered — a Down tap mid-hold
  restores the slot to its loaded value through its own release, and the
  hold must keep its own value in place for the whole hold, not just at
  the edge); write the hold tone's counter, SKIPPED while any entry is in
  flight (pending wait or counter hold — the entry's own counter owns the
  creation window, and this block runs last in the tick); assert the horn
  bit. The counter is the hold tone's counter through
  `DlsToneCounterForTone` (1 for Yelp, 0 for Priority).
- **Release**: unchanged — `DlsToneReset("l3 release")` through the
  existing path, selection to Wail, and the release restores the FAST
  slot to its loaded value (`DlsToneRelease`, the one funnel every final
  release passes through). New `holdTone` / `holdWait` runtime fields are
  cleared in `DlsToneRelease`, `DlsToneForget`, the vehicle-change reset,
  and when a tap takes the pending entry over (`DlsToneTap`).
- **Burst deadlines** stay deferred while L3 is held (existing rule).

## What did NOT change

The 5-tone cycle, burst durations/reverts, mute behaviour,
muted-tap-unmutes-at-Wail, welcome rows, locker default cop, the v0.9.5
badge, DLS. The counter table (`DlsToneCounterForTone`) is unchanged —
the hold passes its hold tone through it, never the current selection;
the 2026-11-14 "sounds at the current tone" order is superseded by the
2026-11-15 contrast order (comments updated in `dls.h` and the tone
section header). No new native, no new write mechanism. The mute-dip was
NOT built; its call is closed as not needed.

## Files changed (4)

- `src/dls.h` — `DlsToneHoldTone` declaration + comment; counter-table
  comment updated.
- `src/dls_mem.cpp` — `DlsToneHoldTone`; `holdTone` / `holdWait` runtime
  fields; press-edge arming; held-wait bookkeeping; hold-aware log
  lines; hold-block rewrite; clearing in release / forget /
  vehicle-change / tap-takeover; section-header comment updated.
- `tools/host-suite/extract.py` — `DlsToneHoldTone` extracted.
- `tools/host-suite/batteries.cpp.inc` — new battery "tone hold contrast
  (L3 hold-contrast pick)" (3 checks).

## Gates

- Base `900563dd` reproduced byte-for-byte before editing.
- Clean build: fingerprint 5/5, signature PASS, post-checks PASS.
- Incremental build byte-identical (`cmp` clean), same SHA-256.
- Self-test census **129 held** (Check 9 + Check1 10 + Check2 110).
- Host suite **180/0** (was 177/0; +3 new hold-contrast checks, nothing
  removed or weakened).

## Honest notes / known edges

1. **The kill is a per-frame race, stated plainly.** During the hold's
   wait the mod clears the horn bit every tick while the game re-sets it
   every frame (`PlayVehicleHorn` while L3 is held ≥ 200 ms). The loop
   dies when `UpdateSiren` observes the bit clear. The ordering is not
   phase-locked — the probe's own readback (bit 0 in 37/38 samples under
   per-tick writes) is the evidence the flap drifts rather than locks —
   so the kill is expected within a few frames, and the 1000 ms wait cap
   degrades to entering anyway. If the loop never died, the hold would
   sound the old tone until release (the same as today's symptom, not
   worse, and the release still resets to Wail). The hardware rows below
   are the verdict: if a hold tone does not sound, the stations lines
   `tone hold …` / `tone hold reentry …` say exactly which leg failed.
2. **Mid-hold tap.** A Down tap while L3 is held takes the pending entry
   over (its own counter + slot write); the hold block's counter write is
   skipped while that entry is in flight, then follows the new selection.
   The tap's selection is preserved and the release resets to Wail. If
   the game creates a loop mid-wait on a stale counter before the tap's
   entry fires, the sound is the stale tone until release — a pre-existing
   corner (the old code had the same exposure), not introduced here.
3. **Press edge while the siren is off** is consumed without arming (the
   edge discipline: edges never go stale). Holding L3 across a siren-on
   needs a re-press to arm the hold.
4. **Tone lines vs the ring flood.** The hold lines are single lines per
   hold; the `siren state:` flood can still evict them from a long
   stations capture — the dedupe of that flood is a separate logging job,
   not built here.

## Hardware rows (StarkillerVv)

Siren on, in the car, pack v3.7 + module v9.0 + this build. At each of the
five tones, hold L3 and name the sound heard, then release:

1. Wail → hold: **Yelp**; release → Wail.
2. Wail 2 → hold: **Yelp**; release → Wail.
3. Yelp → hold: **Priority**; release → Wail.
4. Yelp 2 → hold: **Priority**; release → Wail.
5. Priority → hold: **Yelp**; release → Wail.
6. Down-tap cycle still works through all five (feed names unchanged).
7. Down hold still mutes; muted tap still unmutes at Wail.
8. stations.txt: `tone hold tone=<hold> from=<selection>`,
   `tone hold enter …`, `tone hold active …`, `tone reset (l3 release)`.
   If any hold sounds the wrong tone, send stations — the hold lines say
   which leg failed.
