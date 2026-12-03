# Fourth render-thread crash + Stolen Cop Vehicle entity loss — investigation

Date: 2026-11-15. Read-only pass against frozen source ZIP `~/workspace/lspdnx-src-2aab6932.zip`
(tip `2aab6932`). No build, no tree edits (a locker build owns the tree). The fix build is
dispatched separately after the locker build lands.

Evidence: crash logs `01794763811…_33_y8l2.log` (1), `01794765695…_53_brzs.log` (2),
`01794767969…_55_5k06.log` (3), `01794773410…_0_xlez.log` (4); photos `…_34_3pgi.jpg`,
`…_54_oeks.jpg`, `…_9_t5vn.jpg`; phase files `callout-phase_35_fv7l.txt` (2),
`callout-phase_56_6c0o.txt` (3), `callout-phase_1_1y2x.txt` (4); stations
`stations_31_i1q0.txt`, `stations_51_q20i.txt`, `stations_61_ouor.txt`,
`stations_16_hvui.txt`; heartbeat `heartbeat_8_wnov.txt`, watchdog `watchdog_18_uyz9.txt`.
Prior reports: `HOSTAGE-CRASH-ABANDON-REPORT.md`, `TIER4-EMPTY-TIER3-CRASH-REPORT.md`,
`THIRD-CRASH-SNAPSHOT-REPORT.md`.

## Verdicts (up front)

1. **Four-log comparison: IDENTICAL fault.** All four crash at the same PC/LR with the same
   register shape. Crash 4 is the same crash as 1–3.
2. **Drawable: NOT convicted.** Narrowed to three candidates; the live dispatch box is
   strongest by temporal correlation, the blip route second, the expired feed card third.
   The object class behind the getter is unidentified — "NVNT" is an inlined immediate with
   no source match, and the global slot table's runtime contents are unknown. No blind
   removal proposed.
3. **Entity loss: NOT convicted.** Every population deletion path is excluded by mission
   status (re-verified in source); the mod has no pre-arrival deletion; the setter is a
   no-op. The pairing (vehicle deletion takes the seated ped) is source-proven, so the
   loss is ONE event (the car), not two. The remover is a path that does not check mission
   status, or an unsearched streaming/culling path. The abandon is a consequence, not a
   cause.
4. **Reconciliation: the mission-entity refutation STANDS** (re-verified this pass). The loss
   does not contradict it. The differentiator is not mission status; cruise explains the
   Stolen Cop Vehicle's unknown true distance but not the Tier 4 static losses, and the
   sample (3 losses vs 2 survivals) is too small to convict any differentiator.

## 1. Four-log comparison — identical fault

| Field | Crash 1 (Hostage, 42 m) | Crash 2 (TSB3, latch) | Crash 3 (Hostage, 117 m) | Crash 4 (Prison Transport, latch) |
|---|---|---|---|---|
| Log | `01794763811…_33_y8l2` | `01794765695…_53_brzs` | `01794767969…_55_5k06` | `01794773410…_0_xlez` |
| Exception | Data Abort | Data Abort | Data Abort | Data Abort |
| Fault address | 0 | 0 | 0 | 0 |
| Faulting instr addr | 0x11d | 0x11d | 0x11d | 0x11d |
| Thread | [RAGE] RenderThread | [RAGE] RenderThread | [RAGE] RenderThread | [RAGE] RenderThread |
| PC | game+0x22e9be4 | game+0x22e9be4 | game+0x22e9be4 | game+0x22e9be4 |
| LR | game+0x2316e74 | game+0x2316e74 | game+0x2316e74 | game+0x2316e74 |
| X[01] / X[02] | — (no reg dump) | 2 / 2 | 2 / 2 | 2 / 2 |
| X[03] / X[08] | — | 1 / 1 | 1 / 1 | 1 / 1 |
| X[10] / X[11] | — | 0 / game+0x2316f28 | 0 / game+0x2316f28 | 0 / game+0x2316f28 |
| X[28] == X[00] | — | yes | yes | yes |
| Instr | `ldr w8, [x3, #284]` | same | same | same |

