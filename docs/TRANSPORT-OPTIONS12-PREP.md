# TRANSPORT-OPTIONS12-PREP — Arrested transport options 1 + 2 (2026-10-20)

Analysis + spec ONLY — no code in this document's round. StarkillerVv's
orders via main chat 2026-10-20 02:16: "Prepare 1 and 2". Options 1 + 2
STACK on **option 3** (in flight in a parallel build: transport blip +
ETA feed + arrival watchdog/re-route + Cancel Transport row, applied to
every transport unit, van or bus). Everything below assumes option 3's
machinery exists exactly as specced there; where 1/2 need it, the hook
is named. When option 3 lands, the build brief for 1 + 2 is written
from this document.

Baseline read for this prep: `src/main.cpp` 38,718 lines (the
corner-hints lineage, pre-option-3 — option 3's edits were landing in
another agent's hands while this was written; line numbers below are
that baseline's and will drift by option 3's delta).

## The machine today (C3, shipped — CUSTODY.md "C3 — prisoner transport")

One singleton machine, `CustodyTransport g_ptx` (main.cpp:25627),
ticked from `CustodyTransportTick(officer, ready, now)` (main.cpp:25799,
called from the custody tick at 26696). Stages `PtxStage`
(main.cpp:25606): Load → Enroute → Walkup → Loading → Reenter →
ToDrop → Depart. The facts 1 + 2 build on:

- **Capacity 2, hard-coded in the struct**: `int32_t idx[2]; Ped
  ped[2];` — a second arrested prisoner can be committed while the
  unit is inbound/loading ("Transport will take this prisoner too");
  a third is refused ("Transport already pending"). Commit gates live
  in `CustodyTransportRequest` (main.cpp:25725): arrested base only,
  not seated/entering/tackled/releasing, record must exist
  (`CustodyRecordReady`).
- **One crew ped**: the driver, `CREATE_PED_INSIDE_VEHICLE` seat −1
  at spawn (main.cpp:25900 area, kPtxLoad leg). There is **no second
  crew ped anywhere in the machine** — no passenger officer exists
  today. Driver models: `s_m_y_cop_01` city / `s_m_y_sheriff_01`
  county (kCustodyCopCity/County, main.cpp:24038-39); vehicle follows
  the DELIVERY dropoff's county flag: POLICET city / SHERIFF2 county
  (`CustodyTransportVehModel`, main.cpp:24056).
- **Spawn**: 85 m behind the OFFICER (`kPtxSpawnBack`,
  `CustodyTransportSpawnPoint`), ground-snapped — the unit does NOT
  spawn at a station today. Drive-in `TASK_VEHICLE_DRIVE_TO_COORD`
  15 m/s (`CustodyTransportDrive`), arrive ≤ 9 m (`kPtxArriveDist`).
- **Walkup is vestigial**: at arrival the driver `TASK_LEAVE_VEHICLE`,
  then `TASK_GO_TO_ENTITY(driver, ped[0], −1, 1.2, 1.0, 2.0, 0)`
  (kPtxWalkup, main.cpp:25945) — and the moment he is within 2.5 m of
  the lead prisoner the machine goes straight to kPtxLoading and
  tasks the PRISONER to walk himself into the van
  (`TASK_ENTER_VEHICLE(lead, veh, −1, loading+1, …)`, rear seats 1
  then 2 only — `CustodyTransportSeated` checks seats 1/2 exactly).
  Nobody escorts anybody; the driver just stands there. **This is
  the exact seam option 2 replaces.**
- **Timeouts fail clean**: enroute 45 s → one relocate retry → fail;
  walkup 20 s → warp-fallback load still completes; per-prisoner
  enter 6 s → `TASK_WARP_PED_INTO_VEHICLE` → one 3 s confirmation
  beat → fail; delivery 90 s → one relocate retry → deliver in place.
  Fail = `CustodyTransportFail`: committed prisoners return via
  `CustodyToStanding`, unit released, feed "Transport unavailable".
  Option 3 adds its arrival watchdog/re-route on top of the enroute
  leg (superseding the bare relocate retry's role — the interaction
  is specced in §4 below).
- **Delivery**: nearest of the 5 `kCustodyDrops` (main.cpp:24008 —
  Vinewood, MRPD, Sandy, Paleto, LSIA; county flag on Sandy + Paleto),
  chosen at request time from the officer's position. On arrival
  (≤ 10 m) **every committed prisoner books in the same frame** via
  `CustodyBookRecord(idx, 2)` — arrests +1 each through the records
  backend, charges NOT auto-filed (the standing rule, CUSTODY.md C2).
  Then the driver wanders off with the booked prisoners aboard;
  release at > 120 m or 60 s.
