# Tier 4 empty scenes + Tier 3 crash (second occurrence) — report

**Candidate:** `65070a5c` — SHA-256
`65070a5c12e159a959cfc2f257880d15702abc8b5c77617b0854b83dbb52fd67`,
1,241,088 B, ModuleId
`03da594b2c40d7869a4313e70ed8ef391cd95c19`.
**Base:** `8aecd0ba` (Hostage crash + abandon) — the clean build of the
untouched tree reproduced it byte-for-byte before any edit
(1,236,992 B, SHA-256 `8aecd0ba…`, ModuleId `94ca733d…`,
fingerprint 5/5, signature PASS, post-checks PASS).
**Files changed:** 1 — `src/callouts.cpp` only.

## Summary

StarkillerVv's 13:02 session, on `8aecd0ba`:

- **Issue 1 (Tier 4 empty scenes) — CONVICTED and FIXED.** Both Tier 4
  pilots built their peds and lost all of them before arrival
  (Hostage `built=2/3 alive=0/2`, Drug Transaction `built=2/2
  alive=0/2`). The cause is the game's population cleanup deleting
  non-mission script peds built far from the player. Scene peds and
  scene vehicles are now mission entities at creation.
- **Issue 2 (Tier 3 crash, second occurrence) — the signature is
  CONFIRMED identical, the mechanism is CONVICTED further, but the
  triggering drawable is NOT convicted.** The crash is a game
  render-thread draw-list slot-update dereferencing a
  caller-supplied object pointer of 1 (not NULL). The live dispatch
  box is now identified as a common mod drawable in both crashes
  (the previous build acquitted the mod's draws by listing only
  game objects — blip, route, feed card, peds, vehicle — and
  omitting the live box; that acquittal is withdrawn, see below),
  but which drawable's entry carries
  the 1 is not provable from the binary alone, so no drawable is
  removed and no guessed fix is shipped. A drawables snapshot now
  rides the approach-band and arrive-latch stamps, so a third
  crash names the live drawable set at the crash frame.
- **Issue 3 (Binco car-in-store) — CONVICTED in structure and
  FIXED.** His three answers are in: the store is the Binco Clothes
  in Textile City, a car was inside it, and he was booting
  `8aecd0ba`. The sheet scene's vehicle parks at a blind −3.5 m
  offset from the storefront anchor, which lands inside the Binco.
  The vehicle now snaps to the nearest road node at build and is
  re-parked onto the street at arrival.

## Issue 1 — Tier 4 empty scenes: the ped-death cause, convicted

### The evidence (read from `stations_51_q20i.txt`, Callout events)

| Callout | Built line | Arrive line |
|---|---|---|
| Hostage Situation | `#0=0@427,-806,29 #1=164356@427,-807,29 #2=164612@429,-809,29 peds=2/3` | `built=2/3 alive=0/2` |
| Drug Transaction | `#0=158470@111,-703,32 #1=158726@111,-703,32 peds=2/2` | `built=2/2 alive=0/2` |
| Traffic Stop Backup 3 (control) | `#1=168710@0,0,0 #2=168966@427,-956,28 peds=2/2` | `built=2/2 alive=2/2` |

Both Tier 4 pilots created their peds (2/3 and 2/2) and by arrival
**all of them were dead/gone (alive 0/2 on both)**. The control
case, built with the officer already at the stop, kept both peds
alive (2/2). That differential — far build loses them, near build
keeps them — is the fingerprint of the population cleanup, not of
any mod code: nothing in the tree touches scene peds between build
and arrival (the stage-0 tick has no ped supervision; the choreo
Director runs only after arrival; the 300 m rule only picks the
spot).

### The mechanism, from the build 2699 source tree

- `CPed::CanBeDeleted` (`game/Peds/Ped.cpp:22482`): *"Currently,
  Mission-created peds cannot be removed or converted, but
  randomly-created peds can be."* The gate is
  `if (!bMissionPedsCanBeDeleted && !PopTypeIsRandomNonPermanent())
  return FALSE;` — a ped whose pop type is not random-non-permanent
  (i.e. a mission ped) cannot be deleted or converted by the
  population system.
