# FIX11 — S4-9 Driver Orders (Batch 2, BF3)

**Candidate:** `453e9227a320debb8bd46e3b4764e3118a86aa1adf3a65ed3cd71ca7a4faa910`
**Size:** 1,200,128 B (new size — no collision with any earlier build)
**ModuleId:** `d2905f250e004674aa7ffd22d80353985df02357`
**Base:** BF2 `2270d973` (verified byte-identical reproduction before editing)
**Date:** 2026-11-14 (night)
**Programme:** Batch 2 fix programme, third build (BF3). Basis: BATCH2-MASTER.md §3
S4-9 top-up + `pb1d-stop-orders.md`. PC source:
`~/workspace/lspdfr-nx/reference/pc-mods/LSPDFR-Custom-Pullover-master/Custom-Pullover/TrafficStopAssist.cs`
(624 lines — FollowMe :359–520, MimicMe :204–357, SetCustomPulloverLocation :18–202,
LockPlayerDoors :522–579, CheckForceRedLightRun :581–622).

## Gates

- Fingerprint audit: **5/5**
- Signature audit: **PASS**
- Post-checks: **PASS**
- Clean == incremental: **byte-identical** (`453e9227…` on both)
- Self-test census: **128** (Check2 109 + Check1 10 + Check 9) — **120 → 128**,
  exactly the 8 new Check2 pins below; no other count moved
- Host suite: **162 passed, 0 failed**

## Files changed (5)

| File | What |
|---|---|
| `src/pullover.h` | `kTempActGoForward = 9`, `kCpFastMs = 60`, `kCpMarkMs = 700`; three new native probes (`stoppedAtLights`, `doorsLocked`, `doorLockStatus`); Pullover gains `cpFastAt`, `cpMarkAt`, `lockAt`, `lockHeld`, `lockAssertAt`, `lockVeh`, `markWarned`, `hornRunUntil`; formation fields deleted; MarkerPlace gains 4 D-pad repeat clocks; 8 pure-helper declarations; `StopPlaceAxis` declaration kept (see below) |
| `src/pullover.cpp` | The six verdicts (below); `StopDriveToMarkerRaw()`; `StopMimicChasePoint()`; lock evaluation; pure helpers |
| `src/ped_menus.cpp` | Pullover page 10 → 6 rows (knobs deleted, End Stop 9 → 5); Follow row gate; phase-2 hold gates on the red-light maneuver; footer wording |
| `src/menu.cpp` | Duty-car lock stands down while a stop is live |
| `src/selftest.cpp` | 8 new Check2 pins (one per pure helper) |

## Per-verdict behaviour change (plain words)

### 1. Follow — PC's 60 ms position drive, no more follow task
The old Follow issued one `TASK_VEHICLE_FOLLOW` with a persisted style (Cautious 12 /
Normal 18 / Assertive 30 m/s) and distance (8 / 12 / 18 m). The new Follow drives the
suspect to a point **3 m behind your car**, re-issued **every 60 ms** at **your live
speed, clamped 6.5–17 m/s** — and **17 m/s whenever the gap exceeds 21 m**. He tracks
your speed instead of holding a fixed cruise. **No teleport:** PC teleports the
suspect back when the gap exceeds 45 m; that is deliberately dropped — the B6
catch-up is the only relocation in the tree, and it is kept (retargeted, see §2).
**Safety checks added** (the row refuses, with a feed line, when they fail): the stop
car must exist, the driver must be seated in it, and it must be stopped
(≤ 0.2 m/s) — so Follow now engages only once the car has stopped, as on PC. The
**on-foot fallback is kept verbatim** (PC has none; LSPDNX's own: drive to 6 m behind
you on foot at 8.0 m/s). The endpoint parking (two still samples → park behind you)
and the guidance loop (you pull away again → back to follow) are unchanged.

