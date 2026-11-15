# FIX12 — S3 EMS/coroner (Batch 2, BF4)

**Candidate:** `105970d8a68b96a2e72c7972c0ebbf4e3a1b55308aa45730209b90a561c164f1`
**Size:** 1,208,320 B (new size in this programme — BF3 was 1,200,128 B)
**ModuleId:** `35d434bfd7be7fc3f8293eb57cbab006dae37a2f`
**Base:** BF3 `453e9227` (byte-identical reproduction recorded at the start of this turn, before editing)
**Date:** 2026-11-14 (night)
**Programme:** Batch 2 fix programme, fourth build (BF4). Basis: BATCH2-MASTER.md §§2–4.
PC source: `~/workspace/lspdfr-nx/reference/pc-mods/Arrest-Manager-2025-main/Arrest Manager/Coroner.cs`
(`dealWithBody` :299–367, `determineCauseOfDeath` :386–434, `bluntForceObjects` :386).
His decisions: B-6 = **heal in place**; B-20 = **re-scan every 5 seconds**. B-1 megaphone is
PARKED — untouched in this build.

## Gates

- Fingerprint audit: **5/5**
- Signature audit: **PASS**
- Post-checks: **PASS**
- Clean == incremental: **byte-identical** (`105970d8…` on both)
- Self-test census: **128** (Check2 109 + Check1 10 + Check 9) — **unchanged from BF3**;
  the new pins fold into the existing `EmsTablesSelfTest` / `EmsPatientsSelfTest`
  batteries; no `Check*` site added or removed
- Host suite: **162 passed, 0 failed**
- BF3 → BF4 diff: **exactly one file** (`src/backup_pursuit.cpp`, 690 changed lines
  incl. two block moves); every other source identical to the BF3 ZIP

## Files changed (1)

| File | What |
|---|---|
| `src/backup_pursuit.cpp` | All five findings + B-22 below; 6 new `EmsNatives` probes; `EmsPatient.treatAnim`, `EmsState.rescanAt` + `coronerBag`, `BackupUnit.corStage/corAt/corFlash/corCam`, `BackupState.reportCause`; pure helpers `EmsTreatableCount`, `EmsCoronerCauseIndex` + `kEmsCoronerCause[10]`, `EmsTryRevive`, `EmsClearMedicAnim`, `EmsFireBeat`, `EmsCoronerBeat` / `EmsCoronerTend` / `EmsCoronerFinish`; `EmsScanPatients` now returns the newly-registered count; `EmsNatives` struct + probe moved up beside `ProbeBackupNatives` (see "Caught during the build") |

## Per-finding behaviour change (plain words)

### B-6 — A dead patient can come back (heal in place, his decision)
A patient who is dead when the ambulance scans him — at the first scan or found by a
later re-scan — gets a **25% revive roll** (build data: BetterEMS's API proves revival
exists but states no rate). On success the **same body gets up**: `RESURRECT_PED`,
health to the stabilize level (the same `mh * 3 / 5` `EmsFinishTreatment` writes),
tasks cleared, reclassified Treatable — the medics then work him like any other
patient, and he is **not** counted deceased and **not** a coroner case. A feed line
says "EMS: a patient was revived". If the roll fails, or the resurrect does not take
(checked with `!IS_ENTITY_DEAD` after), or the die native is unprobed, he registers
dead exactly as shipped — no revive is ever guessed. **Boundary, stated:** a patient
who dies *under treatment* still stays dead (dead is dead, coroner) — the revive
only applies to a body that is dead when a scan finds him.

**Not built, stated:** there is no clone native in the tree (PB4-verified: zero
`CLONE_PED` hits) — no clone-and-replace was attempted, per his decision.

### B-7 — The coroner works the body (PC's `dealWithBody`, ported)
When the coroner unit is on scene with a body, the 20 s work window now has beats in
it — opportunistic, the completion still fires at 20 s regardless:

1. **Walk-to:** the driver walks to PC's offset at the body (2.4 m right, 1.0 m
   forward) and the second doctor to the mirror post (−2.0 m, −1.0 m), at the
   shipped 1.0f guard walk.
2. **Photo:** once the driver is on his post *and* you are within 60 m of the body
   (PC's gate), he plays the game's own photography pose
   (`anim@mp_player_intupperphotography` / `idle_a`, looped) and a camera prop
   (`prop_ing_camera_01`) appears in front of him, facing him, frozen. Three
   `DRAW_SPOT_LIGHT` flashes fire from 0.5 m in front of him toward the body at
   +1.0 / +2.5 / +4.0 s (PC's 900/1500/1500 ms gaps, quantized to the 250 ms
   supervision beat). At +5 s the prop is deleted and his pose cleared.
3. **Tend:** the second doctor (or the driver, if there is no second doctor) plays
   the game's time-of-death idle (`amb@medic@standing@timeofdeath@idle_a` /
   `idle_a`, looped) until the window ends.