- `SET_ENTITY_AS_MISSION_ENTITY` (`game/script/commands_entity.cpp:4095`,
  native `0x2d58a6131679d82c`) converts a script-created ped's pop
  type to `POPTYPE_MISSION`. `CScriptEntities::ClearSpaceForMissionEntity`
  (`game/script/script_cars_and_peds.cpp:1089`) is the other side of
  the same coin: when the game places a mission entity it deletes
  the non-mission peds/vehicles colliding with it.
- `CVehicle::CanBeDeletedSpecial` (`game/Vehicles/Vehicle.cpp:5987`)
  applies the same mission-pop-type protection to vehicles, and a
  vehicle carrying mission peds cannot be deleted either.
- Scene peds/vehicles were **never** marked mission entities: the
  only `SET_ENTITY_AS_MISSION_ENTITY` call sites in the tree are
  custody, pullover, backup/pursuit, duty and ped-menus — the
  callout scene builder (`CalloutBuildCreateStep`) had none. So
  every scene ped was a random, deletable ped, built 300 m+ from
  the player, and the population system removed it on the drive
  over. The TSB3 control survived only because it was built within
  the player's loaded area.

### The fix (in `CalloutBuildCreateStep`, `src/callouts.cpp`)

`ENTITY::SET_ENTITY_AS_MISSION_ENTITY(handle, true, true)` — the
tree's own idiom (custody / pullover / backup) — immediately after
a successful creation, in all four entity step kinds:

- `kCoStepPed` (standing scene peds, all tiers and archetypes —
  the builder is shared, and the despawn hits every far-built
  scene, not just Tier 4),
- `kCoStepSeat` (seated principal),
- `kCoStepTowPed` (tow driver),
- `kCoStepVeh` / `kCoStepTowVeh` (scene vehicles, same protection
  via `CanBeDeletedSpecial`).

Props (`kCoStepProp`) are untouched: script-created objects have no
pop type and are owned by the script, not the population system.

### Release behaviour (no new idiom)

The release funnel (`CalloutEndScene`) is unchanged: living peds
are released with `SET_PED_AS_NO_LONGER_NEEDED`, vehicles are
deleted near the officer or released. `SetEntityAsNoLongerNeeded`
(`commands_entity.cpp:4300`) unregisters the script extension but
does **not** reset the pop type (per `CTheScripts::UnregisterEntity`,
`game/script/script.cpp:1239`), and there is no native to unset the
mission flag — so released scene peds keep `POPTYPE_MISSION`,
exactly like every custody / pullover / backup release already in
the tree. No clear call was added, matching the tree's established
pattern.

### Side effect worth knowing

The A1 "nobody on scene" half of the Neighbor Harassment report
(the spawn half that was NOT convicted — code said at least one ped
was created) is the same shape: peds built far away and despawned
before arrival. This fix covers it too; the `callout built` /
`callout arrive` lines from `3836b0d3` will confirm on the next
accept.

### The recurring handle-0 step — explained and instrumented, NOT fixed by guessing

- **Hostage `#0=0`:** the Hostage sheet (`kChoreoSheets`, seatPrincipal
  = false, pedCount = 3, vehCount = 1) plans three standing peds —
  ped 0 at the anchor `(0,0)`, ped 1 at `(0,0.9)`, ped 2 at
  `(2.2,2.2)` — and one uncrewed vehicle. Step #0 is ped 0, and its
  handle 0 means it was **never created**: either its model did not
  load inside the executor's 2,000 ms per-step deadline
  (`CalloutDriveBuild`), or `CREATE_PED` returned 0. The previous
  session's handle-0 step was #1 (ped 1) — the failure moves
  between steps, so it is not a bad ped or a bad model.
- **TSB3 `#1=168710@0,0,0`:** that is a **seat step, and 0,0,0 is
  legitimate**. `CalloutPlanSeat` stores `Vector3{}` as its planned
  coords — the ped is created at the vehicle's own coords at spawn
  time (`CalloutBuildCreateStep`, `kCoStepSeat`). Not a failed
  coordinate.