**Not ported, stated:** PC's four mechanical checks include "player must be within
10 m behind the pulled-over vehicle" and "pulled vehicle must be within 8 m in
front of the player car" as state-condition identification. They are NOT ported as
geometry gates: the suspect sits ~5–10 m AHEAD of the officer, ~20 m from the
rear-10 point, so a literal port would refuse Follow in the normal stop geometry.
The stop's own latch already identifies the car — the checks were identification,
not safety. PC's `FollowTraffic | YieldToCrossingPedestrians` composites and the
loop's `IgnorePathFinding` have no dev_ng bits; the drive uses DRIVINGMODE_STOPFORCARS
(786603 — stops for cars and peds, obeys lights) and the 60 ms refresh IS the
operative PC behaviour.

### 2. Mimic — PC's fast chase-ahead, no more formation creep
The old Mimic crawled at ≤ 2.5 m/s holding a captured formation offset, issuing only
while you moved. The new Mimic chases a point **20–34 m ahead of you** (your suspect's
length × 3.95, clamped), **forward or reverse** by his own front/back geometry
(front × 3 nearer the target than back × 1 → forward, else reverse, on
STOPFORCARS | DF_DriveInReverse = 787627), at **your speed + 4, clamped 10–20 m/s**,
re-issued **every 60 ms**. A still officer still gets a chase: the car drives to
20–34 m ahead of him and stops there. **The formation is deleted whole** —
`mimicOffX/Y`, `mimicForm`, `mimicSideLeft` are gone, the capture, the side flip and
the heading settle with them. The **B6 catch-up (> 45 m) is kept and retargeted**:
it now relocates to the chase-ahead point's road node instead of the formation
point (same 45 m bound, same node discipline, same `cp=mimic catchup` line). The
phase gate (Mimic drives only from Stopped) is kept. On foot, Mimic refuses with
"Mimic - get in your car" (MimicMe reads the player car's live pose; there is no
pose to chase on foot).

