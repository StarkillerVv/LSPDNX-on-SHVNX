# BACKUP.md — Backup subsystem (as built)

Builds on the Callouts build (593,920 B, `7e3cfcd2…`). Spec:
`docs/BACKUP-PREP.md` (incl. the §0 paged-menu amendment) as
amended by `docs/PR-OVERHAUL-PATCH.md` §B1–B8 — where they
differ, the patch + §0 win. Self-test lines: **PHASE10** ×5.
Settings store: **LXP11** (`backup-a.bin` / `backup-b.bin`,
tag `0x4C585042` "LXPB"): auto-dispatch + hardcore toggles,
plus the auto-panic settings bit-packed in w[2] under the
w[3] "AUPN" sentinel (pre-auto-panic records unpack to the
INI defaults).

## The menu — independent, LB + D-pad Right

Not a main-menu page. **LB + D-pad Right opens it, on duty
only**, landing on Assist. The press is read four-variant (both
groups, normal + disabled — the §21.8 lesson: the on-foot
D-pad edge does not reliably report on group 2 alone). While
LB is held, the plain D-pad Right contexts stand down:

- `StopPadJust` returns false for Right with LB down — covers
  the duty point, garage scene, walk-up / ped openers, the
  §20 combo arm, and the custody prompts + tackle.
- DoorLock's toggle read gained the same `!CtrlDown(LB)` term.
  (The §21.5 "group-2-only" premise is stale — item 16,
  2026-10-20: the toggle reads `CtrlJust` on action 190, and
  the G-11 widening already reads groups 0+2 for 189/190, so
  no DoorLock-specific fix is outstanding; only the
  logged-toggle retest remains.)
- The Callout scene-page opener gained the same term.
- `HeadlightTick`'s press read gained the same term, so the
  combo never blinks the headlights in a car (id 74 stands
  down while LB is down).

B closes; LB+Up closes (the universal menu rule). LB/RB cycle
the family's five pages. The menu closes outright if duty
drops under it. Family 7, pages 17–21 (pages 2 and 7 stay
retired):

| Page | Tab | Rows |
|---|---|---|
| 17 | Assist | Patrol Code 2 · Patrol Code 3 · State unit · K9 unit/Search · Partner · status |
| 18 | Pursuit | Pursuit unit · Spike strip · Roadblock · Air support · PIT status · Hardcore joins · status |
| 19 | Tactical | SWAT · Felony stop · Panic · Group · Auto-panic · Auto pkg: Patrol · Auto pkg: SWAT · Auto pkg: NOOSE · status |
| 20 | Services | EMS · Fire · Coroner · status |
| 21 | Units | per-unit rows (A = dismiss) · Dismiss all · Auto-dispatch · status |

Doctrine (§0): the page sets the urgency — Code is a row
choice only on Assist; Pursuit/Tactical roll Code 3; Services
arrive quiet. The status row on every page reads
"N on scene, M en route".

**K9 row doubles as the search action**: with a dog on scene
its value reads "Search" and A runs the search (below);
otherwise A requests the unit.

## The matrix — v2 with capability flags

`tools/gen_backup_tables.py` → `src/backup_tables.h`, from
the decompiled `backup.xml` + `regions.xml` and PR's
`DefaultRegions.xml` + `SpecialUnits.xml`:

- **11 unit types**: the foundation 8 (LocalPatrol,
  StatePatrol, LocalSWAT, NooseSWAT, LocalAir, NooseAir,
  Ambulance, Firetruck) + K9 (PR LocalK9Patrol data, agency
  from the LocalPatrol row) + Bike (PR SpecialUnits "Police
  Bike", agency from the StatePatrol row) + Coroner (PR
  Coroner divisions, agency from the LocalPatrol row).
- **Agency matrix** = backup.xml verbatim. backup.xml has no
  MountChiliad cell for StatePatrol / LocalSWAT / NooseSWAT /
  air / services: a missing cell resolves to the region's
  LocalPatrol agency (sapr) at generation time. NY + Cayo
  columns are data-exact but unreachable on this map.
- **Matrix v2 (B4)**: per (type, region) — spawn distance
  (150 / 200 / 250 as PR writes them; the air types' table
  distances are never used — air spawn is a fixed 300 m
  at +120 m, see Air support), a weighted vehicle
  pool (division chance × vehicle chance) with **pax_chance**
  per vehicle (a unit may arrive with a second officer), and
  a weighted ped pool. PR has no MountChiliad region; its
  division data falls back to BlaineCounty.