- The fix does not guess at the deadline or retry the step. Two
  reason lines are added in `CalloutDriveBuild` so the next
  session's `stations.txt` convicts it: `callout build timeout
  '<name>' step=<i> kind=<k> model=<hash>` (model never loaded in
  2 s) and `callout create fail '<name>' step=<i> kind=<k>
  model=<hash>` (`CREATE_*` returned 0 after the model loaded).

## Issue 2 — Tier 3 crash, second occurrence

### The two-log comparison (read from both Atmosphere logs)

| Field | Crash 1 — Hostage approach (`01794763811…_33_y8l2.log`) | Crash 2 — TSB3 arrival (`01794765695…_53_brzs.log`) |
|---|---|---|
| Type | Data Abort | Data Abort |
| Fault Address | 0 | 0 |
| Crashed thread | `[RAGE] RenderThread` | `[RAGE] RenderThread` |
| PC | game + `0x22e9be4` | game + `0x22e9be4` |
| LR | game + `0x2316e74` | game + `0x2316e74` |
| X[01] | 2 | 2 |
| X[02] | 2 | 2 |
| X[03] | 1 | 1 |
| X[11] | game + `0x2316f28` | game + `0x2316f28` |

**Same PC, same LR, same X[03]=1, same X[11], same thread, same
fault address — the signature is identical.** Only the absolute heap
addresses differ. One code path, two scenes.

### The mechanism, confirmed further by disassembly this build

Disassembled from `elf_main.elf` (base `0x7100000000`) this build:

- The faulting function starts at game + `0x22e9bd0`. It is a
  **draw-list slot-update**: `cmp w2, #0x3f` (slot index 0..63),
  a byte at `this+177` must be non-zero, `cbz x3` guards NULL —
  but **not small integers** — then `ldr w8, [x3, #284]` faults
  when `x3 = 1` (address `0x11d`, unmapped). The dword at +284 is
  checked against the magic `0x4E564E54`; a mismatch only bumps an
  error counter, so the function tolerates a wrong-type pointer —
  it crashes only on an unreadable one.
- The call site (game + `0x2316e70`, `blr`, LR `0x2316e74`) passes
  `(this=x28, class w1=2, slot w2=w26=2, object x3=[entry])`, where
  `x3` is the first pointer field of a 16-byte draw-list entry.
  In both crashes that field holds **1** instead of a pointer.
- The caller `FUN_7102316040` walks a 6-byte-keyed set of draw-item
  arrays (strides `0x230`/`0x238`/`0x240`) — a render-state /
  draw-list submission path on the render thread.

So: a draw item whose entry pointer is 1 is submitted to the
render thread, and the slot-update reads through it. The value 1
is deterministic across both crashes (same class 2, slot 2, same
small registers), so it is the **same draw item** in both — but the
binary does not say which drawable owns that entry.

### The common drawable — NOT convicted; the previous acquittal is withdrawn

The previous build's report said the mod's live contributions at
42 m were "game objects, not mod draws" — the callout blip, the
route, the dispatch feed card, the 3 scene peds, the 1 scene
vehicle — and omitted the live dispatch box entirely. **That is
wrong and is withdrawn.** The live dispatch box (`DrawDispatchBox`,
`callouts.cpp:8442`) draws **every frame while a callout is
active** — 1 panel rect/sprite + 3 text rows — including the
approach and the arrival frames. The panel visible in **both**
crash photos sits at the live box's exact position
(`kDispatchBoxX = 0.218`, `kDispatchBoxBottom = 0.940`, width
0.238): photo 1 shows `DISPATCH / Hostage Situation - Textile City
Binco Clothes / Respond to the marked location`, photo 2 shows
`DISPATCH / Traffic Stop Backup 3 / Assist the stop - speak with
the officer` — the live box's three lines in both cases (the
feed-post card shows the same text, stacked flush by the A/B lift
build, so the photo cannot separate them — but the mod draw is
live in both frames).