### 3. Custom location (marker) — D-pad steps, PC's 700 ms drive
The old marker slid on the left stick (camera-relative, 14 m/s, clamped to 40 m
around the suspect) and drove at 8.0 m/s with no done rule. The new marker:
- **Seed 8 m ahead of YOU** (the officer), not 6 m ahead of the suspect
  (PC's checkpoint is 8 m ahead of the player).
- **Steps on the D-pad** — the Switch has no NumPad, so PC's 1 m NumPad steps become
  Up/Down = 1 m forward/back, Left/Right = 1 m left/right, **in your frame** (your
  forward, not the camera's), on the tree's own NavStep shape (press, then 280 ms
  initial hold, then 70 ms repeat — PC's marker loop runs at 70 ms). The stick does
  nothing while placing (its ids stay in the capture for suppression only).
- **No clamp** — PC has none. The 40 m radius is deleted.
- **Drive at 12.0 m/s, re-issued every 700 ms**, done at **< 1.5 m**. The live
  re-issue rides a new raw drive (`StopDriveToMarkerRaw`, no supervision
  bookkeeping) so the 6 s no-progress re-task and the 25 s timeout keep measuring
  the last bookkeeping send — a 700 ms re-drive that reset `taskedAt` would have
  silenced them forever. The phase-1 stillness arrival at 3.0 m remains the parallel
  path for a car that stopped short; both converge on `StopArrived`.
- **"Stay close to the vehicle"**: once per send, when the driver stands more than
  25 m from you while driving to the marker. The Wait-maneuver ending is the stopped
  hold's seated wait (the same wait the hold already applies — stated as an
  equivalence, not a new task).

### 4. Hold-horn — the suspect runs the red light
Same 800 ms threshold, opposite behaviour. Holding the horn for 800 ms while
stopped **no longer relocates the stop anywhere** (the Reposition knob is dead with
it, and the row is deleted). Instead, when the suspect's car **is stopped at a
traffic light**, the driver runs it: tasks cleared, a `TEMPACT_GOFORWARD` for
2000 ms, feed line "Suspect running the red light", log `cp=horn runlight`. On any
other stop (not at a light) the hold does **nothing** — that is PC's own shape: the
run is a red-light run, not a relocation. A tap does nothing, as before. The
maneuver is gated on the phase-2 hold for its whole run (`hornRunUntil` = now +
2000 ms) so the hold's speed pin and task refresh don't fight the temp action,
and it is suppressed during a live standoff (the standoff tick owns the driver's
aim task).

### 5. Order Out return leg — the SAME walk-back loop, not a second one
After the stop ends (let go / siren-off / abandoned / duty), an ordered-out driver
walks back and re-seats. This is **the same loop as BF2's B-15** (`StopWalkBackTick`
+ `StopWalkBackApplies` + `StopWalkBackSeatFor`) — building a second loop for the
same ped/car pair would have split ownership of the pair between two machines. The
only new code is the arm predicate extracted into the pure helper
`StopWalkBackArmEnd(why, orderedOut)` — the BF2 gate's first bracket, verbatim —
plus a pin proving it arms from the same predicate. Order Out itself is unchanged;
the bidirectional Follow/Mimic-off interplay (below) is what arms it.

### 6. LockPlayerDoors — added to the stop system
PC's shape, running on the 500 ms supervision cadence while the stop lives:
- In your car: speed **> 4 m/s → LOCKED**, **< 0.2 m/s → unlocked**.
- On foot: distance **> 5.2 m → LOCKED**, **< 3.5 m → unlocked**.
- Between the bounds the held state stands (no write until the first decisive
  evaluation).
- Writes only on a desired-state change, plus a 500 ms readback re-assert
  (`GET_VEHICLE_DOOR_LOCK_STATUS`) — the duty lock's own discipline, mirrored.
- Tracks the live officer vehicle; on a vehicle change it unlocks the old tracked
  car first, then tracks the new one.
- Mirrors the duty lock's custody-placing exemption: a prisoner walking to this car
  (`kCustEntering`) keeps it unlocked, so Place in Vehicle still lands.
- On StopEnd the tracking drops **without writing** — the duty-car lock resumes on
  the next tick and heals the doors within 500 ms (its re-assert reads the actual
  state against its own want). The duty lock stands down while a stop is live
  (`DutyCarLockTick` returns early on `StopActive()`), so the two never fight over
  the same doors.

### The proven interplay — preserved exactly, not "fixed"
Engaging Follow/Mimic clears `orderedOut`; any repark (`StopEnterParking`) clears
`orderedOut` plus the standoff; a standing marker is explicitly NOT turned off by
either. All three still hold, byte-for-byte in behaviour. The Follow/Mimic-off
paths and `StopOrderOut`'s own mode-off are unchanged (the formation-clear line
in `StopOrderOut` is gone only because the formation itself is gone).

## What was NOT changed (stated gaps)

- **Scenario gate numbers, the 60/20/20 split, the standoff machine, the D1 arrest
  gate** — untouched, per the brief.
- **Megaphone (B-1)** — PARKED, untouched.
- **The follow endpoint / Behind-Me point** (`StopBehindPoint` — half-lengths + 2 m
  gap) and the follow guidance loop — unchanged; only the drive issue changed.
- **The 45 m stopped abandonment, the 25 s marker timeout, the one re-task** —
  unchanged (the marker's 700 ms loop deliberately does not touch them).
- **The B6 catch-up's node discipline and level band** — unchanged; only its target
  point moved (formation → chase-ahead).
- **The marker blip** (38, chequered flag, red) and the marker render — unchanged.
- **The Behaviour store format** (`cp-a.bin` / `cp-b.bin`: `followDistIdx`,
  `followStyle`, `mimicSide`, `reposition`) — the format must not change; the four
  values are now vestigial. The accessors (`CpFollowStyleParams`,
  `CpFollowDistValue`, `CpMimicLeft`, `CpReposBehind`) stay for the self-test's
  PHASE3 print lines.
- **The seized-vehicle wander and the tow/insurance drives** — untouched (they use
  their own flag words, not the deleted `kFollowMimicFlags`).
- **No teleport** — PC's > 45 m Follow/Mimic teleport is deliberately dropped in
  both modes; the B6 catch-up is the only relocation.
- **The "Stay close" warning is a feed line only** (PC shows it in the same place);
  it does not cancel or re-send anything.
- **PC's `DriveToPosition` flags** (`FollowTraffic`, `YieldToCrossingPedestrians`,
  `DriveAroundVehicles`, `AllowMedianCrossing`) have no dev_ng bits — the mode words
  above are the documented equivalents, and the operative PC behaviour (60 ms /
  700 ms refresh + live speed) is what was ported.