Crash 1's log has no register dump (older log format), but it matches on PC, LR, fault address,
instruction address and thread. Crashes 2–4 match on every register the dump carries.
**Same fault, four times.** The faulting function is the draw-list slot-update
(container, w1=2, w2=2, x3=1): it reads the "NVNT" magic at [x3, #284] and the handle at
[x3, #288], caching (handle, pointer, kind) in a 5-class × 64-slot registry. x3=1 is a
small non-NULL sentinel — the slot-update guards NULL, not 1. The caller
FUN_7102316040 (a render-state applier: it reads a small byte struct at param_1+6..+10 and
applies device state) reaches the faulting call site (game+0x2316e70) only from draw-list
item types 15/23, where the object's getter at vtable+0xb0 returns the value carried
untouched into the slot-update.

### What the binary says about the getter's object (new this pass)

- The object comes from a global pointer table `DAT_7103c2b6f8 + slot*8`, slot = w26 = 2 in
  all four crashes (decompiled `FUN_7102316040`, `decompiled_0063.c:35664+`: the
  `(uVar34 & 0xf00) == 0x100` branch fetches `plVar38` from that table, calls
  `(**(code **)(*plVar38 + 0xb0))(plVar38)`, and carries the result into the slot-update).
- The same function keeps a 64-entry cache (`DAT_7103c2d178 + (ptr>>4 & 0x3f)*8`) of
  previously-seen objects, and range-checks each object's vtable pointer against
  0x71022cb9f0 (the earlier "vtable sanity-check" claim stays withdrawn: 0x71022cb9f0 is a
  code address used as a range-check reference, not a vtable).
- **"NVNT" (0x4E564E54) appears nowhere in the build-2699 source tree and nowhere in the
  decompiled output** (grepped `rage/`, the full source tree, and `game_nx/out_main/`):
  it is an inlined immediate in the slot-update, not a named constant. The object class
  therefore cannot be identified by source search.
- The global table `DAT_7103c2b6f8` is only *read* in the decompiled output; no writer was
  found there, so what sits in slot 2 at runtime is unknown from static analysis.

## 2. The drawable — narrowed, not convicted

### The named live sets (the only two snapshots with drawable fields)

| Field | Crash 3 (band 2, 117 m) | Crash 4 (latch) |
|---|---|---|
| Scene | Hostage Situation | Prison Transport |
| blip | 13303871, spr 58, col 1 (red) | 13434943, spr 1, col 3 (blue) |
| rt (route on) | 1 | 1 |
| box (live box) | 1 | 1 |
| menu | 0 | 0 |
| title / line | 1 / 1 | 1 / 1 |
| cardAge / cardLive | 20150 / — (cardLive not yet logged; 20150 > 17500 pinned life, so expired) | 34095 / 0 (expired, measured) |
| peds alive/dead/gone/stored | 0/0/3/3 | 3/0/0/3 |
| vehs exist/stored | 0/1 | 1/1 |

Crash 2's phase file has only the latch line (the latch stamp did not yet carry the snapshot
in build `8aecd0ba`; the snapshot rode the latch stamp from `65070a5c` on). Crash 1 predates
the snapshot. For crashes 1–2 the live set is known from the photos only: the DISPATCH
feed card visible, the callout active with the menu closed (so the live box was drawing),
the scene blip + route on.

### What the intersection says

Common across both named snapshots: **box=1, rt=1, card expired, menu=0, title=1, line=1**.
Two legs are dead:

- **Entity state does NOT correlate with the crash.** Crash 3 happened with all 3 peds gone
  and 0 vehicles; crash 4 happened with all 3 peds alive and the vehicle present. A
  deleted-entity → stale-draw-entry mechanism is therefore not the common cause. The crash
  is about the draw list, not about the scene entities.
- **The blip sprite does NOT correlate.** Sprite 58 red vs sprite 1 blue, different handles,
  different colours. The blip *object class* is common, but no specific sprite is.

### Candidate weighting

1. **Live dispatch box — strongest.** It is the only mod drawable drawn *every frame* for
   the whole active callout (DrawDispatchBox + panelTitle/panelLine texts + DISPATCH label),
   in every crash, at every phase (approach 42 m, approach 117 m, latch ×2). The crash
   happens at any time during an active callout, never with no callout active, never with
   a menu open. Temporal correlation is the only discriminator the snapshots give, and the
   box is the only drawable that is live in all four crashes at all times. Not convicted:
   the getter's object class is unidentified, and the snapshot records the box *predicate*
   (callout active, menu closed), not a measurement that DrawDispatchBox executed on the
   crash frame.
2. **Blip route — second.** rt=1 in both snapshots; the route is a persistent blip property
   drawn by the game every frame while the callout is active. It is the only other drawable
   live in both snapshots besides the box. Not convicted: the route is a game-side
   minimap/HUD object, and nothing in the snapshots separates it from the box (they are
   always on together while a callout is active).
3. **Expired feed card — third.** Expired in both snapshots (cardAge 20150, 34095 vs the
   17500 ms pinned life). A stale draw-list entry lingering after the game's feed retired
   the card is the mechanism this leg needs. Weakened: the card is a game-managed Scaleform
   feed item; its expiry is game-managed, and the mod's only lever is to not post it. The
   card is also the only candidate that is *not* live at the crash (it is expired), which
   cuts both ways — a stale entry is exactly what an expired item leaves behind, but there
   is no evidence any entry lingers.

### What is left open, and what would name it

- The getter's object class (which resource the slot-update is caching for the item in
  slot 2). Static analysis cannot name it: the magic is an immediate, the table is
  runtime-filled.
