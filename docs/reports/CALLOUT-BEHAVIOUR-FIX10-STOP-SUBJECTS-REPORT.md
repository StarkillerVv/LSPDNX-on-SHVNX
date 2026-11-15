# Callout Behaviour Fix 10 — S4 traffic-stop subjects (Batch 2, BF2)

**Build:** `2270d973` — stacks on BF1 candidate `8447ecd1`
**Date:** 2026-11-15
**Basis:** Batch 2 master `BATCH2-MASTER.md` §§2–4 (fix shapes table); frozen audit basis tip `1c24700e`
**Status:** source-built, all gates PASS. **No hardware proof yet — every behaviour below awaits StarkillerVv's boot.**

## The file

- **NRO:** `lspdnx-2270d973.nro`
- **SHA-256:** `2270d973c90d149af4e91317eeb4a803d196e1ad39d594cb5fdc42e03bd1e592`
- **Size:** 1,196,032 bytes
- **ModuleId:** `051e8a8a814b1a5d3ca5a6728540d750eadef5d4`
- **Source ZIP:** `lspdnx-src-2270d973.zip` (76 files: `build.sh` + `build-inc.sh` + `build-inc.py` + `src/` + `tools/`, no docs — same file list as the BF1 zip)
- **Verify before copying to SD:** `sha256sum` must read exactly the hash above. Same-size collisions are common in this stack; the hash is the only distinguisher.

## Gates

| Gate | Result |
|---|---|
| Base reproduction (prior turn of this task) | Tree reproduced BF1 candidate `8447ecd1` byte-for-byte before editing |
| Fingerprint audit | 5/5 sites equal in source, profile and game binary |
| Signature audit | PASS — 9 settings × 20 colors unmask exactly to kDlsFleet; model→setting map consistent |
| Clean build (`build.sh`) | PASS — 20 units, `-Werror` |
| Incremental build (`build-inc.sh`) | Byte-identical to clean (`cmp` clean, same SHA-256 `2270d973…`) |
| Post-checks | PASS (NRO0 magic, size field, ModuleId stamp, no ctor/dtor tags) |
| Self-test census | **120** (was 116 — plus the 4 new Check2 pins below; the custody posture pin adds no call site) |
| Host suite (`tools/host-suite/run.sh`) | **162 passed, 0 failed** |

## Files changed (8)

- `src/pullover.h` — stop natives set (`wanderArea`, `playAnim`, `reqDict`, `isPlayingAnim`, `goToEnt`, `enterVeh`, `warpIn`); `scenarioPending` + `occupantSeat[3]`; walk-back constants; pure helpers `StopSeatedAnimFor`, `StopWalkBackApplies`, `StopWalkBackSeatFor`, `StopShootFootStage0` (+ decision constants); `StopWalkBackTick` / `StopSeizeTick` / `StopSeizeWander` / `StopSeatedHoldTask` / `StopScenarioRoll` declarations.
- `src/pullover.cpp` — the probes; the four pure helpers; `StopSeatedHoldTask`; the walk-back and seize machines (state + ticks); `StopBegin` (init), `StopEnd` (walk-back arm + release deferral), `StopLatchOccupants` (seat record + passenger hold), `StopHardStop` / `StopArrived` (roll armed, not run), `StopCpSettle` (seated hold task), `StopOrderOut` (occupant leave), the shoot-foot rework; section-15/16 comment updates.
- `src/ped_menus.cpp` — `PulloverTick`: the B-4 walk-up roll hook + the two machine ticks; the hold refresh (seated anim, occupant wait refresh, outed-occupant stand-still); `StopServiceHandover`: the seize arm before the coupled `StopEnd`.
- `src/custody.h` — `originVeh` + `walkStage` on the entry; `kCustWalkBack = 11`.
- `src/custody.cpp` — origin capture at claim; clear reset; the walk-back arm + both release arms; the supervision `kCustWalkBack` case; guards (movement gate, cuff toggle, place, transport request, arrest verb + classify, undetain, both cells contexts, transport batch skip); state text; posture pin.
- `src/backup_pursuit.h` / `src/backup_pursuit.cpp` — `BackupFelonyActive()` accessor; the car-fire immediate poll in `PursuitCarFireTick500`.
- `src/selftest.cpp` — 4 new Check2 pins (one per pure helper).

## What changed, in plain words

