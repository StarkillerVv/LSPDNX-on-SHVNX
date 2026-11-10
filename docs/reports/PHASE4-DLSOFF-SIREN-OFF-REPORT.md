# PHASE4 — DLS-OFF SIREN-OFF FIX REPORT

Candidate: `57c954c30bf4e66275c9a253217225c383d4c6fd20a563ce69d5c1e54552f281`
Size: 1,073,152 B — ⚠ SAME SIZE as `8d7fbad5`, `e6ec169a` and
`0c392834`. SHA-256 is the only distinguisher.
ModuleId: `12b76eaf4d3fc5377f39ce3dc0cebba3204f31b3`
Baseline: `0c392834` (tree verified byte-identical to
`lspdnx-src-0c392834.zip` before editing). This build carries that
baseline's breathe-hold fix (the `DlsForceNoContext` `==` correction)
untouched — retest 2 below covers it.

## Hardware report (StarkillerVv, 2026-11-08, on `e6ec169a`)

"When holding left D-pad, dls off should turn siren off."

## The defect, in plain words

Under the Phase 4 scheme, holding D-pad Left means **siren OFF**,
and the mute toggle moved to holding D-pad Down. But that scheme was
only wired into the DLS-On path (`DlsDleftHoldOff`, the per-car OFF
state). In **DLS Off** mode — DLS set to Off in the menu, the siren
sounding is the game's own stock siren — all three hold-Left sites in
the D-pad Left classifier still called the pre-Phase-4 legacy
behaviour left over from the 2026-11-01 DLS on/off build:
`DlsDleftFireHold`, the **mute toggle**. So in Off mode a hold could
only mute or unmute the stock siren; nothing could switch it off
from the hold.

## The change (`src/dls_mem.cpp` only)

A new helper, `DlsOffModeSirenOff(Vehicle veh)` (beside
`DlsDleftHoldOff`): at the hold's single firing, if the
`SET_VEHICLE_SIREN` native is available (`g_p2n.setSiren`) and the
vehicle's siren is on, it calls `SET_VEHICLE_SIREN(veh, false)`
once and pushes one runtime log line, `siren off (DLS off mode)`.
If the siren is already off — or the native is missing — it does
nothing: no write, no log, no claim.

The three **Off-mode** Left-hold sites now call it instead of
`DlsDleftFireHold`:

1. the gated/drop classifier (context lost mid-press, classified at
   the drop);
2. the live classifier's threshold crossing while held;
3. the release sample's "crossed between samples" path.

Nothing else moves:

- The **DLS-On** hold paths (`DlsDleftHoldOff` — the Phase 4 OFF
  state) are bit-for-bit as before, at all three sites.
- The **D-pad Down classifier is untouched**: its mute toggle still
  fires only while DLS is On, exactly as ordered.
- No DLS stage state changes, no mute-state changes, no table
  writes. Three comments that still described the removed legacy
  behaviour were updated to match.

Two factual notes, no action taken on either (out of scope):

- **A Left TAP in Off mode does nothing today** — and still does
  nothing in this build. `DlsDleftCycleTap` returns immediately
  while DLS is disabled: no stage step, no feed, no siren action.
  Only the hold acts.
- **Off mode now has no mute toggle at all**: Left hold is the
  siren-off, and Down stands down while Off (it is DLS-On only).
  That is the direct consequence of this order; if a mute is ever
  wanted in Off mode it needs its own order.

Manifest vs `0c392834`: **only `src/dls_mem.cpp`** differs.

## Gates

- Incremental (1 unit: dls_mem.cpp) + clean `./build.sh`
  **byte-identical** (`cmp` direct), both `57c954c3…`.
- Fingerprint **5/5** + signature **PASS** + post-checks **PASS** on
  both runs.
- Boot census **112 unchanged** (Check 9 + Check1 10 + Check2 93;
  selftest.cpp untouched).
- Host suite re-run: **128 passed, 0 failed** (all 11 batteries).
  Honest scope note: the host suite covers the parser, compose and
  the pure decision functions — it does not exercise the live
  D-pad classifier path. This fix's proof is the hardware retest
  below.
- Tests NRO `82d2bda5…` preserved. `TASK_ARREST_PED` **0** in
  source and binary.

## Retests (simple words)

This build carries BOTH fixes — the new siren-off and the breathe
hold from the previous build.

**Setup for both:** copy `lspdnx-57c954c3.nro` and **verify the
SHA-256 starts `57c954c3`** (four builds now share this size — the
hash is the only way to tell them apart). Load manually the same
way.

**Retest 1 — DLS Off hold turns the siren off:**

1. In the menu, set **DLS to Off**.
2. Get in a police car and turn the **stock siren on** with the
   game's own siren control, so it is sounding.
3. **HOLD D-pad Left.** The siren must **switch off** — fully off,
   not just muted.
4. A short **tap** on Left must NOT do it — tap stays inert in Off
   mode; only the hold switches the siren off.

**Retest 2 — Breathe-Off hold on foot (from the previous build):**

1. Set **DLS back to On**.
2. Get in a police car, tap D-pad Left to **Stage 1** (the
   Stanier's Breathe-Off stage), siren on.
3. Step out and stand next to the car: **the lights must keep
   their no-breathe hold while you are on foot** — steady pattern,
   no breathing. (The driverless siren *tone* is silenced by the
   game itself — lights only, as before. Walking away or turning
   the siren off ends the hold, by design.)

## Deliverables

- `~/workspace/lspdnx-57c954c3.nro` (hash above)
- `~/workspace/lspdnx-src-57c954c3.zip` (`82eae085…`, 70 entries,
  integrity PASS, contents verified == tree)
- This report, also in `docs/`.
