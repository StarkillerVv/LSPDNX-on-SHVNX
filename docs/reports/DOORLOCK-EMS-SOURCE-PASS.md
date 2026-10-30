# DOORLOCK + EMS SOURCE PASS

**Desk pass only — no code, no candidate, no edits to the LSPDNX tree.** Ordered by
StarkillerVv via main chat, 2026-10-29. Two halves, clearly separated: Part 1 grades
DoorLock v5 against the game's door code; Part 2 grades the Better EMS supervision
layer against the game's medic code.

- **Game side (read-only):** `~/workspace/gtav-source/GTAV Source/src/dev_ng/` (GTA V
  build 2699 source). All game citations are `src/dev_ng/...` relative to that root.
- **LSPDNX side (read-only):** `~/workspace/LSPDNX-on-SHVNX`, the verified **9a992f69**
  tree. The 48-file `src/` manifest was hashed before this pass and re-verified
  byte-identical after it (see the closing statement).
- **Method:** read the game implementation, state what it does, then grade the shipped
  LSPDNX behaviour against it. Each flagged item gives the shipped behaviour, the
  source fact, and the consequence. Nothing in either half is a fix proposal; findings
  are for StarkillerVv to rule on.

---

# PART 1 — DOORLOCK

Game sources read: `game/Objects/Door.cpp` (6,106 lines — the load-bearing regions in
full: creation, physics attach, the script state paths, pairing, the door system),
`game/Objects/Door.h` (whole), `game/Objects/DoorTuning.h` + `DoorTuning.cpp` (whole),
the door native implementations in `game/script/commands_object.cpp`, door creation in
`game/Objects/objectpopulation.cpp`. `game/Vehicles/door.cpp` was checked: **it covers
vehicle doors only and does not bear on building doors** — nothing in this half depends
on it.

LSPDNX sources read: `src/doorlock.cpp` (whole, as shipped in 9a992f69) and the catalog
`src/door_models.h` (746 models).

## 1.1 How doors exist in the game

**A door is a single `CObject` per leaf.** `CDoor : public CObject`
(`game/Objects/Door.h:41`). There is no multi-leaf door entity anywhere in the code:
every leaf is its own object with its own physics, its own open ratio, and its own lock
state.

**Creation is placement-driven and streaming-bound.** Doors enter the world from
placement dummies: when a `CDummyObject` whose model uses door physics streams in,
`objectpopulation.cpp:441/451` constructs a `CDoor` from the dummy
(`rage_checked_pool_new(CDoor)(ownedBy, pDummy)`). The dummy constructor
(`game/Objects/Door.cpp:158`) swaps the dummy for the `CDoor` in `ms_doorsList`
(`Door.h:376`) — the list holds dummies while unstreamed and live `CDoor`s while
streamed — and the destructor (`Door.cpp:179`) restores the dummy. A door therefore has
two engine representations over its lifetime, and which one a script command finds
depends on streaming (this matters in §1.3).

**There IS a door system, but it is a state registry, not a pairing structure.**
`CDoorSystemData` (`Door.h:449`) is one record per door holding the *script* state:
`DoorScriptState`, target ratio, unsprung flag, automatic rate/distance, broken/damaged
flags, hold-open. It links 1:1 to at most one live `CDoor` (`m_pDoor`) and one network
object. Two maps hold it (`Door.h:753-754`):

- `ms_doorMap` — keyed by the door's enum hash; populated by script door registration
  (`ADD_DOOR_TO_SYSTEM`-family commands).
- `ms_lockedMap` — keyed by `GenerateHash32(position)` (§1.3); populated by the locked
  commands.

Neither map, and no field in `CDoorSystemData`, records pairing. **Placement data
carries no pairing either.** The per-door placement extension (`CDoorExtension`,
fields at `Door.h:30` ff.) contributes exactly four things, copied in
`CDoorExtension::InitEntityExtensionFromDefinition` (`Door.cpp:108`): `m_startsLocked`,
`m_enableLimitAngle` / `m_limitAngle`, `m_doorTargetRatio`, `m_audioHash`. In
`AddPhysics` (`Door.cpp` ~970–996), when the door has no door-system record, the
extension is applied: the door's `IS_FIXED` base flag is set from `m_startsLocked` and
the target ratio from `m_doorTargetRatio`. That is the whole of placement-authored door
behaviour: initial lock, a swing limit, an initial ratio, a sound. **No partner field,
no pair id, no group.**

