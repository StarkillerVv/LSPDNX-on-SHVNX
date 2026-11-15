# TRANSPORT INCHING — source pass + fix (2026-11-14)

**Candidate:** `4c4f0d283d4088f36594c8423aec7a9648e178b259a34a3a9fdf615fb99a0c41`
· 1,118,208 B · ModuleId `fd987626a1874317715ba8206003232aac0ea2b3`
⚠ **Size collision:** 1,118,208 B is now a **seven-way** collision among
delivered NROs — the SHA-256 is the only identity.
**Base:** `6e45fab5…` (backup staffing), clean-built untouched first and
reproduced byte-for-byte before any edit. Badge v0.9.4.
**Diff vs the `6e45fab5` source ZIP:** exactly one file, `src/custody.cpp`
(one new constant + comment block, one call-site argument).

**His reports:** (1) "As soon as the transport gets next to the pd, it
start inching steps" — the transport van creeps in little steps as it
approaches the station dropoff. (2) Both 2026-11-14 transport sessions
logged **three** `transport-reroute` lines against a stated max of 2.

**The fix in simple words:** the transport van now steers around parked
cars and obstacles on its way in, instead of stopping and waiting behind
each one. Nothing else about transport changes.

---

## 1. The drive, as issued — full census

Every drive the ptx machine ever issues goes through one function,
`CustodyTransportDrive` (custody.cpp:3243), called from exactly six
sites, **all of them stage-entry one-shots**:

| Site | Leg | Speed | Destination |
|---|---|---|---|
| :4088 (kPtxLoad completion) | → officer (enroute) | 15.0 | officer's position |
| :4423 / :4439 / :4445 (kPtxEscortRet exits) | → dropoff | 17.0 | drop point |
| :4467 (kPtxReenter, driver back in) | → dropoff | 17.0 | drop point |
| :4536 (kPtxToDrop 90 s timeout retry) | → dropoff | 17.0 | drop point (after a teleport 25 m out) |

The call itself (custody.cpp:3249–3251), decoded against dev_ng
`commands_task.sch:1870` — `TASK_VEHICLE_DRIVE_TO_COORD(Ped, Vehicle,
VECTOR, FLOAT Speed, DRIVINGSTYLE Style, MODEL_NAMES, DRIVINGMODE Mode,
FLOAT TargetRadius, FLOAT StraightLineDist)`:

- Speed 15.0 (enroute) / 17.0 (to-drop), DRIVINGSTYLE 0 (NORMAL)
- **DRIVINGMODE = `kFollowFootFlags` = 3** ← the problem, §2(a′)
- TargetRadius 2.0, StraightLineDist 4.0

The to-drop leg (`kPtxToDrop`, custody.cpp:4490ff) contains **no
watchdog and no re-issue at all**: one drive in, then per-frame it only
reads the 2D distance; at ≤ `kPtxDropDist` (10 m) it stops the van
(`SET_VEHICLE_FORWARD_SPEED 0`), books every prisoner, and departs on
`TASK_VEHICLE_DRIVE_WANDER` (30.0, style 786469). The enroute leg's
watchdog (custody.cpp:4160ff) judges distance progress (≥5 m inside an
18 s window) and its only remedy is a reroute — which **despawns the
unit and respawns a fresh one closer** (`CustodyTransportReroute`,
custody.cpp:3501ff: `CustodyTransportDespawnUnit()` + stage back to
kPtxLoad). That is the "relocated" he saw — a pop, not a creep.

## 2. Candidate verdicts

### (a) Our drive re-issue — DISPROVEN
No code path re-issues, temp-actions, or speed-touches the transport
van during either drive leg. Census above: six one-shot issuances; the
only other writes to `g_ptx.veh` in the whole file are the two arrival
`SET_VEHICLE_FORWARD_SPEED 0` stops. Nothing in LSPDNX can produce a
stop-start cadence on the final approach. Traffic Manager obstacle
braking is separately **DISPROVEN**: `TmTrafficTick` skips mission
entities (traffic_manager.cpp:1530), and the transport van and driver
are mission entities (custody.cpp:3999, :4013).

