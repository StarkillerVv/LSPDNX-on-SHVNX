# SFIX-2 — SF-2: roll once per stop (scenarioRolled latch)

**Programme:** LSPDNX traffic-stop audit fix chain (SF), fix SF-2
(audit F-11; TS-P4 correction C-2 folded in).
**Base:** `b45ca51fdecb5cdddcb946b6ac0ce5bb405c6777faaca2850128eba30c7d9029`
(SFIX-1; reproduced byte-for-byte before the first edit).
**Candidate:** `a0d3ea37dad13bba272af760ca7d78fd10c3d34d3706aa90736a85229d2f56fa`
· 1,359,872 B · ModuleId `d1f4786212d5ec0a28c755b03fcf49042810be70`.
**Source ZIP:** `lspdnx-src-a0d3ea37.zip`, SHA-256
`8bab2d9b482d9730723747777ee34dcd242ed6176488de5afa9d1b85ed8e5fd6` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **nine-way** collision. Only the hash
> tells them apart.

## Delta vs the SFIX-1 tree — 2 files

- `src/pullover.h` — the `scenarioRolled` field beside
  `scenarioPending`.
- `src/pullover.cpp` — the latch set inside `StopScenarioRoll`;
  both arrival entries arm `scenarioPending` only while the
  latch stands false; the latch zeroed at `StopBegin` and in
  `StopEnd`'s zero block beside `scenarioPending`.

## The defect (convicted, F-11)

`scenarioPending = true` was set by both arrival entries, and
every reposition (Follow endpoint, marker send, hold-horn)
re-enters through those same entries — so each subsequent
walk-up re-ran the full scenario roll. No classify input changes
between rolls (same persona truths, same wanted state), the
deterministic legs are idempotent, so all that re-drew was the
invented residual 3% (24‰ car + 6‰ foot, arithmetic verified) —
compounding to ≈8.7% by the third roll and ≈14% by the fifth,
taxing exactly the drivers already judged compliant. PC's resist
roll is fresh dice per *call*, but its calls are per-demand
decision points answering new officer actions; LSPDNX's re-arm
was per-*arrival*, an event in the officer's layer. It is the
flee analogue of the boundary re-roll XD-IMPAIR convicted: the
encounter's dice were not rolled once per encounter.

## The fix

A `scenarioRolled` latch on the stop:

- **Arm gate:** `StopArrived` / `StopHardStop` set
  `scenarioPending` only when the roll has never run this stop.
- **Latch set:** inside `StopScenarioRoll` itself, immediately
  after the persona read — and **only on a ready-persona read**
  (TS-P4 C-2: `p.used && p.ready && p.ped == s.driver`). A
  persona not yet generated at the first walk-up reads
  all-clean, making that roll residual-only; latching on it
  would leave the driver never judged once known, and exotic
  mid-stop live-wanted writes (ALPR migration / stamp mirror)
  can still flip the wanted leg. On a ready read the driver is
  judged, once, whatever the outcome.
- **Zeroing:** `StopBegin` and `StopEnd`'s zero block, beside
  `scenarioPending` (the audit's named sites).

B-11's repair is preserved exactly (TS-P4 V-6): a stop whose
first arrival never got a walk-up still rolls at the first
walk-up after a reposition (the roll has never *run* — pending
was never consumed by a run); the hook's custody-clear branch
is untouched (a custody claim still clears a pending roll
without setting the latch); an unrolled stop still ends
unrolled. The fleet-test and unprobed early returns in the roll
never reach the read and never latch.

Disclosed placement pick: TS-P4 described the latch as set
"beside the hook's roll call" (ped_menus.cpp) — but the hook
cannot see whether the roll's read was ready, and C-2 makes
readiness the latch's condition. The latch therefore sets
inside the roll, at the one point the read's readiness is
known; the hook is unchanged. Same semantics, the only seam
where C-2 is implementable.

## Gates

- Base `b45ca51f` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`a0d3ea37…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Stop a compliant driver, walk up (he complies), then
   reposition the car several times and walk up again each
   time: he **never** flees on a later walk-up — the roll ran
   once. (Before the fix, each reposition carried a fresh ~3%
   flee draw.)
2. A wanted driver still flees at the **first** walk-up,
   exactly as before.
3. A stop whose first arrival never gets a walk-up (reposition
   first, then approach): the roll still runs at that first
   walk-up — B-11's behaviour preserved.
4. Claim the driver into custody before any walk-up, release
   him, reposition, walk up: the roll can still run (the
   custody clear never latched it).