The live box is therefore the prime mod-side suspect, alongside
the scene blip + route (also live in both) and the feed card
(game-rendered). But "prime suspect" is not a conviction: the
class/slot numbering in the draw-list container is not identified,
and several drawables share the shape. **No drawable is removed,
no guessed fix is shipped, and the callout blip is NOT blindly
removed.**

### The instrumentation built instead

`CalloutDrawablesSnapshot` (`src/callouts.cpp`, new) appends the
live drawable set to the approach-band stamps (220/120/50 m) and
to the arrive-latch stamp in `callout-phase.txt`:

```
draw blip=<handle> spr=<intended sprite> col=<colour> rt=<route 0/1>
box=<live box 0/1> menu=<menu open 0/1> title=<panel title 0/1>
line=<panel line 0/1> cardAge=<ms since accept> peds=<alive>/<reg>
vehs=<existing vehicles>
```

- `box` is the live box's own draw condition (`state == kCoActive
  && scene.used && !menu.open`); `cardAge` tells whether the feed
  card is still inside its 17.5 s window; `spr`/`col` are the
  intended blip face from `CalloutArchBlip` (the keeper already
  proves the face once per scene); `peds`/`vehs` are the scene
  entity census at the stamp.
- The phase file holds one line (each stamp overwrites), so the
  last stamp before a crash is the evidence. Crash 1 (42 m) would
  have left a band-3 stamp; crash 2 (at/after the latch) left the
  latch stamp — the snapshot now rides both.
- If a third crash occurs, the snapshot + the crash PC name the
  drawable set at the crash frame, and the fix (if any) will be
  built against that, not against this build's guess.

### What the crash is NOT (unchanged from the previous forensics)

- Not the mod's own fiber: heartbeat `frame=9480 section=station
  done=menu timer=315856` and watchdog `alive frame=9031
  section=draw done=draw timer=300523` show both fibers alive;
  no `stall.txt`.
- Not the arrival latch / beat-0 / choreo path for crash 1 (42 m,
  before the latch); crash 2 happened at/after the latch, which is
  why the latch is instrumented rather than exonerated this time.
- Not the blip keeper's script-side handling (unchanged).

## Issue 3 — Binco car-in-store

### His answers (all three now in)

- The store is the **Binco Clothes in Textile City** — the same
  store from the crash photo and the `427,-806,29` scene
  coordinates in `stations_51_q20i.txt` (table spot "Textile City
  Binco Clothes", `427.145, -806.859, 29.491`, heading `97.546°`,
  `callout_tables.h:586`).
- A car was inside it ("A car") — scene-vehicle vs ambient is not
  settled by that answer, and he was not pressed again.
- He was booting **`8aecd0ba`** ("Last one") — the base build, not
  an older one.

### The spot resolution (read from the sheet, not inferred)

The Hostage sheet (`seatPrincipal = false`, `vehCount = 1`) plans
its vehicle at `CalloutOffset(A, H, -3.5, 0.0)` — 3.5 m behind the
anchor along the spot heading. For the Binco spot that is
`(423.68, -806.40, 29.49)` — 3.5 m west of the storefront point,
inside the building footprint. Sheet scenes keep their authored
spots with no edge resolution (`CalloutSpotEdgeClass` returns
`kCoSpotKeep` for sheets), so nothing ever checked whether that
offset is on a road. The scene vehicle is the only spawner that
can put a car there: ambient cars spawn on road nodes.

### The fix (two layers)

- `CalloutSnapVehSpot` (new, `src/callouts.cpp`): resolves a
  vehicle spot through `PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING`
  (the same native `CalloutFindSpot` already uses, node flags 1)
  and takes the node position + node heading when a node is within
  12 m; otherwise the planned spot stands. The 12 m bound keeps
  the snap from dragging the car to a different street, and a
  failed lookup (area not streamed yet) falls back silently.
- Applied at creation in `CalloutBuildCreateStep` (`kCoStepVeh` /
  `kCoStepTowVeh`), and re-applied at the arrive latch for each
  registered scene vehicle — but only when the car sits more than
  4 m from its nearest node (inside a building / off the road). A
  car already in the lane sits within ~2 m of its node and never
  moves. A re-park logs `callout veh re-park '<name>' veh=<handle>
  moved=<m>m` to `stations.txt`, so the next boot proves it fired.

## What did NOT change (stated)

- Manager-spawn logging (`a9bba676`), the abandon arming
  (`8aecd0ba`), the A/B box lift (`ee5d2430`), the red-dot blip
  (`af11d9a0`), the 5-tone cycle (`50ce64b9` / `8ab1b040`), the L3
  hold (`3eda9139` / `64af0c00`), the locker (`900563dd`), the
  welcome screen (`b3139b24` / `72f0354f`), the heartbeat/watchdog
  instrumentation (`1f207b29`), and the v0.9.5 badge — none touched
  except as the defects above required.
- The callout blip is NOT removed. The live dispatch box is NOT
  removed or hidden. No drawable was removed on suspicion.
- The choreo Director, the beat tables, the archetype machines,
  the abandon rule, the 300 m rule, the build executor deadlines
  (2,000 ms per step / 20,000 ms overall), the release funnel, and
  the self-test are all untouched.
- No other file changed: `src/callouts.cpp` only (the incremental
  build recompiled 1 unit).

## Verification

- **Baseline:** clean build of the untouched tree reproduced
  `8aecd0ba` byte-for-byte (1,236,992 B, SHA-256 `8aecd0ba…`) before
  any edit; abort condition not triggered.
- **Candidate:** clean build 1,241,088 B, SHA-256
  `65070a5c12e159a959cfc2f257880d15702abc8b5c77617b0854b83dbb52fd67`,
  ModuleId `03da594b…`, fingerprint audit 5/5, signature audit
  PASS, post-checks PASS.
- **Clean == incremental byte-identical:** incremental build
  (1 unit recompiled: `callouts.cpp`) produced the same SHA-256
  `65070a5c…` and size.
- **Host suite:** 182 passed, 0 failed (nothing removed or
  weakened).
- **Self-test census:** 129, unchanged — no self-test code was
  touched (the `PHASE1 menu rows=4 FAIL` line in his selftest file
  is the known stale pin, not re-investigated).
- **Source ZIP verified:** `lspdnx-src-65070a5c.zip`, SHA-256
  `f2d385591f3a0b8f825d2093fbc154b52730ea18f03696cd92e3b6d179e26c3e`;
  the ZIP's `src/callouts.cpp` matches the tree byte-for-byte
  (SHA-256 `58f9d9b9…`).

## Hardware rows for StarkillerVv

Boot `lspdnx-65070a5c.nro` (verify SHA-256 `65070a5c…` before
booting — 1,241,088 B is a new size, no collision). One boot covers
all rows; send `stations.txt` + `callout-phase.txt` +
`heartbeat`/`watchdog`/`stall` after.

1. **Tier 4 Hostage:** manager-start Hostage Situation → drive to
   the scene → arrive. Expect: peds present on scene (the arrive
   line should read `alive=2/2` or `alive=3/3`, not `0/2`), and
   the getaway car parked on the street in front of the Binco, not
   inside it (a `callout veh re-park` line in `stations.txt` if it
   moved at arrival).
2. **Tier 4 Drug Transaction:** manager-start → arrive. Expect:
   both peds present (`alive=2/2`).
3. **Tier 3 Traffic Stop Backup 3:** manager-start → arrive.
   Expect: no crash, scene alive (`alive=2/2`), and the
   `callout-phase.txt` last line is the arrive latch **with the
   draw snapshot** (`draw blip=… spr=… box=…`).
4. **If it crashes again:** send the new Atmosphere log + a photo
   + `callout-phase.txt` (the snapshot on the last stamp names the
   live drawable set) + `stations.txt`. Do not re-boot an older
   candidate for comparison — the snapshot is the evidence.
5. **If a ped step still shows handle 0** in a built line, send
   `stations.txt`: the new `callout build timeout` /
   `callout create fail` line next to it names timeout vs
   create-0, which decides the next fix.