- **The marker's Wait ending** is the stopped hold's seated wait, not a new
  `PerformDrivingManeuver(Wait)` task — the temp-action wait is the tree's own
  stopped hold.

## New pure helpers + pins (census 120 → 128)

| Helper | Pin |
|---|---|
| `StopWalkBackArmEnd(why, orderedOut)` | 4 arming ends arm it; fled/towed/lost don't; seated doesn't |
| `StopFollowSpeedFor(offSpd, gapM)` | 10→10, 3→6.5, 20→17, gap 22→17, gap 21→6.5 |
| `StopMimicTargetDist(lenM)` | 4.6→20 (clamp), 6.0→23.7 (range pin — float rounding is not pinned to a literal), 10→34 |
| `StopMimicSpeedFor(offSpd)` | 8→12, 2→10, 20→20 |
| `StopMarkerDone(distM)` | 1.4 done, 1.5 not, 3.0 not (strictly less) |
| `StopFollowSafetyOk(vehOk, driverSeated, vehSpeed)` | 0.0/0.2 ok, 0.21 refuses, each missing term refuses |
| `StopLockDesired(inVeh, speedM, distM, held)` | in-car 5→lock, 0.1→unlock, 2.0 holds; on-foot 6→lock, 3→unlock, 4 holds |
| `StopPlaceStepOffset(dir, fx, fy, &ox, &oy)` | facing north: Up (0,1), Down (0,−1), Left (−1,0), Right (1,0); dir 4 refuses |

## Native verification (dev_ng + shipped code)