- **Capability flags (B3)**, bit0 pursuit / bit1 felony_stop /
  bit2 code_2: Patrol, State, K9, Bike = all three (Bike is
  PR's explicit entry); SWAT + NOOSE = pursuit + felony;
  air = pursuit only; services = none (services never join
  pursuits, by construction of the join pick).
- **Roadblock flag (PURSUIT-PREP §2b, added with the §2b
  build)**: mask 8 on LocalPatrol / StatePatrol / K9 only —
  the patrol-family car units a roadblock deployment may
  field. The flags array is now {15, 15, 3, 3, 15, 7, 1, 1,
  0, 0, 0} (generator regenerated; the rest of the table is
  byte-identical). Roadblock units are requested through
  `BackupRequestRoadblockUnit` — the shared request impl with
  the anchor at the block spot, a custom across-the-road park
  point, and the unit's `roadblock` flag set; on deploy the
  crew squares the car across the road and kills the engine
  (see PURSUIT.md §2b).
- **Zone → region**: the generated 96-zone table from
  regions.xml, overlap priority Cayo > NY > Chiliad > Blaine
  > County > City; an unknown zone resolves to the city.
  (2026-10-20, audit D-F01: regions.xml lists `MTCHIL` /
  `PALFOR` under Blaine and `MTChil` / `PalFor` under
  MountChiliad, and the runtime lookup is case-insensitive
  first-match — the generator now emits the priority
  winner's row first within a case-variant collision
  group, so both zone ids resolve Chiliad (SAPR); the
  all-caps Blaine rows remain in the table, shadowed.
  `BackupPickSelfTest` pins `MTChil` / `PalFor` → Chiliad.)

**How a unit is composed** (at request): region from the
player's zone → agency from the matrix → vehicle = PR pool
weighted pick **intersected with the agency's loadout fleet**
(so patrol-family cars are always DLS fleet models);
services + air take the PR pool as written (an ambulance is
not a fleet car); fallback = the agency's first loadout
fleet, equal weights, pax 25. Officer = PR ped pool weighted
pick intersected with the agency's loadout peds; fallback =
loadout 0's peds. Officers are armed from the agency
loadout's inventory (the FinishDutyOn application), plus
PR's long-gun roll for patrol types (50%: carbine 67 /
shotgun 33, per the divisions' LongGuns). Officers wear the
COP relationship group.

## AI lights — the honest reconciliation

The DLS engine's writes are **global per carcols setting
id** and its instance binds to the player's vehicle, so
per-vehicle DLS choreography for AI cars does not exist on
the proven contract. Code 3 units therefore run the **stock
siren show through natives** — `SET_VEHICLE_SIREN` +
unmuted at drive-in, off at park / dismiss — which is the
model's own carcols sequencer: the same data DLS
choreographs for the player. This is also exactly what the
original `backup.sc` shipped. Code 2 units run
the same show with the sound muted — lights on, sound off,
the Ultimate Backup model (BACKUP MECHANICS #12) — and
services, requested at Code 1, still run dark. **First-use watch**: an AI car's stock
sequencer under the DLS engine's standing writes to that
setting id (13 = police/sheriff, …) shows the DLS pattern,
not the vanilla one — expected, and arguably desirable; the
siren SOUND is native-driven either way.

## The unit pipeline

request → **staged load** (models polled at the 250 ms
supervision cadence — never a blocking wait; 6 s deadline →
"unavailable" stand-down) → spawn at a road node at the
matrix distance grown by 50 m per other active ground
unit, capped at 300 m (bearings behind the anchor first, the
order rotated by the number of other active units, a
node a live unit already spawned on is skipped, and a node
the unit would be visible at from the player's camera is
skipped — if every node is visible the first is used
anyway, the spawn is guaranteed; fallback
= offset point + ground-Z, the service pattern) → **drive
in**: Code 3 = 30 m/s assertive + siren; Code 2 = 20 m/s
cautious, lights on with the sound muted; Code 1 = 13 m/s cautious, dark; every
drive-in eases off on arrival — capped at 20 m/s inside
30 m of the park point and 12 m/s inside 9 m (EMS units
keep their own banding) → park at a
slot offset from the anchor (the player's position + heading
at request), node-resolved — with an occupancy step-back
(#11): a point another live unit already holds (its assigned
park point or its vehicle), or any vehicle within 2.5 m,
steps the unit one full slot further back along the anchor
frame, never sideways, up to three step-backs, the last
candidate accepted regardless; EMS-scene units (the
incident's ambulance, firetruck and coroner) skip the slot
table entirely and queue behind their incident anchor on
one line — 1.0 m left, first unit a half-length + 1.5 m
behind the anchor point, each further unit a length +
1.5 m behind the previous, under the same step-back →
**deploy**: siren off, crew
exits, guard points taken (halfway car→anchor, spread by
slot parity — ±3.0 m: slots 0/2 to one side, 1/3 to the
other) with `TASK_GUARD_CURRENT_POSITION` + a defensive area —
the engine's assist behaviour (COP group) — plus this
section's two targeted rules, checked per unit every 2 s:

- a callout scene ped **in combat with the player** →
  officers `TASK_COMBAT_PED` him;
- a **custody ped fleeing** within 25 m → officers run him
  down on foot (the arrest stays the player's).

→ **dismiss**: crew re-boards (enter task, 5 s warp
fallback — the custody place pattern), drive-wander off,
released to the game at 130 m (air: 250 m; EMS units:
200 m) or 90 s — a hospital run is exempt from both limits
until it arrives (Better EMS, below). Drive-in
failure: one re-task, then settle-in-place inside 30 m, else
stand-down + dismiss. Crew all dead → the unit retires and
releases. Vehicle destroyed on scene → the crew carries on
on foot; the wreck is forgotten. **Caps: 4 ground + 1 air**
(the air slot is separate — a full ground cap never blocks
air, and vice versa). Off-duty or player death tears the
whole registry down (entities released, never hard-deleted).

**Officer dress — vanilla, pinned (2026-10-19).** Backup
officers wear their model's stock uniform, deterministically:
`SET_PED_DEFAULT_COMPONENT_VARIATION` runs at creation on the
unit driver, the passenger, and the partner, before arming.
The freemode pair (`mp_m_freemode_01` / `mp_f_freemode_01`) is
excluded from `BackupPickPed` candidacy in both stages (pool
intersection and the loadout-0 fallback scan): spawned bare, a
freemode ped wears randomized civilian clothing — the
blue-tee-and-jeans officer in StarkillerVv's photo, rolled by
~5 of 6 city LocalPatrol picks at weights 220 + 25 against the
cop model's 50. City patrol now resolves to `S_M_Y_COP_01`;
a fallback scan that finds only freemode peds returns "no
officer available" rather than fielding a civilian. Service
crews (EMS/fire/coroner) spawn from dedicated uniform service
models outside the picker and carry no freemode exposure;
their dress is pinned by the same creation call. The K9 dog
is not dressed (no components).

## Stop context — parking + dismissal at a traffic stop (2026-10-19)

A ground police unit requested to the officer (menu, package,
auto-dispatch, auto-panic — anything unanchored) **while a
traffic stop is live** belongs to that stop
(`stopCtx` on the registry entry, stamped with the stop's
`startedAt`). The stamp covers **every Assist arrival at the
stop, all unit types** (StarkillerVv, 2026-10-19: "like
every assist"): the Assist page's Patrol / State / K9,
Tactical's SWAT rows, the Panic / Group packages' patrol
cars, auto-panic and the Dispatch suggestion send all ride
the one unanchored request path. The stamp no longer waits
for the Stopped phase — a unit requested while the stop is
still pulling over is only *staged* at request time (models
stream, then `BackupSpawnUnit` reads the officer vehicle's
live position), so the queue point resolves against the
settled stop; and a stop that ends first dismisses the unit
by stamp whatever state it reached, exactly as a
Stopped-phase request could already be dismissed mid-load.
Anchored requests (scenes, EMS incidents), roadblock units,
pursuit-flagged hunters, air and services never take the
flag. (The Partner is not a registry unit — he rides in the
player's own vehicle and has no parking case.)

**Parking — the stop queue.** A stop unit's park point is
computed in the **officer vehicle's frame**
(`BackupStopParkPoint`): slot 0 directly behind it with a
**1.0 m left** lateral offset, each further slot one
car-step behind the previous along the same line, park
heading = the officer vehicle's heading. Spacing: half the
officer length + half the unit length + **1.5 m**, then unit
length + 1.5 m per slot (`GET_MODEL_DIMENSIONS`, 4.6 m
fallbacks) — slot 0 sits **1.5 m behind the player's car**,
bumper-to-bumper, StarkillerVv's number (2026-10-19;
tightened from the shipped 2.0 m clearance). Because
*behind* and *left* resolve in the vehicle's own frame, the
queue stands on the officer's side of the road **by
construction** — the generic park points (which alternate
sides of the anchor and snap to the nearest road node,
landing units across the road) are not used. A point
something already occupies steps the unit one slot further
back along the line, never sideways — up to three
step-backs; the fourth candidate is taken as it stands.
The point is the raw
offset point: **no road-node snap exists anywhere on the
stop path** (verified in source for this build — the snap
lives only in the generic `BackupParkPoint` /
`BackupFindSpawnNode`). One exception: if the officer's
vehicle no longer exists when the point resolves,
`BackupStopParkPoint` fails and the unit falls back to
the generic park point, snap and all — the only case a
stop unit's point passes through the generic path.

**Settling — the unit drives the last metres.** The shipped
drive-in let a stop unit stop short mid-lane (StarkillerVv's
photo, 2026-10-19): `TASK_VEHICLE_DRIVE_TO_COORD`'s
TargetRadius was **6.0 m** — the drive task considers itself
arrived six metres out, in its approach lane — and the
supervision arrival test deployed the unit anywhere within
**9 m** of the point at under 1 m/s; the deploy-time heading
square then matched its heading but never closed the
remaining distance. Now, for stop units only: the drive is
issued at a **1.0 m TargetRadius** (dev_ng
commands_task.sch:1870), the supervision arrival radius is
**3 m**, and a stop unit stalled short of the point (speed
under 0.5 m/s, still ≥ 3 m out) is re-tasked on a 2 s beat
to **creep the rest of the way** at the same tight radius.
The deadline fallbacks are unchanged (a unit still stuck at
the 90 s deadline inside 30 m deploys where it sits; beyond
that it retries once, then stands down). On deploy, a unit
that settled at its point is squared to the officer
vehicle's heading (the roadblock square, gated on being at
the point). Code 3 keeps its en-route urgency and parks in
the same queue on arrival. Non-stop arrivals keep the 6.0 m
radius, the 9 m arrival test and the deadline-only retry —
byte-for-byte the old behaviour.

**Dismissal — the stop takes its units with it.**
`StopEnd`'s funnel calls `BackupOnStopEnd` once per stop:
every non-fled end dismisses the stop's units immediately,
through the registry's normal exit (crew boards, drives off,
releases at range — the dismiss-all tow/transport survival
property is untouched; those are not registry units). A
**fled** end defers: the flee-by-car path calls
`PursuitStartFromStop` immediately after `StopEnd`, and a
taken latch **transfers** the units' context to the pursuit
(`BackupStopTransferToPursuit` — the seam's own `pursuit`
flag: enroute units hunt from the next beat, and on
`PursuitFinish` they revert to normal units like every seam
unit). If the pursuit never claims them (flee on foot, or a
busy pursuit refused the latch), the supervision sweep
dismisses them 2 s after the deferral. Units on scene for
another context (callout, an unrelated pursuit) carry no stop
stamp and are never the stop's to dismiss.

**Air support** (the 1 air slot; Assist has no air row per
§0 — it lives on the Pursuit page and works with or without
a pursuit): spawns 300 m out at +120 m, `TASK_HELI_MISSION`
MISSION_CIRCLE over the anchor, hover distance 55, flight
height 45 / min terrain 30; the orbit anchor is the dispatch
position stored at request and never follows the player
(BACKUP MECHANICS #7) — a pursuit-flagged air unit (the
escalation join) re-tasks onto the seam's suspect vehicle
when it moves 60 m off the anchor instead. **Spotlight at night**
(20:00–06:00, `SET_VEHICLE_SEARCHLIGHT`). A on the row
dismisses it while it's up: dismissal tasks a GOTO
fly-out to a point 600 m in +x (world east, not along its
heading) and 80 m up from the heli's position, and the
unit is released at 250 m from the player or 90 s — long
before it reaches the point. (No "~800 m" figure exists
anywhere in the docs or the code; the target offset is
600 m.) No weapons — the heli never
fires.

## Denial reasons — every refusal names its gate (2026-10-19)

StarkillerVv: "Why does it say, backup: no officer available
for that unit?" — the old request path answered three
different refusals with three interchangeable generics.
Every gate in the request path (`BackupRequestUnitImpl` and
its pickers) now names itself in ONE feed line of the shape
`Backup: <Type> - <reason>` (`BackupDenyFeed`). Census:

| Gate | Condition | Feed line |
| --- | --- | --- |
| Cap, ground | all 4 ground slots used (`BackupFindSlot`) | `Backup: Patrol - at capacity (4 ground) - dismiss one first` |
| Cap, air | the 1 air slot used | `Backup: Air Support - at capacity (1 air) - dismiss one first` |
| No vehicle staffed | the type's region division pool ∩ the resolved agency's fleet is empty AND the agency loadout fallback has no vehicle (`BackupPickVehicle`) | `Backup: State - no vehicle staffed in this region` |
| No officer staffed | the officer pool intersection is empty AND the loadout-0 fallback scan finds only excluded (freemode) peds or none (`BackupPickPed`) | `Backup: State - no officer staffed in this region` |
| Spawn refused | request accepted, staged models loaded, but `CREATE_VEHICLE` / `CREATE_PED_INSIDE_VEHICLE` returned nothing (`BackupSpawnUnit`) | `Backup: State (LSPD) unavailable - unit stood down` |
| Load timeout | staged models never landed inside the 6 s stage deadline | `Backup: State (LSPD) unavailable - unit stood down` (unchanged) |
| Cannot reach | enroute deadline + one retry exhausted short of the park point | `Backup: State (LSPD) could not reach - stood down` (unchanged) |

There is **no separate "cannot arrive in time" request
gate** in the source — arrival feasibility is the post-accept
enroute machine, whose failure already posted its own line
("could not reach - stood down"); it is censused above, not
invented at request time. One silent precondition remains:
`PlayerReady` failing at request time returns -1 with no
line (the officer is not in a state to be answered at all —
the same precondition every caller in the tree shares).

**Channels, per caller.** The denial line is emitted inside
the request path itself, so every caller hears it through
the channel it already used — no caller adds a line of its
own, and none needs its return value re-plumbed:

- **Menu rows** (Assist / Tactical / Services / Pursuit
  pages), the **Dispatch suggestion** send and the **Panic /
  Group packages**: the feed line above.
- **Auto-panic** and **pursuit auto-joins**: automatic
  callers of the same path — a refusal posts the same named
  line (unchanged behaviour; previously the generic). A
  cap-bound package therefore names the cap once per refused
  request, as it did the generic.
- **Roadblocks** (pursuit engine) and **anchored EMS /
  callout requests** (`BackupRequestUnitAt`): the same named
  lines; "in this region" resolves from the anchor's region.
  (Amended 2026-10-20, D-F03: the roadblock preference
  loop's per-type attempts no longer post these lines —
  see the behaviour-pack section below.)
- **stations.txt**: `BackupLog("request", …)` still logs
  accepted requests only; denials are feed-only, as before.

The Partner's own picker refusal keeps its separate line
("Partner: no officer available") — the partner is not a
registry request and is outside this census.

## Unit Manager (B1) + packages (B2)

The Units page lists **backup units only** — the §20 tow
and the Custody transport are separate subsystems' machines
and are never listed, so **Dismiss all cannot sweep them by
construction** (this is B1's exclusion, structural rather
than a filter). Per-unit rows dismiss individually.

**Panic** = PR's table verbatim: LocalPatrol ×3 +
StatePatrol ×2, Code 3 — five requests into the four-slot
ground cap, so the fifth hears the cap line (B2: packages
stay cap-bound). **Group** = Ambulance + LocalPatrol
(PR GroupBackupUnits, Code 3 response): the patrol car
brings the code; the ambulance rides the quiet service
pattern (B8).

## Partner

Toggle on Assist. One persistent officer of the **player's
on-duty agency** (loadout ped + inventory, COP group),
spawned at a node ~55 m and walking in. Behaviour (on the
250 ms supervision beat):

- Player driving → he runs to the car and takes **seat 0**
  (enter task; 6 s warp fallback if the seat is free).
- Player on foot → he exits and follows at the shoulder.
- **At a stopped traffic stop** he takes the **passenger
  side of the suspect car**.
- **A custody prisoner within 20 m** → he stands guard
  beside the prisoner, facing him (Custody synergy: the
  prisoner is held by Custody's own hold; the partner's
  post is beside him).
- He fights by the same two targeted assist rules as unit
  officers. Down → "Partner is down", slot cleared.
- Off → he leaves the car, walks away from the player, and
  is released at 60 m / 30 s. Off-duty / death clears him
  with the registry. He is **not** counted in the 4-unit
  cap and does not persist across shifts.
- **Model release (2026-10-20, register J-05a).** The
  toggled-on model request is paired: released immediately
  after the spawn's `CREATE_PED` (success or failure —
  `partnerModel` is request bookkeeping only; nothing
  re-reads it for a respawn), and on the paths that abandon
  the load before a spawn — the 6 s load-timeout stand-down,
  a toggle-off mid-load, and a mid-load teardown — under a
  stage-1 guard, so it is never released twice.

## Felony stop (B5)

Tactical page. Gates: an active **Stopped** traffic stop,
driver still seated, no felony already running.
Auto-dispatch is **0** (PR's FelonyStopAutoDispatchUnits) —
nobody is sent; units already on scene do the work.

1. Felony-capable units **on scene** (flag check) walk to
   gunpoint positions at the suspect car's corners (front
   pair + rear pair, in the car's frame); officers aim at
   the driver (`TASK_AIM_GUN_AT_ENTITY`, refreshed) once in
   place. Units still en route keep coming to their normal
   park points. (If no unit is present the procedure still
   runs — the player is the gunpoint.)
2. After the box sets (~4 s), occupants are ordered out
   **one at a time**, driver first (seats −1, 0, 1, 2): the
   occupant gets `TASK_LEAVE_VEHICLE`; the driver also sets
   the stop's `orderedOut`, so the stop's own holds treat
   him as out from then on.
3. Out occupants walk to the rear of the car, then hold
   **hands up** there for the arrest. (Fixed 2026-10-19: the
   hands-up used to be issued first and replaced in the same
   supervision pass by the walk / stand-still behind it, so
   the occupant never actually raised his hands. The walk now
   owns him until he is at the point; in position the
   hands-up is issued last and maintained by the custody
   build's watchdog rule — re-issued only when
   `GET_IS_TASK_ACTIVE` says it is gone — until the flow's
   next step tasks him.) The feed prompts the arrest — the
   player claims each one through the Ped menu's Custody
   page (the shipped claim recipe). `CustodyHasEntry` is the
   advance signal.
4. An occupant who flees is written off the procedure
   (feed line; Custody / pursuit owns him now). All
   occupants secured (or gone) → "Felony stop complete",
   units return to their guard points. The suspect car
   moving (> 3 m/s), the stop ending, or A on the row again
   stands the procedure down.

**Per-occupant exit backstop (2026-10-20, B-04).** Stage 1
used to wait on a seated occupant forever: the leave task
was issued once and there was no deadline, so an occupant
who never exited stalled the procedure for the stop's
whole lifetime. Each occupant now gets a deadline
(`felonyOccDue`, stamped when he is ordered out) of
**15 s** — the boxing stage is 4 s and the K9 caps are
12 s, so 15 s leaves a complying occupant ample time and
still bounds the stall. On expiry, still seated, the
procedure advances past him exactly like the dead /
custody / fleeing paths (feed: "occupant did not exit -
moving on") and completes when all occupants are
processed. He is not claimed, not warped out and not
tasked again — he stays in the car under the normal stop;
the leave task is not re-issued first (the stage timer
doubles as the issued flag, so the backstop advances
directly).

## K9 (B6)

The dog (a_c_shepherd, PEDTYPE_ANIMAL) is created beside
the unit car at deploy — he never rides in a seat on the
way in. At dismissal he is tasked back into seat 1, with
the crew's 5 s warp fallback; if the warp misses he is
released with the crew. He **heels** at his officer
(go-to refresh beyond 3.5 m). **Attack — only** a custody
ped fleeing within 20 m, or a callout ped in combat with
the player within 20 m (`TASK_COMBAT_PED`). Never ambient.

**Search** (Assist page K9 row, dog on scene): the subject
is, in reach order — the stopped stop's ordered-out
driver ≤ 5 m, a custody ped ≤ 5 m, or the stop car ≤ 6 m.
The dog runs to the subject and rolls **the officer's own
searches' pools and odds** (frisk items at 25%, vehicle
items at 20% — the CompuLite pack pools §18/§20 draw), so a
dog find and a hand find agree by construction; the same
journal events fire (EV_FRISK / EV_VEHICLE_SEARCH). On a
find the dog **SITs** at the spot — PR's default indication
— via the rottweiler sitting clipset for 4 s while the feed
names the item; no find → "K9: no indication", and he
returns to his officer. **First-use watch**: the dog-sit
clipset on this port — if the anim dict never lands he
stands still instead (same feed), which is the fallback to
watch for.

**Dog model release (2026-10-20, register D-F07).** The
shepherd model (`0x431FC24C`) is requested per K9 request
in the request path; `BackupFreeUnit` now releases it
beside the veh/ped model releases whenever the freed unit
is a K9 unit or holds a dog. Every K9 exit — staging
timeout, spawn failure, dismissal release at range, crew
down, teardown — funnels through `BackupFreeUnit`, so the
request is paired exactly once per request.

## Services (B8) + the coroner report (B7)

Fire / Coroner ride the unit pipeline as service types,
**Code 1 quiet** (B8: external dispatch runs Code 1; our
shipped tow + prisoner transport already ran quiet — the
coroner now names the code in the pattern). Crew: fireman
×1–2 in FIRETRUK, doctor in a white SPEEDO. On scene the
crew walks to the work point — the **callout A3 body** when
one exists, else the anchor — works (Fire 20 s, Coroner
20 s; a body-less coroner visit is a 6 s look) and clears
itself:

- Fire: "scene declared safe — clearing".
- **Coroner (B7)**: with a body, ~**40 s after the unit
  clears**, the autopsy report posts to the feed:
  "Coroner's report: \<name\> — cause of death: \<flavour\>".
  The name is the body's persona name when its record has
  generated by then, else "Unidentified person"; the cause
  is flavour picked deterministically from the body's seed
  (the Records tie: the same seed keys the person record).
  One report slot: a second coroner finishing while a
  report is pending overwrites it. One coroner unit at a
  time (the row refuses a second).

## Better EMS — the EMS row rebuilt (2026-10-19)

The Services **EMS row no longer requests the generic
service**: it starts a Better EMS incident (PNWParksFan's
Better EMS 4.1b, per `docs/BETTER-EMS-PREP.md`, mined from
its INI + EMSUnits.xml). The row reads "On scene" while an
incident runs. (The Group backup package's ambulance entry
is unchanged — it still requests the generic quiet service;
the incident model lives on the Services row and the
Dispatch suggestion.)

**Composition** — ambulance always (paramedic ×2, pax 100).
A **firetruck first responder** joins by the INI's rules as
the prep simplified them, evaluated at the call:
fire/explosion at the scene (`GET_CLOSEST_FIRE_POS` within
50 m), an MVA (a vehicle within 50 m under 850 engine
health), patients known at the call > 2, or the nearest
fire station closer than the nearest ambulance origin by
400+ (station points from EMSUnits.xml). When the ambulance
is on scene first with a medic for every treatable patient,
the truck is **cleared en route** (`ClearFirstResponderIf-
AmbulanceOnScene`). A **second EMS call at the same scene**
(player within 75 m) sends what was held back
(`SecondCallSendsFirstResponderLater`); a call from
elsewhere hears "EMS is working another scene". Both units
are ordinary Backup registry units (flagged `ems` with a
role + incident serial); EMS supervision bypasses the
generic service walk/timer — the incident machine drives
the crews.

**Patients** — when the ambulance deploys, a one-time scan
registers the casualties within **50 m** of the scene point
(INI `PatientRadius`): the nearby-ped enumeration merged
with the live callout scene's peds, minus crews/partner/
prisoners/animals. Classes: **dead** (left in place; counted
as deceased), **treatable** (health below max, injured, or
ragdolled; a casualty still seated counts only in a stopped
wreck — engine ≤ 700). Patients are mission-flagged and
persona-linked. Two medics (the ambulance crew; the fire
crew joins when present) each treat one patient at a time:
walk to them, work **5 s + injury share of 15 s** (the worse
the injury, the longer), the patient stabilized at 60%
health, walks to the ambulance, and is **loaded** into a
back seat (a third patient with no free bunk vanishes at
the doors — the tow-flow pattern). A patient who dies under
treatment counts as deceased ("a patient didn't make it");
a waiting patient who leaves the 75 m area is released.

**The player is a patient** below **90% health** (INI
threshold 0.9): a medic treats him on scene (8 s) and
treatment restores **health and armour to max** (INI
`MaxArmorOnTreatPlayer`) — the Deadly Weapons
counterweight. This reads current health only; no damage
values are touched. Walking 60 m+ away from the medic
abandons the treatment.

**The dead → the coroner chain**: when the scene resolves
with deceased registered, one coroner unit is requested to
the first deceased patient's position and the coroner work
point homes on that body (the EMS hand-off takes precedence
over the callout body pick); the shipped B7 autopsy report
follows as usual. The body releases when the coroner unit's
registry entry is freed (5 min cap).

**Driving (INI [Response])** — EMS units respond on
road-class bands in supervision: **30 far (> 300 m), 18
normal, 12 with no road node at the unit (dirt), 8 inside
60 m of the scene**; the drive task re-issues only on a band
change. A **speed-6 zone** (Traffic Manager machinery,
25 m radius) is placed at the scene when the ambulance
deploys and removed when clearing begins. Departures: the
loaded ambulance **drives to the nearest hospital** (the
prep's table of 4: Mount Zonah / Pillbox Hill / Sandy Shores
/ Paleto Bay — delivery points from EMSUnits.xml) at
**18**, unloads the patients there, and the unit frees;
unloaded units return at **10** (wander). EMS release
distance is **200 m** (`DismissDistance`) instead of the
service 130 m. A hospital run is exempt from the range/90 s
free rules; 5 min caps it.

**Incident report + Records** — on completion the feed
posts "EMS incident report — treated N, transported N,
deceased N" (+ "Transported to \<hospital\>" when anyone
rode). The Records write: journal event **EV_EMS** (a =
treated, b = transported | deceased<<8), each registered
patient's durable CompuLite person record ensured + touched
(persona seed resolved at report time), and a
`backup emsreport <treated> <transported>` line in
stations.txt. Logs: `backup ems <fire 0/1> <patients known>`,
`backup emsabort <phase> 0`, `backup emssuggest 1 0`.

**Suggestion** — a callout ending or a pursuit ending in a
wreck reports its scene's casualties in; if anyone
classifies as a patient (or the player is below 90%), the
Dispatch page gains an **"EMS suggested"** row (30 s, the
shipped suggestion mechanism extended — it sits below the
backup-suggestion row when both are live): "Ambulance —
casualties on scene"; A sends the incident to the stored
scene point. Suggested, never forced.

**Hygiene** — the zone, every patient registration, and both
units release on every exit: completion, the ambulance
stood down mid-incident ("scene released"), dismissal, and
off-duty / officer-down teardown (`EmsTeardown` runs inside
`BackupTeardownAll`).

**Phase 1 overall backstop (2026-10-20, B-03).** The
working phase now has the same overall cap the responding
phase always had: **180 s** (`kEmsWorkTimeoutMs`, timed
from `phaseAt`, which the phase 0 → 1 transition stamps).
Phase 1 was the one phase with no timer — a patient the
medic could never get within 4 m of (2D) pushed his
`treatAt` +2 s per beat forever, looping the phase and
blocking any new EMS incident. On expiry the incident
exits through phase 0's timeout path exactly: the bare
incident reset, freeing the incident slot. The
per-patient treat/load mechanics and phase 3's 300 s cap
are unchanged.

**Self-test** (PHASE10): `ems hospitals=4 OK` (table shape +
nearest picks: MRPD→Pillbox, Sandy field→Sandy, Paleto
field→Paleto), `ems patients registry OK` (register /
duplicate / dead-class / overflow / resolved dry run),
`ems compose OK` (8 composition cases incl. the 400 m
boundary and the second-call rule).

**First-use watches**: `GET_PED_NEARBY_PEDS`' effective
range on this port (the callout-ped merge covers the
primary scenes regardless); seated-MVA extraction (the
medic treats, the patient leaves the wreck on stabilize);
the door-load vanish for a 3rd+ patient; medics work
standing at the patient (positional + timed — no medical
animations are driven).

## Auto-dispatch (prep §5) + the suggestion line

Mapped by callout **archetype** at accept (one line inside
`CalloutAccept`): **A7 robbery → Patrol ×1 Code 3; A2 armed
threat → Patrol ×2 Code 3**; A1/A4/A5/A6/A8 → none.

- Toggle **ON** (Units page, persisted LXP11): the units
  roll at accept, feed "Dispatch: backup rolling
  (auto-dispatch)".
- Toggle **OFF** (default): nothing rolls. The **Dispatch
  page gains a conditional row 5, "Backup suggested —
  Patrol Code 3 xN"**, live for 30 s from the accept; A on
  it sends the units. That row is the only edit inside the
  Dispatch page's hooks.

## Auto-panic (Deadly Weapons §1) — built 2026-10-19

The automatic sibling of the manual Panic row, per
`docs/DEADLY-WEAPONS-PREP.md` §1 (Deadly Weapons 4.0.1.0,
SuperPyroManiac). The damage model (§2 of that prep) is NOT
in this build — it is research-gated and scheduled last.

**Trigger** — the player takes gunfire damage on duty; no
menu, no key press. Detection runs on the 250 ms supervision
beat inside BackupTick:

- Vitals poll: `GET_ENTITY_HEALTH` + `GET_PED_ARMOUR`; a
  drop is a candidate event (armour-only loss counts).
- Attribution: `PED::GET_TIME_PED_DAMAGED_BY_WEAPON` over
  the ported weapons table (`src/dw_tables.h`, generator
  `tools/gen_dw_tables.py`) — the freshest per-weapon
  timestamp newer than the consumed mark names the weapon.
- The weapon's **PanicIgnore** flag (resolved per hash, OR
  over duplicate rows) swallows the event silently (log
  `backup autopanic-ign <hash> 0`).
- No table weapon fresh → `WEAPON::
  HAS_PED_BEEN_DAMAGED_BY_WEAPON(ped, 0, 0)`: an unlisted
  weapon still counts (DW's table is a subset of the game's
  guns); no weapon record → not gunfire (fall / fire / ram),
  no dispatch.
- `WEAPON::CLEAR_PED_LAST_WEAPON_DAMAGE` wipes the record
  at arm time (nothing from before the shift can attribute)
  and after every processed event.
- All three damage natives are verified in dev_ng + the
  host native-index and **probe-gated as a set**: a missed
  probe means the trigger never arms — fail closed, never a
  spurious dispatch. Going off duty disarms; the next shift
  re-arms with fresh baselines.

**Packages** — settings on the Tactical page (rows 4–7,
persisted in LXP11): master **Auto-panic** On/Off (INI
`Panic`, default ON) and three package toggles (INI
`[Backup]`: Code3Backup default ON, SwatBackup / NooseBackup
default OFF; multiple may be enabled and all roll):

- Patrol package = **LocalPatrol ×2, Code 3**
- SWAT package = **LocalSWAT ×1, Code 3**
- NOOSE package = **NooseSWAT ×1, Code 3**

Every request goes through `BackupRequestUnit`, so the
units are ordinary registry units afterwards (caps, dismiss,
Dismiss all, off-duty teardown all apply unchanged). The
manual Panic row is untouched and shares the same machinery.

**Cooldown** — 120 s between dispatches (INI
`PanicCooldown`), started by the call going out, even if
the cap eats every unit.

**Escalation** — combat-capable units already **on scene**
(states OnScene / Airborne; services never count) when a
fresh trigger lands: instead of the configured packages,
ONE unit of the next tier up — the lowest enabled tier
strictly above the heaviest tier present (patrol family 0
< SWAT 1 < NOOSE 2); if no enabled tier is above, the
highest enabled tier reinforces. Feed: "Dispatch:
AUTO-PANIC - escalating, heavier units rolling" (base:
"officer under fire, backup rolling"). Log lines:
`backup autopanic 0 <sent>` / `backup autopanic 1 <tier>`.

