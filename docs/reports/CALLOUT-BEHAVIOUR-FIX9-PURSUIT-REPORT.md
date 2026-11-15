# CALLOUT-BEHAVIOUR-FIX9 — S2 PURSUIT LIFECYCLE (Batch 2, BF1)

**Date:** 2026-11-14 · **Base:** tip `1c24700e` (reproduced byte-for-byte before
editing: SHA-256
`1c24700e9cc7c1030855b96ca2844a346aa0b6dbb9512179c9783cc01647c696`,
1,183,744 B) · **Candidate:** `8447ecd1…`

**NRO:** `lspdnx-8447ecd1.nro` — SHA-256
`8447ecd1359e01f91b8e51ff3546bbfb32927172289e07fc23c4b625c135207f`,
1,187,840 B, ModuleId `a73f978a…` — **new unique size (no collision)**.
**Source ZIP:** `lspdnx-src-8447ecd1.zip`, SHA-256
`ad808861da9d4b88660cc64bbf920e722f55bc4f2b21a3c958f1819b3699c512`
(76 files; both edited files hash-verified inside the ZIP against the tree).

**Gates:** fingerprint audit 5/5 · signature audit PASS · post-checks PASS ·
clean build == incremental build BYTE-IDENTICAL (same SHA) · self-test census
**116** (unchanged — the new pins are assertions inside the existing pursuit
test functions, and the census counts only `Check(`/`Check1(`/`Check2(`
call sites, of which this build adds none) · host suite **162/0**.

**Scope:** BATCH2-MASTER.md §4 fix shapes for **B-2, B-3, B-12, B-18, B-21**
(S2 pursuit suspect lifecycle) only. B-1 (megaphone) is PARKED by his order and
was not touched. Nothing outside these five findings was changed.

## Files changed (2)

- `src/backup_pursuit.cpp` — all five findings (398 changed lines vs base).
- `src/callouts.h` — 3 lines: a declaration for `CalloutCombatPed`, so the
  pursuit's fight branch can call the callout's own combat helper (the
  definition in `callouts.cpp` is unchanged).

