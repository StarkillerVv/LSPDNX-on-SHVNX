# Callout Behaviour Fix 7 — Cruising Spawns (D3 + D4)

**Candidate:** `7ce798c248efabda3639f173318726fcb499cef65a9edb9bb22256a09dc1ae82`
**Size:** 1,179,648 B · **ModuleId:** `b1c18b1d9a64cf366f4f6248ec9a9a4d6e0bd15e` · badge v0.9.4
**Base:** `0ba2456563c2b08b511ba4886e4a9f30305a35a4fbea05b70bebc74204e27d72` (Fix 6), clean-reproduced byte-for-byte before any edit.

> ⚠ **SIZE COLLISION — the candidate is the same size as its own base.** 1,179,648 B was unique to `0ba24565`; it is now a **two-way** collision (`0ba24565` / `7ce798c2`). SHA-256 is the only distinguisher — verify by hash before booting.

## What this build is

The last build of the callout behaviour programme. The stolen/chase family and the
two parked offences no longer sit parked, engine off, waiting for the officer:
**their vehicles spawn already driving.** Decisions: StarkillerVv's D3
("Spawn them cruising — PC way") and D4 ("Make them moving too"), both
2026-11-14. PC contrast, proven from the readable originals in the behaviour
audit (§2b/§6): `StolenPoliceVehicle.cs:148` — the suspect cruises from spawn,
`CruiseWithVehicle(car, 18f, FollowTraffic|YieldToCrossingPedestrians)`;
`PetrolTheft.cs:125` is the same shape at 17 m/s.

**Descriptor set** (audit census §4, resolved from the report, not memory):

- Chase family — A6 variants 9–16: Stolen Emergency Vehicle, Stolen Cop Vehicle,
  Stolen Bus Incident, Stolen Bus, Stolen Commercial Vehicle, Stolen Dumptruck,
  Stolen Tanker, Money Truck Theft, Manhunt. A4 variants 9–11: Hit and Run,
  Aggressive Driver Reported, Tractor Pursuit.
- Parked pair — A4 variant 4 (Vehicle Driving Without Lights), A4 variant 8
  (Reckless Dirt Bike).
- **Not touched:** A6 variant 17 (High Speed Pursuit) — it already spawns
  rolling via `kCoFxWander21` / stage 21 and is the in-tree precedent, not a
  patient.

## The change (spawn motion only)