### B-4 — the scenario roll moves from the park to the walk-up
The roll (wanted flees, shoot gate, residual dice) no longer runs when the car parks. Each arrival at Stopped only *arms* it (`scenarioPending`). It runs on the first tick the officer reaches the driver's window on foot (phase 2, driver seated, within the existing 3.0 m walk-up range). A wanted driver now flees in front of the officer, not while the officer is still driving up. A stop that never gets a walk-up ends unrolled. If custody claims the driver before the walk-up, the pending roll is cleared, never run.

### B-5 — stop passengers get behaviour
- **Hold:** every latched passenger now gets the stopped hold's seated wait (`TASK_VEHICLE_TEMP_ACTION`, 10,000 ms) at the latch, refreshed on the same 2 s hold cadence as the driver. The refresh reads each passenger's recorded seat.
- **Order Out:** ordering the driver out now orders every seated passenger out too — one `TASK_LEAVE_VEHICLE` per passenger, the felony stop's own loop shape.
- **Ped-form hold:** once the driver is out, the hold's stand-still keeps the outed passengers standing where they got out, on the same cadence as the driver.
- **Seize/wander:** when the tow/insurance service takes the car, its latched occupants get out and wander where it was seized (10 m radius, the callouts' own `TASK_WANDER_IN_AREA` shape, 3.0/6.0 s) — one leave task each at the arm, the wander once all are out or after a 3,500 ms deadline (a straggler still seated gets the wander anyway, logged degraded).
- All occupant handling stands down while the felony stop owns the occupants, and for any occupant custody already claims.

### B-15 — ordered-out drivers walk back and re-seat
After the stop ends (let-go, siren-off, abandoned, duty), an ordered-out driver on foot within 25 m of his held car walks back to it (`TASK_GO_TO_ENTITY`, 1.45 m/s, 10,000 ms), re-seats (`TASK_ENTER_VEHICLE`, 6,000 ms window + 6,000 ms hard deadline with the `TASK_WARP_PED_INTO_VEHICLE` fallback from `CustodyPlace`), and only then are driver and car released — a re-seated driver drives off himself (30.0 / AVOIDCARS), a driver who never gets in is released where he stands. Driver's own seat first, then passenger seats in order; no seat anywhere means release on foot. No walk-back during a standoff, or while custody owns him (the machine stands down and releases only the car).
- **Same loop, custody side (S6-7):** a released custody ped walks back to his own vehicle the same way, as entry state `kCustWalkBack = 11` on the entry's own clock. The car is the one he was in when claimed (never the officer's car), else the live stop's car when he is its driver. Cuffs come off at the arm; "Released" posts at completion, not at the press. Every custody verb refuses a walking-back ped ("Ped unavailable"), the cells/transport contexts skip him, and posture orders meet the Busy default.