**Engine pairing exists, but it is runtime-geometric and sliding-only.**
`CDoor::CheckForDoubleDoor()` (`Door.cpp:1829`) returns immediately (clearing any
pairing) unless `m_nDoorType == DOOR_TYPE_SLIDING_HORIZONTAL`; the header comment on
the partner pointer says the same (`Door.h:322`, `m_OtherDoorIfDouble`: "currently only
used for sliding doors"). The partner is *derived*, never authored: expected partner
origin = own origin + 2 × doorWidth along the slide-side direction (width =
max(−bboxMin.x, bboxMax.x)), then a sphere search of radius doorWidth around that
expected origin. A candidate must pass `CheckIfCanBeDoubleWithOtherDoor`
(`Door.cpp:1484`): same door type, not already paired to a third door, and orientation
tests (same-direction models ⇒ start quaternions ~180° apart, cosHalfAngle ≤ 0.0872;
opposite-direction models ⇒ cosHalfAngle ≥ 0.996). Detection runs **lazily**: only
from `DetermineShouldAutoOpen` (`Door.cpp:3567–3584`), when a leaf has actually decided
to auto-open and its CHECKED_FOR_DOUBLE flag is unset; a successful detection sets
`DOOR_CONTROL_FLAGS_DOUBLE_DOOR_SHOULD_OPEN` on the partner, consumed in the partner's
own `DetermineShouldAutoOpen` (`Door.cpp:3354`). Consequences, stated once because the
rest of this half leans on them:

- Hinged (standard) doors — the bulk of the station/jail catalog — have **no engine
  pairing at all**.
- Sliding pairs are detected only when a leaf auto-opens, and the pairing exists
  **solely to co-open**. It never co-locks. Lock state is strictly per-leaf in every
  code path in this file.

**What identity a lock command addresses:** a *model hash + a position*, resolved to
the closest matching door object (§1.3). There is no door handle, no door id, and no
pair identity a script can address. `DoorTuning` (`DoorTuning.h/.cpp`, read whole)
changes none of this: it is per-model *behaviour* tuning (auto-open volume offset and
radius modifier, auto-open rate, breakable-by-vehicle, breaking impulse, latch-shut,
mass multipliers, rotation limits) held by `CDoorTuningManager` keyed by model name.
No pairing data, no lock data.

## 1.2 Lock states

The script-facing state space is `DoorScriptState` (`Door.h:389`):

| Value | Meaning |
|---|---|
| `DOORSTATE_INVALID` (−1) | no state / pending cleared |
| `DOORSTATE_UNLOCKED` | unlocked |
| `DOORSTATE_LOCKED` | locked |
| `DOORSTATE_FORCE_LOCKED_UNTIL_OUT_OF_AREA` | locked until the area is vacated |
| `DOORSTATE_FORCE_UNLOCKED_THIS_FRAME` | one-frame force |
| `DOORSTATE_FORCE_LOCKED_THIS_FRAME` | one-frame force |
| `DOORSTATE_FORCE_OPEN_THIS_FRAME` | one-frame force |
| `DOORSTATE_FORCE_CLOSED_THIS_FRAME` | one-frame force |

`CDoorSystemData::GetLocked()` (`Door.h:692`) is true for LOCKED,
FORCE_LOCKED_UNTIL_OUT_OF_AREA, and FORCE_LOCKED_THIS_FRAME. There is **no "ajar"
state** in this enum: openness is a separate continuous quantity (the door ratio),
orthogonal to lock state. "Broken/damaged" likewise exists only as flags on
`CDoorSystemData`, not as lock states. "Hold-open" is a flag on the system record, not
a state.

On the live entity, "locked" is not a ratio state — it is **physics-fixed**.
`CDoor::ScriptDoorControl(bLock, openRatio, …)` (`Door.cpp:2732`): locking sets the
target ratio and calls `SetFixedPhysics(true)`; unlocking calls
`SetFixedPhysics(false)`. `ProcessDoorBehaviour` early-outs entirely when any fixed
flag is set (`Door.cpp:3043`). ScriptDoorControl also converts the door type between
the automatic variants (`_STD` etc.) and the script-controlled variants (`_SC`) when
the commanded ratio is non-zero / zero (`Door.cpp:2756–2772`) — a script-locked door
stops being an automatic door until a script command converts it back.

**Transitions are not governed by a legality table.** `CDoorSystemData::SetState` and
`SetPendingState` (`Door.cpp:5970` / `:5981`) are plain assignments; what governs a
transition is the application logic in `CDoorSystem::SetPendingStateOnDoor`
(`Door.cpp:5281`), applied at stream-in / link time, which includes one safety rule for
`DOORSTATE_LOCKED`: the player must be ≥ 3 m away, the door fully closed (ratio
≤ 0.005), and the lock must not trap the player inside the door's interior proxy.
Any state may follow any state; the pending mechanism exists so a state commanded
while unstreamed can be applied when the door streams in.

## 1.3 The two natives v5 uses, at engine level

v5's apply primitive (`ApplyDoorBoth`, `src/doorlock.cpp`) is, for every leaf:

1. `SET_STATE_OF_CLOSEST_DOOR_OF_TYPE(model, coords, locked, 0.0f, false)`
2. `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE(model, coords, locked, 0.0f, 0.0f, 0.0f)`

**`SET_STATE_OF_CLOSEST_DOOR_OF_TYPE`** (`game/script/commands_object.cpp:2491`) calls
`CDoor::ChangeDoorStateForScript(hash, pos, NULL, addToLockedMap=false, lockState,
openRatio, removeSpring)`. **It writes no record to either door-system map.** Its
effect is entirely on whatever it finds *now*: if it finds only the placement dummy
(unstreamed), see below; if it finds the live `CDoor`, it drives `ScriptDoorControl`
directly (with the smooth-lock behaviour below).

**`SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE`** (`commands_object.cpp:2599`) computes
`bSmoothLock = bLockState` unless |openRatio| > SMALL_FLOAT (v5 passes 0.0, so locking
is always smooth, unlocking never is), then calls `ChangeDoorStateForScript` with
**addToLockedMap=true**, and **only if the result is not SUCCESS** (no door found
streamed) calls `CDoorSystem::SetLocked(scriptPosition, …)` itself. If the door *was*
found, `ChangeDoorStateForScript` writes the locked-map record from the **entity's
actual position** — preferring a related dummy's position when one exists
(`Door.cpp:2929–2946`).

**`ChangeDoorStateForScript`** (`Door.cpp:2801`) is the shared core:

- The search position is **rounded to whole metres** per axis
  (`Floorf(pos + 0.5)`, `Door.cpp:2822–2825`).
- Search radius is `GetScriptSearchRadius` (`Door.cpp:2998`): **1.0 m base**, plus
  max(−min.x, max.x) for sliding-horizontal doors, plus bbox height for
  sliding-vertical, plus half width + full height for garage doors.
- `FindClosestDoor` (`Door.cpp:4546`) iterates `ms_doorsList`, matches the **model-info
  pointer exactly**, and returns the closest door within the radius, measured at the
  entity's **current transform position** — for a slid-open sliding door that is the
  *displaced* position, which is why the radius is inflated for sliders and garages.
  Fallback if no door object matches: `GetPointerToClosestMapObjectForScript`.
- **Dummy path:** if the found object is the placement dummy (door unstreamed), the
  function sets only the dummy's `IS_FIXED` base flag to the lock value and returns
  SUCCESS (`Door.cpp:2870–2874`). No ratio, no system record from this path — and
  because the result *is* SUCCESS, the `SET_LOCKED_UNSTREAMED` fallback in the command
  does not run either (see Finding D-3).
- **Live path:** with smooth lock, if the door is open or not fixed, the command first
  calls `ScriptDoorControl(false, currentTargetRatio)` and sets the LOCK_WHEN_CLOSED
  flag; `ProcessDoorBehaviour` (`Door.cpp:3087–3111`) then walks the target ratio to 0
  at the effective auto-open rate and calls `SetFixedPhysics(true)` once
  `IsDoorShut()`. A "lock" of an open door is therefore a *close-then-fix* sequence
  executed by the door's own behaviour pass, not an instantaneous state write. Without
  smooth lock, `ScriptDoorControl` is called directly with the commanded values.

**`CDoorSystem::SetLocked`** (`Door.cpp:5080`): if the passed door already has system
data, that record is used; otherwise the key is `GenerateHash32(position)` and the
entry is created via `AddDoor(position, modelHash)` if absent; then target ratio,
unsprung, auto rate/distance are set, pending state is cleared to INVALID, and the
state is set to LOCKED or UNLOCKED. **It reuses an existing cell entry without any
model check.**

**`GenerateHash32`** (`Door.cpp:5715`): x and y are quantized to **1 m cells**
(floor(pos + 0.5) after the world offset); **z is quantized to 4 m buckets**
((floor(z + 0.5) + 200) / 4 — the code comment says "4m accuracy"); the key packs
z<<24 | y<<12 | x. **The key is position only. There is no model component.**

**`AddDoor(pos, modelHash)`** (`Door.cpp:4976`): on a position-hash miss it tries
`FindDoorSystemData(pos, modelHash, 0.5f)` (the comment says "within 20 cm"; the radius
actually passed is 0.5f) and can **adopt an existing nearby entry and re-key it** —
moving it to the new position hash in both maps.

**Stream-in application** — how a locked-map record reaches a door that streams in
later — has two paths, and they differ in rigour:

- `CDoorSystem::LinkDoorObject` (`Door.cpp:5187`; called from `AddPhysics`,
  `Door.cpp:1006`): if the door is not already linked, it looks data up via
  `FindDoorSystemData(doorPos, modelHash, GetScriptSearchRadius)`; if a nearer door
  already holds the entry, the nearer door keeps it; a non-UNLOCKED state is then
  applied as pending via `SetPendingStateOnDoor` (`Door.cpp:5281`), including the
  SP safety rule of §1.2.
- `EnforceLockedObjectStatus` (`Door.cpp:357`): looks up `GetDoorData(entity)` — the
  locked map by the entity's **current** position hash (`Door.cpp:5174`) — and applies
  locked / target / unsprung **only if the entry's stored model hash equals the door's
  model hash**. This is the one model-checked read path.

`CDoorSystem::Update` (`Door.cpp:5506`) iterates **only `ms_doorMap`** (script-registered
doors) for pending states and removals. Locked-map entries are applied at link/enforce
time, not per frame — which is precisely the gap v5's own enforcement pass exists to
close (§1.5, Finding D-2 context).

## 1.4 Pairing risk — what the ±2.8 m fan can get wrong

The game has no pairing data for the fan to consult (§1.1): for hinged doors there is
no authored pairing *anywhere* — not in placement, not in tuning, not in the door
system. The only pairing the engine ever computes is its own sliding-door co-open
derivation, and its acceptance test (`CheckIfCanBeDoubleWithOtherDoor`, `Door.cpp:1484`)
is strictly stronger than the fan's: same door type, not already paired elsewhere, an
expected partner origin derived from the leaf's own width, and quaternion orientation
tests. The fan (shipped, `src/doorlock.cpp`) tests none of these: at the toggle press
it probes ±2.8 m (`kDoorFanLength`) along the targeted leaf's plane from the leaf's
bbox centre, with two object-flagged LOS probes, and accepts **any catalog-model hit**
as the partner.

Against that, the concrete wrong-pair cases, by construction:

- **Unrelated neighbour.** A single door standing within 2.8 m along the target leaf's
  plane — a side door of an adjacent cell, a corridor door continuing the same wall —
  is adopted as a "partner" and locked/unlocked with the target. The engine's own test
  would reject it (wrong expected origin, wrong orientation); the fan has no test to
  reject it with.
- **Three-or-more-leaf sets.** The fan pairs at most two leaves per press. In a
  three-leaf frontage, pressing leaf A pairs A+B; leaf C keeps its own state until it
  is itself targeted or disagrees at its own press. There is no set identity in v5's
  records (each leaf is an independent record) and none in the game to borrow.
- **Asymmetric pairs.** The probe length is fixed at 2.8 m from the *targeted* leaf's
  centre. Pressing the narrow leaf of an asymmetric pair can miss a wide partner whose
  centre lies beyond 2.8 m; pressing the wide leaf finds the narrow one. The failure is
  directional by construction — the engine's derivation scales the expected origin by
  the leaf's own width (2 × doorWidth); the fan's does not scale at all.
- **Sliding pairs.** For sliding doors the engine's expected-origin derivation uses the
  leaf width and the slide direction; the fan probes along the leaf's *plane* from its
  centre, which for a slider is a different line than the slide axis the engine would
  use, and a slid-open leaf's centre is displaced from its placement position (the same
  displacement `GetScriptSearchRadius` inflates for). The fan's geometry is least
  aligned with the engine's exactly where the engine does have a pairing notion.