- **Custody registry**: `kCustodyCap = 4` (main.cpp:24080),
  `CustodyEntry g_custody[4]`. States (main.cpp:24082): Free 0,
  Detained 1, Arrested 2, Held 3 (grab), Follow 4, Entering 5,
  Seated 6, Transport 7, Tackled 8, Releasing 9. A committed prisoner
  sits in `kCustTransport`; the supervision cadence maintains his cuff
  package there but never touches his tasks (the machine owns them).
- **The grab (cuff round, shipped)**: `CustodyGrabAttach(e, officer)`
  (main.cpp:24392) — `ATTACH_ENTITY_TO_ENTITY(ped, officer, bone 0,
  offset (0.55, 0, 0), rot 0, detach-on-dead TRUE, detach-on-ragdoll
  TRUE, collisions off, relative)` after `CLEAR_PED_TASKS`. The
  package re-asserts OVER the attach (`CustodyPresent(e, true)`), and
  the supervision Held leg (main.cpp:26394) is the attach watchdog:
  two consecutive scans `!IS_ENTITY_ATTACHED_TO_ENTITY` → one
  re-attach (`kGrabRetried`) → stand down to standing. Grab survives
  an Uncuff by spec (`CustodyStripCuffs` never touches the attach).
  `CustodyDetachGrab` is state-gated (`e.state == kCustHeld` only).