- Whether the box actually drew on the crash frame (predicate vs measurement).
- Whether the box and the route can be separated (they are always on together during an
  active callout, so no snapshot can separate them).

### Fix plan (drawable)

No blind removal. The next step is a bisect, not a deletion:

- **Instrumentation (fix build, no behaviour change): draw-frame log.** Record per frame
  which drawables actually executed (box drawn? route set? card posted?) with a frame
  counter, into the callout ring + `callout-phase.txt`. This turns the box predicate into
  a measurement, so the crash frame's draw set is known. Cost: a few lines of logging.
- **Bisect probe (one session, diagnostic): box-off build.** A build flag that suppresses
  DrawDispatchBox (panel + texts) for one session. If the crash recurs with the box off,
  the box is excluded. If it never recurs across several sessions, the box is convicted
  by elimination. Trade-off: the officer loses the on-scene panel ("On scene: X" +
  dispatch/backup lines) for that session.
- **If the box is convicted:** stop drawing the live box (or draw it only while the menu
  is open). Trade-off: the callout's on-scene panel is gone for every callout — the
  officer loses the live "On scene" + dispatch/backup readout. A distance gate (draw only
  within X m of the anchor) does NOT cover the latch crashes, so it is not a fix.
- **If the route is convicted:** stop setting the route on the scene blip
  (`SET_BLIP_ROUTE` off). Trade-off: the officer loses the GPS line to the scene — the
  main navigation aid. The bar for this is high.
- **If the card is convicted:** stop posting the dispatch card (or post it without the
  pinned 17.5 s duration). Trade-off: no dispatch card at all — the offer surface itself.
  Weak candidate; only after the box and route are excluded.

## 3. Stolen Cop Vehicle entity loss — the WHY is open

### What the watch caught

Session `stations_16_hvui.txt`, Callout events:

- **Stolen Cop Vehicle** (Tier 3 in the stations label, archetype A6 v10, police car
  `0x79fbb0c5` + driver, cruises from spawn via `TASK_VEHICLE_DRIVE_WANDER`, cruise
  speed 18 m/s per PC's `StolenPoliceVehicle.cs:148`): mgr start → built #1=23053@0,0,0
  peds=1/1 → accepted outcome 1 → blip re-asserted →
  `callout entity lost 'Stolen Cop Vehicle' #0 ped alive->gone dist=446` →
  `callout entity lost 'Stolen Cop Vehicle' #4 veh alive->gone dist=446` →
  callout abandoned outcome 4.
- **Prison Transport** (Tier 4 field, archetype A1 v7): spot edge off 3 m → built
  #1=40973@0,0,0 #2=41229@132,-1482,29 #3=41485@132,-1484,29 peds=3/3 → accepted
  outcome 1 → arrive built=3/3 alive=3/3 → crash. All 3 peds alive at arrival.

The ped and the vehicle flipped alive→gone on the **same tick**, at officer-to-anchor
distance 446 m. The `dist=` in the watch is the officer-to-**anchor** distance, not the
officer-to-**car** distance — the car cruises at 18 m/s away from the anchor, so by the
loss tick it had driven hundreds of metres from the anchor in an unknown direction, and
the officer-to-car distance is unknown (anywhere from ~0 to ~900 m).

### What is excluded (re-verified in source this pass)

- **Population ped deletion** (`game/Peds/pedpopulation.cpp`): `CanPedBeRemoved` requires
  the ped to be `PopTypeIsRandom()` (`PopTypeIsRandom() && !IsPlayer()`); the mission
  check (`IsScripted()` / `IsMission()` / `IsMissionChar()`) is the first branch and returns
  FALSE. The removal sweep's distance test is irrelevant because the ped fails the mission
  gate first. The reuse pool (`CanPedBeReused`, `CanPedBeReusedForScenario`,
  `IsPedAReuseCandidate`) also requires `PopTypeIsRandom`.
- **Population vehicle deletion** (`game/Vehicles/vehiclepopulation.cpp`): the excessive-
  cop-cars cleanup at :1882 requires `!pVeh->PopTypeIsMission()` AND
  `!pVeh->HasMissionCharsInIt()`; `IsVehicleWreckedOrEmpty` returns FALSE first if
  `pVeh->PopTypeIsMission() || pVeh->HasMissionCharsInIt()`. The car holds a mission ped,
  so it is protected twice over.
- **Patrolling-law removal** (`game/Peds/patrollinglaw.cpp`, `RemovePed`): requires the
  ped to be dispatch-created (`IsDispatchCreated()`) or a patrolling law ped
  (`IsPatrollingLaw()`) — the scenes set neither flag, and no patrolling dispatch ran
  (the stations show no such spawn).
- **Mod deletion:** no `DELETE_PED`/`DELETE_ENTITY` anywhere pre-arrival; no `CLEAR_AREA`
  calls anywhere in the mod (the three `CLEAR_AREA` hits in `callouts.cpp` are a comment
  and two natives called in `CalloutEndScene` only — `CLEAR_AREA_OF_COPS` /
  `CLEAR_AREA_OF_VEHICLES` at 1225/1230, inside the end funnel).
- **Mod release:** every `SET_PED_AS_NO_LONGER_NEEDED` / `SET_VEHICLE_AS_NO_LONGER_NEEDED`
  (1235–1317) sits inside `CalloutEndScene` (starts 1205), the release funnel that runs
  only when the scene ends. Nothing releases a scene entity pre-arrival.
- **Mission status itself** (see §4): the entities are `POPTYPE_MISSION` from birth, so
  the population paths cannot touch them regardless of distance.

### What is proven: the pairing

`game/script/script_cars_and_peds.cpp`: **"Peds in vehicles will be deleted when the
vehicle is deleted."** The driver and the car flipping on the same tick is therefore ONE
event — the car was deleted, and the seated driver went with it — not two independent
deletions. The question narrows to: what deletes a driving mission vehicle?

### What is NOT excluded — the open mechanisms

- A game path that deletes a driving vehicle **without checking mission status**. None was
  found in the searched paths (vehicle population, ped population, patrolling law, the
  script spawn-collision cleanup in `script_cars_and_peds.cpp` — whose assert requires the
  vehicle to be *deletable*, which a mission vehicle is not). The streaming/culling side
  (whether `CStreaming` removes a far driving entity) was not found in the searched code
  and remains open.
- A script-handler GUID invalidation is **excluded** as a mechanism: only these two entities
  went gone; the Prison Transport entities, the duty car, blips and everything else in the
  same plugin, same session, survived. It is entity-specific, not handler-wide.

### The abandon is a consequence, not a cause

After the vehicle vanished, the tick's distance measurement falls back to the anchor
("measures to the vehicle while it exists, else to anchor"). The officer was 446 m from
the anchor at the loss tick (inside the 650 m arm range, so the abandon clock was armed);
after the loss he spent 10 s at >650 m from the anchor — he was chasing the car's actual
position, not the anchor — and outcome 4 fired. The abandon mislabels a game-side entity
loss as officer abandonment.

## 4. Reconciliation with the mission-entity refutation

The refutation stands and was re-verified this pass: `CommandCreatePed` /
`CommandCreateVehicle` → `CTheScripts::RegisterEntity(entity, newObject=true)` →
extension `OnRegistration(newObject=true)` → `SetupMissionState()` unconditionally →
`PopTypeSet(MISSION)` (`GameScriptEntity.cpp:197-259`; `DynamicEntity.cpp:1478`).
`SET_ENTITY_AS_MISSION_ENTITY` is a silent no-op on registered entities; `CanBeDeleted`
is already FALSE. The Stolen Cop Vehicle loss does **not** contradict this, because the
population paths are all excluded by mission status — the remover must be a path that does
not check mission status (or an unsearched streaming/culling path), not the population
cleanup the refutation ruled out.

What differs between the two scenes in this session:

| | Stolen Cop Vehicle (lost) | Prison Transport (survived) |
|---|---|---|
| Archetype / variant | A6 v10 (chase) | A1 v7 (backup/service) |
| Vehicle | police car `0x79fbb0c5`, **cruises at 18 m/s** from spawn | prison bus, **static** at the anchor |
| Peds | 1 (driver, in the car) | 3 (static, at the anchor) |
| Officer-to-entity distance at loss/arrival | unknown (anchor-dist 446 m; car had driven hundreds of metres away) | 0 m at arrival (all alive) |
| Spot | — | edge off 3 m |

Cruise explains the Stolen Cop Vehicle's unknown true distance but **not** the Tier 4
static losses (Hostage peds gone by 117 m in crash 3; Drug Transaction peds gone in the
same session as crash 3 — both static scenes). The loss pattern across sessions:

- **Lost:** Hostage (Tier 4, static), Drug Transaction (Tier 4, static), Stolen Cop
  Vehicle (Tier 2, cruising).
- **Survived:** TSB3 (Tier 3, static, 2/2 alive at the latch), Prison Transport (Tier 3,
  static, 3/3 alive at arrival).

n=3 vs n=2 is too small to convict any differentiator, and the Tier 4 losses have no timed
watch data (they were gone by the time the snapshot was taken; no loss tick recorded).
Open differentiators: officer-to-scene distance at loss (unknown for Tier 4),
time-since-build at loss (unknown), anchor location, archetype/variant, and whether the
officer was on foot or in a vehicle.

## 5. Proposed fixes (for the fix build, after the locker build lands)

### Instrumentation (no behaviour change — highest value, do first)

1. **Entity-watch distance fix.** Log the officer-to-**entity** distance (and the
   officer's position and time-since-build) at the loss tick, not just the
   officer-to-anchor distance. For cruising scenes the anchor distance is meaningless
   once the car has driven away. This names the true distance the next time it fires.
2. **Draw-frame log.** Record per frame which drawables actually executed (box drawn?
   route set? card posted?) with a frame counter. This turns the box predicate into a
   measurement, so the crash frame's draw set is known.

### Diagnostic bisect (one session)

3. **Box-off build.** Suppress DrawDispatchBox for one session. Crash recurs → box
   excluded. No crash across several sessions → box convicted by elimination.
   Trade-off: no on-scene panel for that session.

### Candidate fixes for the entity loss (with trade-offs)

4. **Cruise leash.** Cap how far a cruising scene vehicle can wander from its anchor
   (e.g. if the car exceeds ~300 m from the anchor, steer it back toward the anchor or
   hold it). Trade-off: changes the stolen-family behaviour — PC lets the car wander
   freely, and the leash does not address the Tier 4 static losses, so it is a partial
   fix, not a root-cause fix.
5. **Vehicle-gone re-acquire.** If a scene vehicle goes gone pre-arrival, respawn the
   car + driver once at the anchor instead of abandoning. Trade-off: masks the root cause,
   and a respawned car appearing out of nowhere is visible to the officer; but it
   recovers the callout instead of abandoning it.
6. **Abandon snap-back fix.** When the vehicle is gone, do not measure the abandon clock
   to the anchor (pause the clock, or hold the last-known vehicle position). Trade-off: a
   callout whose car vanished lingers instead of abandoning — but outcome 4 currently
   mislabels a game-side loss as officer abandonment.

### Hardware rows that would prove each

| Change | Proving row |
|---|---|
| Watch distance fix | A loss line with the true officer-to-car distance + officer pos + time-since-build |
| Draw-frame log | The crash frame's draw set (which drawables actually executed) |
| Box-off bisect | Crash recurs with box off (box excluded) / no crash across several sessions (box implicated) |
| Cruise leash | A cruising scene where the car stays within the leash and arrives |
| Vehicle-gone re-acquire | A loss followed by a respawn + arrival |
| Abandon snap-back fix | A loss that does NOT produce outcome 4 |

## 6. What was checked and ruled out (for the record)

- `NVNT` / `0x4E564E54`: no hit in the build-2699 source tree, in `rage/`, or in the
  decompiled output — inlined immediate only.
- `DAT_7103c2b6f8` (global object table): read-only in the decompiled output; no writer
  found; slot 2's runtime contents unknown.
- `FUN_7102316040` decompiled (`decompiled_0063.c:35664+`): render-state applier; the
  `(type & 0xf00) == 0x100` branch fetches from the global table and calls vtable+0xb0;
  the 64-entry object cache and the vtable range-check vs 0x71022cb9f0 confirmed.
- `OnRegistration` → `SetupMissionState` → `PopTypeSet(MISSION)` re-verified
  (`GameScriptEntity.cpp:197-259`); `CommandCreateVehicle` registers with
  `newObject=true` (`script_cars_and_peds.cpp:442-455`).
- `CanPedBeRemoved` / `CanPedBeReused` / `IsPedARemovalCandidate` require
  `PopTypeIsRandom`; `IsVehicleWreckedOrEmpty` and the excessive-cop-cars cleanup
  require `!PopTypeIsMission()` and `!HasMissionCharsInIt()`; patrolling-law removal
  requires dispatch-created / patrolling flags.
- Mod: no `DELETE_*` pre-arrival; no `CLEAR_AREA` in gameplay code; all
  `SET_*_AS_NO_LONGER_NEEDED` inside `CalloutEndScene` (1205+).
- "Peds in vehicles will be deleted when the vehicle is deleted"
  (`script_cars_and_peds.cpp`) — the pairing mechanism.
- Cruise speed 18 m/s for the chase family (`CalloutCruiseSpeed`, PC
  `StolenPoliceVehicle.cs:148`); `CalloutEnRoute` and the abandon rule (>650 m for 10 s,
  armed only after first ≤650 m) re-checked.