v5 does log the fan's verdict per press to stations.txt (hit / blocked / miss / nr, and
"fan unavailable" when its sensors are missing) — the failure modes above are at least
observable after the fact. They are not preventable inside the fan's current criterion.

## 1.5 v5 audit — mishandled by construction

**Finding D-1 — The locked map's key can alias two different doors onto one record;
v5 cannot represent them apart at the engine layer.**
Shipped behaviour: v5 keeps its own records keyed by model + coordinates rounded to
0.1 m (`DoorRound01`), so v5 itself can hold two nearby doors as distinct records, and
applies each through the two natives. Source fact: the engine's persistence for those
applies is the locked map, keyed by `GenerateHash32` — a 1 m × 1 m × **4 m** position
cell with **no model in the key** (`Door.cpp:5715`), and `SetLocked` reuses an existing
cell entry **without a model check** (`Door.cpp:5080`). `AddDoor` can additionally
adopt and re-key a nearby entry (`Door.cpp:4976`). Consequence: two different doors
whose positions fall in the same cell — stacked floors inside one 4 m z-bucket, or two
doors under a metre apart — share one engine record; the last write wins for both at
the engine layer, while v5's own records continue to claim they are independent.
`EnforceLockedObjectStatus`'s model check (`Door.cpp:357`) limits which door a shared
record is *applied* to at enforce time, but `FindDoorSystemData` adoption at link time
(`Door.cpp:5187`) has no equivalent guard. This is the streamed/unstreamed boundary
risk in its precise form: not that state is lost, but that two v5 records can be backed
by one engine record.

