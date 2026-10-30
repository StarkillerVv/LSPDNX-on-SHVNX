# LSPDNX — Traffic Manager (main menu page 10, the "Scene" page)

The scene builder: a 48-prop catalog placed into the world through a
modal placement editor, saved and loaded as numbered scenes, with
three traffic behaviour layers over the placed set — obstacle braking,
per-prop speed zones, and spike strips.

**Fix round (2026-10-18, his hardware list).** Five fixes on the
first build, all in this doc where they belong: the page is renamed
**Scene** (below); placement no longer throws a punch on A; the
camera is decoupled from the preview (seed-once, free camera, preview
moves only on the left stick); B out of placement returns to the
Scene page in the menu; and the catalog gains the **Spike Strip**,
which bursts the tyres of anything that crosses it.

**Reversing filter live (2026-10-20, Group F audit-fix build
`2322e4f5…` — A-01):** the obstacle scan's "not reversing
away" filter was silently dead since the TM build —
`ProbeTmNatives` probed GET_ENTITY_VELOCITY with a
truncated 15-digit hash (`0xc35fbd95659582c`), so
`g_tmn.velocity` never came up and the forward-velocity
check (skip vehicles whose forward component is < −1.0,
i.e. reversing away from the obstacle) never ran. The
probe literal is now the full registered hash
`0xc35fbd95659582c4`; the filter executes as designed.
Nothing else in the probe block changed (re-glanced —
all adjacent literals are full 16-digit hashes).

Design and numbers come from the prep package in the goal workspace
(`files/LSPDNX-TRAFFICMANAGER-PREP.md` +
`files/trafficmanager-prop-catalog.csv`), itself built from the
decompilations at `~/workspace/chilltrafficmanager-analysis/`.

**Licensing.** Behaviour and data are a clean-room reimplementation of
ChillTrafficManager v1.0.2 (BB) — all rights reserved, no code or text
copied; model names, numeric rules and feature shape are data/behaviour.
The speed-zone layer is TrafficBlock v1.4.1's mechanism (NightYield);
TrafficBlock's licence permits reuse with credit — **credit: NightYield
/ Traffic Block**, whose per-prop road-node speed zones this layer
follows.