No new native was introduced. Every native used was already probed in the
tree: `GET_PED_IN_VEHICLE_SEAT` (the stop's own seat read),
`GIVE_WEAPON_TO_PED` (the stop's `g_sn.giveWeapon` probe),
`TASK_DRIVE_BY` + its underneath query/clear (the stop's car-fire set),
`TASK_COMBAT_PED` (the callout helper), `IS_PED_SHOOTING` (the pursuit's
shots witness). MICROSMG hash `0x13532244` is the tree's own value
(`dw_tables.h:39`, `loadout_tables.h:337`).

## What changed, in plain words

### B-2 — Pursuit passengers exist now
At the fresh latch (stop flee or callout chase), the car is read for
passengers: every occupied passenger seat (0–2) joins the pursuit as his own
suspect in a free slot, on the same vehicle and the same origin as the driver.
He gets the same drive task, and is counted, filed (evading charge from his
own origin) and wanted-written per suspect exactly like the driver — the
existing per-slot ending machinery does that with no extra code. One in four
passengers is armed (PC's roll): an armed passenger is given a Micro SMG
(250 rounds, equipped) and fires the stop's drive-by shape from the car.
A passenger carries no blip of his own — the driver's mark already names the
car, and a second mark on the same car would read as two cars. The bail bails
both: every bail trigger is per suspect and reads the shared vehicle, so the
passenger's leg fires on the same wreck / pin / strip the driver's does.
**Watch it:** the passenger's drive-by has its own witness latch (below),
because a passenger has no driving task for the underneath query to read.

### B-3 — The boxed surrender is no longer a remote arrest
The boxed trigger is unchanged (≥ 2 officer vehicles within 12 m, speed
< 0.5 m/s for ≥ 4 s). What changed is the claim: `PursuitClaimSuspect` now
fires only when the officer — or a backup officer on scene (partner, then
registry crews) — is within **3.0 m** of the suspect, the custody verb range
(`kPuClaimRange`, the same literal as `custody.cpp`'s `kCustodyRange`). Out of
range the beat retries as today and the suspect waits. The surrender hands-up
is now **indefinite (-1, the standoff's own shape)** instead of 8,000 ms — the
8 s timer that expired while the officer parked and walked up is gone. The
claim's own 3 s cuffing hands-up (the arrest beat inside the claim) is
untouched, and Pass 1's direct custody-upgrade path (G-13: a detained entry
upgrades, never resolves directly) is untouched.

### B-12 — Bailed suspects stop running, and some fight back
At the bail, two things are rolled per suspect: the run's length, **25–50 s**
(PC's exhaustion model), and a **1-in-4** roll for whether this suspect turns
and fights when the officer closes on him on foot. On foot now:
- **Exhaustion:** when his run ends he stops and surrenders — indefinite
  hands-up — and the B-3 proximity-gated claim path takes him from there. If
  the officer never walks up and loses sight of him for 30 s, the standing
  lost rule still ends him (Lost). The 30 s lost rule itself is unchanged.
- **Fight:** if the bail rolled him a fighter and the officer closes on foot
  inside **8.5 m** (PC's ring), he turns and fights — one call to the
  callout's own `CalloutCombatPed`, the same helper the knife callout uses.
  The fight ends the way fights end here: arrest (custody claim), death
  (Wrecked), or lost to sight. If exhaustion fires first, he surrenders and
  never fights.
- The foot surrender's claim retry lives in Pass 1, because Pass 3 skips
  bailed suspects — a bailed man who surrendered is claimed from the same
  pass that already watches him for custody and death.

### B-18 — The bail is a decision first, a mechanical exit second
On the wrecked, pinned and strip-crawl triggers, the suspect first rolls the
ChaseData surrender table — **wrecked (badly damaged) 50%, strip crawl (tyre
burst) 25%, pinned (the PIT column, by the incident's phase) 5/25/50%** — and
on a won roll he surrenders **in the car** (engine off, speed pinned,
indefinite hands-up) instead of bailing, with the B-3 claim path taking him
from there. On a lost roll the existing mechanical bail runs, byte for byte.
The car-gone trigger (the vehicle no longer exists) rolls nothing — there is
no car to surrender in — and bails as today.

### B-21 — The chase drives on capability, not on a clock
The 26.0 → 33.0 at 30 s → 40.0 at 90 s phase ladder is gone. Each suspect's
drive speed is rolled at his latch from ChaseData's band, **20–50 m/s**, and
his style follows the shipped table's own boundary (33, the old phase-2
speed): at or above it he drives reckless (786468), below it road-legal-ish
(786469). A burst tyre — strip-confirmed or a PIT tyre effect — multiplies his
speed by **0.15**, applied by re-issuing his drive task the moment the burst
lands. The phase clock itself survives: it still opens PIT authorization
(phase 2) and the seam's escalation signal (phase 3), and the panel still
shows it — it just no longer sets the speed. The pursuit level clock (90 s
steps, roadblocks) is untouched.

## What did NOT change (stated gaps)

- **The passenger's drive task is issued, not proven.** The passenger slot
  gets the same `TASK_VEHICLE_DRIVE_WANDER` issue as the driver, as the fix
  shape orders. The engine most likely no-ops a drive task on a passenger
  (he is not the driver), but if it instead disturbs the driver's task or
  shuffles seats, the pursuit's driving breaks visibly — hardware row (a)
  below is the check. The one-line revert, if it ever fires, is to skip the
  drive issue for passenger slots.
- **The passenger's drive-by re-issue witness is `IS_PED_SHOOTING`.** It
  reads an instantaneous state, so a re-issue can land in a gap between
  bursts and restart the aim cycle. Bounded (one re-issue per gap, only
  inside the 50 m abort range), no feed or log spam, but the driver's
  underneath query remains the cleaner witness — the passenger simply has
  no driving task for it to read.
- **The 1-in-4 fight roll is this build's stated choice.** No PC percentage
  for the pursuit fight is on disk (the audit cites the knife's 8.5 m ring
  and the fake-surrender ambush, not a pursuit number). The 25–50 s run, the
  8.5 m ring and the 20–50 / 0.15 capability numbers are PC data; the fight
  frequency is not.
- **The 30–40 s exhaustion interval is data held, not wired.** PC's model is
  a 25–50 s run then a 30–40 s interval; this build uses the run, and the
  surrender it ends in is terminal — the claim path or the lost rule ends
  the pursuit from there, so there is no second run to space out.
- **Join-time passengers are not read.** A PUR-02 join latches one ped by
  design; a joiner's own passengers stay in his car unlatched. The fresh
  latch (stop flee, callout chase) covers the two latch families the audit
  names.
- **The pinned surrender roll uses the PIT column by phase (5/25/50%).**
  The audit's table lists "PIT 5/25/50%" without saying what the three
  numbers key on; phase is the read that fits the tree (PIT chance itself is
  phase-keyed, 25/40). If the compare chat's ChaseData read says otherwise,
  the table is one pure function to re-key.
- **G-13 stands.** A custody entry resolves only when arrested; detained
  upgrades, never resolves directly — verified untouched (Pass 1's upgrade
  path and `PursuitClaimSuspect`'s upgrade branch are byte-identical).
- **No megaphone work.** B-1 is parked by his order; `megaphone.cpp` is
  untouched.

## Self-test pins added (all in `PursuitPhaseSelfTest`, census stays 116)

Capability band 20/50 + min < max · style cut at 32.9 / 33.0 / 20 / 50 ·
drive speed 40.0 unburst, burst mult constant 0.15, burst speed 40 → ~6.0
(windowed, not exact — float product) · `PursuitSuspect` defaults (cap 26,
style 786469, all new flags clear) · surrender table (wrecked 50, strip 25,
pinned 5/25/50 by phase, unknown trigger 0) · claim range 3.0, fight ring
8.5, exhaustion run 25000/50000, passenger armed roll 1-in-4 (draw 0 armed,
1–3 not). The old `kPursuitPhases` pins were removed with the table.

## Hardware rows

Boot `8447ecd1` and run a pursuit. `stations.txt` should carry the new
lines named below.

- (a) **Passenger latch + driving (B-2, the risk check).** Stop a car with a
  passenger and let the driver flee (or chase a callout car with two people).
  The car must drive normally for the whole chase — no seat shuffle, no
  stutter, no parked car. `stations.txt` shows `pursuit: passenger latched`
  (once per passenger). If the car misbehaves with a passenger aboard, say so
  in one line — that is the one-line revert above.
- (b) **Passenger armed fire (B-2).** Repeat (a) enough times to catch an
  armed passenger (1 in 4, Micro SMG). He should fire at you from the
  passenger seat while the car runs; the driver must keep driving under it.
- (c) **Boxed surrender waits (B-3).** Box a suspect in (two of your cars
  within 12 m, car still), then sit 20 m away in your car for 30 s. He must
  stay hands-up and NOT be arrested — no "Arrested" feed line, no custody.
  Walk up to within arm's reach: he is claimed and the pursuit ends Arrested.
- (d) **Exhaustion (B-12).** Chase a bailed suspect on foot without closing
  in. After 25–50 s he must stop and put his hands up where he stands. Walk
  up and claim him. If you hang back and lose sight for 30 s, he resolves
  Lost instead.
- (e) **Fight (B-12).** Run a bailed suspect down on foot, inside arm's
  reach. One in four turns and fights you. (Repeat chases to meet one.)
- (f) **Surrender roll (B-18).** Wreck a suspect's car (or pin him, or strip
  him to a crawl). About half the wrecked ones should give up in the car
  instead of bailing. The ones that do must wait, hands-up, for the walk-up
  claim — same as (c).
- (g) **Capability speeds (B-21).** Run two or three separate pursuits. The
  suspects must drive at visibly different speeds — one slow (~20), one fast
  (~50) — from the start, not all three stepping 26 → 33 → 40 on the clock.
  After a strip or PIT tyre burst, the hit car must crawl (roughly one
  seventh of its pace).