**Finding D-2 — v5's persistence for a streamed door rests on one native's record plus
its own enforcement pass; the first native contributes no persistence at all.**
Shipped behaviour: `ApplyDoorBoth` always calls both natives, and a round-robin
enforcement pass (≤ 8 records/tick within 80 m) re-applies state continuously. Source
fact: `SET_STATE_OF_CLOSEST_DOOR_OF_TYPE` writes **no** door-system record
(`commands_object.cpp:2491`, addToLockedMap=false) — for a streamed door its entire
effect is the immediate `ScriptDoorControl`, which the door's own behaviour,
streaming, or any other script's door command can supersede; and `CDoorSystem::Update`
never re-applies locked-map entries per frame (`Door.cpp:5506`). Consequence: the
two-native apply reads as redundancy but is not — remove the enforcement pass and a
streamed door's v5 state would be exactly as durable as the last
`SET_LOCKED_UNSTREAMED` record and nothing more. As shipped this is sound (the
enforcement pass exists and is the real persistence mechanism for streamed doors), but
it is a property of v5's supervision, not of the natives — the same class of fact
Part 2 establishes for EMS.

**Finding D-3 — The dummy path short-circuits the locked-map write.**
Shipped behaviour: v5 applies state to unstreamed doors through the same
`ApplyDoorBoth`, and its unstreamed enforcement pattern re-applies on a ≥ 1 s cadence.
Source fact: when `ChangeDoorStateForScript` finds the placement **dummy**, it sets
only the dummy's `IS_FIXED` flag and returns SUCCESS (`Door.cpp:2870–2874`); because
the result is SUCCESS, `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE`'s own fallback — the
`CDoorSystem::SetLocked` call that would create a locked-map record — **does not run**
(`commands_object.cpp:2599`). Consequence: for a door addressed while unstreamed, the
state lives on the dummy's flag alone. The dummy is the persistent map object, so the
flag survives streaming cycles (the ctor/dtor swap at `Door.cpp:158`/`:179` preserves
it), and on stream-in `AddPhysics` applies `IS_FIXED` from that flag — but no target
ratio, unsprung, or auto-rate record exists for the door, and any flow that expected
the locked-map record (D-1's cell) will not find one. v5's records claim a full apply
happened; at the engine layer, for this path, only the fixed flag was written.

**Finding D-4 — v5's default-unlock overrides placement-authored `startsLocked`, by
policy, and the record cannot say so.**
Shipped behaviour: doors are **unlocked by default** — first acquisition of an
untracked door silently applies unlock through both natives and records
{locked=false}; the state is never seeded from the game's own door state.
Source fact: placement can author a door locked (`m_startsLocked`, `Door.h:30`,
applied in `AddPhysics`, `Door.cpp` ~970–996). Consequence: for any catalog door the
player targets, v5's first touch overwrites an authored-locked door to unlocked and its
record thereafter describes v5's policy, not the placement's data. This is
StarkillerVv's declared rule ("unlocked by default"), recorded here as a
policy-vs-data divergence, **not** as a defect — but it is by construction: v5 has no
representation for "the game had this locked before I arrived."

**Finding D-5 — The fan can leave a pair split, and nothing re-syncs it.**
Shipped behaviour: pairing is derived **at the toggle press only**; the partner gets
its apply and its own record in the same tick; afterwards each leaf is enforced
independently from its own record. Source fact: the game offers no pair state to
reconcile against (§1.1 — co-open signal only, sliding only, and a physics-fixed locked
leaf makes the co-open signal moot while locked). Consequence: any press where the fan
misses (asymmetric pair from the narrow side, three-leaf set, occluded probe) leaves
the two leaves with opposite records, and v5's enforcement will then *maintain* the
split indefinitely — each leaf is being correctly enforced to a different state. The
split is only healed by a later press on the missed leaf. This is the pairing risk of
§1.4 in its shipped form: not a wrong lock, a durably maintained disagreement.

**Finding D-6 — v5's identity resolution and the engine's can pick different doors.**
Shipped behaviour: v5 targets by gameplay-camera LOS raycast (12 m, 150 ms aim grace)
with a chunked `GET_CLOSEST_OBJECT_OF_TYPE` catalog sweep as fallback, gates
acquisition to the same floor (|dz| ≤ 1.6 m), and verifies before fanning that the
live handle's model and rounded coordinates still match the record. Source fact: the
natives resolve independently — whole-metre-rounded position, exact model-info pointer,
closest within the script search radius at the entity's *current* transform
(`Door.cpp:2801`, `:2998`, `:4546`). Consequence: in a dense run of same-model doors
(a cell block), v5 can identify leaf A while the native's closest-match resolves leaf
B; v5's subsequent record, sphere marker, and fan are all about A, and the engine
applied B. The fan identity guards check v5's own target, not the native's resolution.
Bounded in practice by the 1.5 m interaction range (both resolutions must be within
~1.5 m of the player to matter), but it is a by-construction gap, not a tuning one.

**Items checked and found clean:** v5 uses no door native outside the two above for
apply; it never calls the registration family, so it does not interact with
`ms_doorMap` or `CDoorSystem::Update` at all. The smooth-lock close-then-fix sequence
(§1.3) matches how v5 locks (it always passes ratio 0.0, so locking is always the
smooth path) — a v5 lock of an open door closes it first by the door's own behaviour
pass, which is the engine's designed behaviour, not a v5 anomaly. Door-type conversion
to the `_SC` variants under script control is likewise the engine's own consequence of
script locking and affects any script caller equally.

---

# PART 2 — EMS

Game sources read: `game/task/Service/Medic/TaskAmbulancePatrol.cpp` (2,900 lines,
whole) + `TaskAmbulancePatrol.h`; the dispatch side in
`game/game/Dispatch/DispatchServices.cpp` and `game/game/Dispatch/Orders.h` /
`Incidents.h`.

LSPDNX sources read: the Better EMS layer in `src/backup_pursuit.cpp` (current
9a992f69 line numbers cited), `docs/G04-FIX-REPORT.md`, and
`docs/G10-CORONER-AUDIT.md` for the shipped reasoning.

## 2.1 The game's medics, as coded

**There is exactly one medic task.** `game/task/Service/Medic/` contains a single task
family: `CTaskAmbulancePatrol`, an FSM clone task (`TaskAmbulancePatrol.h`) whose
states run Start, Resume, Unalerted, ChoosePatrol, RespondToOrder, PatrolInVehicle,
PatrolAsPassenger, PatrolOnFoot, GoToIncidentLocationInVehicle, StopVehicle,
GoToIncidentLocationOnFoot, GoToIncidentLocationAsPassenger, PullFromVehicle,
ExitVehicleAndChooseResponse, PlayRecoverySequence, HealVictim, ReturnToAmbulance,
SuperviseRecovery, TransportVictim, TransportVictimAsPassenger, ReviveFailed,
WaitForBothMedicsToFinish, WaitInAmbulance, Finish. There are **no separate
treatment or transport tasks** — what LSPDNX models as treat / load / transport phases
are states inside this one FSM, and (see below) two of them are vestigial.

**Dispatch trigger and shape.** Medics are not spawned by scripts; they are a
*dispatch service*. An injury incident (`CInjuryIncident`, `Incidents.h:335`) is
created by the incident system for an injured/dead ped. `CAmbulanceDepartmentDispatch`
(`DispatchServices.cpp`) reserves **2 peds and 1 vehicle** per incident
(`CInjuryIncident::NumPedsPerDispatch = 2`, `Incidents.h:342`;
`GetNumNetResourcesToReservePerIncident`, `DispatchServices.cpp:4253`).
`AssignNewOrders` (`DispatchServices.cpp:4209`) creates one `CAmbulanceOrder`
(`Orders.h:309`) per resource entity and registers it with the order manager; each
medic ped's intelligence then carries that order, and `CTaskAmbulancePatrol` reads it
via `HelperGetAmbulanceOrder()` (`TaskAmbulancePatrol.cpp:2260` ff.). If no ambient
medic is available, `SpawnNewResources` (`DispatchServices.cpp:4260`) spawns the
ambulance around the player (`CDispatchSpawnHelper`), seats driver + passenger, and on
spawn failure sets a 2 s retry timer and increments the incident's spawn attempts —
**exceeding the attempt cap clears the incident entirely**
(`CIncidentManager::ClearIncident`). Response timing is zone-based
(`GetTimeBetweenSpawnAttempts`, `DispatchServices.cpp:4339`: the zone's
`m_lawResponseDelayType`, default `AMBULANCE_RESPONSE_DELAY_MEDIUM`). A ped is
eligible for an order only if it is population-random, is `PEDTYPE_MEDIC`, and its
vehicle does not already contain an alive victim (`GetIsEntityValidForOrder`,
`DispatchServices.cpp:4224`).

**Destination and routing.** The destination is the **incident's location**, not the
body's live position. On entering GoToIncidentLocationInVehicle
(`TaskAmbulancePatrol.cpp:770`), the medic sets `m_iTimeToLeaveBody` to a random
3000–4000 ms, turns the siren on, marks itself on duty, records the emergency vehicle
and driver on the order, and refines the destination through `GetBestPointToDriveTo`
(`TaskAmbulancePatrol.cpp:2632`): the closest road node to the incident within 40 m,
walked forward up to 10 nodes / 30 m along the road direction, rejecting water, ped,
parking, open-space, junction, and traffic-light nodes. Driving is a vehicle-mission
subtask at cruise speed 15.0 with arrival distance 10.0 and
AvoidCars | SteerAroundPeds | ForceJoinInRoadDirection flags.

**Arrival is tolerance-based, and the tolerance is generous.** The drive is considered
arrived at XY < 60 m with z within `ACHIEVE_Z_DISTANCE`. Within 40 m and stopped, the
FSM moves to StopVehicle (`TaskAmbulancePatrol.cpp:979`), which re-checks the same
60 m / z tolerances before letting anyone out.

**"Treating" is a scenario, and it cannot succeed.** On exiting, the two medics
arbitrate through the order: the first to register (or the order's designated
responding ped) becomes the reviver (`ExitVehicleAndChooseResponse_OnEnter`,
`TaskAmbulancePatrol.cpp:1215` — arrival order, first-come, exactly one
`SetRespondingPed` winner); the other supervises. The reviver plays
**PlayRecoverySequence**: walk to a scenario point 1.0 m from the victim's pelvis and
run the `CODE_HUMAN_MEDIC_TEND_TO_DEAD` scenario (`TaskAmbulancePatrol.cpp:1283` ff.),
with navmesh blocking bounds placed around the body for the duration. If the scenario
finishes with the medic more than 3.0 m from the incident location, the attempt is
abandoned as unreachable (order finished, incident addressed, ReturnToAmbulance). On
success it enters **HealVictim — which is a stub**: "We no longer heal the victim so
play the revive fail scenario" (`TaskAmbulancePatrol.cpp:1515` region), transitioning
unconditionally to **ReviveFailed**, which plays `CODE_HUMAN_MEDIC_TIME_OF_DEATH` and
then waits for the partner. The supervisor kneels (`CODE_HUMAN_MEDIC_KNEEL`,
SuperviseRecovery) and watches the reviver's state; if the reviver dies or vanishes,
`UpdateCheckForNewReviver` (`TaskAmbulancePatrol.cpp:2260`) lets the supervisor
**greedily assume reviving duties** — the game's medics re-assign the treating role
among themselves; no external supervisor does it.

**There is no patient loading.** `ALLOW_PULL_VICTIMS_FROM_VEHICLES` is 0
(`TaskAmbulancePatrol.cpp:2130` region): a victim inside a vehicle gets a walk-up,
a look, incident marked addressed, and the medics leave. **TransportVictim exists but
is unreachable as a treatment outcome**: it is entered only from ChoosePatrol when the
medic's vehicle *already* `HasAliveVictimInIt()` (`TaskAmbulancePatrol.cpp:595`), and
its content is a siren-on wander drive (`CTaskCarDriveWander` at double cruise speed)
with no hospital destination and no unload — it ends only when a new unaddressed order
interrupts it. In the shipped game flow, the medic lifecycle for a body is:
**respond → tend-to-dead scenario → time-of-death → wait for partner → return to
ambulance → WaitInAmbulance / ChoosePatrol**. The body stays where it lies. (What
removes bodies in the shipped game is population/cleanup, not the medics.)

**Clearing — what makes a medic unit leave.** Every exit runs through the order, not
through a supervisor: `MarkPedAsFinishedWithOrder` (`TaskAmbulancePatrol.cpp:410`)
calls `pOrder->SetEntityFinishedWithIncident()`; `ReturnToAmbulance_OnEnter` marks the
incident addressed and marks the ped finished *on entry*. A medic whose order
disappears falls back to ChoosePatrol from almost every state (order-NULL checks head
RespondToOrder, StopVehicle, both GoTo states, SuperviseRecovery, PlayRecoverySequence)
— the task is **self-recovering by construction**: lose the order, lose the incident,
partner dies, vehicle unreachable — each has a coded route back to patrol or to
State_Finish, whose default after abort is State_Resume
(`GetDefaultStateAfterAbort`, `TaskAmbulancePatrol.h`). When the task finishes, the
ped reverts to its default decision maker (restored in `CleanUp`,
`TaskAmbulancePatrol.cpp:351`); the medics remain in the world as ambient
`PEDTYPE_MEDIC` peds and their vehicle as an ambient vehicle. Nobody despawns them;
dispatch may re-order the same peds for the next incident. Per-frame, `ProcessPreFSM`
(`TaskAmbulancePatrol.cpp:94`) also sets far-cull flags on the medic and the victim so
an active response is not culled mid-incident.

## 2.2 The game's own stuck / abandon modes

The game's medics are never *stranded the way LSPDNX's could be* — but they abandon,
by design, in named places. These are the cases a supervision layer exists for, so
they are listed precisely:

- **Unreachable body (drive):** if the drive subtask finishes within tolerance but
  `CheckBodyCanBeReached(victim)` fails — a capsule obstruction test across the two
  standing positions beside the pelvis (`TaskAmbulancePatrol.cpp:2287`) — the medic
  waits out `m_iTimeToLeaveBody` (~3–4 s), then marks itself arrived + finished, marks
  the incident **addressed**, and finishes (`TaskAmbulancePatrol.cpp:819` ff.). If the
  drive finished *outside* tolerance, the same abandonment fires immediately ("The
  ambulance isn't able to get to this dead body, finish").
- **Unreachable body (parked):** StopVehicle repeats the check with the same wait and
  the same addressed-and-finish outcome (`TaskAmbulancePatrol.cpp:979`).
- **No route on foot:** `IsUnableToFindRoute()` in GoToIncidentLocationOnFoot,
  PlayRecoverySequence, SuperviseRecovery, or ReturnToAmbulance ⇒ order finished,
  incident addressed, return/patrol (`TaskAmbulancePatrol.cpp:1124`, `:1283`, `:1684`,
  `:1529` regions).
- **Body moved:** if the victim's pelvis moves > 0.2 m² (squared) from the recorded
  position (`HasBodyMoved`, `TaskAmbulancePatrol.cpp:2346`), both the reviver and the
  supervisor abandon to ReturnToAmbulance.
- **Too far after the scenario:** reviver finishing the tend scenario > 3.0 m from the
  incident location ⇒ addressed + finished + return.
- **Victim in a vehicle:** pull-from-vehicle is compiled out; the medics walk up, mark
  addressed, and leave (§2.1).
- **Partner coordination waits:** WaitForBothMedicsToFinish
  (`TaskAmbulancePatrol.cpp:1922`) waits while the partner is in PlayRecoverySequence /
  HealVictim / SuperviseRecovery / ReviveFailed, gated by its own randomised
  0–2000 ms leave timer; WaitInAmbulance (`:2039`) waits for a partner whose patrol
  task is in any state other than PatrolOnFoot, and a passenger whose driver died
  swaps toward the driver role via ReturnToAmbulance. These waits are state-polling,
  not event-driven — a partner stuck in a listed state holds the other medic until the
  partner's own state exits.
- **Spawn exhaustion:** dispatch gives up on the *incident*, not the unit — after the
  spawn-attempt cap, the incident is cleared and no unit is ever created
  (`DispatchServices.cpp:4260` region).
- **Incident addressed by someone else:** a passenger medic whose incident becomes
  addressed en route finishes its order and goes to State_Finish
  (`TaskAmbulancePatrol.cpp:1056` region) — first unit to address an incident retires
  the others' interest in it.

Note the asymmetry with LSPDNX: in the game's design the **incident** is the durable
object and units are interchangeable resources attached to it; abandonment marks the
*incident* addressed and releases the unit back to the pool. A game medic therefore
cannot leak: every path either keeps its order, finishes its order, or loses its
order and patrols.

## 2.3 The LSPDNX supervision assumptions, as shipped

From `src/backup_pursuit.cpp` (9a992f69) and the two reports:

- **A1 (G-04's premise).** LSPDNX dispatches its *own* ambulance/fire units through
  the Backup registry (ground slots of `g_bk.units[5]`, no eviction), stamps them with
  the incident serial (`u.emsSerial = e.serial`, `backup_pursuit.cpp:3385`, `:3427`
  region), and drives them with its own incident machine. The Backup supervisor
  deliberately defers: service units that are EMS-stamped skip the generic work-timer
  logic (`backup_pursuit.cpp:1213-1215`). Assumption: **if the incident machine
  forgets a unit, nothing anywhere recovers it** — and pre-G-04, the three abort exits
  (ambulance stood down; phase-0 180 s timeout; phase-1 180 s work timeout) did exactly
  that. G-04's fix: `EmsDismissIncidentUnits()` (`backup_pursuit.cpp:3932`), serial-gated
  via the pure `EmsUnitOwned` seam (`:3128`), called before every abort reset
  (`:3971`, `:3982`, `:4041`).
- **A2 (cadence).** The incident machine runs on a **500 ms** cadence (`kEmsTickMs`,
  `backup_pursuit.cpp:2900`; `EmsTick`, `:3938`) and its transitions — arrival bands,
  treat timers, load, transport, clearing — are all evaluated on that tick.
- **A3 (treatment model).** LSPDNX implements a real treatment outcome the game does
  not have: patients are scanned and registered (`EmsScanPatients`, `:3485`; cap
  `kEmsMaxPatients = 8`, `:2896`; candidacy radius `kEmsPatientRadius = 50.0f` 2D,
  `:2897`), treated in registry order (G-14 I-B1 moved the player's registration ahead
  of NPCs), and a treated patient is **loaded**: `EmsLoadPatient` seats the patient in
  the ambulance and zeroes the registry's ped (`pat.ped = 0`, `:3598`) — from then on
  the unit's registry, not LSPDNX, owns the ped.
- **A4 (G-10's premise).** The coroner hand-off is a **singleton living outside the
  incident lifecycle**: `coronerBody / coronerSlot / coronerBodyAt` sit in the incident
  struct but reset/start never clear them; the coroner unit is a generic Backup unit,
  **never EMS-stamped**, so G-04's serial gate never covers it; the body watch in
  `EmsTick` releases the body when the coroner unit's slot frees or after a 5-minute
  cap. Pre-fix, the clearing pass could select the retained coroner body as an ordinary
  patient (overwrite-orphan) and double-count it in the post-scene report. Shipped fix
  (Option 1 + 3(a)): the `coronerBody` exclusion in `EmsCandidateAtScene` and the
  `e.coronerBody == 0` grant guard in `EmsBeginClearing` (`:3869`).
- **A5 (work point).** Every generic service unit reads its work point through
  `EmsCoronerBodyPed()` — the retained EMS body is preferred over the callout A3 body —
  so the hand-off state influences units that have no EMS stamp at all.

## 2.4 Divergence table

| # | LSPDNX assumption | Verdict | Game fact |
|---|---|---|---|
| 1 | EMS units can be stranded by abort paths and need an external, serial-gated dismissal (A1, G-04) | **NOT ADDRESSED by the game's design — LSPDNX supervises something the game never promised** | The game's medics cannot strand because the *task* owns the lifecycle: order loss, unreachable body, no route, and partner death all have coded routes to Finish/patrol (§2.2), and dispatch clears the incident itself on spawn exhaustion. That self-recovery exists only inside `CTaskAmbulancePatrol` + the order system. LSPDNX's units are script-spawned Backup units running script tasks — they are not `PEDTYPE_MEDIC` population peds carrying a `CAmbulanceOrder`, so none of the game's recovery machinery applies to them. The stranding G-04 fixed was real, and the fix's shape (an owner-side sweep keyed by incident serial) mirrors the game's own principle — the incident owns the units — re-implemented because the game's implementation is not reachable from a script. |
| 2 | The clearing pass can double-book a body held by the coroner hand-off (A4, G-10) | **NOT ADDRESSED** | The game has no coroner, no hand-off, and no clearing pass: its medics never take custody of a body at all (§2.1 — HealVictim is a stub; the body stays). A double-booking between two LSPDNX subsystems has no game counterpart to confirm or contradict. The G-10 defect and its singleton-exclusion fix are entirely intra-LSPDNX. |
| 3 | Patients are treated in registry order (A3; G-14 I-B) | **CONTRADICTED as a model of the game; LSPDNX-only by design** | The game has no patient registry and no queue: one incident = one victim entity (`CInjuryIncident` carries a single entity), 2 medics, and the *treating role* is arbitrated by arrival — first medic to register as responding ped treats, the other supervises, with greedy re-assignment if the reviver dies (`UpdateCheckForNewReviver`, `TaskAmbulancePatrol.cpp:2260`). Multi-patient scenes, an 8-patient cap, a 50 m candidacy radius, and registration order are all LSPDNX constructions with no game analogue. G-14's I-B1 ruling (player registered before NPCs) therefore stands or falls as LSPDNX policy; the game offers no precedent either way. |
| 4 | A 500 ms supervision cadence sees every transition it needs (A2) | **NOT ADDRESSED** | The game's FSM is per-frame and state-polling (partner waits poll the partner's FSM state every frame, §2.2). Nothing in the game validates or invalidates a 500 ms cadence for LSPDNX's machine, because LSPDNX's transitions (bands, treat timers, phase timeouts at 180 s) are its own. The one game-side observation: the game's own coordination waits are exactly the kind of state-polling that can hold a unit indefinitely when the partner wedges in a listed state — LSPDNX's phase timeouts (the 180 s abort exits of A1) are the mechanism the game *lacks* an equivalent of inside the task (its backstop is incident-level: addressed flags and dispatch clearing). |
| 5 | A loaded patient's ped can be handed to the game (`pat.ped = 0`) and the unit's registry owns it from there (A3) | **CONTRADICTED in mechanism** | The game has no load-patient mechanism to hand a ped *to*: medics never seat a victim (§2.1). `TransportVictim` — the only transport state — starts from a victim already in the vehicle and merely wanders. LSPDNX's hand-off works (shipped, hardware-exercised) because seating a ped in a vehicle is a generic script capability, not because any game medic system receives the patient. The assumption as G-04/G-10 state it — after the zeroing, LSPDNX's EMS machine no longer tracks that ped and the Backup unit registry is the owner — is accurate about LSPDNX's own bookkeeping; it should not be read as the game providing a transport system underneath. |
| 6 | The coroner unit needs no EMS stamp because the hand-off watch supervises it (A4/A5) | **NOT ADDRESSED** | There is no coroner in the game. The nearest game analogue — a unit working a body outside the incident that dispatched it — does not exist: a game medic's body is always its order's incident entity. |
| 7 | EMS supervision must supply arrival, treatment, and clearing behaviour for its units (whole layer) | **CONFIRMED as a necessity — by absence** | Everything LSPDNX's layer does — dispatch bookkeeping, arrival bands, treat timing, loading, clearing, dismissal — corresponds to something the game does *inside* `CTaskAmbulancePatrol` + `CAmbulanceDepartmentDispatch` for its own incidents, none of which is exposed to a script-driven caller: there is no script command that creates a `CInjuryIncident`, assigns a `CAmbulanceOrder`, or attaches the medic FSM to a script-spawned crew. LSPDNX re-implements the service because the game's version is not callable, not because it was overlooked. |

## 2.5 Re-implementation, and assumptions the game does not have

**LSPDNX re-implements, perforce:** dispatch (Backup registry + serial stamping vs
`AssignNewOrders` + order manager), destination/arrival supervision (bands vs
`GetBestPointToDriveTo` + tolerance checks), role arbitration (registry order vs
first-arriver responding-ped), abandonment (180 s phase timeouts + serial-gated
dismissal vs addressed-and-finish inside the task), and clearing (the clearing pass vs
ReturnToAmbulance → patrol). In each case the game's version exists but is reachable
only by being a population medic with an engine order.

**LSPDNX assumes from the game that the game does not have:**

- **Successful treatment.** The game's HealVictim is a stub that always fails
  (`TaskAmbulancePatrol.cpp:1515` region: "We no longer heal the victim"). LSPDNX's
  treat outcome — a patient who recovers or is loaded for transport — is an LSPDNX
  invention (inherited from Better EMS's design), not a game behaviour being
  reproduced.
- **Patient transport to a destination.** The game has no hospital run: TransportVictim
  is a siren-on wander with no destination, entered only when a victim is already in
  the vehicle. LSPDNX's load-and-transport is its own construction on generic vehicle
  natives.
- **A coroner service.** No game system collects bodies. The G-10 hand-off, its
  5-minute watch cap, and the service-unit preference through `EmsCoronerBodyPed()`
  are LSPDNX-only; the "game's coroner" does not exist to diverge from.
- **Multi-patient incidents.** One game incident = one victim. LSPDNX's 8-patient
  registry, its scan order, and its 50 m candidacy radius have no game counterpart.

**Where the game's design does validate LSPDNX's choices:** the incident-owns-units
principle behind G-04's serial gate is exactly the game's architecture (orders belong
to incidents; finishing is marked on the order). And the game's own abandon list
(§2.2) is the honest catalogue of what supervision is *for*: unreachable bodies,
routeless approaches, moved bodies, dead partners. LSPDNX's abort exits cover the same
ground from the supervisor side, plus the one failure the game structurally cannot
have — the supervisor itself forgetting a unit — which is what G-04 closed.

---

## Closing statement

This was a **desk pass only**: no code was written, no candidate was built, and the
LSPDNX tree was not edited — the 48-file `src/` manifest of the verified 9a992f69 tree
was hashed before the pass and re-verified byte-identical after it; the only files
written are this report and its root copy. The frozen candidate **9a992f69**,
**dc2eb6f0**, and the post-audit v2 line are all unaffected. **DoorLock v5 and the EMS
supervision layer remain in force exactly as shipped** until StarkillerVv rules on the
findings above.
