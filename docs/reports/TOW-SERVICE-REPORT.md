# TOW SERVICE PASS — PC comparison + fix (2026-11-14)

**Candidate `3fdc70a6504a1ba759ff89c6b09a9e6a2a88f3afdb1f92b077960215ef3880b2`** — 1,122,304 B, ModuleId `0e5bee0ac32b790d3fe43a1c10606a7edee908bf`, badge v0.9.4, stacked on `846b70a2` (reproduced byte-for-byte before editing).
⚠ **Size collision**: 1,122,304 B is also the size of `846b70a2`, `019a2242` and `f43b0edd`. Identity is the hash — verify SHA-256 before SD copy.
Source ZIP `lspdnx-src-3fdc70a6.zip` (`a85c67c3…`): manifest identical to the base ZIP (76 entries); full extraction diff = **exactly one file changed: `src/ped_menus.cpp`**.

**His report**: accepted the "Suspicious Parked Car" callout, called a tow on the car from the Vehicle menu; the truck *spawned right over the car* and never picked it up. His log (`stations_14_m9eh.txt`) shows `service=tow requested standalone` → `service=tow stage=enroute` → nothing — no arrival, hook, depart or cleanup line, and the pullover ring was not full (14/32), so nothing was evicted.

## PASS 1 — the shipped machine (ped_menus.cpp, "section 20" services)

One machine serves tow (kind 1, model `towtruck`) and insurance (kind 2, model `flatbed`). Stages: Load → Enroute → Pause → Depart, ticked every frame from `PulloverTick` in the main loop (not menu-gated).