1. **New spawn effect `kCoFxCruise`** (Fx kind 23), following the
   `kCoFxWander21` pattern: planned on the driver's seat step, it resolves the
   step's vehicle and issues `TASK_VEHICLE_DRIVE_WANDER(driver, veh, speed,
   786603)`, and sets the new scene flag `s.cruise`. The native is the tree's
   own — hash `0xad6cdbcda713560a`, dev_ng `commands_task.sch:1843`
   (`PED_INDEX, VEHICLE_INDEX, FLOAT CruiseSpeed, DRIVINGMODE Mode`), already
   probed as `g_sn.driveWander` and hardware-proven in HSP, the ChaseFlee
   fallback, and the WarnOff move-along. Style 786603 is the tree's
   normal-traffic pairing (service departures, repaired drivers leaving,
   WarnOff at 10–14 m/s); the flee style 786469 belongs to flight, which has
   not happened yet at spawn.
2. **Crucially, `kCoFxCruise` sets no stage.** `kCoFxWander21` flips the scene
   to stage 21 — High Speed Pursuit's intercept latch. Reusing it would have
   re-fictioned every stolen call as an intercept and stood down the
   deadline/abandon rules. Cruising scenes keep **stage 0** and their shipped
   triggers exactly: the arrival `CalloutChaseFlee` for the family, the A4
   verbs for the pair.
3. **Speeds, one pure home** (`CalloutCruiseSpeed`, battery-pinned): chase
   family **18.0 m/s** (PC's cited figure); the pair **10.0 m/s** (the tree's
   own move-along speed — the brief's "slow drive/cruise").
4. **Engine on at spawn** for the family members that were staged engine-off
   (A6 v9–16, A4 v9, A4 v11 now plan their vehicle with `engineOn = true`,
   joining A4 v10/v4/v8 and HSP, which already did).

## The blip / keeper question (brief point 3) — how HSP's rolling scene is tracked, and the reuse

How the existing machinery treats High Speed Pursuit's rolling scene today:

- The **scene blip** sits static at the anchor (the spawn point) under
  `CalloutBlipKeep`, for the scene's whole pre-latch life.
- The **car itself** carries a second mark — `CalloutFleeBlipKeep`'s entity
  blip (sprite 54, colour 1) on `s.vehs[0]` — while the scene stands pre-latch
  (stage 21 for HSP, stage 22 for a fled-unlatched scene).
- At the pursuit latch, `CalloutBlipYieldToPursuit` retires both and the
  pursuit's own suspect blip rides the car for the chase.

Fix 7 reuses exactly this, no second system: the keeper's band became the pure
`CalloutFleeBlipBand(stage, cruise)` — stages 21/22 as shipped, **plus a
stage-0 scene whose cruise still stands** — and `CalloutSceneTick500` now calls
the keeper on the stage-0 path for cruising scenes (the stage ≥ 20 call inside
`CalloutChaseTick500` covers the rest). A cruising stolen car therefore wears
the same mark HSP's rolling car already wore, from spawn to latch; the anchor
blip stays at the spawn point, as it does for HSP. The pair wears the same mark
while it cruises and sheds it the tick after it pulls up.

## The abandon rule — checked, and fixed (brief point 3)

The shipped rule (and the arrival latch beside it) measures **officer ↔
anchor** (`s.ax/s.ay`): more than 650 m for 10 s abandons the call; under 25 m
is arrival. Against a moving scene both break the way the brief suspected: the
officer following a cruising car away from its spawn point reads as
*abandoning* the scene, and "arrival" would fire at the empty point the car
left — `CalloutChaseFlee` latching a pursuit on a car hundreds of metres away,
or the pair's verbs unlocking beside nobody.

**Fix, in the rules' own voice:** while a scene's cruise stands, the tick's
one `dist` — the value both the abandon rule and the arrival latch read — is
measured to the **scene vehicle** instead of the anchor. Consequences, all
intended: a cruising car the officer never engages drives out of the call
(650 m / 10 s, outcome "abandoned") instead of waiting forever; arrival fires
when the officer actually closes on the car; `CalloutChaseFlee` latches with
the officer on the suspect, as shipped. Parked scenes are untouched (car and
anchor are the same place). The 12-minute deadline is unchanged. The choreo
band's private copy of the abandon rule is not involved — no cruising scene is
a sheet scene.

## The parked pair — D4 is a reversal, and the pull-up

The parked staging of A4 v4/v8 was **deliberate**: both planner comments
recorded the reasoning (the tree's only wander consumer was the stage-21
pursuit latch, which would re-fiction the calls as chases, and the A4 verbs
need the car at the kerb). **StarkillerVv reversed that decision on
2026-11-14 (D4)**; both comments now record the reversal, his words, and the
date, in place of the old text.

The pair cruises on `kCoFxCruise` (no stage set — the old objection does not
apply to it). At arrival — measured to the car, per the seam above — the
driver **pulls up**: the arrival latch clears his task (`TASK::CLEAR_PED_TASKS`,
the vandal anim's arrival shape from Fix 4), the car coasts to a stop with the
driver seated, `s.cruise` clears, and the shipped verbs (Speak → Warn / Cite /
Leave) take the scene. One disclosed seam: the Callout page's proximity gate
(`CalloutOfficerAtScene` — 6 m to open, 40 m availability) is anchor-based, and
the stopped car is not at the anchor. For an arrived, pulled-up pair scene
only, that helper reads proximity from the stopped vehicle. **The anchor
itself never moves** (it stays the spawn point, per the brief); every other
scene reads it exactly as before.

## Disclosures

- **Stolen Bus Incident's victim** stays standing at the anchor while his bus
  cruises away from him — he is flavour at the spot where the bus was taken;
  the scene resolves through the chase, as shipped.
- **Hit and Run's victim + wreck** likewise stay at the anchor; the offender
  cruises off on his shipped S10 tells (engine health 250, burst front tyre)
  — a damaged car limping away from its own accident, which is the call.
- **Manhunt (v16)** is unchanged in semantics: its wanted guarantee still
  waits on arrival and still loses to a latched pursuit (the C-F2 ordering);
  arrival is now measured to the moving car.
- The cruise task issues during the staged build, so a scene's car can begin
  rolling inside the build window — the same property `kCoFxWander21` already
  has for HSP.
- **Fix 6 interaction:** none. Fix 6's classifier holds these families at
  `kCoSpotKeep` (vehicles anchor on the road node); cruising builds on the
  node anchor — a car cruising *in* its lane — exactly as HSP already did.

## Files

Manifest diff vs the `0ba24565` source ZIP — exactly 3 files:
`src/callouts.cpp`, `src/callouts.h`, `src/selftest.cpp`. The new pure halves
(`CalloutCruisesAtSpawn`, `CalloutCruiseIsPair`, `CalloutCruiseSpeed`,
`CalloutFleeBlipBand`) are pinned inside the existing Check2 battery —
classification table, both speeds, and the keeper band's truth table including
the stage-20 exclusion.

## Gates

Base `0ba24565` clean-reproduced byte-for-byte before editing · fingerprint
5/5 · signature audit PASS · post-checks PASS · clean == incremental
byte-identical (`cmp`) · **census 116, delta 0** · host suite **162 passed /
0 failed** — plainly: the host suite covers the pure DLS decision functions
only and does not exercise callout cruising; this build's proof is the boot
battery pins above plus the hardware rows. Rebuild from the delivered source
ZIP alone reproduces the NRO byte-for-byte.

## Deliverables

- NRO: `lspdnx-7ce798c2.nro` — SHA-256
  `7ce798c248efabda3639f173318726fcb499cef65a9edb9bb22256a09dc1ae82`
- Source ZIP: `lspdnx-src-7ce798c2.zip` — SHA-256
  `678f657d8967f450de46192ccaa07da7d72644f5942b283f57b3826455119497`
  (76 entries, every entry byte-identical to the built tree)

## Hardware rows

- (a) **A stolen-car callout** (Stolen Cop Vehicle, Stolen Commercial Vehicle,
  any of the family) — the car is already **DRIVING** when you get near, not
  parked waiting with the thief sitting in it; a red mark rides the car while
  you close in, and when you reach it he flees into the pursuit as before.
- (b) **Reckless Dirt Bike / Driving Without Lights** — the offender is
  **moving** when found; when you close on him he pulls up and stops, and you
  walk up and work the usual Speak / Warn / Cite at the car.