| Native | dev_ng | Shipped-MG / game-source leg |
|---|---|---|
| `IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS` 0x7f25db35334461e0 | commands_vehicle.sch:1301 | **MG leg ABSENT** (zero hits in MG source — only in the decompiler's natives.dat). Game-source leg instead: called by the shipped scripts `taxiLauncher.sc:1769` and `AM_TAXI.sc:7968` (build 2699 source tree). Stated honestly in the report and in code. |
| `SET_VEHICLE_DOORS_LOCKED` 0x3b2646b62e7bbe11 | commands_vehicle.sch:1693 | MG uses it (`submenus_all.sch:1371/1373`, `util_vehicle_catalog.sch:973`); the duty-car lock already writes it. |
| `GET_VEHICLE_DOOR_LOCK_STATUS` 0xa09765d2ade13cae | commands_vehicle.sch:1774 | Already probed by the duty-car lock. |
| `TEMPACT_GOFORWARD = 9` | commands_vehicle.sch:323 (TEMPACTION enum) | Called by the game's own test scripts (`vehicle_test.sc:1223/1265/1402/1438`, 3000 ms each). No MG usage — it is an enum value, not a native. |
| `TASK_VEHICLE_DRIVE_TO_COORD` 0x3b8f94419979a0b1 | already probed | Already in the tree's probe set. |
| DRIVINGMODE values | commands_vehicle.sch:213–271 | STOPFORCARS 786603, AVOIDCARS 786469, DF_DriveInReverse 1024. |

## Caught during the build (stated, not hidden)

1. **`StopPlaceAxis` is shared.** Deleting it broke the clean build:
   `traffic_manager.cpp:1307` uses it for the Traffic Manager's placement. It is
   restored verbatim as the shared axis reader; only the stop's own marker placement
   stopped using it. (One extra clean build; final gates are on the restored tree.)
2. **Left/right were swapped in the first draft of `StopPlaceStepOffset`.**
   With forward (0,1), the tree's right is (fw.y, −fw.x) = (1,0) — my first draft
   returned (1,0) for Left. Caught while writing the pin (the pin asserts Left =
   west), fixed in the implementation; the pin now verifies the corrected mapping.

## Hardware rows (StarkillerVv)

Boot this candidate (`453e9227`, 1,200,128 B — verify SHA-256 first; it is a new size).
All rows are on duty, in a police car, with a stopped car. Bring `selftest.txt` +
`stations.txt` (`passed=8` expected) and the `cp=` / `walkback` log lines.

| # | Row | Steps | Expected |
|---|---|---|---|
| 1 | Follow drives at your speed | Stop a car. Pullover page → Follow On. Drive off slowly, then faster, then stop. | The suspect follows at your pace (not a fixed cruise), keeps ~3 m behind you, and parks behind you when you stop. `cp=follow` then `cp=follow parked` in stations.txt. |
| 2 | Follow refuses a moving car | While the suspect is still pulling over (moving), open the Pullover page → Follow On. | Feed line "Follow - car must be stopped"; the row stays Off. (New gate — the old build would have engaged.) |
| 3 | Mimic chases ahead | Stop a car. Pullover page → Mimic On. Drive off at road speed, then stop. | The suspect drives to 20–34 m AHEAD of you at road speed (not a 2.5 m/s crawl) and stops ahead of you when you stop. `cp=mimic` in stations.txt. |
| 4 | Mimic refuses on foot | On foot at the window, Pullover page → Mimic On. | Feed line "Mimic - get in your car"; the row stays Off. |
| 5 | Marker seeds ahead of you + D-pad steps | Mark Position → place. Note where the red cursor starts; tap D-pad Up/Down/Left/Right; press A. | Cursor starts 8 m ahead of YOU (not the suspect). Each D-pad tap moves it 1 m in your frame. After A, the driver drives to the point at road speed and arrives (marker retires on arrival). |
| 6 | Marker "Stay close" warning | While the driver is driving to a marker, walk/run more than 25 m away from him. | Feed line "Stay close to the vehicle" once per send. |
| 7 | Hold-horn runs the red light | Stop a car AT a red light. Hold the horn 800 ms. | The suspect drives forward through the red light. Feed line "Suspect running the red light", `cp=horn runlight` in stations.txt. |
| 8 | Hold-horn does nothing off a light | Stop a car NOT at a light. Hold the horn 800 ms. | Nothing happens — no relocation, no re-park. (The old build would have relocated the stop.) A tap does nothing either way. |
| 9 | Order Out walks back | Order the driver out, then End Stop (let go). | The driver walks back to his car and gets in (the BF2 walk-back: `walkback arm` in stations.txt). Same behaviour as BF2's B-15 — this row proves the Order Out leg arms the same loop. |
| 10 | Door lock — driving | During a stop, in your car, drive faster than ~15 km/h. | Your doors lock (an NPC cannot get in). Stop the car → they unlock. `cp=lock locked` / `cp=lock unlocked` in stations.txt. |
| 11 | Door lock — on foot | During a stop, on foot, walk more than ~5 m from your car, then walk back within ~3 m. | Doors lock when you walk away, unlock when you come back. |
| 12 | Door lock handover | End the stop while the stop lock holds your doors locked. | Your car unlocks on the next tick after the stop ends (duty lock resumes — no separate step needed). Check the doors open freely. |
| 13 | Custody placing still works | During a stop, arrest the driver and Place in Vehicle. | The prisoner gets into your car even if the stop lock had it locked (placing exemption). |
| 14 | Menu rows | Open the Pullover page. | Six rows only: Target, Status, Follow, Mimic, Mark Position, End Stop. No Follow Dist. / Follow Style / Mimic Side / Reposition. |

## Deliverables

- NRO: `~/workspace/lspdnx-453e9227.nro` (1,200,128 B,
  SHA-256 `453e9227a320debb8bd46e3b4764e3118a86aa1adf3a65ed3cd71ca7a4faa910`)
- Source ZIP: `~/workspace/lspdnx-src-453e9227.zip` (1,044,168 B,
  SHA-256 `880344442d0b6ce442a7dc2a977b197cfd6575e38e322eee1024dcdc0d225f85`,
  82 files: build scripts + `src/` + `tools/`, host-suite build outputs excluded)
- This report: `docs/CALLOUT-BEHAVIOUR-FIX11-DRIVER-ORDERS-REPORT.md`