**The weapons data, honestly**: Weapons.yml holds **40
weapon entries in 201 lines** — the prep's "201 weapons"
was the file's line count. The port is data-exact (40
rows, 3 ignored: FireExtinguisher, Flare, Stun_gun). DW's
own data lists hash 1198879012 twice (Flare_Gun,
PanicIgnore false / Flare, true); both rows stand and the
OR rule lets the harmless reading win. Self-test:
`PHASE10 panic weapons=40 ignored=3 OK` + `PHASE10
autopanic machine OK` (the decision machine dry-run incl.
the tier math and the LXP11 roundtrip / legacy defaults).

**First-use watches (hardware)**: (1) the
`GET_TIME_PED_DAMAGED_BY_WEAPON` clock — attribution assumes
it is monotonic per ped; (2) the `(0, 0)` any-weapon form —
an unlisted gun (e.g. the Carbine Rifle) should dispatch;
if it stays silent, that form does not mean "any weapon" on
this port and the fallback needs rework; (3) melee damage
(an unlisted knife) may read as weapon damage to the
fallback — watch whether a stab calls the cavalry.

## The pursuit seam — live vs seamed

Driven **only** through `BackupSetPursuit(active, ped, veh,
escalated)` — a named state the Pursuit build (next in the
queue) will call. Nothing in this build sets it.

