# Policing Redefined overhaul patch (2026-10-19)

Source: PolicingRedefined V1.0.0.5 (filed in the reference library;
mined from its own Settings INIs + Backup/Data XMLs — behavior and
data structure only, no code). This doc PATCHES the existing preps;
where a patch targets a BUILT system it is a revision note, applied
at that layer's next revision — never a rebuild trigger on its own.
REJECTED at the end, with reasons.

## Patch → BACKUP-PREP.md

- **B1. Unit Manager.** PR has a second menu listing every active
  unit (status en route/on scene, dismiss individually). Ours: the
  Backup menu gains a **Units** section — one row per active unit
  (type + status), select = dismiss that unit. Dismiss-all stays,
  and per PR it EXCLUDES prisoner transports and tow trucks with a
  vehicle assigned.
- **B2. Panic + Group presets.** One-press packages from PR:
  Panic = 3× LocalPatrol + 2× StatePatrol, Code 3 · Group = a
  configured mixed package (default: Ambulance + LocalPatrol,
  Code 3). Ours: two menu rows **Panic (all units)** and
  **Group response**, packages as static tables, still cap-bound.
- **B3. Unit capability flags.** PR's unit XML carries flags per
  unit: `pursuit`, `felony_stop`, `code_2`. Ours: the unit matrix
  gains the same three flags — pursuit joins only pull pursuit-
  flagged units (bike/SWAT yes, services never), felony stops only
  pull felony-flagged units.
- **B4. Richer region divisions.** PR's per-region unit data:
  spawn_distance per region, weighted vehicle choices, **pax
  chance** (a unit may arrive with 2 officers), weighted officer
  loadouts incl. long-gun chance. Ours: matrix v2 adopts
  spawn_distance + pax_chance + vehicle weights (our agency/DLS
  tables already cover loadouts). Rain/snow outfit variants: skip.
- **B5. Felony stop procedure** (PR has a felony stop menu + auto-
  dispatch count). New Backup/Pullover seam: a stop can escalate to
  FELONY — units box the car, occupants ordered out one at a time
  at gunpoint into the custody pipeline. Spec'd fully in the patch,
  built with/after Backup; auto-dispatch default 0 (player calls
  units himself) per PR's recommended-off stance.
- **B6. K9 depth.** PR: remote door-open/attack quick action +
  indication behavior (dog sits or barks on a find). Ours: K9 row
  gains dog search of ped/vehicle (uses the search-item tables),
  indication = SIT (PR default), attack only on fleeing/hostile.
- **B7. Coroner autopsy report.** After a coroner unit clears, an
  autopsy result arrives ~40 s later as a feed card (cause of death
  flavor). Ties the coroner seam to Records — cheap, adopt.
- **B8. Service dispatch codes confirmed.** PR dispatches tow and
  prisoner transport at Code 1 externally — validates our quiet
  service arrivals; write Code 1 into the service pattern.

## Patch → PURSUIT-PREP.md

- **P1. Enhanced PIT.** PR treats the PIT as a tuned maneuver
  (difficulty factor), not contact counting. Ours: PIT success is
  judged on suspect yaw + speed scrub at contact; a clean PIT in
  Phase 2+ can pop a tire / kill the engine at escalating chance —
  the authorization rule stands as specced.
- **P2. Pursuit joins respect capability flags** (see B3) — no
  services, no non-pursuit units in the join pool.

## Patch → Interaction layer (Phase 3 — BUILT; revision notes)

- **I1. Question banks as data.** PR ships Questions.xml +
  TrafficStopQuestions.xml. Ours: ped/stop dialogue questions move
  to static tables ported from these banks at the next interaction
  revision (answers flavored by I4).
- **I2. Observation misses.** You can MISS things: general miss 5%,
  weapon-in-vehicle miss 25% (PR values). Search/observation results
  roll against these before reporting.
- **I3. Test fallibility.** Drug test wrong 5%, alcohol test
  no-result 5% (PR values) — our breathalyzer/drug tests gain
  failure modes; a failed test is flavor + retest, not a dead end.
- **I4. Moods.** Ped mood rolls (sad/nervous/cooperative weights)
  flavor question answers and compliance edges.
- **I5. Seized-weapon serial checks.** Frisk/vehicle-search weapons
  roll: scratched serial 12%, stolen 15%, unregistered 10% — results
  write to the person/vehicle records (a stolen gun is a charge).
- **I6. Dismissed peds resume life** — 45% chance a released ped
  returns to what they were doing instead of wandering (PR value).
- **I7. Ambient layer** (optional, Callouts T1.5): PR spawns
  ambient drunk/high peds and tinted vehicles on capped timers —
  organic A1/A6 material. Adopt the caps (4+4) if adopted at all.

## Patch → CUSTODY (BUILT; revision notes)

- **C1.** PR independently ships tackle + grab keys — our C1 design
  is validated as-is; no change. Autopsy cross-ref = B7.

## Data to port (structure + values, at Backup build time)

DefaultRegions.xml division shape (B4) · SpecialUnits.xml bike
unit · Questions/TrafficStop question banks (I1) · PR's
PatDownItems/VehicleSearchItems deltas merge into our STP lists
(color tiers + serial checks, I5) · Panic/Group package tables (B2).

## Audio — not rejected, two research routes (his question, 00:38)

PR's 160 scanner wavs don't fit the Self Radio shape: a station is
a continuous in-vehicle stream — you cannot cue clip #47 at a
dispatch moment, and nothing plays on foot. BUT the radio
toolchain (MEGATARD's Self Radio NX / GTA Radio Editor) proves
wav → game-audio conversion + RPF injection works on this port.
Two routes to real dispatch audio, both research, neither promised:
(R1) extend that conversion from station streams to a one-shot SFX
bank + audio-metadata patch the port accepts — unproven, nobody has
shipped a custom sfx bank for this port; if it works, clips become
script-triggerable sounds like our frontend beeps. (R2) a SHVNX
audio API from Bap (plugin plays wav from SD) — cleanest, his
runtime call. (R2b, added 00:42 — his "could we build the audio
API?": yes, plausibly ourselves, provider-plugin pattern. Probe
NRO first: audout session inside the game process + one wav off
the SD + result codes logged. The one gating unknown is
audout/audren coexistence in-process. If the probe passes, the
player becomes an lspdnx subsystem + custom natives — the same
shape as the memory-API answer. PoC ≈ 5/10, usable ≈ 6–7/10.)
Until one lands: text dispatch + frontend beeps, and
LSPDFR's compositional scanner design (1,032 fragments) is the
blueprint for clip naming if audio ever opens.

## Rejected (do not resurrect)

Scanner audio as a radio station (see above — wrong shape) ·
FastDispatch teleport (cheat; breaks the drive-in doctrine) ·
speed boost (cheat) · mouse menus · EU ID/licence separation
(records already model this) · rain/snow outfit variants ·
CommonDataFramework postals (zone names already cover "Reported
in"; postals are a PC-community layer we don't need).