### (a′) Our drive PARAMETERS — PROVEN (the convicted cause)
DRIVINGMODE 3 = `DF_StopForCars` (1) | `DF_StopForPeds` (2) — and
nothing else. The game's own header (dev_ng `commands_vehicle.sch:212–
250`) defines the bits mode 3 lacks: `DF_SteerAroundStationaryCars`
(8), `DF_SteerAroundPeds` (16), `DF_SteerAroundObjects` (32); the
standard mode `DRIVINGMODE_STOPFORCARS = 786603` is documented right
there as "stops for cars, peds, and lights, **goes around stationary
obstructions**". A mode-3 driver does the opposite: it **waits** —
it will not steer around a stationary car or object in its path.
On the MRPD back street (the dropoff at 479.84, −1021.21) the path is
crowded with parked cars, ambient traffic and peds, so the van stops
behind each one, waits for the path to clear, creeps to the next —
little steps, exactly as reported, and worst exactly where he saw it:
next to the PD. This is an LSPDNX-side cause (our parameter choice),
so it is fixed in this build (§4).

### (b) His duty car's ACT_AS_IF siren field — DISPROVEN for the transport
The make-way behaviour lives in the game's
`CTaskVehicleGoToPointWithAvoidanceAutomobile::MakeWayForCarWithSiren`
(game source, `vehicleAi/task/TaskVehicleGoToAutomobile.cpp:6397`),
and the vehicles it may move are gated at :6432–6436: the reacting
vehicle must be `PopTypeIsRandom()`, **not** a law vehicle/ped, in
STATUS_PHYSICS, with a driver that is null or `PopTypeIsRandom()`.
The transport driver is a script-created mission ped driving a mission
law vehicle on a script task — he fails the gate on every term. The
siren field cannot move the transport van, whatever his own car is
broadcasting.
**Implication for the ambient MRPD inching:** ambient cop cars meet
every gate term (random pop, random drivers), and the scan that feeds
them runs off the siren vehicle on a reaction-distributor cadence
(game source `task/Vehicle/TaskCar.cpp:3004–3012`, `TaskVehicleGoTo
Automobile.cpp:595–622`) — a cadence is exactly what "little steps"
looks like. So (b) remains the standing, mechanism-proven explanation
for the AMBIENT case; his A/B (fresh boot, on foot at MRPD, no car
taken yet) is still the observation that closes it. This build does
not touch ambient behaviour.

### (c) Station-side scene items — CANDIDATE (contributor, not separable in source)
Parked cars and peds around the dropoff are precisely the obstacles a
mode-3 driver waits for, so (c) is the trigger (a′) fires on. Source
cannot separate "he waited for that parked car because of the mode"
from "he waited because of the field" — but (b) is disproven for this
vehicle, so the mode is the only mechanism left standing. Hardware
rows (a)/(b) below separate them on the console: row (a) removes his
car's field from the scene entirely; the parked cars remain.

## 3. The three `transport-reroute` lines — SOLVED, not a defect

- `g_ptx.reroutes` is a **per-job** counter: reset only in
  `CustodyTransportReset` (custody.cpp:3031, job end), incremented in
  exactly one place (:4168), under the cap check at :4167
  (`reroutes < kPtxMaxReroutes` = 2). The cap is enforced as written.
- The **fallback** is a separate, third relocation: when the counted
  reroutes are spent, the next no-progress window sets `wdFallback`
  (:4172) and calls `CustodyTransportReroute(..., true)` **without
  incrementing the counter** — but the log line
  (`transport-reroute`, :3506) is written inside
  `CustodyTransportReroute` for both kinds.
- So a hard job logs: reroute 1, reroute 2, fallback = **3 lines,
  counter never above 2**. The constants block already documents this
  shape (custody.cpp:2866ff: "At most 2 re-routes per job; the final
  fallback spawns at the vehicle node nearest the scene…"). His two
  sessions each show a van that struggled, burned both reroutes, and
  took the fallback — consistent with the "relocated + escort fallback"
  sequence he described.
- No code change. Optional future tidy (NOT done, to keep the log
  vocabulary stable while the freeze hunt compares logs across
  builds): log the fallback as `transport-fallback`.

## 4. The fix

One constant, one call site, `src/custody.cpp` only:

```cpp
constexpr int32_t kPtxDriveMode = kFollowFootFlags | 8 | 32;   // :2864
...
TASK::TASK_VEHICLE_DRIVE_TO_COORD(..., kPtxDriveMode, 2.0f, 4.0f);  // :3251
```

The transport drive keeps StopForCars | StopForPeds and gains
`DF_SteerAroundStationaryCars` (8) + `DF_SteerAroundObjects` (32) —
the two steer bits the standard mode uses for stationary obstructions.
The shared `kFollowFootFlags` is **not** changed: the pullover follow
drive and the ped_menus service drives keep their shipped mode 3.
Everything else in the transport machine is byte-stable — stages,
watchdog (18 s / 5 m / 2 + fallback), arrival radii (9 m / 10 m),
speeds (15 / 17), booking, depart, keeper.

## 5. Gates

- Base `6e45fab5…` reproduced byte-for-byte from the untouched tree
  before editing.
- Fingerprint 5/5 · signature audit PASS · post-checks PASS.
- Clean build == incremental build **byte-identical**
  (`4c4f0d28…`, 1,118,208 B).
- Host suite **162 passed / 0 failed**, unchanged (its scope is the
  DLS extractions; custody is not covered by it — stated plainly).
- Boot census **115, delta 0** — no battery added or removed;
  `CustodyTransportSelfTest` pins the watchdog constants, which are
  untouched, and does not pin the drive mode.
- Source ZIP manifest identical to the `6e45fab5` ZIP (76 files);
  contents differ in exactly `src/custody.cpp`.

## 6. Hardware rows

- **(a)** Call transport to MRPD and wait **away from your car** — on
  foot, your car parked with its siren fully off. Watch the van's
  final approach to the back-street dropoff: it should drive in and
  go around parked cars, not stop-and-creep behind them.
- **(b)** Same call, but sit **in your car at the dropoff with your
  lights engaged**. Compare the approach with (a): the van's behaviour
  should be the same as (a) — your car's siren field cannot move it
  (source-proven, §2b); any difference you see is the parked-car
  geometry, not the field.
- **(c)** On a clean run (van arrives without struggling), count
  `transport-reroute` lines in stations.txt: expect **0**. On a hard
  run, up to **3** is correct — 2 reroutes + the fallback (§3).
- **(d)** Regression: the enroute approach to you in a crowded spot
  (busy street pickup) should also stop queueing behind parked cars;
  booking at the dropoff, depart, and the keeper all behave as before.
