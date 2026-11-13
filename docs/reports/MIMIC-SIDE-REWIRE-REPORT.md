# MIMIC SIDE RE-WIRE — option B, FLIP LIVE

**Date:** 2026-11-13 · **Stacked on:** CUS-11 candidate `91c3f12a`
**Parity-audit row:** O-P9 (Mimic Side row reachable, cycling, persisting — but inert)

## Candidate

- **SHA-256:** `70fdb63501525fcd0418b59007abed742524198e2a69ca238f998d6654f489d2`
- **Size:** 1,089,536 B · **ModuleId:** `5f9f8153be8c8bd1a81d345f1d98c54db984509b`
- ⚠ **Size collision:** 1,089,536 B is now **seven-way** among delivered NROs
  (`114ef1bf`, `c597a358`, `32d63cf0`, `666acac1`, `03aff3dd`, `91c3f12a`,
  `70fdb635`). The hash is the only identity.
- Source ZIP: `lspdnx-src-70fdb635.zip`, SHA-256
  `59e3015197eb2d48e4cd10c4eb1c8416709366e64aea7f7ed20abb819cfe60bb`,
  74 files, byte-identical to the built tree (verified by extraction + cmp).

## Base discipline

The untouched tree clean-built first and reproduced
`91c3f12a42effe122b489dba449809438a379403a3826a378a41eedff0306ea4`
byte-for-byte before any edit. PUR-14's origin guard
(`backup_pursuit.cpp`, `g_pu.origin == kPuOriginCallout`) and the CUS-11
handover (`custody.cpp` `CustodyBookReleasePed` / `CustodyBookWalkAway`)
are untouched — the manifest diff against the `91c3f12a` source ZIP is
exactly two files: **`src/pullover.cpp` and `src/pullover.h`**.

## The defect

Since the 2026-10-19 mimic retune (§13.7), the mimic drive holds a
formation offset captured once from the officer vehicle's frame
(`Pullover::mimicOffX/Y`) and nothing read the Mimic Side selection:
`CpMimicLeft()` was consulted only by the row's label, its adjust case
and the self-test print. The row cycled and persisted and changed
nothing — PHASE3-PULLOVER §13.7 flagged it at the time as his call;
option B is that call.

## The re-wire (flip live)

In `StopCpTick`'s mimic block (`src/pullover.cpp`), every supervision
cycle (500 ms — the cadence every mimic drive issue already uses):

- The selection is read fresh via `CpMimicLeft()` — section 12's
  original discipline ("the sign of the mimic offset's X, read per
  tick — a mid-mimic edit flips sides", PHASE3-PULLOVER §12 settings
  table), laid over the retune's captured formation.
- The drive point's lateral component is the captured offset
  **negated while the row reads Left** (`|mimicOffX|` under the row's
  sign), in both point paths (the `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`
  path and the manual forward-vector fallback). `mimicOffY` is untouched.
- The capture itself is never mutated — the capture-once formation
  model stands exactly as §13.7 built it. A mid-stop row change
  negates the **live** formation's lateral offset on the next cycle:
  no re-capture, no waiting for the next engagement.
- A new `Pullover::mimicSideLeft` field (zeroed by StopBegin/StopEnd
  beside `mimicForm`, set at capture) records the side the standing
  capture was last computed under; a change against it writes one
  stations line — `cp=mimic side=left` / `cp=mimic side=right` — on
  the flip cycle, so the hardware verdict is in the log, not just
  in the eye.

Scope kept: the row, `SetSide` (unchanged — it still just persists
the selection) and the formation offset application only. No other
pullover behaviour changes; Follow / Marker / reposition untouched.

## PC reference — what was checked, and the flip-timing verdict

- **LSPDFR 0.4.9 decompilation** (`~/workspace/lspdfr049-decompiled/`):
  no mimic feature exists in it at all — a full-text search of the
  decompiled source finds zero occurrences of "mimic". LSPDFR has no
  side selection and no flip timing to match.
- **Custom Pullover** (the CP layer's actual original;
  `~/workspace/lspdfr-library-package/pc-mods/LSPDFR-Custom-Pullover-master/Custom-Pullover/TrafficStopAssist.cs`,
  `MimicMe()`): no side setting anywhere. Its drive point is
  `playerCar.GetOffsetPosition(Vector3.RelativeFront * modifier)`,
  recomputed from the player car's **current** pose on every ~60 ms
  loop iteration.
- **Traffic Policer** (Albo1125; `.../Traffic-Policer-2025-Update-main/Traffic Policer/TrafficStopAssist.cs`,
  `mimicMe()`): the same code lineage, the same live-recomputed front
  point, likewise no side selection.

**Verdict:** no PC implementation defines a Mimic Side or a flip
timing, so there is no PC flip-at-capture behaviour to diverge from.
The one timing fact the PC side does establish is that the mimic
reference is re-read continuously from live state — nothing is frozen
at engagement. FLIP LIVE matches that shape; the frozen-at-capture
behaviour being replaced was LSPDNX's own §13.7 retune, and LSPDNX's
§12 design (the layer modelled on the PC original) was explicitly
flip-live ("a mid-mimic edit flips sides on the next tick"). His
explicit FLIP LIVE pick is therefore implemented with **no PC
divergence to declare** — the divergence is against §13.7 only, and
it is the fix itself.

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** · post-checks **PASS**
- Clean build == incremental build **byte-identical**
  (candidate hash above from both)
- Host suite **160 passed / 0 failed** — unchanged; stated plainly:
  the suite covers the pure DLS decision functions, not the live
  pullover path. This fix's proof is the hardware row below.
- Census **112, unchanged** (Check 9 / Check1 10 / Check2 93) —
  no self-test call sites added or removed.

## Hardware proof row (owed)

One live pullover: stop a car, Pullover page → **Mimic → On**, creep
forward so the suspect settles into formation on one side. Without
ending the stop, set **Mimic Side** to the other side (Left ⇄ Right).
**Pass:** on your next creep the suspect crosses to the mirrored side
of your car — the current formation flips immediately, mid-stop, no
re-engagement — and `stations.txt` gains a `cp=mimic side=left` (or
`=right`) line at the flip. Flip it back: he crosses back.