4. **Completion:** the autopsy report now carries the **real cause**, read from the
   body with `GET_PED_CAUSE_OF_DEATH` and mapped by PC's `determineCauseOfDeath`
   verbatim (vehicle collision / fist fight / animal bite / knife / high fall /
   fire / explosion / bleeding out / blunt force weapon / firearm). The body is
   bagged (`prop_ld_binbag_01`, only if it is not in a vehicle — PC's condition)
   and deleted, and the unit cruises away at **15.0 m/s** (PC's cruise, `departMode
   2`). The bag is deleted when the coroner hand-off clears (body watch or
   teardown), and the camera prop is deleted at completion and if the unit is
   freed mid-photo.

If the body is gone by completion, or the cause read returns no data (hash 0), the
report falls back to the legacy canned text — the report never goes missing.

**Not ported, stated:** PC's shutter sound (no in-tree sound hook for a camera
shutter) and the in-scene cause subtitle (the report carries the cause). PC's
`IsVehicle` sub-branch of the cause check is not replicated (the two vehicle hashes
are mapped directly). PC's walk speed is 8.0f; the doctors walk at the shipped 1.0f
guard walk — the 20 s window accommodates it. PC's photo clip is `idle_a_fp`; that
clip is cited **nowhere** in build 2699's scripts (zero hits), so `idle_a` is used.
PC's tend dicts `tendtodead@enter/base` are likewise absent from the 2699 scripts
(zero hits), so the `timeofdeath@idle_a` loop is used.

### B-13 — The third treatable patient is not registered (bunk cap)
The registry now caps at the ambulance's real capacity: **two treatable non-player
patients** (seats 1–2, the same seats `EmsLoadPatient` fills). A third treatable
patient is simply **not registered** — he is not deleted, not treated, not a patient.
The player never consumes a bunk (he is treated on scene and never loads) and the
dead never load, so neither counts toward the two. The old `EmsLoadPatient`
`DELETE_PED` branch stays as an unreachable backstop only.

**Correction, stated:** the firetruck-as-carrier is NOT wired (PB4) — there is no
second carrier; the fix is the registration cap only.

### B-17 — The medic kneels and works the patient; only ambulance crew treats
When a medic reaches the 1.8 m treatment band he now plays the game's own medic
kneel loop (`amb@medic@standing@kneel@idle_a` / `idle_a`, `AF_LOOPING`) instead of
standing still — issued once on entering the band (only after the dict is loaded;
until then the shipped stand-still covers the beat) and cleared when the treatment
ends for any reason: completion, the patient dying under treatment, the medic
dying or vanishing, the patient walking away or being released, and the player
walking away from his medic. If the medic is sent walking again (patient out of the
band) the flag drops with the walk, so the kneel re-issues when he returns.
At the same time `EmsCollectMedics` gained the missing role check: **only
ambulance-crew peds treat** — firetruck crew stand by (they are still collected
for the fire beat, B-22).

### B-20 — The scan re-runs every 5 seconds (his decision)
Phase 1 now re-runs `EmsScanPatients` **every 5 s** (every 10 beats at the 500 ms
tick, stamped at the phase 0→1 transition). A casualty who arrives — or becomes a
casualty — after the ambulance is on scene registers with the same classification,
cap and exclusions, including the B-6 revive roll for a late death. Duplicates are
refused by the registry, so nobody is counted twice and the deceased count never
doubles. A re-scan that finds anyone posts one feed line: "EMS: *n* more patient(s)
found on scene". The cap (8) and the exclusions stay.

### B-22 — The fire unit CAN fight fire (vocabulary check: BUILDABLE, built)
`STOP_FIRE_IN_RANGE` exists in the probed vocabulary — dev_ng `commands_fire.sch:133`
("Extinguishes fires within the specified radius"), SDK, host index
`registered=true`, and the game's own scripts use it to extinguish world fires
(`FMMC_header.sch:31675/36495/37987`). Built: on the same 500 ms treatment beat,
once the fire unit is deployed on scene, its on-foot crew walks to the closest
fire (the same 50 m rule the composition uses) at 2.0f, and when any crew member
is within 20 m the range call fires with radius 10.0f. A beat after the fire dies
there is no fire position, so no more tasks are issued — the crew stands where
they are. Composition, timeouts, the 75 m SecondCall rule and hospital speeds are
unchanged.

## What was NOT changed (stated gaps)

- EMS composition (one ambulance + firetruck rules), timeouts (response 180 s, work
  180 s, hospital run 300 s, body retained 300 s), the 75 m SecondCall rule,
  hospital run speeds (18 / return 10) — all untouched.
- The megaphone (B-1) — PARKED, untouched.
- Mid-treatment death stays dead (B-6 boundary above).
- The `EmsLoadPatient` `DELETE_PED` branch stays as an unreachable backstop (B-13).
- No new native without dev_ng + shipped-script + SDK + host-index verification
  (table below). No invented clip, coordinate or native.
- One-body-per-incident serialization and the 20 s work / 40 s report timers are
  unchanged.

## New pure helpers + pins (census holds 128)

| Helper | Pin (folded into existing battery) |
|---|---|
| `EmsTreatableCount` | `EmsPatientsSelfTest`: 0 → 2 → 2 (dead not counted) → 3 (counter counts; the scan's ≥ 2 gate refuses) → 2 (player not counted) |
| `EmsCoronerCauseIndex` + `kEmsCoronerCause[10]` | `EmsTablesSelfTest`: 0 → −1; both vehicle hashes → 0; one hash per named cause (1–8); unknown hash → 9 (firearm); table non-empty |
| `kEmsRescanMs` | `EmsTablesSelfTest`: 5000, exactly 10 ticks |
| `treatAnim` default | `EmsPatientsSelfTest`: false on a fresh registration |
| `EmsTryRevive` | Not pure (gated die + natives) — no self-test pin; hardware rows below |

## Native verification (dev_ng + game scripts + SDK + host index)

| Native | Hash | dev_ng | Game scripts (2699) | SDK `natives.h` | Host index |
|---|---|---|---|---|---|
| `PED::RESURRECT_PED` | `0x6adb1e9f1234cde6` | `commands_ped.sch:3423` | — | :15528 | registered=true |
| `PED::GET_PED_CAUSE_OF_DEATH` | `0x91947acf8b072be2` | `commands_ped.sch:3819` | — | :15756 | registered=true |
| `GRAPHICS::DRAW_SPOT_LIGHT` | `0xd86164ee7a432643` | `commands_graphics.sch:355` | — | :4006 | registered=true |
| `FIRE::STOP_FIRE_IN_RANGE` | `0x85050cac8798cdd0` | `commands_fire.sch:133` | `FMMC_header.sch:31675/36495/37987` | :3935 | registered=true |
| `OBJECT::CREATE_OBJECT` | `0x0e536d72ab30f4c8` | `commands_object.sch:319` | in-tree (custody prop) | :14229 | registered=true |
| `ENTITY::DELETE_OBJECT` | `0x4bda5afd88c085eb` | `commands_entity.sch:1645` | in-tree (custody prop) | :3359 | registered=true |
| `ENTITY::SET_ENTITY_HEALTH` | `0xf160248d9083ed0c` | already probed (`g_emsn.setHealth`) | in-tree (`mh * 3 / 5`) | — | registered=true |
| `FIRE::GET_CLOSEST_FIRE_POS` | `0xd0773d0c37d0a612` | already probed (`g_emsn.firePos`) | in-tree (`EmsFireNear`) | — | registered=true |

Anim clips (all from the game's own build 2699 scripts, Fix 5 provenance rule):
`anim@mp_player_intupperphotography` / `idle_a`, looped — `net_interactions.sch:2352–2356`;
`amb@medic@standing@kneel@idle_a` / `idle_a`, `AF_LOOPING` — `net_peds_juggalo_hideout.sch:1833`
(also `net_peds_music_studio.sch:3243`); `amb@medic@standing@timeofdeath@idle_a` / `idle_a` —
`net_peds_juggalo_hideout.sch:2094–2098` (also `net_peds_warehouse.sch:1031–1035`).
`idle_a_fp` and `tendtodead` — **zero hits** in the whole 2699 script tree; not used.
Prop hashes (lowercase joaat, verified this build): `prop_ing_camera_01` `0xB34D3EAD`,
`prop_ld_binbag_01` `0xC83B7CA7`. Cause hashes verified against `weapon_enums.sch`
(`weapon_bat` `0x958A4A8F`, `weapon_knife` `0x99B507EA`, `weapon_unarmed` `0xA2719263`,
`weapon_hammer` `0x4E875F73`, `weapon_golfclub` `0x440E4788`, `weapon_crowbar`
`0x84BD7BFD`, `weapon_nightstick` `0x678B81B1` — all match).

## Caught during the build (stated, not hidden)

1. **Declaration order, three rounds.** The coroner helpers were first placed before
   `BackupSuperviseUnit`, but they read `g_ems` / `g_emsn` / `EmsCoronerCauseIndex`,
   which live in the EMS section below — so they are now forward-declared there
   and defined after `EmsCoronerBodyPed`. `EmsClearMedicAnim`'s forward declaration
   referenced `EmsPatient` before it is declared — it is now defined above the
   registry section instead. `BackupFreeUnit`'s camera cleanup read the EMS probe
   flags from above the EMS section — so the `EmsNatives` struct + `ProbeEmsNatives`
   moved up beside `ProbeBackupNatives` (self-contained: only `nativeIsAvailable`).
   No behaviour changed in any of the three moves.
2. **Design-note correction.** The brief said `GET_PED_CAUSE_OF_DEATH` was already
   probed in this file — it was not (no such field existed in the live `EmsNatives`
   struct); the probe was added here. The brief's description of the `EmsNatives`
   struct also did not match the live file (no `causeOfDeath` / `fireNear` /
   `closestVeh` fields) — the live struct was read fresh and the six new probes
   added to it.
3. **Photo anim may skip a beat.** The photo pose plays only if the photography
   dict is already loaded when the photo starts (a not-yet-streamed dict means
   the photo runs without the pose — flashes + prop still run). The tend loop
   retries until its dict loads instead (stage 2 holds until it plays).

## Hardware rows (StarkillerVv)

Run each row on this build, on foot or on duty as noted. One boot covers all rows
if you stage the scenes in order.

| # | Setup | Watch for | Verdict to report |
|---|---|---|---|
| B-6 | Call EMS to a scene with a dead ped already on the ground (or kill a ped after the ambulance arrives, before the next 5 s re-scan). Repeat a few times — the roll is 25%. | Feed "EMS: a patient was revived"; the same body stands and a medic kneels over him; he is treated/loaded, never counted deceased. | Revive seen? Same body (not a duplicate ped)? Treated after? |
| B-7a | Call EMS to a scene with a dead ped; stay within 60 m of the body. | The two doctors walk to the body (driver right-forward, second doctor left-behind); driver photographs — camera prop in front of him, three flashes; second doctor tends the body; at ~20 s the body is bagged and gone; coroner cruises away; report ~40 s later names a real cause (e.g. "a firearm", "a collision with a vehicle"). | Photo / flashes / tend / bag / cruise / cause each seen? |
| B-7b | Same, but stand more than 60 m from the body. | No photo (tend only); examination still completes, bag still appears, report still comes. | Photo correctly skipped? Tend + bag still ran? |
| B-13 | Call EMS to a scene with three hurt peds (no dead). | Only two are treated/loaded; the third is left alone — not deleted, not treated, no feed line about him. | Third patient left standing, untouched? |
| B-17a | Call EMS to a hurt ped; watch the medic arrive. | Medic kneels (not stand-still) while treating; stands up when treatment ends / patient loads. | Kneel seen on arrival? Cleared on finish? |
| B-17b | Call EMS to a burning car (fire unit joins). | Firetruck crew stand by the truck — they do not walk to patients or kneel. | Fire crew stood by? |
| B-20 | Call EMS; after the ambulance is on scene, injure or kill a new ped nearby (within 50 m) — e.g. shoot a ped who walks in. | Within ~5 s: feed "EMS: *n* more patient(s) found on scene"; the late casualty is treated (or revived / coroner-bound if dead). | Late patient found + treated? |
| B-22 | Call EMS to a burning vehicle (fire unit joins). | Fire crew walk to the fire; the fire goes out once a crew member is near it; crew then stand where they are. | Fire out? Crew walked (not teleported)? |
| B-22b | Call EMS to a scene with NO fire, fire unit on scene for another reason. | Fire crew do not wander — they hold their posts. | No wandering without a fire? |

## Deliverables

- NRO: `~/workspace/lspdnx-105970d8.nro` — SHA-256
  `105970d8a68b96a2e72c7972c0ebbf4e3a1b55308aa45730209b90a561c164f1`, 1,208,320 B
- Source ZIP: `~/workspace/lspdnx-src-105970d8.zip` (76 files, same set as the BF3 ZIP)
- Report: `docs/CALLOUT-BEHAVIOUR-FIX12-EMS-REPORT.md` (this file) + root copy
  `~/workspace/CALLOUT-BEHAVIOUR-FIX12-EMS-REPORT.md`
- **Verify SHA-256 before copying to SD** — same-size collisions are routine in this
  programme; the hash is the only distinguisher.