- **Place (the player's own verb)**: `CustodyPlace` (main.cpp:25070)
  — nearest vehicle within 4.5 m OF THE PRISONER, rear seat 1 then 2,
  entry → `kCustEntering` with the 6 s enter deadline + warp fallback
  in supervision. The transport machine does NOT reuse it today (it
  issues its own `TASK_ENTER_VEHICLE` in kPtxLoading); §3 specs the
  escort load in the same shape.
- **Off duty** aborts transport (`CustodyTransportFail(true)` via the
  unwind); a committed entry that dies/is cleared is compacted out of
  `idx[]/ped[]` by the tick's validation pass, and an emptied inbound
  unit aborts silently. Both behaviours are inherited by 1 + 2
  unchanged.

## Grounded census — stations, buses, seats

### PrisonBus entries in stations.xml (LSPDFR 0.4.9 decomp data)

`stations.xml` carries `<PrisonBusPosition>` + `<PrisonBusHeading>`
on **exactly 2 of the 11 stations**:

| Station (in-tree index) | PrisonBusPosition | Heading | Also has DropOff |
| --- | --- | --- | --- |
| Paleto Bay Sheriff Station (kStations[7]) | −458.76, 6019.04, 31.60 | 314 | yes (−452.70, 5998.00, 31.40 — a custody drop, county) |
| Los Santos Intl. Airport Field Office (kStations[9]) | −861.22, −2346.49, 14.21 | 86 | yes (−864.73, −2363.62, 13.43 — a custody drop, city) |

The other nine stations define none. **The in-tree `StationDef`
(main.cpp's `src/data_tables.h:20`) carries NO prison-bus fields** —
the mechanical extraction kept Position/DropOff/Garage/Spawn only.
Option 1's build therefore starts with a data step: a small
`kStationBus[2]` table (station index + position + heading) generated
from the same stations.xml (the dutyflow generator pattern), NOT a
StationDef widening — the other nine stations must not grow zeroed
bus fields that read as data.

Both bus stations are also custody dropoffs, and both sit at map
extremes (far north-west, far south) — there is NO bus station in
central Los Santos. That geography drives the dispatch rule's
fallback (§2): most city scenes are far from both.

LSPDFR's own data model corroborates the shape: the decomp resolves
each station's bus point into a `SpawnPosition("PBUS", …)`
(yWEoSzmQBIjEgqgFqkeDdatQUmdq.cs:721 for LSIA) and spawns the bus AT
that authored point; SASPA's agency.xml loadout "Prison Bus" is the
bus's crew source — vehicle `pbus`, peds `s_m_m_prisguard_01` (50%)
/ freemode SASPA (25/25), NumPeds 1. Our dispatch rule (§2) is
StarkillerVv's spec, not LSPDFR's — LSPDFR is cited for the data
only.

### The bus model

`pbus`, JOAAT `0x885F3671` — already in-tree: the Vehicle Selector
roster (dutyflow_tables.h:101/146), the SASPA loadout vehicles
(loadout_tables.h:273), and the fleet name table (main.cpp:5713).
Known port note (his fact, 2026-10-18): the RCV/riot2 absence is a
DLC-not-loaded case — pbus is NOT in that class (it is in the shipped
roster and the SASPA loadout), but the bus has never been spawned by
this mod; first spawn is a build-time self-test + hardware item
(§6), in the fleet-test idiom (a LOADFAIL line is a verdict, not a
crash risk — the staged-load leg already fails clean on a model that
never streams).

### Seating capacity — NOT statically knowable from the tree; runtime-read it

No vehicles.meta for pbus exists in the decompilation or the game
dump on disk, so no honest static seat count can be cited. The SDK
exposes `GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS` (ScriptHookV-NX
`include/natives.h:23204`) — option 1's build probes it (the custody
probe-set pattern: a `g_cun`-style availability flag) and reads the
bus's passenger count ONCE at first bus spawn, logging
`transport bus seats=<n>` to stations.txt. All capacity math in §2
uses `min(his batch cap, seats read)`. For design purposes the batch
cap below is written as **8 (his number)**; if the runtime read ever
returns less, the read wins and the doc's "~8" is understood as
capped by the vehicle. Prisoners occupy passenger seats only (seat
indices ≥ 0 in dev_ng's VEHICLE_SEAT terms as the machine uses them:
driver −1, then 0, 1, 2, … — note the van flow uses rear seats 1/2;
the bus load assigns sequentially from seat 0 up, skipping none).

### Crew composition today (the van)

Exactly one ped: the driver. Any escort in option 2 is THEREFORE
either (a) that same driver, on foot, between arrival and re-enter —
for the van this is free, he already exits — or (b) a NEW second ped
the build adds. For the bus, §3.3 decides: the recommendation is a
dedicated escort officer (second ped) on the bus only, driver stays
seated — matching SASPA's prisguard crew flavour and keeping the
bus's driver in place during a multi-prisoner collection.

## OPTION 1 — Batch pickup, prison bus

### 2.1 When the bus is chosen (dispatch rule)

At `CustodyTransportRequest` time (first commit of a job; later
commits join per §2.3), decide the unit kind ONCE for the job:

1. Count the job's expected batch: the committing prisoner + every
   OTHER custody entry that is batch-eligible at the scene (§2.3's
   marking rule applied at request time: arrested base, not already
   committed elsewhere, within the scene radius of the committing
   prisoner).
2. **Batch ≥ 2 → bus requested.** Batch == 1 → today's van, exactly
   as shipped (a lone prisoner never waits for a bus from Paleto).
   *(Threshold flagged as decision point D2 — "≥2" is the natural
   reading of "batch pickup", but "always bus when available" is a
   defensible alternative; recommendation: ≥2.)*
3. Bus source: the NEAREST bus station (of the 2) to the SCENE (the
   committing prisoner's position). No range gate in v1 — Paleto
   serves a Vinewood scene if it is the nearer of the two — but see
   the ETA consequence: option 3's ETA feed posts the number either
   way, and the player can Cancel (option 3) and fall back manually.
   *(A max-range gate past which vans dispatch instead is decision
   point D3; recommendation: NO gate in v1 — the ETA feed + Cancel
   row already give him the out, and a silent downgrade contradicts
   "the dispatch feed names which".)*
4. **Fallback to vans**: if the bus model fails its staged load
   (5 s deadline, the kPtxLoad leg's existing fail shape) OR the
   runtime seat read returns 0, the job re-dispatches as today's van
   flow — per-prisoner vans in the sense that the van machine runs
   its shipped 2-prisoner job for the first entries and the
   remaining marked entries stay marked for a follow-up request (the
   feed says so, §2.4). The fallback is a re-dispatch, not a
   degradation mid-drive: it can only trigger at the load leg, before
   anything has moved.

Structurally this is a **generalization of `g_ptx`, not a second
machine**: `vehModel` already varies; option 1 adds `bus` (bool),
`busStation` (index into the new bus table), a spawn-at-station
branch in the load leg (the bus spawns AT its authored
PrisonBusPosition/heading instead of 85 m behind the officer — it is
a station vehicle; the van keeps the officer-relative spawn), and
the capacity growth in §2.2. The drive-in, delivery and depart legs
are shared verbatim. Delivery dropoff stays the nearest drop to the
scene as today (the bus delivers to the same 5 drops; it does not
return to its home station — flagged: decision point D4,
recommendation = nearest drop, today's rule; "bus returns prisoners
to Bolingbroke" is a bigger fiction with no dropoff data there —
Bolingbroke's station entry defines NO DropOffPosition).

### 2.2 Capacity — the custody-cap interaction (DECISION POINT D1)

His batch cap is "~8"; the custody registry is `kCustodyCap = 4`.
A batch can never exceed the number of LIVE custody entries, so
without touching the registry the bus's batch is ≤ 4 by construction
— and the van already carries 2 of those. Three honest options:

- **(a) Batch = live entries only (≤ 4).** No registry change.
  `idx[2]/ped[2]` grow to `idx[8]/ped[8]` (the machine's arrays, not
  the registry) with `cap = min(8, kCustodyCap, seats)`. The bus
  earns its keep at 3–4 prisoners (van takes 2 + a second job).
  Zero risk to every other custody consumer (booking ring, tackle
  gate, page subject scan all sized on 4 today).
- **(b) Raise `kCustodyCap` to 8.** Every loop over `g_custody`
  widens: supervision scan, subject resolution, the cells ring is
  separate (4-slot, its own constant — verify), `CustodyClaim`'s
  full-list refusals ("Custody full" becomes rarer), self-test
  counts. The entries are small (CustodyEntry ≈ 23 words) — BSS is
  not the issue; the audit surface is: PHASE8 prints and the
  flaw-register's custody sizing were written against 4.
- **(c) Bus-side overflow list** (entries beyond 4 live in a
  transport-only holding array). Two registries for one prisoner =
  the persona/record/booking paths would each need a resolver; the
  §29 doctrine's "one binding" lesson says no.

**Recommendation: (a)** — batch limited to live entries (≤ 4), arrays
sized 8 so the machine never re-caps if D1 is revisited. It satisfies
every realistic scene (a stop yields 1–2 arrests; a callout scene
2–4), it touches nothing outside the transport machine, and (b)
remains a one-constant change later if he wants 5+ prisoner scenes
to exist at all — which is a GAMEPLAY decision (where would 8
arrested entries come from? custody claims happen one verb at a
time) more than a transport one. D1 stays HIS call; the build brief
must not silently pick (b).

Machine changes under (a): `idx[8]`, `ped[8]`, seat assignment per
prisoner = his load-order index mapped to the vehicle's seat order
(van: 1, 2 as today; bus: 0, 1, 2, … sequential — `CustodyTranspor
...[truncated 19565 chars]tSeated`
generalizes to "his assigned seat reads him").

### 2.3 Marking — what "the same scene" means

There is no scene object for a custody arrest (a stop has one, a
callout has one, a tackle has none), so the mark is **positional +
temporal**, defined on the job:

- At job creation, the job captures `sceneX/sceneY` = the committing
  prisoner's position and `sceneAt` = now.
- An entry is **batch-eligible** for the job iff: `base ==
  kCustArrested`, state is a standing/movement custody state (not
  `kCustTransport` in another job — there is only one job — not
  Seated/Entering in the PLAYER's car: a prisoner already placed by
  hand is the player's own booking problem, see §3.4 for how he
  still gets collected), not Tackled/Releasing, record ready (the
  shipped commit gate), and **2D distance to (sceneX, sceneY) ≤
  `kPtxSceneRadius = 30.0f`**.
- **Joining**: any later `CustodyTransportRequest` on an eligible
  entry while the job is in Load/Enroute/collection stages commits
  him into the SAME job (the shipped "will take this prisoner too"
  path, generalized past 2) — no radius re-check against the
  ORIGINAL officer position; the scene anchor governs. An eligible
  entry the officer never requests is NOT auto-swept: batching is
  by request, per prisoner, as today (the first request pre-marks
  nobody; the count in §2.1 step 1 only DECIDES bus vs van, it does
  not commit anybody — committing stays an explicit verb press per
  prisoner, exactly the shipped interaction). If the bus was chosen
  on a count of 3 but only 2 ever commit, the bus simply carries 2 —
  no downgrade mid-job.
- The anchor does NOT follow the officer. Prisoners committed from a
  stop 40 m away are a different scene and get their own job (which
  must wait — one job at a time, as today; their request while a job
  runs at a DIFFERENT anchor is refused with today's "Transport
  already pending" — flagged seam, acceptable v1).

### 2.4 Dispatch feed composition (with option 3's ETA feed)

Request press, in order:
1. Kind line (new, option 1): bus → `Transport: prison bus dispatched
   from <station name>`; van → today's `Prisoner transport
   dispatched`. Fallback re-dispatch (§2.1 step 4) posts `Prison bus
   unavailable - van dispatched` and, if marked entries remain over
   the van's capacity, `Remaining prisoners need a second transport`.
2. Option 3's ETA feed then posts/updates as specced there (it reads
   the unit's live distance — for the bus that distance starts at
   the STATION, which is the honest number and the reason D3
   recommends no silent range gate).
3. Join commits keep today's line: `Transport will take this
   prisoner too`.

### 2.5 Collection, departure, booking

- Collection = option 2's sequential escorts (§3) run per committed
  prisoner in commit order; without option 2 landed yet, the
  machine's shipped per-prisoner `TASK_ENTER_VEHICLE` sequence
  generalizes to N prisoners identically (seat per §2.2).
- **Departure gate**: the job leaves the scene when every COMMITTED
  prisoner reads loaded (seated check per prisoner) — the shipped
  `loading == count` condition, generalized. A prisoner who fails
  his load (enter + warp + confirmation all miss) fails the JOB
  clean as today (all committed back to standing) — v1 keeps the
  shipped all-or-nothing failure rather than inventing partial
  departure; flagged seam.
- Delivery + booking: unchanged shape — at the dropoff every loaded
  prisoner books via `CustodyBookRecord(idx, 2)`, arrests +1 each,
  charges NOT auto-filed (the loop at kPtxToDrop already iterates
  the committed set; it generalizes from 2 to N verbatim).

### 2.6 Option 1 state additions (to `CustodyTransport`)

```cpp
int32_t bus;        // 0 = van (today), 1 = prison bus
int32_t busStation; // index into kStationBus, -1 for a van job
int32_t seats;      // runtime passenger read for the bus; 2 for a van
float sceneX, sceneY; // the §2.3 anchor (also the van's, harmless)
int32_t seatOf[8];  // assigned vehicle seat per committed prisoner
```
`idx[2]/ped[2]` → `idx[8]/ped[8]`; `count` semantics unchanged.
Tick placement: dispatch decision inside `CustodyTransportRequest`
(the idle branch); spawn branch inside kPtxLoad; nothing else moves.

## OPTION 2 — Escorted handoff

### 3.1 What changes, exactly

Only the kPtxWalkup → kPtxLoading span. Today: driver walks to the
lead prisoner, then prisoners task themselves into the van. With
option 2, per prisoner, in commit order:

1. **Walk-to**: the escort officer walks to the current prisoner —
   van: the driver (already out; kPtxWalkup's `TASK_GO_TO_ENTITY`
   with the shipped constants, target = `ped[loading]` instead of
   always `ped[0]`); bus: the escort officer (§3.3) who exits at
   arrival.
2. **Take**: within 2.5 m (the shipped walkup arrival read), the
   escort takes the prisoner with the EXISTING grab:
   `CustodyGrabAttach(entry, escort)` — the shipped call, verbatim
   args (bone 0, offset (0.55, 0, 0), detach-on-dead/ragdoll,
   collisions off). The prisoner's standing task is cleared first
   (the shipped grab order), his cuff package re-asserts OVER the
   attach via `CustodyPresent(e, true)` when `CustodyCuffWanted(e)`
   — the cuff round's exact sequence from `CustodyGrab`
   (main.cpp:24933). An UNCUFFED prisoner: `CustodyCuffWanted` is
   false, nothing presents, the attach alone carries him — the
   shipped "grab survives uncuff" rule, inherited not re-decided.
   The prisoner is NEVER un-presented by the escort: no
   `CustodyStripCuffs`, no `CustodyUnpresent` call exists anywhere
   in the escort chain (census rule for the build).
   - Bookkeeping: the entry's state stays `kCustTransport` for the
     whole job (the machine owns him; flipping him to `kCustHeld`
     would hand his tasks to the supervision Held leg AND the
     player's verb gates — wrong owner). The grab is therefore a
     RAW attach + a per-job flag (`escortHolding`, §3.6), NOT the
     `kCustHeld` state: `CustodyDetachGrab` is state-gated and will
     not fire — the escort chain detaches via the shipped
     `DETACH_ENTITY` native directly at load/drop/fallback points.
     The supervision cadence already skips task interference on
     `kCustTransport` entries and maintains only the package —
     which is precisely what a held prisoner needs (prop verify +
     pose repair ride along free).
3. **Walk-back**: the escort (prisoner attached at his side) walks
   to the vehicle's loading door — `TASK_GO_TO_COORD` to the door
   point (the vehicle's coords offset to its rear-left in its own
   frame via `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`, the tree's
   offset idiom), stop radius ~1.2 m. The prisoner moves by
   construction (attach), no task of his own — therefore NO
   prisoner-side task conflict can exist during the escort: his
   task slot is empty by design, the attach is the movement.
4. **Load**: at the door — detach (`DETACH_ENTITY(prisoner, true,
   true)`), then the shipped load: `TASK_ENTER_VEHICLE(prisoner,
   veh, −1, seatOf[loading], 2.0, 0)` with the shipped 6 s deadline →
   warp fallback → 3 s confirmation beat (`CustodyTransportSeated`
   generalized). This IS the existing Place path's shape (verb
   Place: enter task + supervision warp fallback) executed by the
   machine. On confirm: `loading++`, escort returns to step 1 for
   the next prisoner (walk-to from the vehicle).
5. **Return**: after the last prisoner — van: driver re-enters
   (kPtxReenter, shipped). Bus: escort re-enters his seat, driver
   never left; the job proceeds to kPtxToDrop.

### 3.2 The seated-in-the-player's-car prisoner

A committed prisoner cannot be seated today (the request gate
refuses Seated/Entering). Option 2 widens the gate for ONE case:
entry `kCustSeated` with `e.veh ==` the officer's current vehicle
(the Route to Jail read's own test) may commit. His escort then
starts at that car:

1. The unit arrives and stages as usual; the escort walks to the
   PLAYER's car door (the prisoner's `e.veh/e.seat` door point, same
   offset idiom).
2. **Exit into the grab**: `TASK_LEAVE_VEHICLE(prisoner, e.veh, 0)`
   (the Release verb's own first step); when he reads out
   (`!IS_PED_IN_ANY_VEHICLE` — the port-correct test, never the
   sticky seated read), the escort takes him (`CustodyGrabAttach`)
   at the car door and §3.1 step 3 resumes. His entry state moves
   Seated → `kCustTransport` at commit (machine owns the exit; the
   supervision Seated leg must stand down the moment he commits —
   the commit sets state before any leg can re-seat him; the build
   verifies the Seated leg's exit condition keys on state, which it
   does by construction of the state machine).
3. Deadline: exit not read within 6 s (the enter-deadline constant)
   → the escort does NOT force a warp out of the player's car in v1;
   the prisoner is UN-committed back to `kCustSeated` (his pre-commit
   state, entry untouched otherwise) and the job continues with its
   remaining prisoners; if he was the only one, the job fails clean
   with the feed `Transport could not collect the prisoner`. Flagged
   seam: a warp-out variant is a one-line escalation if hardware
   shows the exit task unreliable.

### 3.3 Who escorts — van vs bus

- **Van: the driver.** He already exits at arrival (shipped); no new
  ped, no new model. His re-enter is kPtxReenter as shipped.
- **Bus: a second crew ped, the escort officer; the driver stays
  seated.** Rationale: a bus collection is up to 4 sequential
  escorts; the driver leaving a bus at a scene reads wrong, and
  SASPA's own crew data is prisguard-flavoured. Spec: at bus spawn,
  `CREATE_PED_INSIDE_VEHICLE` a second ped in passenger seat 0,
  model `kCustodyGuardModel` (`s_m_m_prisguard_01`, 0x56C96FC6 —
  already in-tree for the booking guard; SASPA's bus ped at 50% in
  agency.xml), mission entity + keep-task + events blocked, the
  driver treatment verbatim. He exits at arrival
  (`TASK_LEAVE_VEHICLE`), runs §3.1, re-enters seat 0 at collection
  end (enter task + warp fallback, the Reenter leg's shape applied
  to him before kPtxToDrop). His handle lives in `g_ptx.escort`
  (0 for a van job — the van's escort IS `g_ptx.driver` via an
  accessor `PtxEscort()` so the chain is written once). Release:
  `CustodyTransportReleaseUnit` gains him (same no-longer-needed
  treatment); every fail path already funnels through it.

### 3.4 The fallback (HARD RULE — his words: the prisoner NEVER strands)

Detection: **distance-not-closing on foot**, per escort sub-leg,
mirroring option 3's arrival watchdog pattern (a progress sampler,
not a bare timer):

- Each walk sub-leg (walk-to, walk-back, escort-return) samples the
  escort's distance to his current target every 500 ms (the custody
  scan cadence — the escort chain ticks inside
  `CustodyTransportTick` on its own beat field, no new timer loop).
- A sub-leg is STUCK when: **no net closing ≥ 1.0 m over a 4 s
  window AND current distance > the sub-leg's arrival radius** —
  OR the sub-leg exceeds its absolute cap (walk-to 20 s = the
  shipped `kPtxWalkTimeoutMs`; walk-back 15 s; return 15 s). The
  shipped 20 s bare timeout remains as the walk-to backstop; the
  progress sampler fires earlier in the genuinely-blocked case
  (wedged on a prop, door geometry) instead of standing the full
  20 s.
- Prisoner-side failure reads: the attach watchdog's own verdict —
  during walk-back, `IS_ENTITY_ATTACHED_TO_ENTITY(prisoner, escort)`
  false on two consecutive samples → ONE re-attach (the Held leg's
  rule, `kGrabRetried` idiom, a job-side flag) → second loss =
  sub-leg failure.

Revert point + prisoner state: on ANY escort failure, the chain
reverts **for the current prisoner only** to today's direct load:
detach if attached (prisoner stands wherever he is — on the ground,
custody-owned, state still `kCustTransport`, cuff package exactly
as it was: the revert touches NO presentation state), then the
shipped sequence runs for him: `TASK_ENTER_VEHICLE` into his seat
with the 6 s/warp/confirmation ladder. If he also fails THAT (the
shipped ladder's own fail), the job fails clean as today
(`CustodyTransportFail` → standing custody). **There is no path in
which a failure leaves a prisoner attached, tasked-out, or
state-orphaned**: every revert lands him either seated in the unit
or back in standing custody — the two states he could be in today.
Remaining prisoners continue with the ESCORT chain (a failure is
per-prisoner, not per-job — one blocked doorway must not degrade
the whole batch; the failed prisoner's own load is the only
degraded one).

Feed: **silent by default** (recommendation) — the fallback is
invisible when it works, which is the point of it; the verdict goes
to stations.txt (`transport escort fallback ped=<model> leg=<n>`) so
a hardware session shows where escorts struggle. One exception: if
the revert's direct load ALSO fails and the job fails, today's
`Transport unavailable` posts as shipped. *(Decision point D6:
silent + logged (recommended) vs one feed line `Transport officer
loading directly` — his call; the log line exists either way.)*

### 3.5 Task-conflict census (prisoner side)

- Standing states (Detained/Arrested): his task is the hands-up
  watchdog's or the cuffed idle's — the grab's `CLEAR_PED_TASKS`
  (shipped grab order) clears it before the attach; the package
  re-asserts over the attach. During the escort his task slot is
  EMPTY (attach moves him). At load, the enter task is the first
  task he is given, after detach. No conflict is constructible.
- `kCustTransport` supervision: maintains the package, never tasks
  — verified in the cuff round's census (CUSTODY.md); the escort
  adds no supervision behaviour.
- The player grabbing the SAME prisoner mid-escort: his entry is
  `kCustTransport`, and every custody verb's gate already refuses
  transport-owned entries ("Transport already pending" /
  `CustodyPedBusy` includes the state) — verified in the shipped
  gates; the build re-censuses rather than assumes.
- Escort officer's own tasks: he is machine-owned end to end
  (mission entity, keep-task, events blocked — the driver treatment);
  his chain is a sequence of single tasks, each issued once per
  sub-leg transition, never per frame.

### 3.6 Option 2 state additions

New stages — inserted WITHOUT renumbering the shipped ones
(g_ptx stage values persist nowhere, but the stations.txt log words
do; the build keeps shipped stage names/numbers and adds):

```cpp
kPtxEscortTo    = 8,  // escort walking to ped[loading]
kPtxEscortBack  = 9,  // escort + prisoner walking to the door
kPtxEscortLoad  = 10, // the shipped enter/warp/confirm ladder
kPtxEscortRet   = 11, // bus escort returning to his seat
```
kPtxWalkup (3) becomes the arrival→first-escort bridge (driver/escort
exit + first walk-to issue) and kPtxLoading (4) is retired as a stage
in escort mode — **flagged honestly**: the clean implementation runs
the escort stages INSTEAD of Walkup/Loading whenever option 2 is
active (always, once built — there is no toggle; the fallback lives
inside the stages, not beside them). The build brief may fold
Walkup/Loading into the escort stages outright; the prep's constraint
is only that the shipped TIMEOUT/FAIL semantics survive per prisoner.

Fields: `Ped escort` (bus only, 0 = driver escorts), `int32_t
escStep` (sub-leg), `int32_t escAt` (sub-leg deadline), `int32_t
escSampleAt` + `float escLastD` (progress sampler), `int32_t
escRetried` (re-attach spent, per prisoner — reset at each
`loading++`), `int32_t holding` (attach currently believed live).
Tick placement: the escort stages are cases inside
`CustodyTransportTick` beside the shipped ones; the whole chain runs
on the tick's existing call from the custody tick — no new top-level
tick.

## 4. Interactions with option 3 (blip + ETA + watchdog/re-route + Cancel)

- **Blip**: rides `g_ptx.veh` — bus and van identically, no option-1
  branch. During a bus collection the blip sits on the parked bus,
  which is the correct read.
- **ETA feed**: computed from the unit's live position — for the bus
  that is the station spawn until it moves; option 3's formula needs
  no change, but its text gains the §2.4 kind line ahead of it.
- **Arrival watchdog / re-route**: option 3's watchdog is a
  DRIVE-leg mechanism. On the collection leg it applies to the
  inbound drive only, exactly as for a van — with one bus-specific
  subtlety the build must honour: **a re-route replaces the unit**,
  and on a bus job the replacement spawns at the BUS STATION (the
  job's origin), not behind the officer; committed prisoners are
  untouched either way (they are scene-side). **Passengers aboard
  during a re-route: impossible on the collection leg** — the
  re-route exists only BEFORE first arrival, when the bus is empty
  by construction. After collection (departure/delivery legs), the
  drive watchdog that applies is the delivery leg's shipped one
  (relocate retry → deliver in place), whose relocate moves the bus
  WITH its loaded prisoners — the shipped semantic, stated here
  because "re-route with passengers aboard" is only ever that
  delivery relocate, never a fresh empty unit. The escort officer
  and driver ride the same relocate (they are in/on the vehicle or,
  mid-collection, the delivery leg has not started — the two legs
  never overlap).
- **Cancel Transport row**: with a batch, Cancel cancels the WHOLE
  job (all committed entries back to standing custody, unit
  dismissed per option 3's cancel path) — there is no per-entry
  cancel in v1 (decision point D5; recommendation: whole-job — a
  per-entry cancel needs a target-picker UI the page doesn't have,
  and releasing one prisoner is already the Release verb's job
  before he commits). Mid-escort cancel: detach the held prisoner
  first (he stands, custody-owned), then the job teardown —
  the cancel path must route through the same detach point as the
  §3.4 fallback (one detach site, census rule).

## 5. Decision points (his calls — the build brief takes them as answered)

| # | Question | Recommendation |
| --- | --- | --- |
| D1 | Batch cap vs `kCustodyCap = 4`: (a) batch = live entries ≤ 4, machine arrays sized 8 / (b) raise registry to 8 / (c) overflow list | **(a)** — zero blast radius; (b) stays a one-constant revisit |
| D2 | Bus threshold: batch ≥ 2, or bus whenever a bus station exists | **≥ 2** — a lone prisoner keeps today's fast van |
| D3 | Bus range gate (nearest bus station beyond X m → vans instead) | **No gate in v1** — ETA feed + Cancel are the honest out |
| D4 | Bus delivery: nearest of the 5 drops (today's rule) vs return-to-station / Bolingbroke | **Nearest drop** — Bolingbroke has no DropOffPosition data |
| D5 | Cancel with a batch: whole job vs per-entry | **Whole job** — per-entry release already exists pre-commit |
| D6 | Escort fallback feed: silent + stations.txt log vs one feed line | **Silent + logged** |
| D7 | Bus escort: second prisguard ped (driver stays) vs driver escorts (van shape) | **Second ped** — SASPA crew data backs it |
| D8 | Seated-in-player-car collection (§3.2): include in option 2's build, or defer | **Include** — it is the doctrine case that motivated decoupled custody; small, gated, degrades to un-commit |

## 6. Build order + self-test notes

**Build 2 (escorts) BEFORE 1 (bus)** — recommendation, firmly:
option 2 overwrites the Walkup/Loading span that option 1 then
generalizes to N seats; building 1 first means writing the batch
load loop twice (once direct-load, once escort). Option 2 is also
fully testable on the van alone (every hardware script below runs
without a bus), while option 1's collection test depends on 2's
chain. Option 3 lands first (in flight); 2 stacks on it; 1 stacks
on 2. Each is one build, one NRO, full gates.

Self-test additions (PHASE8 family, per build): option 2 — escort
stage constants + the `PtxEscort()` accessor's van/bus resolution on
a zeroed machine, native-free. Option 1 — the `kStationBus` table
exactness (2 entries, Paleto + LSIA positions/headings against
stations.xml), the seat-order mapping, and the bus spawn self-check
line in the fleet-test idiom (`transport bus seats=<n>` is a runtime
log, not a self-test print — the self-test asserts the TABLE; the
seat count is hardware's verdict, logged at first spawn).

Native census for the build: NO new natives beyond option 3's set
plus `GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS` (SDK natives.h:23204 —
registered check at build) and the already-probed custody set
(`TASK_GO_TO_ENTITY`, `TASK_GO_TO_COORD` — in dev_ng
commands_task.sch; `TASK_LEAVE_VEHICLE`, `TASK_ENTER_VEHICLE`,
`TASK_WARP_PED_INTO_VEHICLE`, `ATTACH_ENTITY_TO_ENTITY`,
`DETACH_ENTITY`, `IS_ENTITY_ATTACHED_TO_ENTITY`,
`GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`, `CREATE_PED_INSIDE_VEHICLE`
— all shipped users in-tree today). TASK_ARREST_PED census stays 0.

## 7. Retest scripts (hardware, per build)

**Option 2 (van, no bus needed):**
1. Arrest 1 → Request Transport → driver parks, gets out, walks TO
   the prisoner, cuffs visibly stay ON through the grab, walks him
   to the van, loads him, re-enters, drives off, books (arrests +1).
2. Same with the prisoner UNCUFFED first (Cuff/Uncuff verb) → escort
   works identically, no cuffs appear.
3. Arrest 2 at one scene → both requested → sequential escorts:
   prisoner 1 loaded before the driver walks back for prisoner 2.
4. Prisoner placed in YOUR car (Place) → Request Transport (the
   §3.2 widened gate) → escort collects him FROM your car door;
   Route to Jail no longer applies to him once committed.
5. Block the escort: park a prop/car hard against the van's rear
   door side → stations.txt shows `transport escort fallback` and
   the prisoner still boards (direct load); nobody strands.
6. Cancel mid-escort (option 3's row) → held prisoner stands free
   of the attach, in custody, where he stood.

**Option 1 (bus):**
7. Arrest 3–4 at one scene → request on each → feed names the bus +
   its station; blip on the bus from spawn; escorts sequential;
   all book on arrival (arrests +1 EACH in CompuTeLink).
8. Arrest 1 only → van comes (no bus), today's timings.
9. Scene near Paleto vs near LSIA → the nearer station's bus
   dispatches (feed names it).
10. A second arrest DURING the bus's drive-in, requested → joins
    the same pickup (no second unit).
11. Cancel with a batch → whole job unwinds, all prisoners back to
    standing custody, bus dismissed.
12. First-ever bus spawn: stations.txt `transport bus seats=<n>`
    line present; if the model never streams, the feed falls back
    to the van line and the job completes by van.