**Menu home — supersession recorded.** The prep settled the Traffic
Manager as "its own independent context menu" per the 2026-10-18 menu
direction. StarkillerVv's word the same evening ("Add trafficmanagrr
page to main menu") supersedes that: the page lives in the **main menu**
(family 0) next to DLS, as page 10. It shipped with tab "Traffic",
title `LSPDNX - TRAFFIC`; his fix-round word ("Name should be other
than just traffic, maybe scene?") renamed it the same night: tab
**"Scene"**, title **`LSPDNX - SCENE`**, and the page footer's prefix
follows ("Scene: …"). LB+Up opens the main menu on DLS as before; RB
flips to Scene. The placement editor remains a modal in-world state,
as the prep specified. (The feed lines keep the subsystem's name —
"Traffic Manager: placed …" — and so does stations.txt's section;
the rename is the page's, per his words.) One side effect of the same edit: the tab-strip loop
bound was raised to match the page count, so page 9's (Character) tab
now also draws inside the duty family — the strip's own contract ("names
every page in the currently open menu") predates page 9; the bound had
simply never been updated.

## The page (14 rows, no dead rows)

| Row | Kind | Behaviour |
|---|---|---|
| Prop | slider | Cycles the **valid** catalog entries by display name (Left/Right). The footer names the selected prop's family and obstacle radius. |
| Place | A | Enters placement mode for the selected prop (menu closes). |
| Repeat | slider On/Off | Continuous placement: after each confirm, the next preview of the same prop starts immediately. Default **On** (the source default). |
| Ground Snap | slider On/Off | Preview follows the ground height every frame. Default **On**. Off: the preview keeps its seeded height instead of following the ground. (The fix round removed the right-stick height nudge that originally rode on this toggle — the right stick is the camera's now.) |
| Placed | readout | `<n> / 250`. |
| Delete Last | A | Removes the most recently placed prop (its speed zone goes first). |
| Clear Scene | A | Removes every placed prop (and cancels placement / an in-flight load). |
| Scene | slider | Slot 1–4, showing `(empty)` or `(<n> props)`. |
| Save Scene | A | Serializes the placed set into the selected slot (see format). |
| Load Scene | A | Clears the placed set and spawns the slot's records, incrementally. |
| Zones | slider On/Off | Per-prop speed zones (below). Off removes every live zone; on re-creates them for the placed obstacles. Default **On**. |
| Braking | slider On/Off | The obstacle-braking layer (below). Default **On**. |
| Close Road | A | The Automatic Roadblocks quick action, ported to the Scene side by PURSUIT-PREP §2b (below). Value reads Close / Closing / Reopen. |
| DUI Checkpoint | slider + A | The checkpoint operation (below). Left/Right picks the layout while closed (Great Ocean Hwy / Route 68 / Free placement); A opens the operation where the officer stands, A again closes it. Value reads the layout name while closed, then Setting up / Open / Detaining / Checking / DUI - arrest with running counts. |

Repeat, Ground Snap, Zones, Braking, the selected scene slot, the
selected catalog prop and the checkpoint layout persist in a journaled settings store
(tag `0x4C585036` "LXP6", files `lspdnx-tm-a.bin` / `lspdnx-tm-b.bin`),
in the same SavedSettings family as the other subsystems' stores.

## The catalog (48 props)

`src/tm_tables.h`, generated by `tools/gen_tm_tables.py` from the prep
CSV: display name, JOAAT model hash (recomputed and asserted against the
CSV at generation time), family, obstacle radius. Families: Cones 4,
Road Posts 9, Barriers 9, Road Signs 15, Work Lights 5, Scene
Equipment 6. Obstacle radii (m): Cones 0.45, Road Posts 0.60, Road
Signs 0.80, Barriers 1.50 (concrete barrier 2.50; work barriers
`prop_barrier_work04`/`work06` 2.00), everything else 0 (not an
obstacle).

**The casino barricade is not in the catalog** (StarkillerVv,
2026-10-18: "Forget about the casino barrier"). `ch_chint10_st_barricade001`
stays in the prep CSV as reference; the build skips it.

**The MP Traffic Cone is the 48th prop** (StarkillerVv, 2026-10-19:
"`prop_mp_cone_04` is in heist update and we have it installed!").
Model **`prop_mp_cone_04`** (JOAAT `0x05985d75` — the same hash the
Route 68 source scene itself stores), Cones family, radius 0.45 —
`prop_roadcone02a`'s treatment exactly, appended at the end of the
catalog so no existing index moves (saved scenes store model hashes,
and DUI template rows carry indices; both are append-safe, and the
append keeps them so). It works because the model is heist-update
content and his install carries that update; on an install without
it, validation drops and logs it like any unstreamable model. Its
arrival restores the Route 68 DUI template's cone field (below).

**The Spike Strip is the 47th prop** (his fix-round ask: "Add spike
strips to the prop list if not already there" — they were not). Model
**`p_stinger_03`** (JOAAT `0x4c107cfc`), Scene Equipment family,
appended to the CSV so the generator's JOAAT assertion covers it like
every other row. Radius 0 on purpose: a strip is not a braking
obstacle and carries no speed zone — its behaviour is the tyre-burst
pass (Traffic behaviour (c)). The name comes from the game's own prop
data; whether the port streams it is decided by the same validation
gate as every other prop (below) — if it does not, it is dropped and
logged, never a wedge.

**Validation (CTM's pattern, adapted).** On first use, every model is
checked with `IS_MODEL_VALID` + `IS_MODEL_IN_CDIMAGE`; a model the game
does not carry is dropped from the Prop cycle and its name logged
(stations.txt). Two honest notes:

- The prep also named `IS_MODEL_AN_OBJECT` as verified present. It is
  not: it exists in **neither** dev_ng's headers **nor** the SDK's
  `natives.h`. The operative second gate is therefore the
  placement-time staged load (below) — a model that passes the static
  check but still will not stream is dropped at placement, with the
  same stations.txt entry. No wedge either way.
- Validation runs against the live game, so the dropped list is only
  known from hardware (first stations.txt).

## Placement editor

Entered from the Place row. The menu closes; the preview is a real
object of the selected model, spawned collisionless at alpha 180
(ghost). Its position is seeded **once, at the open**, from the
**camera raycast** — a LOS probe
(`START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE`, map+object include)
from the gameplay camera to 30 m; if the probe finds nothing, the
preview starts 6 m in front of the player. (dev_ng has no async
`START_SHAPE_TEST_RAY` by that name — the prep's substitution.)

**Seed-once, free camera (fix round).** The first cut re-read the
camera constantly: Y re-aimed the preview to the camera target,
every Repeat spawn re-seeded from the camera, and the capture
disabled the look axes — which froze the camera outright. His model,
now the contract: the raycast seeds the preview only when placement
opens; after that **the right stick moves the camera and nothing
else** (the look axes are not in the capture set at all), and **the
preview moves only on the left stick**. The slide still reads the
camera rotation as its direction reference — the basis, never a
position source. The Y re-aim and the right-stick height nudge are
gone, not rebound. A Repeat preview starts where the last prop was
confirmed, so a line of props grows from the last placement, not
from wherever the camera has wandered.

Controls (placement has its own input capture; the game never sees
these while it is active):

| Input | Action |
|---|---|
| Left stick | Slide the preview over the ground plane, camera-relative, 6 m/s, clamped 30 m from the player (the Mark Position idiom, incl. its on-foot/in-vehicle axis merge). |
| Right stick | The camera — free. Moves the aim only; the preview never follows it. |
| LB / RB | Rotate heading in 5° steps (menu repeat discipline). |
| A | Confirm: the preview becomes a placed prop (alpha restored, collision on, ground-snapped when snap is on, hardened — see below). With Repeat on, the next preview starts at once, at the confirmed spot. With Repeat off, the session ends **back on the Scene page**. |
| B | Exit: preview deleted, **back to the Scene page** in the menu (the Place row selected) — his fix-round flow. Only the silent aborts (another menu opened, the player gone) still drop to the game. |

**No punch while placing (fix round).** The capture also disables
the melee action set for the whole placement session — the canonical
ids (140/141/142) and their legacy aliases (263/264), both groups,
§25's settled set. On this pad the accept button is the melee button
positionally, so an A press leaked through as a punch; the §25 combo
arm's discipline, widened to the editor. The Place row's own entry
press is covered by the menu capture, which already carries the
canonical melee set.

**No weapon wheel while placing (2026-10-19).** LB is a working
modifier in the editor (rotate), and holding it — or RB — opened
the game's weapon wheel over the preview (his reports 22:25 /
22:26). The wheel's open action is its own control,
INPUT_SELECT_WEAPON (37): both bumpers' holds surface through it
on this pad, and the capture already disabled the frontend
bumper ids (205/206) without stopping it — which is what
convicts 37. `CaptureWeaponWheelControls()` now disables the
wheel family (37 + the wheel-internal axes/cycle 12–15) in
groups 0+2 from both placement captures (`TmPlaceCapture` and
Mark Position's `StopPlaceCapture`, the same defect class).
Placement-scoped only: the disable exists solely on frames a
placement capture runs, so the wheel is vanilla everywhere
else. Placement's own reads never touch the family — rotation
reads 205/206 through the disabled-aware CtrlJust/CtrlDown
path, which the capture already disables today with rotation
proven on hardware — so placement input is unchanged.

**No RB/LB actions while placing either (2026-10-20, G-13
second round).** The wheel fix held, but RB still registered
in-game while placing (his report 02:02): RB's on-foot
gameplay action INPUT_COVER (44) was in neither placement
set — TM had RB's frontend id (206) and Stop had neither
frontend id, and cover is a separate action the game reads
on foot. Both placement captures now disable the bumpers'
full alias blocks in groups 0+2, mirroring the menu
capture's hardware-proven resolution: RB 206 / 44 / 69
(drive-by fire) / 76 (handbrake) / 90 / 153, LB 205 / 37 /
58 (grenade throw, its tap alias — the same hole) / 68
(drive-by aim) / 89 / 152. Placement-scoped exactly like
the wheel family; rotation still reads 205/206 through the
disabled-aware path, and no added id is a placement read,
so the editor's input is unchanged — and outside placement
both bumpers are vanilla.

A and B **arm only after the opening press has been seen released** —
the menu's Place-row A can never confirm or cancel on its first frame.
Placement aborts silently (preview deleted, nothing recorded) if the
menu opens, the vehicle-selection scene activates, or the player goes
away. A standing help line shows the controls while placing.

Model loading is staged (the garage discipline): `REQUEST_MODEL` with a
5 s deadline, never a blocking wait. A model that fails to load is
dropped from the catalog and logged — CTM's "failed to load gets
dropped, never a wedge".

Placed props are hardened the TrafficBlock way: mission entity (the
game's cleanup leaves them), frozen, invincible,
`SET_DISABLE_BREAKING` + `SET_DISABLE_FRAG_DAMAGE`. The placed set is a
fixed array, **cap 250** (CTM's validation number; the prep flags the
Switch streaming budget may argue for lower — a number change, not a
redesign, if hardware says so). Bookkeeping survives menu closes and
traffic-stop activity; nothing in the stop paths touches it.

## Scenes

Four numbered slots (no keyboard API on this stack — the prep's open
item, settled as numbered slots). Absolute coordinates, as placed (CTM
scenes are absolute; nothing is rebased to the player).

Binary format: 16-byte header `{ u32 magic "LXTM", u32 seq, u32 count,
u32 crc32 }` + records of 28 B `{ u32 model; f32 x, y, z; f32 pitch,
roll, yaw }`. A full 250-prop scene is 7,016 B — far inside the 64 KiB
`scriptSaveFile` cap. (The prep's ~13.5 KB worst case includes custom
paths, a seam this pass.)

Each slot is an **A/B journal pair** (`tm-scene<slot>-a.bin` /
`-b.bin`), in the other stores' spirit: a save writes the file that
does **not** hold the newest valid record, with the sequence bumped; a
load takes the newest record that parses (magic + count ≤ 250 + CRC32
over the record bytes), falling back to the other file if the newest
was damaged. Slot state (empty / prop count) is discovered at boot by
reading both files.

Loading is incremental: the current set is cleared, then records spawn
a few natives per tick with the same staged-load discipline as
placement; a record whose model will not stream is skipped and counted
in the completion feed line ("scene loaded - k placed, m skipped").
Records whose model is not in our catalog still spawn (a scene is
data); they register with no catalog entry, so they are never obstacles
and carry no zone.

## Traffic behaviour

### (a) Obstacle braking (CTM's TrafficControl)

Every **175 ms**, when Braking is on: placed obstacle props within
120 m of the player (cap 128) are tested against world vehicles
(`GET_ALL_VEHICLES`, within 140 m; cap 96 walked, **16 interventions
per scan**). A vehicle is eligible when it is ambient traffic: alive, a
human NPC driver, not the player's vehicle, not a mission entity, not
fleeing or in combat. (CTM also excludes path-managed vehicles; custom
paths are a seam this pass, so no vehicle is path-managed yet.)

For each eligible vehicle, the nearest obstacle inside its forward
corridor — half-width 1.15 m + the prop's radius, ±2.5 m vertical,
from 0.75 m behind the bumper to the awareness distance
`min(55, max(12, 10 + speed×1.6))` m — inside the braking distance
`min(30, max(5, 4 + speed×1.05))` m, and not reversing away, earns:

- driving style **183** re-asserted on the driver (at most 1×/s per
  vehicle), and
- `TASK_VEHICLE_TEMP_ACTION` — maneuver **1 for 1,200 ms** at ≤1.25 m/s,
  else **24 for 900 ms** (at most 1 per 650 ms per vehicle; per-vehicle
  state table 64 entries, 5 s staleness eviction).

This is a bounded nudge: traffic brakes and creeps around the scene.
The speed zones are what hold it stopped. Zero cost when no obstacle
props are placed (the scan exits before enumerating vehicles).

### (b) Per-prop speed zones (TrafficBlock's layer)

**Provenance — why these ship, not seam.** The prep marked the zones
probe-first because `ADD_ROAD_NODE_SPEED_ZONE`'s behaviour on this port
was unproven. The build settles it from data: the native is declared in
dev_ng (`commands_vehicle.sch`) with full semantics **and is called by
Rockstar's own shipped single-player scripts for this title** —
`Towing.sc` puts radius/speed-0 zones around broken-down cars (and
removes them after), `taxi_support_lib.sch` slows traffic near a scene,
plus `Tonya3.sc`, the hijack lib and the freemode race creator. That is
TrafficBlock's exact mechanism, proven in the game's own SP code. It
ships on that evidence, flagged first-use below.

Per placed obstacle prop, at placement (and when the Zones toggle turns
on): `ADD_ROAD_NODE_SPEED_ZONE(center, radius, 0.0, false)` —
**radius 5 m for the Barriers family, 2 m for every other obstacle
family, speed 0**. (TrafficBlock defines exactly two radii — 5 m
barriers, 2 m cones; Road Posts and Signs define no value in either
source, so they take the cone value — a documented interpolation, not a
found number.) Removing a prop removes its zone (the index is stored
per placed record); Clear and Delete Last unwind zones before objects.
The toggle off removes every live zone without touching the props.

Honest limit, from the native's own documentation: a road-node speed
zone "only affects cars running `TASK_VEHICLE_CRUISE`" — ambient
cruising traffic. A tasked driver (a mission vehicle, a fleeing
suspect) is not held by a zone; the braking layer's temp actions are
the part that touches tasked-adjacent traffic, and both layers exclude
mission entities by design.

### (c) Spike strips (fix round)

A placed Spike Strip gets **no braking and no zone** (radius 0 — see
the catalog). Instead, on the same 175 ms scan cadence (its own pass,
not gated on the Braking toggle), any vehicle whose centre crosses
the strip's footprint — the ~3.7 m segment along the strip's heading,
±2.4 m along and ±1.2 m across, ±1.5 m vertical — while moving
(> 1 m/s; parked on a strip is not crossing it) gets its **four road
wheels burst**: `SET_VEHICLE_TYRE_BURST(veh, wheel, true, 1000.0)`
for wheel ids 0/1 (front) and 4/5 (rear), dev_ng's `SC_WHEEL_LIST`
car set (commands_vehicle.sch:1326; InstantBurst = VFX + straight to
rims). A wheel already burst is skipped via `IS_VEHICLE_TYRE_BURST`
(:1321). **Once per vehicle per strip**: a 32-entry (vehicle, strip
object) pair table remembers each burst (the stalest pair yields when
full; pairs leave when either entity despawns), so a car sitting on
a strip is not re-burst every scan. **No eligibility filter** — this
is the deliberate difference from the braking layer: mission and
fleeing vehicles burst (a strip that spares the suspect is
furniture), and so does **the player's own car** — he can spike
himself, documented, not a defect. Without the tyre native the strip
is an inert prop.

## Close Road (PURSUIT-PREP §2b's TM port)

AR's quick action, on the Scene side as §2b directs — it is
not a pursuit feature. One tap on the row: the closest vehicle
node ahead of the player (probed 25 m out along his heading;
refused with a feed line beyond **60 m** or when no node
resolves) becomes the closure point, and a line of four
**Police Barricades** (`prop_barrier_work05`, the catalog's own
entry) is placed across the road there — laterals −4.5…+4.5 m
in the node's frame, heading across the road, ground-snapped
and hardened like any placement, staged-loaded with the usual
5 s deadline (a model that won't stream leaves the road open,
with a feed line). Each barricade carries its own per-prop
speed zone through the ordinary registration — the Barriers
family's 5 m zone **is** the closure's slow zone, and it rides
the Zones toggle like every placed prop.

The props are deliberately **not owner-flagged**: they are
the player's scene props — they save into scenes, Delete Last
and Clear Scene treat them like any placement. The page keeps
a handle list only so a **second tap reopens** the road (the
line is deleted by handle; the row's value reads Reopen while
closed). A 500 ms reconcile forgets the closure if the player
removed the line by hand. First-use watch: the barricade
model's long axis at the +90° heading (the block cars'
convention) — if it reads along-road instead, the line still
stands, just thinner per prop.

## DUI Checkpoint (DUI-CHECKPOINT-PREP, built 2026-10-19)

The DuiCheckpoint loop as a Scene-page operation — no menu of
its own (his decision): the row above starts and closes it,
runtime control is two contextual prompts at the inspection
point (Detain / Release), and the driver check is the traffic
stop's own interaction. Everything below assembles from shipped
systems; the checkpoint layer only aims them.

**Layouts are templates.** `tools/gen_dui_tables.py` extracts
the prop arrangement from the two mined scenes into
`src/dui_tables.h`: per template, an anchor (the kept props'
centroid — for a layout with a stop line, the stop line's own
centroid, so the frame the layout was authored in cannot move
when the kept set grows), a scene heading (the prop line's PCA
major axis in GTA heading convention, sign chosen so the source
scene's own traffic sits at +across), and each kept prop as
frame-local centimetres + a heading offset. Extraction results:

| Template | Source | Kept | Dropped props | Dressing skipped |
|---|---|---|---|---|
| Great Ocean Hwy | DUI.Project (Menyoo), 74 placements | **25** × `prop_roadcone02a` (catalog 0) | 14 × `prop_warninglight_01` (not in catalog) | 19 peds, 16 vehicles |
| Route 68 | DUI_Checkpoint_MapEditor.xml, 65 objects | **37**: 3 × `prop_mp_barrier_02b` (catalog "Freestanding Barricade") + 34 × `prop_mp_cone_04` (catalog "MP Traffic Cone") | 5: 2 × `prop_trafficdiv_01`, 2 × `prop_consign_02a`, 1 unidentified | 7 peds, 16 vehicles |
| Free placement | — | 0 (the zone + point are the layout) | — | — |

(The prep's source summary said 78 entities / 130 props; the
files themselves hold 74 placements / 65 objects — the counts
above are the files'.) The generator self-verifies the round
trip (local → world on the source frame reproduces every kept
prop within 7 mm); the binary self-test re-verifies it from the
emitted integers. The cone field joined the kept set on
2026-10-19 when `prop_mp_cone_04` entered the catalog (above);
Route 68's frame did not move — its anchor (1173.20, 1817.09,
73.65), heading (136.0°) and inspection constant (−7.6 m) are
the shipped values, because the generator anchors that
template on its stop line and measures the inspection point
from the barriers, not from the whole kept set.

The inspection point is a design constant per template, in the
traffic lane 3.6 m across from the prop line: Great Ocean at
the cone line's midpoint (along +4.74 m), Route 68 just before
the barrier stop line (along −7.6 m), Free 6 m ahead of the
officer.

**Fix round (2026-10-19, evening — his Great Ocean session).**
Two corrections, full record in docs/DUI-CHECKPOINT-PREP.md.
(1) *Orientation*: the Menyoo author's cone line is a stop line
built **across** the highway — its PCA axis (133.4°) sits ~84°
off the scene's own traffic axis (a coherent 12-vehicle stream
at 46.8°) — so the shipped Great Ocean template is the authored
arrangement **rotated rigidly about its anchor by −83.5°** onto
the road's bearing (scene heading **49.9°**; frame locals,
counts and the inspection constant unchanged). Route 68 was
checked for the same class and stands as authored — its kept
axes agree and its vehicle yaws carry no coherent stream to
convict another bearing. (2) *Single instance*: a press during
the staged deploy used to **cancel** it (spam toggled
start/cancel/start, each restart re-anchoring the frame), and
an adopted operation was closed by the cleared-scene reconcile
on its first beat (the reconcile counts deployed handles; an
adoption has none — its props are fixtures). Presses during
deployment are now inert, and the reconcile skips adopted
operations; every close still funnels through the one
`ChkClose`.

**Opening.** A on the row (on duty, on foot; refused during a
stop / callout / pursuit / fleet test, or when the placed set
can't hold the template) anchors the frame at the officer's
position + heading — he stands where the checkpoint goes,
facing along the traffic. The one exception is a preset opened
at its own home: that **adopts the standing setup** (below)
instead of deploying a temporary copy. Template models staged-load on the
Close Road discipline (5 s deadline); props then place
atomically: frame math, per-prop ground snap, hardened,
registered under a third owner flag (`chkpt` on `TmPlaced`) —
scene saves skip them, and unlike Close Road's line they are
the operation's, not the player's scene props. A model that
won't stream drops its props + counts them in the open feed
line; a template that places zero props aborts the operation.
Opening completes with the funnel: one dedicated speed zone
over the inspection point (radius 14 m, speed 2.0 — a creep,
not a stop) on top of the template props' own per-prop zones
and obstacle braking, so traffic slows, queues and threads the
checkpoint lane.

**Detain.** With the operation open and idle, a candidate scan
(the TM vehicle-pool walk, on the 500 ms supervision only —
never per frame) keeps the nearest valid car within 16 m of the
point: the driver terms mirror `StopCandidate`'s exactly
(seated living human driver, the persona opt-out read
lookup-only, siren-audio emergency vehicles excluded), plus
not a mission entity, not the officer's car, driver not in
custody, and the car roughly aligned with the frame (±65°,
either direction). When a candidate exists and the officer
stands within 6 m of the point, the prompt
`~INPUT_FRONTEND_LEFT~ Detain vehicle` shows (DoorLock's
D-pad Right toggle still yields at the point via
`ChkPromptHolds`, the section 17 pattern — the term is
retained from the prompts' Right era) and D-pad Left detains:
**`StopBegin(veh, driver, officerVeh,
"checkpoint")`, then the stop's marker is set to the inspection
point and `StopEnterParking(kParkMarker)` sends it there** —
the §22 marker drive under the shipped phase-1 supervision
(stillness arrival inside 3.0 m, one no-progress re-task, 25 s
hard-stop settle). The stop's officer-vehicle slot takes the
officer's own car when he has one and the detained car itself
when he does not: the armed siren-off cancel samples that slot,
so a checkpoint stop can never be cancelled by the cruiser's
siren state — it ends by release, by the check's outcomes, or
by the stop's own supervision (abandon at 45 m included).

**At the point.** Arrival runs `StopCountStopped` +
`StopScenarioRoll` inside the stop, untouched: a car flee (7%)
ends the stop into `PursuitStartFromStop` — **the pursuit latch
is the stop's own, nothing checkpoint-specific was added** —
and a foot flee (3%) likewise; the checkpoint's supervision
counts both as fled. A complying arrival is seeded *before any
test can run*: `impairRolled` is pre-set with the checkpoint
incidence — **15% day / 25% night (20:00–06:00)** via
`GET_CLOCK_HOURS`, split 70% alcohol / 20% drugs / 10% both,
the alcohol half split evenly between §18's own BAC bands
(8–15 / 3–7). One truth in the stop's own fields, so the §18
cores, the §19 DUI offences and the verdict all read it
unchanged; ordinary stops keep the §18 roll. The check itself
is the shipped walk-up: D-pad Right at the window → the Traffic
Stop menu (Request ID → CompuLite record, Breathalyzer, Drug
Swab), with the Vehicle menu on the §20 combo for search/tow.
When both tests are in, the checkpoint reads the verdict off
the stop's own flags — DUI = a breath result in the
over-the-limit band (BAC ≥ 8) or a positive swab — and posts
it. (The prep's "PR fallibility applies" is **not true of the
shipped cores**: fallibility is a PR-OVERHAUL-PATCH revision
note, not built; the checkpoint adds none, deliberately — a
reported-vs-truth split belongs to that revision.)

**Outcomes.** Clean → the Release prompt (D-pad Left since
2026-10-19, offered
away from the window where the walk-up owns the press, or the
menu's Let Go anywhere) ends the stop `kStopLetGo` and §24
drives the seated driver away to rejoin traffic. DUI → the
officer orders the driver out and claims him through Ped →
Custody, the shipped path; **the moment the claim lands, the
checkpoint itself calls `StopServiceRequest(1)`** — the §20 tow
takes the car and ends the stop `kStopTowed`. A DUI verdict the
officer releases anyway counts as neither (his call, logged as
such by omission). Every outcome writes the ordinary records:
the stop journal + `TimesStopped`, the test events, the custody
booking, the pursuit journal on a flee — Records coverage is
inherited, not duplicated. Session counts (detained / released
/ DUI / fled) ride the Scene row's value and footer, and the TM
section of stations.txt.

**Closing — total cleanup.** A on the row, going off duty, or a
Clear Scene that removes the whole layout (reconciled on the
supervision) all run the same close: a live detained stop ends
first (Let Go on a manual close, Duty on a duty drop), the
funnel zone is removed, and every deployed prop is deleted by
handle through the registry — closing mid-detain and mid-check
included; props the player already deleted by hand are simply
missed by the matcher. Partial prop loss (Delete Last eating
into the line) does not close the operation: the props are
scenery, the zone and the point are the operation. The live
blip (below) is removed inside the same close, so every close
path takes it down; an adopted operation closes the same way
except its props — fixtures — stay standing.

**Standing setups + blips (2026-10-19).** The two presets are
physically set up at their authored anchors for the whole
session — they are world fixtures, not deployments. Their
props ride the placed set under the `chkpt` owner flag plus a
standing-home mark (`TmPlaced.home` = the template index), so
scene saves skip them as before, the placed count (and every
room check that reads it) accounts for their 62 props, and
**Clear Scene cannot eat them** — `TmClearSet` skips
home-marked entries outright (the other owner flags keep their
shipped reconcile-after behaviour; the fixtures are the one
class Clear never touches). Blips exist from boot — a keeper
on the station keeper's 2 s cadence, gated on the same
MP-entered step, creates and re-asserts them — while the props
materialize when the officer first comes within **300 m** of a
home (the sheriff-station proximity pattern: objects created
cross-map at boot would not stream) and the keeper re-places
any standing prop that vanishes, from the template tables, on
the same pass; the tables are the record, so a lost registry
entry heals too. Operation gates are unchanged — duty governs
the *operation*; the fixtures stand off duty like the station
blips do.

Each home is marked by a blip labelled **"DUI Checkpoint"** at
its template anchor (Great Ocean −1723.91, 36.29; Route 68
1173.20, 1817.09 — read from `dui_tables.h` at run time, so
the marker cannot drift from the layout). Sprite **60** (the
police-station badge — checked against the port's own
BLIP_SPRITE data in dev_ng: no checkpoint-flavoured sprite
exists in it) in **yellow (BLIP_COLOUR 5)** where the stations
wear blue, display both, and **short-range TRUE** — they
follow the stations' rule (the full-map exception they shipped
with was retired 2026-10-19 at StarkillerVv's report:
checkpoint blips visible from anywhere on the map are noise;
the one shared creation, `ChkMakeBlip`, sets it, so the
keeper's recreations agree and the temporary live blip is
short-range too). While a checkpoint
is open, a temporary or Free deployment carries its own
**flashing** blip (same badge/colour) at the inspection point,
removed by `ChkClose` on every close path and re-asserted by
the supervision if the game wipes it; an **adopted** operation
instead flashes its home blip for the duration and stops at
close. Opening a preset within **60 m** of its home anchor
adopts the standing setup — no double-deploy: the operation
runs on the authored frame, the funnel zone and Detain spin up
on the fixture props, and closing returns them to dormant.
Opening the same preset anywhere else deploys a temporary
copy at the officer exactly as before (deleted on close; the
home setup is untouched), and Free placement is unchanged.

First-use watches: the funnel zone's effect on TASK_VEHICLE
cruise traffic at speed 2.0 (the per-prop zones are speed 0;
2.0 is this build's choice for a rolling queue); the candidate
scan's heading filter on curved approaches; the marker drive's
arrival on a point that sits in a live lane (the 25 s hard-stop
settle is the honest fallback); flee attribution when a pursuit
is already active from another source at the moment a detained
car's stop ends (the gates make this near-impossible, not
impossible).

## First-use / probe items (hardware will confirm or kill)

1. **TEMP_ACTION 1 / 24 semantics** (prep risk #3): the maneuver ids
   come from RAGE enums; on this build they are expected to brake/hold,
   but hardware must confirm they do not e.g. reverse. If they misbehave,
   the braking layer turns off with one row (Braking → Off) and the
   zones still hold cruising traffic.
2. **Zones on this port**: evidence is shipped-SP-script usage (above),
   not a live run. Watch whether cruising traffic actually stops at a
   coned-off lane; the zone indices and counts are in stations.txt.
3. **GET_ALL_VEHICLES buffer ABI**: the SDK wrapper takes the plain
   pointer; the shipped scripts use the script-array size-prefix
   layout (`word[0] = capacity`, handles from `word[1]`, return =
   count). The implementation follows the shipped layout and validates
   defensively (count clamped to capacity, every handle existence-
   checked before use) — but the port's exact behaviour is first-use.
4. **Catalog validation counts**: which of the 48 models pass
   `IS_MODEL_VALID` + `IS_MODEL_IN_CDIMAGE` on the port is unknown until
   the first stations.txt (`PHASE5 traffic catalog=48 valid=<n>` in
   selftest.txt; dropped names in stations.txt). The Spike Strip's
   `p_stinger_03` is one of the unknowns by the same rule.
5. **Tyre-burst semantics**: `SET_VEHICLE_TYRE_BURST` is dev_ng-verified
   (signature + hashes) but first-use on this port; hardware confirms
   the burst reads as a strip hit (VFX + rims), and that a vehicle
   with burst-proof tyres (the game's `SET_VEHICLE_TYRES_CAN_BURST`
   flag) simply does not burst — that flag is the game's own, left
   alone.
5. Camera natives, LOS-probe placement and object hardening are the
   same already-proven shapes as DoorLock / the garage scene / placed
   mission entities elsewhere in this codebase — listed for
   completeness, not as open risks.

## Self-test / logs

Stage 3 gains three counted checks (the PHASE4 pattern): catalog
integrity (48 rows, all named with nonzero models, family counts
4/9/9/15/5/6, every radius in {0, 45, 60, 80, 150, 200, 250} cm), the
scene roundtrip (two synthetic records serialize → parse field-exact,
a corrupted payload fails CRC, the journal pick prefers the newer valid
file — pure buffer work, no files touched), and the caps
(250 placed / 4 slots). Report lines:

```
PHASE5 traffic catalog=48 valid=<n> OK|FAIL
PHASE5 traffic scene roundtrip OK|FAIL slots=4 cap=250
PHASE5 dui templates props=62 dropped=19 OK|FAIL
PHASE5 dui anchor OK|FAIL incidence OK|FAIL cleanup OK|FAIL homes OK|FAIL
```

The DUI lines are the checkpoint's counted checks: the template
tables' totals (62 kept props / 19 dropped across the two source
scenes) with per-template invariants (catalog indices valid,
inspection-point constants, dressing counts), the re-anchor round
trip on each template's own source frame plus the extracted spans
(the Great Ocean line spans ~57 m within a cone's width of its
axis; Route 68 is 37 props in two catalog entries — the 3-barrier
stop line plus the 34-cone field), the
incidence function walked over all 24 hours, a cleanup
dry-run of the close path's registry matcher over a scratch
registry (25 deployed handles interleaved with foreign ones must
all be found; a foreign handle must not), and the standing
setups' data check (the two homes field 62 props together, each
home-blip position reads back as its template's anchor, and the
adoption test resolves each home at its anchor and nothing a
kilometre away).

stations.txt gains a Traffic Manager section: catalog valid/dropped,
placed count, live zones (+ toggles), and per-slot scene counts.
The checkpoint publishes its state and session counts into the
same section (`checkpoint: open layout=… detained … released …
dui … fled …`).

## Seams (not built this pass — no rows for them)

- **Custom paths** (the prep's TM-4): a collector that records driven
  paths and replays them to ambient drivers (≤8 paths, ≤64 waypoints,
  the prep's distance validation). The braking layer's eligibility
  already carries the "not path-managed" exclusion point where a
  path driver would be skipped.
- **Siren Traffic Stop auto-zone** (TrafficBlock layer (c)): while a
  stop runs — officer parked diagonally (≥30°) or at a junction, siren
  on, driver exited — a temporary zone (9/8/5 m by road class) slows
  traffic past the stop. Lands with the traffic-stop work, not here.

---

**2026-10-20 (AUDIT-I F2, campaign item 15):** TM placement now stands
down the lighting classifiers. While `g_tm.placing` is active, the DLS
D-pad Left classifier and the headlight D-pad Right handler carry a
placement term in their gates (via `PlacementActive()` =
`g_place.active || g_tm.placing`) — no stage cycle, mute hold or
headlight tap/hold fires under the editor, including from the driver's
seat (the Scene page opens in a car; `TmPlaceStart` has no on-foot
gate). The gate term is the load-bearing half because both classifiers
sample disabled-aware; `TmPlaceCapture` additionally disables
189/190/74 (groups 0+2) so the presses never reach the game either.
The editor's own controls (LB/RB rotate, A/B, stick) are unchanged —
it reads none of the three ids.