- **Spawn (the convicted defect)**: `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target, (0, −70, 0))` — 70 m behind the target **in the target's own frame**, ground-Z snapped, created with the target's heading. No street-node query, no road/reachability test, no level test, no clearance test against the target or anything else. If the offset probe is missing, the fallback is **the target's own coordinates** — the truck spawns *on* the car. For a car parked in a lot, against a wall, or under a deck, the offset point can be inside geometry, off-road, or on another level entirely.
- **Destination**: a point 9 m behind the target, same frame method.
- **Drive**: one `TASK_VEHICLE_DRIVE_TO_COORD` at 13 m/s with mode `kFollowFootFlags` = 3 (`DF_StopForCars|DF_StopForPeds` only — no steer-around bits; the same mode class convicted in the transport-inching fix: the truck *waits* behind obstacles instead of steering around them), TargetRadius 2.0.
- **Arrival**: 2D distance truck→dest ≤ 9.0 m. **No level term** — a truck on the deck above the car is "arrived".
- **Watchdog ladder**: progress judged on best-distance (≥5 m improvement restarts an 18 s window). Stuck → relocate #1 (teleport to the vehicle node nearest the target, ≤25 m, re-drive) → relocate #2 (teleport to the destination point itself) → **fake completion**: `StopServiceHandover(false)` deletes the car in place and notifies "Vehicle towed". The 120 s absolute backstop lands in the same fake completion.
- **Hook**: on a real arrival + 2.5 s pause, `ATTACH_VEHICLE_TO_TOW_TRUCK(truck, car, −1, (0, −1.5, 0))` (MG's shipped arguments) — called from wherever the truck stopped inside the 9 m radius, the car left at whatever angle it was parked. If the attach probe is missing, the car is deleted in place as the fallback.
- **Depart**: drive-wander; released at >130 m from the officer or a 40 s cap, logged `released`.
- **Timeouts**: every stage has one on paper (Load 5 s, Enroute ladder + 120 s, Pause 2.5 s, Depart 40 s) — so the log's total silence past `enroute` is *not* explained by a missing timer. It is consistent with the spawn geometry: a truck placed on/over the car or on the wrong level has no sane approach for the ladder to judge, and two of the ladder's three exits are invisible-or-fake (a teleport he may not have been looking at, and a deletion that reports success). The geometry defects are convicted from code; the fix removes the whole class and makes every outcome loud.

## PASS 2 — the PC working version (Arrest Manager, Albo1125 — `VehicleManager.cs` + `SceneManager.cs`)

LSPDFR core's own tow is minimal (no tow implementation in the 0.4.9 decomp API surface worth copying); Traffic Policer's lineage routes to the same Arrest Manager model. The working recipe:

1. **Spawn solve**: street positions sampled ~75 m around the target (`GetNextPositionOnStreet`, preferring `GET_NTH_CLOSEST_VEHICLE_NODE_FAVOUR_DIRECTION` toward the target + a node-safety check). Acceptance: straight-line distance **> 55 m** (the truck must have room to drive in), road travel distance (`CALCULATE_TRAVEL_DISTANCE_BETWEEN_POINTS`) < 4.5× the spawn distance, node heading within 150° of the direction to the car. Retries, then relaxes, then **tells the player the car is unreachable** (or offers a forced close spawn).
2. **Truck setup**: persistent, invincible, tires cannot burst; driver a mission ped; blip attached.
3. **Approach**: a *supervision loop*, not fire-and-forget — the drive task is re-issued whenever inactive, 15 m/s, driving flags with DriveAroundVehicles/Objects, style 786607, aggressiveness 0.
4. **Stuck ladder**: a slow-speed counter → relocate to a **fresh spawn solve** → stuck again → **close-spawn teleport**: a street point ~15–20 m from the car, rejected unless |Δz| ≤ 3 m (same level) and ≤ 26 m away, truck heading set facing away (rear to the car). A parking phase then closes to <19 m **with a |Δz| ≤ 2.5 m level test**.
5. **Hook**: the caller stages the car — `car.Position = truck.GetOffsetPosition(RelativeBack × 7)`, `car.Heading = truck.Heading` — *then* `towTruck.TowVehicle(car, …)` (the same attach native). The game command itself checks no geometry (build 2699 source, `commands_vehicle.cpp` `CommandAttachVehicleToTowTruck`: it finds the tow-arm gadget and attaches from wherever the car sits) — the staging is the caller's job, and PC does it every time. Flatbeds attach the car to the bed instead.
6. **Departure**: cruise off at 25 m/s; driver, car and truck dismissed (no-longer-needed); blips deleted.
7. **Failsafes**: every failure is a player-visible message — "service interrupted", "towing service cancelled" (>80 m separation), "take the car to a more reachable location". **PC never deletes the car and claims a tow.**

## PASS 3 — the diff and the fix (all in `src/ped_menus.cpp`)

| Seam | PC | Shipped | Now |
|---|---|---|---|
| Spawn placement | street node ~75 m, banded, level-tested | raw frame offset; fallback = on the car | **copied** |
| Spawn heading | node's own | target's | node's |
| Drive mode | DriveAround flags | mode 3, waits behind obstacles | steer-around bits added |
| Arrival judge | distance + level band | 2D only | + \|Δz\| ≤ 3.5 m |
| Stuck ladder | fresh solve → close placement → hook or message | node → dest → **fake completion** | node → close placement → **loud failure** |
| Backstop | — (every loop exits) | 120 s → fake completion | 120 s → loud failure |
| Hook geometry | car snapped 7 m behind truck, aligned, then attach | attach from wherever, car as-parked | **copied** |
| Hook call | attach native | attach native, MG's args | unchanged |
| Depart | cruise + dismiss | wander + timed/distance release | unchanged |
| Failure surface | always a message | silent or fake success | feed + log, car left in place |

What changed, seam by seam:

- **Spawn — `StopServiceSpawnSolve`** (new): samples vehicle nodes on a 65 m ring around the target (8 bearings, `GET_CLOSEST_VEHICLE_NODE_WITH_HEADING`, the tree's existing probe); a node passes only inside the 40–95 m distance band, within |Δz| ≤ 4 m of the car, and ≥15 m from the officer. Fallback 1: the node nearest the car (≥15 m clear of it, on level, ≥10 m from the officer). Fallback 2: the shipped offset point (node deserts / probe miss), keeping its ground snap. The branch taken is logged (`spawn=node` / `spawn=node-near` / `spawn=offset`). The truck is created at the node with the **node's heading**.
- **Drive mode — `kSvcDriveMode`** = `kFollowFootFlags | 8 | 32` (steer around stationary cars + objects), at both drive-to-coord sites (spawn and relocate) — the same two bits the transport fix adopted for the same convicted class.
- **Arrival**: now also requires |truck z − dest z| ≤ 3.5 m (`kSvcArriveLevelM`); the relocate node pick gained the same level band. Pause entry logs `stage=pause`.
- **Enroute ladder**: one node reposition (`kSvcMaxReloc` 2 → 1, pin amended with the reason recorded), then the close placement at the car, then **`StopServiceUnreachable`** — logs `fail reason=unreachable`, feeds "Tow truck couldn't reach the vehicle" (insurance wording for kind 2), releases the truck, frees the slot, **leaves the car standing**. The 120 s backstop routes to the same failure. Both `StopServiceHandover(false)` fake completions are gone; the handover now runs only on a real arrival.
- **Hook**: before the attach, the car is staged exactly as PC stages it — set to the truck's (0, −7, 0) offset, heading aligned to the truck's, ground-properly — then MG's attach call, unchanged. Probe-miss on the offset keeps the shipped no-snap attach; probe-miss on the attach keeps the shipped delete fallback (named here, not hidden).
- **Sibling (insurance/flatbed)**: it shares this machine, so it inherits the spawn solve, drive mode, level bands and the loud failure — an unreachable insurance pickup no longer deletes the car and claims a load. Its arrived take (delete-in-place "loaded") is byte-stable, as are the request sites, menu rows, gates (driver-out / driverless), the coupled StopEnd reason flow, and the depart stage.

Stage story in the next log, end to end: `requested [standalone]` → `spawn=node|node-near|offset` → `stage=enroute` → (`reroute n=1` / `fallback` if judged) → `stage=pause` → `handover arrived=1` → `released`; or the honest exits `fail reason=target|responder|unreachable`.

## Gates

- Base `846b70a2…` reproduced byte-for-byte before editing; fingerprint **5/5**; signature **PASS**; post-checks **PASS**.
- Clean build == incremental build, **byte-identical** (`3fdc70a6…` both).
- Host suite **162 passed, 0 failed** (unchanged — it covers the DLS decision functions; the service machine's proof is the hardware rows below).
- Boot self-test census **115, unchanged** — no battery added or removed; `SvcPinsSelfTest` still passes with its one deliberate amendment (`kSvcMaxReloc` 2 → 1, recorded in its comment). Boot headline `passed=8` stands for hardware to confirm.

## Hardware rows

- **(a) The reported case**: accept a callout with a parked car (or bind any parked car), Vehicle menu → Tow. The truck spawns **down the road on the street**, drives in, pauses behind the car, the car settles onto its hook, and it leaves with the car. Log shows `spawn=node` (or `node-near`), `stage=pause`, `handover arrived=1`, `released`.
- **(b) The original path**: tow a car at a live traffic stop (driver out) — unchanged behaviour, works as before; the stop ends with the towed reason.
- **(c) The unreachable case**: tow a car somewhere a truck genuinely cannot get to (deep off-road, inside a structure with no road level). The call now answers in the feed — "Tow truck couldn't reach the vehicle" — the log shows `fail reason=unreachable`, the truck leaves, **the car stays where it was**, and the service slot is free for another call. Nothing sits at `enroute` forever, and nothing is deleted-and-claimed.