| Piece | State |
|---|---|
| Pursuit page itself, status rows | **Live** |
| Air support row | **Live** (orbits the dispatch anchor stored at request — BACKUP MECHANICS #7; the pursuit auto-join heli orbits the suspect vehicle) |
| Pursuit-unit request machinery | **Built** — a pursuit-flagged unit spawns Code 3, drives to the suspect, and `TASK_VEHICLE_FOLLOW`s inside its chase distance; joined units stack LSPDFR+-style (BACKUP MECHANICS #4): ranked nearest-first by distance to the suspect, the follow distance is 12 m + 15 m per joined cop ahead in the order (12 / 27 / 42), and a unit whose stacked distance exceeds 32 m engages its follow at that distance instead of 32 m; pursuit joins spawn suspect-relative with the 85%-front intercept roll (BACKUP MECHANICS #9): the node pick re-anchors on the suspect vehicle, 85% ahead of his course (the unit then drives the intercept lead point until it merges), 15% behind him, an independent 10% flips the spawn heading +180° (against traffic), and a dead seam at spawn time falls back to the player-anchored pick; while the seam is inactive the row refuses "No active pursuit" |
| Auto-join (15–20 s interval, ≤ 3 joined ground units; Hardcore = SWAT-only) | **Built**, dormant until the seam is driven |
| Tactic-lite (BACKUP MECHANICS #10; the Hardcore toggle also selects the joined units' chase profile) | **Built** — Hardcore OFF: the stay-back convoy exactly as shipped (stacked follow distance, no driver writes). Hardcore ON: the boxing profile — follow ideal distance 0 and the driver overrides latched per unit (ability 1.0, aggressiveness 0.5, LSPDFR+ PLUS-AI:138/:162-170), the pre-profile aggressiveness restored when the profile comes off (toggle flipped off mid-pursuit, or the pursuit ending under the unit). PC's chase behaviour flags (32/8) have no surface here — no joined unit runs TASK_VEHICLE_CHASE — and are not written |
| Air join on escalation | **Built**, dormant (once per pursuit, when `escalated` is raised) |
| Pursuit units when the pursuit ends | **Built** — they revert to normal units at the player's position |
| Spike strip ahead / Roadblock ahead | **Live since the Pursuit build** — the strip is the Pursuit section's TM prop; the roadblock is §2b's deployment engine, which fields its units through THIS registry (roadblock flag, above) |
| PIT authorisation row | **Readout seam** — "No pursuit" until the Pursuit build owns PIT state |

## Behaviour pack — coroner eligibility + denial / package honesty (2026-10-20)

Item 12 of the consolidated audit's fix list (AUDIT-E §8
E-05, AUDIT-D F-D03 + F-D04), built on the item 11 build
(`cf876aab…`): **806,912 B, SHA256
`7e71495ffef0c136e462ba567b6731f34103e778eda4570bad6983d1dd47f4d8`,
ModuleId `b8d0987bdd28c1c436413877e72488b17f313286`** —
fingerprint 5/5, signature PASS, post-checks PASS,
byte-identical double build, zero warnings,
`TASK_ARREST_PED` census 0 (source + binary), binary
strings compulink 0 / compulite 0 / computelink 8.

- **E-05 — a patient who dies under treatment is now
  coroner-eligible.** `EmsWorkBeat`'s housekeeping death
  resolution counted `deceased` and resolved the patient
  Left but left his `cls` at `kEmsClsTreat`, so
  `EmsBeginClearing`'s body pick (`cls == kEmsClsDead`)
  never found him — a lone mid-treatment death produced
  no coroner at all. The resolution now also sets
  `pat.cls = kEmsClsDead`. All `cls` consumers were
  checked: no double-count (the housekeeping increment
  is the single count; a Left patient is never
  revisited) and the EMS report (built from the
  `deceased` counter) is unchanged. **Known remainder:**
  with several scan-dead bodies only the first reaches
  the coroner — the clearing/coroner flow is a
  single-body machine (one body/slot hand-off, one
  request per incident), and queuing further bodies
  would restructure it; the rest are still released at
  `EmsResetIncident` unexamined.
- **D-F03 — roadblock preference attempts are silent.**
  `PursuitDeployStart` tries Patrol → State → K9 per car;
  each failed attempt used to post its own named denial.
  A new `quietDeny` parameter on `BackupRequestUnitImpl`
  suppresses the cap / no-vehicle-staffed /
  no-officer-staffed denial lines, passed only by
  `BackupRequestRoadblockUnit` (the preference loop is
  its sole caller). The aggregate outcome speaks once:
  "roadblock denied - no unit available" on total
  failure, nothing on success. Types, order and
  composition counts unchanged; every direct request
  (menu pages, panic, auto-dispatch, EMS anchors) keeps
  its named denials byte-identical.
- **D-F04 — package success lines report actuals.**
  Panic (`BackupRequestPackage(true)`) now counts the
  five requests' results in `sent`: "Backup: PANIC - all
  available units rolling" posts only when `sent ≥ 1`,
  and the log records the true count
  (`BackupLog("panic", sent, 0)`, was a hardcoded 5) —
  at cap, the five named denials are the whole story.
  Auto-panic's escalation branch counts its single
  request the same way (mirroring its base branch's
  `sent` counting): "escalating, heavier units rolling"
  and its log post only when the unit actually rolled.
  The 120 s auto-panic cooldown consumption is unchanged.

Hardware retest: EMS — a patient who dies during
treatment now gets a coroner + autopsy report. Roadblock
at cap → exactly one denial line; roadblock with Patrol
unstaffed but State available → the block deploys with
NO denial line. Panic at cap → denials only, no "all
units rolling" line. Auto-panic escalation with nothing
dispatchable → no "escalating" line.

## Honesty / limits

- Officers' tactical behaviour beyond the guard task +
  the two targeted rules is the **engine's** (relationship
  groups + defensive guard areas) — there is no per-officer
  combat AI here, deliberately.
- A unit's anchor is fixed at request; a unit still en
  route does not chase a fast-moving player (it parks where
  the officer was). Pursuit-tagged units are the exception:
  they hunt the suspect.
- The dog spawns at deploy beside the car rather than
  exiting a seat — animals in vehicle seats are not
  reliable on this port. Dismissal still attempts the
  seat (enter task into seat 1 + the 5 s warp); a miss
  releases him with the crew.
- NOOSE SWAT has no menu row of its own (§0 enumerates
  Tactical as SWAT / Felony / Panic / Group): it joins via
  Hardcore pursuit joins. The Bike type is fully tabled
  (PR SpecialUnits) and pursuit/felony-capable; no row
  requests it directly in this build — it is exercised by
  the matrix self-test and reserved for the Pursuit build's
  join picks if it wants it.
- EMS/Fire "work" is positional + timed (no medical or
  fire-attack animations exist to drive honestly).

## First-use watch list (hardware)

1. LB+Right opener on foot AND in a car (in a car: headlights
   must NOT blink; on foot: no door toggles / prompts fire).
2. A Code 3 unit's arrival: siren audible + stock light show
   (with the DLS pattern standing on shared setting ids),
   siren off at park.
3. Pax roll: some units arrive with two officers.
4. The dog-sit clipset (fallback = stand still, same feed).
5. The heli orbit + night spotlight; heli dismiss fly-out.
6. Coroner timing: report ≈ 40 s after the unit clears.
7. Partner seat-0 warp fallback when the enter task stalls.