### B-16 — the seated driver animates
The stopped hold's seated task is now the driver's looping idle anim instead of the bare temp-action wait: sober leans toward the window (`oddjobs@taxi@driver` / `leanover_idle`), drunk idles in his seat (`random@drunk_driver_2` / `driver_idle_m`), both `AF_LOOPING`. It runs at the hard stop, the mode-off settle, and the 2 s hold refresh (re-issued only when the ped is not already playing that pair — the drunk-driver scenario's own `IS_ENTITY_PLAYING_ANIM` read). No anim can play (no native, no dict) → the old temp-action wait, unchanged. The anim only plays while he sits in his own car; on foot it never fires. Order Out / the scenario-roll tasks interrupt it exactly as they interrupted the wait.

### B-24 — the shoot branches stop degrading silently
- **Shoot-foot:** on the 3,500 ms exit timeout, the sequence now re-checks the exit before fleeing. Still seated on the first window → it re-issues the exit alone and holds one more window; still seated on the second → the flee, as before. A flee-issued-while-seated that could choose vehicle escape no longer happens on the first timeout.
- **Shots-fired line, both branches:** the line now posts on an immediate `IS_PED_SHOOTING` poll right after the shoot task is issued (foot: `TASK_SHOOT_AT_ENTITY`; car: the pursuit's `TASK_DRIVE_BY` in `PursuitCarFireTick500`), and sets the seen latch so the observation poll never re-posts it. The 250 ms / frame-rate observation polls stay in place for shots that start later. The task call's own return is never used as proof (TASK natives return void). A shot that never starts is never claimed.

## New natives (all verified in dev_ng first, re-probed in the stop's own set)

| Native | Hash | dev_ng | Already probed by |
|---|---|---|---|
| `TASK_WANDER_IN_AREA` | `0x5315f7ac22dc95f1` | commands_task.sch:1436 | callouts (`g_con`) |
| `TASK_PLAY_ANIM` | `0x49d97b076e3590ac` | commands_task.sch:1577 | callouts (`g_con`) |
| `REQUEST_ANIM_DICT` | `0x8fb472886552d737` | commands_streaming.sch:102 | callouts (`g_con`) |
| `IS_ENTITY_PLAYING_ANIM` | `0xfcf559c8631abed7` | commands_entity.sch:452 | callouts (`g_con`) |
| `TASK_GO_TO_ENTITY` | `0xc149e50fbb27dd70` | commands_task.sch:1321 | custody (`g_cun`) |
| `TASK_ENTER_VEHICLE` | `0xb486640392ec50bb` | commands_task.sch:1881 | custody (`g_cun`) |
| `TASK_WARP_PED_INTO_VEHICLE` | `0x73a521eac1ef5c1b` | commands_task.sch:2239 | custody (`g_cun`) |

Clip provenance (same rule as Fix 5 — every clip from the game's own build 2699 scripts, nothing invented): `oddjobs@taxi@driver` / `leanover_idle` — taxiService.sc:2969–2970 (a seated driver, gated on `IS_PED_SITTING_IN_VEHICLE`); `random@drunk_driver_2` / `driver_idle_m` — re_drunkdriver.sc:217–219 (the game's own `IS_ENTITY_PLAYING_ANIM` check on the drunk driver; the `TASK_PLAY_ANIM` form is the same file's :2430, commented out there). Drunk reads the stop's own `impairBac >= 8`, the threshold the traffic manager already uses for the same driver.

## Self-test pins (new, run at boot)

- `StopSeatedAnimFor` — sober → taxi lean, drunk → drunk idle, both flags 1.
- `StopWalkBackApplies` — all-true at 0 m and exactly 25.0 m; every failing term (no car, seated, custody, standoff, 25.01 m) refuses.
- `StopWalkBackSeatFor` — driver-first order (-1, 0, 1, 2), -2 when every seat is taken.
- `StopShootFootStage0` — fire / retry / flee across the six (out, shootReady, retried) cells.
- Custody posture gate — `kCustWalkBack` pins to Busy (the gate's existing default; no code change needed there).

## Two build fixes made along the way (same build, stated plainly)

1. **Declaration order.** The walk-back/seize machine state has to be declared before `StopEnd` (which arms it) — the two structs moved ahead of `StopEnd`. `StopScenarioRoll` had no header declaration (it was only ever called inside pullover.cpp); it gained one in `pullover.h` because the walk-up hook in `ped_menus.cpp` calls it.
2. **Vector3 in file-scope state is forbidden.** The first clean build failed its post-check (`DT_INIT_ARRAY`): the SDK's C++ `Vector3` has a user-provided constructor, so a file-scope struct holding one gets a dynamic initializer. `StopSeizeSeq` now stores the seizure anchor as three floats (`posX/Y/Z`), composed with `MakeVec` at the wander call — the tree's existing discipline (the callout scene stores coordinates as floats for the same reason).

## What I did NOT change (stated gaps)

- **Scenario gate numbers untouched:** the shoot-gate formula, the 60/20/20 split, the residual 3% dice, the persona booleans — only the roll's trigger moved.
- **Standoff machine untouched:** event-driven first shot, 2 m submit, 12 s hold — clean row, kept as-is.
- **D1 arrest gate untouched** (callouts). **Megaphone untouched** (B-1 is PARKED, his order).
- **No new native without verification:** every native above was dev_ng-verified and already in use by the callouts or custody sets.
- **B-5's seize/wander was built, not stated as unbuilt:** the callouts' `TASK_WANDER_IN_AREA` shape fit the stop system cleanly, so the half landed whole.
- **The walk-back has no blip:** the stop ended; the driver walks back unmarked. The stop's marker blip goes with the stop.
- **Accepted edge, no lock built:** a released ped re-pulled-over mid-walk-back — a new stop could bind him while custody's walk-back still owns him. The window is seconds (walk ≤ 10 s + enter ≤ 12 s) and both machines complete on their own; no cross-system lock was added.
- **B-24 timing:** the shoot-foot sequence can now take up to 7 s (2 × 3,500 ms) before the flee on the still-seated path.
- **Immediate poll limits:** a drive-by / shoot task takes a beat to start firing, so the issuance-time poll often reads false — the 250 ms observation poll remains the real witness; the immediate poll covers the already-firing case only.
- **Not hardware-proven:** nothing in this build is proven until the rows below run. Source-level checks only.

## Hardware rows (run on `lspdnx-2270d973.nro` — verify the SHA-256 first)

Do these in order, on duty, with the stations log running. Report back with the log lines named in each row.

1. **B-4 — wanted driver flees at the window.** Wanted driver (ID shows wanted), pull over, park. Wait at the car — he must sit still, no flee at the park. Walk to the driver's window. Expected: he flees (by car) as you reach the window. Log: `walkback` must NOT appear; the scenario line should read the flee. Also confirm a clean driver still complies at the window.
2. **B-4 — no walk-up, no roll.** Pull a driver over, park, then drive away without ever walking up (abandon the stop). Expected: no flee, no scenario line — the stop just ends.
3. **B-5 — passengers sit, then get out.** Stop a car with 2+ passengers. Expected: passengers sit still through the stop (no wandering off, no exiting on their own). Press Order Out. Expected: driver AND every passenger exit, one by one. Then end the stop and confirm nobody is stuck standing in the car.
4. **B-5 — tow with passengers.** Stop a car with passengers, order the driver out, call the tow (coupled). Expected: after the tow takes the car, the passengers wander on foot near where the car was seized — nobody frozen, nobody still seated in a deleted car. Log: `seize wander arm` then `seize wander done`.
5. **B-5 — felony stop unchanged.** Run a felony stop with passengers. Expected: the felony stop orders occupants out one at a time exactly as before — the new occupant handling must not interfere (no double orders, no stand-still fighting the felony machine).
6. **B-15 — driver walks back.** Stop a driver, order him out, let him go (Release / End Stop). Expected: he walks back to his car, gets in the driver's seat, and drives off. Log: `walkback arm` then `walkback done`. Confirm the car is NOT left ownerless and he is NOT left standing where he was released.
7. **B-15 — driver walks back, seat taken.** Same as row 6, but park a second car / leave a passenger in his car so the driver's seat is taken. Expected: he takes a free passenger seat (or, with every seat taken, is released where he stands — log `walkback no seat`). He must never clip into an occupied seat.
8. **B-15 — custody release walks back.** Arrest a driver from his own car, place him in the cruiser, drive a short distance (his car still within ~25 m), Release him. Expected: cuffs off at the press, he walks back to his own car and re-seats; "Released" posts only when he is in. Log: `walkback arm` then `walkback done`. While he walks, the Custody page must refuse verbs on him ("Ped unavailable").
9. **B-15 — custody release, car far away.** Same as row 8, but drive far from his car first (over 25 m). Expected: immediate release where he stands, no walk-back, "Released" at the press.
10. **B-16 — seated driver animates.** Stop a driver, watch him in the car for ~10 s. Expected: hands-on-wheel lean toward the window, looping — not frozen mid-pose. Repeat with a drunk driver (high BAC on the breathalyzer): expected the drunk seated idle (slumped/stagger variant). Order him out mid-anim: expected the anim drops at once and he exits normally.
11. **B-24 — shoot-foot retry.** Wanted + armed driver who shoots on foot (the shoot-foot branch). If he is slow to exit, expected: the exit is re-issued once and the flee waits one more window — he must NOT flee while still seated on the first timeout. Log: `scenario=shoot foot (exit retry)` on the slow-exit case.
12. **B-24 — shots-fired line on issuance.** Any shoot branch that fires (foot or car). Expected: "Shots fired!" posts as the shooting starts — never silent on a fired shot, and never posted when no shot was fired. The line must appear exactly once per shooting suspect.

## Stack position

BF2 stacks on BF1 (`8447ecd1`). Next in the Batch 2 programme (on this tip, when he gives the word): S1 backup on scene (B-10, B-11, B-14, B-23), S3 EMS/coroner (B-6, B-7, B-13, B-17, B-20, B-22 — probe first), S6 custody/transport (B-8, B-9, B-19), plus the S4-9 driver orders top-up.
