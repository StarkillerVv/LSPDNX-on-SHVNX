# TRANSPORT-OPTIONS12-REPORT — Transport Options 1 + 2 implemented (2026-10-29)

Built per `docs/TRANSPORT-OPTIONS12-PREP.md` (read whole; its seams,
constants, feed/log strings and state rules are the spec), in the
prep's binding order: **Option 2 (escorted handoff) first, then
Option 1 (prison-bus batch pickup)**, stacking on Option 3's shipped
machinery (entity blip, dispatch ETA line, 18 s arrival watchdog with
re-routes, conditional Cancel Transport row) and on the v0.9.1 badge
candidate as baseline.

- **Baseline verified before any edit:** `build/lspdnx.nro` and
  `build-inc/lspdnx.nro` both SHA-256
  `2a8411bbfb4a2f1231252d9728b8fd8b1c50e7070e6e5e740b25a41def80bcd5`
  (937,984 B) = frozen `9a992f69` + the core.cpp welcome-badge change
  only; 48-file `src/` manifest snapshotted before and diffed after.
- **Candidate:** SHA-256
  `e1fa2c6a8523da205275a36fd0c5637be29415375ae54cc3f23f4a7ca08962f5`,
  **946,176 B**, ModuleId `75ae39a32273700889641d3dde96c449fac804fd`,
  at `~/workspace/lspdnx-e1fa2c6a.nro`.
- **Files changed (manifest diff, exactly these three):**
  - `src/custody.cpp` — the whole implementation (both options live
    in the transport machine).
  - `src/custody.h` — `CustodyTransport` state additions (prep
    §2.6/§3.6), two probe flags, one self-test declaration.
  - `src/selftest.cpp` — one added counted check (the bus
    self-test's Check2 call).
- FEATURES.md, `docs/WEEKEND-ACCEPTANCE-SHEET.md`, the frozen
  artifacts and the v2/dc2eb6f0 line were not touched. No git
  operations. The candidate does not join the accepted stack on
  delivery — it joins on StarkillerVv's source-review verdict.

## Option 2 — Escorted handoff (built first)

The kPtxWalkup → kPtxLoading span is replaced by an escort chain,
per prisoner in commit order. New stages inserted **without
renumbering** the shipped ones (prep §3.6): `kPtxEscortTo = 8`,
`kPtxEscortBack = 9`, `kPtxEscortLoad = 10`, `kPtxEscortRet = 11`.
`kPtxWalkup (3)` is now the arrival bridge (escort exits → first
walk-to issues); `kPtxLoading (4)` is retired as a live stage (the
EscortLoad ladder carries its semantics; a defensive case routes a
stale Loading state into the ladder rather than stalling).

- **Walk-to (§3.1 step 1):** `PtxEscortBeginTo` issues the shipped
  walkup's own `TASK_GO_TO_ENTITY(escort, ped[loading], -1, 1.2,
  1.0, 2.0, 0)` — target is the current prisoner, not always
  `ped[0]`. The chain is written once against `PtxEscort()`: the
  van's driver escorts (he already exits at arrival); the bus's
  second ped escorts (§3.3 below).
- **Take (§3.1 step 2):** within the shipped 2.5 m arrival read,
  `PtxEscortTake` runs the shipped grab's exact sequence —
  `CLEAR_PED_TASKS` first, then `CustodyGrabAttach(entry, escort)`
  **verbatim** (bone 0, offset (0.55, 0, 0), detach-on-dead TRUE,
  detach-on-ragdoll TRUE, collisions off), then the cuff package
  re-asserts OVER the attach via `CustodyPresent(e, true)` when
  `CustodyCuffWanted(e)`. Uncuffed prisoners present nothing; the
  attach alone carries them. The entry **stays `kCustTransport`**
  for the whole job (the machine owns him; the grab is a raw
  attach + the `holding` flag, never `kCustHeld`), and the chain
  detaches through the one site `PtxEscortDetach()`
  (DETACH_ENTITY directly — `CustodyDetachGrab` is state-gated and
  never fires here). Census: **no `CustodyStripCuffs` /
  `CustodyUnpresent` call exists in the escort chain** — the
  prisoner is never un-presented by the escort.
- **Walk-back (§3.1 step 3):** the escort walks to the vehicle's
  loading-door point — `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`
  to the rear-left in the vehicle's own frame, the rear offset
  scaled by the vehicle's own length via `GET_MODEL_DIMENSIONS`
  (the tree's Backup park-point pattern, so the bus's door point
  is at the bus's rear, not its middle). The prisoner moves by
  construction (attach); his task slot is empty by design. The
  attach watchdog rides this leg: on a 500 ms sample beat, two
  consecutive `IS_ENTITY_ATTACHED_TO_ENTITY` misses spend ONE
  re-attach (the Held leg's `kGrabRetried` rule, job-side
  `escRetried`, reset per prisoner); a second loss is a sub-leg
  failure.
- **Load (§3.1 step 4):** at the door (≤ 1.6 m) — detach, then the
  shipped ladder in `kPtxEscortLoad`: `TASK_ENTER_VEHICLE` into
  the prisoner's assigned seat (`seatOf[loading]`), 6 s deadline →
  warp fallback → 3 s confirmation beat → the job fails clean as
  today (`CustodyTransportFail`). `CustodyTransportSeated`
  generalized per §2.2: his assigned seat reads him, and (as the
  shipped check allowed) any passenger seat reading him confirms.
  On confirm, `loading++` and the escort returns to walk-to for
  the next prisoner — **sequential loading**, exactly as shipped.
- **Return (§3.1 step 5):** van — the driver re-enters through the
  shipped `kPtxReenter` leg. Bus — `kPtxEscortRet`: the escort
  re-enters through the Reenter leg's shape (enter task + warp
  fallback + confirmation beat) before `kPtxToDrop`; a lost
  escort or no free seat never strands the batch — the job drives
  on and the escort is released with the unit at job end.
  *Seat-resolution note:* the prep puts the escort in passenger
  seat 0 at spawn (§3.3) and assigns prisoners sequentially from
  seat 0 (§2.2) — at re-entry those two statements collide, so
  the escort takes the **first free passenger seat** at return
  time; the prisoners' seat mapping is untouched.
- **Fallback (HARD RULE, §3.4):** every foot sub-leg carries the
  progress sampler (samples distance to its current target; stuck
  = **no net closing ≥ 1.0 m over a 4 s window while still
  outside the arrival radius**) plus its absolute cap (walk-to
  20 s = the shipped `kPtxWalkTimeoutMs`, walk-back 15 s, return
  handled by its enter/warp ladder). On ANY escort failure,
  `PtxEscortFallback` reverts **the current prisoner only** to
  today's direct load: detach if attached (he stands wherever he
  is, custody-owned, state still `kCustTransport`, cuff package
  untouched), log `transport escort fallback ped=<model> leg=<n>`
  to stations.txt (leg 0 walk-to, 1 walk-back, 2 return /
  no-escort), then the shipped enter/warp/confirm ladder for him.
  Remaining prisoners continue with the escort chain. If the
  revert's direct load also fails, the job fails clean as today
  and `Transport unavailable` posts as shipped. No failure path
  leaves a prisoner attached, tasked-out, or state-orphaned:
  fail and cancel both detach through the one site first and
  return every committed prisoner to standing custody — or back
  to his seat in the officer's car (§3.2, below).
- **§3.2 seated-in-player-car collection (D8: INCLUDE):** the
  request gate is widened for ONE case — an entry `kCustSeated`
  whose `e.veh` is the officer's current vehicle
  (`OfficerVehicle`, the Route to Jail read's own test) may
  commit. His entry's veh/seat are **not** cleared at commit —
  they are the collection's address. At his turn the escort
  walks to him at that car; within 2.5 m, `TASK_LEAVE_VEHICLE`
  runs (the Release verb's own first step); when he reads out
  (`!IS_PED_IN_ANY_VEHICLE`, the port-correct test) the escort
  takes him at the car door and the normal chain resumes. The
  build verified the supervision Seated leg's stand-down by
  construction: its switch keys on state, and the commit sets
  `kCustTransport` before any leg can run on him (the transport
  branch of the supervision cadence maintains only his cuff
  package). Exit not read within 6 s (`kPtxExitMs`, the enter-
  deadline constant): **no warp out of the player's car in v1** —
  he is un-committed back to `kCustSeated` (entry untouched
  otherwise), the job continues with its remaining prisoners,
  and if he was the only one the job fails clean with the feed
  `Transport could not collect the prisoner`. The same seated
  restore is used by the fail/cancel funnels and the bus
  seat-overflow trim for a prisoner who never left the car.
- **Mid-escort cancel (§4):** `CustodyTransportCancellable`
  carries Loading's exact shape across the escort stages
  (cancellable only while nobody has boarded: `loading == 0`,
  and step 0 on the load stage); `CustodyTransportCancel`
  detaches the held prisoner through the one detach site before
  the job teardown.

## Option 1 — Prison-bus batch pickup

Structurally a generalization of `g_ptx`, not a second machine.

- **Data step (§"Grounded census"):** `kStationBus[2]` in
  custody.cpp — Paleto Bay Sheriff Station (station index 7,
  −458.76, 6019.04, 31.60, heading 314) and LSIA Field Office
  (station index 9, −861.22, −2346.49, 14.21, heading 86),
  verbatim from stations.xml. NOT a StationDef widening; the
  other nine stations grow no bus fields. Bus model `pbus`,
  JOAAT `0x885F3671` (already in-tree; JOAAT re-computed and
  matched during this build).
- **Dispatch rule (§2.1), decided ONCE at the first commit:**
  count the expected batch = the committing prisoner + every
  other batch-eligible entry at the scene (§2.3 eligibility:
  arrested base, standing/movement custody state, record link
  landed, within `kPtxSceneRadius = 30.0f` of the committing
  prisoner; seated/entering/transport/tackled/releasing entries
  do not count). The count only DECIDES — committing stays an
  explicit verb press per prisoner, nobody is pre-marked.
  **Batch ≥ 2 → bus** (D2); a lone prisoner keeps today's van
  exactly. Bus source = nearest of the 2 stations to the scene,
  **no range gate** (D3). Feed (§2.4), in order: the kind line
  `Transport: prison bus dispatched from <station name>` at
  request, then Option 3's ETA line at spawn computed from the
  station spawn (the honest distance); join commits keep
  `Transport will take this prisoner too`. (A van posts no
  request-time line, as today — Option 3's ETA line is its
  announcement; the prep's van kind-line wording predates
  Option 3's ETA shape.)
- **Spawn (§2.1):** the bus spawns AT its authored
  PrisonBusPosition/heading; the van keeps the 85 m
  officer-relative spawn. Crew: driver in seat −1 (model still
  follows the DELIVERY dropoff's county flag, as shipped) plus —
  bus only, D7 — a second ped in passenger seat 0, model
  `kCustodyGuardModel` (`s_m_m_prisguard_01`, already in-tree for
  the booking guard), mission entity + keep-task + events
  blocked, the driver treatment verbatim; he is in
  `g_ptx.escort`, released/deleted with the unit on every
  release/despawn/fail/cancel path. The driver stays seated for
  the whole bus job.
- **Seat count (§2.2):** runtime-read via
  `GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS` **once per session at
  the first bus spawn**, logged to stations.txt as
  `transport bus seats=<n>`; all capacity math uses
  `min(batch cap, seats read)`. If the probe misses, the machine
  cap stands in (logged nowhere — the read simply never landed;
  documented limit below). If the read returns 0, §2.1 step 4
  fallback fires. A batch already committed past the read is
  trimmed at spawn: overflow prisoners are un-committed back to
  their pre-commit form for a follow-up request.
- **Capacity (D1(a)):** `kCustodyCap` stays **4** — the batch is
  live custody entries only (≤ 4 by construction). The machine
  arrays grew to `idx[8]`/`ped[8]`/`seatOf[8]` so the machine
  never re-caps if D1 is revisited. Seat assignment (§2.2): van
  rear seats 1, 2 as today; bus sequential from passenger seat
  0, skipping none (`PtxSeatFor`).
- **Fallback to vans (§2.1 step 4):** triggers ONLY at the load
  leg, before anything has moved — bus model (or guard model)
  fails its staged 5 s load, or the seat read returns 0. The job
  re-dispatches as today's van flow: feed `Prison bus
  unavailable - van dispatched`, and if committed entries
  remain over the van's capacity, `Remaining prisoners need a
  second transport` (the overflow returns to standing/seated;
  the van machine runs its shipped 2-prisoner job for the
  first entries). A re-dispatch, never a mid-drive degradation.
- **Scene anchor + joins (§2.3):** at job creation the job
  captures `sceneX/sceneY` = the committing prisoner's position.
  A later request on an eligible entry while the job is in
  Load/Enroute/collection stages commits him into the SAME job
  (generalized past 2, capacity permitting) — but a subject
  beyond 30 m of the anchor is refused with today's
  `Transport already pending` (the prep's flagged seam,
  acceptable v1: a different scene's job must wait). If the bus
  was chosen on a count of 3 but only 2 ever commit, the bus
  simply carries 2 — no downgrade mid-job.
- **Collection/departure/booking (§2.5):** Option 2's sequential
  escorts run per committed prisoner in commit order. Departure
  gate = every committed prisoner reads loaded (the shipped
  `loading == count` condition, generalized). A prisoner whose
  load ladder fails fails the JOB clean as today (all committed
  back to standing) — the shipped all-or-nothing failure, no
  partial departure invented. Delivery stays the **nearest of
  the 5 drops** (D4, today's rule; the bus does not return to
  its home station). At the dropoff **each passenger books
  through the same `CustodyBookRecord(idx, 2)` path** — the
  custody-booking truthfulness fix applies per prisoner
  (EV_BOOKED / "<name> booked" gated on `wrote`,
  `Booking not recorded.` on failure); charges NOT auto-filed,
  as shipped.
- **Option 3 interactions (§4):** the blip rides `g_ptx.veh`,
  bus and van identically. The arrival watchdog/re-route
  replaces the unit only before first arrival (bus empty by
  construction); on a bus job the replacement spawns at the
  **bus station** (the job's origin), and the guard model is
  re-requested with it. After collection, the delivery leg's
  shipped relocate moves the bus WITH its loaded prisoners —
  never a fresh empty unit. **Cancel with a batch = whole
  job** (D5): all committed entries back to standing custody
  (or their car seats), unit dismissed; there is no per-entry
  cancel in v1.

## Decision points D1–D8, as implemented

| # | Prep recommendation | Implemented |
|---|---|---|
| D1 | (a) batch = live entries ≤ 4, machine arrays sized 8, registry NOT raised | ✅ `kCustodyCap` still 4 (self-test asserts it); `idx[8]`/`ped[8]`/`seatOf[8]` |
| D2 | Bus threshold ≥ 2 prisoners | ✅ `kPtxBatchMin = 2`; lone prisoner → van |
| D3 | No bus range gate in v1 | ✅ nearest of the 2 stations serves any scene |
| D4 | Bus delivery to the nearest drop (today's rule) | ✅ dropoff chosen as shipped |
| D5 | Cancel with a batch = whole job | ✅ cancel unwinds all committed entries |
| D6 | Escort fallback silent in feed, logged to stations.txt | ✅ no feed line; `transport escort fallback ped=<model> leg=<n>` logged |
| D7 | Bus escort = second prisguard ped; driver stays | ✅ seat-0 prisguard at bus spawn; driver never exits a bus |
| D8 | Include §3.2 seated-in-player-car collection | ✅ widened gate + exit-into-the-grab + 6 s un-commit |

No stop-rule point was hit: every D-recommendation was buildable
as written against the actual code.

## Natives — newly used, verified before use

| Native | Verified in | Signature used |
|---|---|---|
| `GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS` | SDK `include/natives.h:23204`; host `sdk/native-index.json` registered=**true** | `int32_t (Vehicle)` → hash `0xadd893bd545be5fc`, probe-gated (`g_cun.maxPass`) |
| `TASK_GO_TO_COORD_ANY_MEANS` | dev_ng `commands_task.sch:1281`; SDK `include/natives.h`; host index registered=**true** | `(Ped, Vector3, float MoveBlendRatio, Vehicle, bool UseLongRangeVehiclePathing, int32_t DrivingFlags, float MaxRangeToShootTargets)` → hash `0x9603c0ec536c6425`, probe-gated (`g_cun.goToCoord`), called with vehicle 0 / false / 0 / −1.0f |

**Substitution disclosed:** the prep's §3.1/§6 name
`TASK_GO_TO_COORD` for the walk-back. No such native exists in
dev_ng, the SDK header, or the host index (checked all three) —
the plain name is a prep shorthand. The walk-to-coord primitive
that DOES verify in all three sources is
`TASK_GO_TO_COORD_ANY_MEANS`, used above; if its probe ever
misses, the chain falls back to the shipped `TASK_GO_TO_ENTITY`
against the vehicle. Every other native in this build was
already called in shipped tree code (`TASK_GO_TO_ENTITY`,
`TASK_LEAVE_VEHICLE`, `TASK_ENTER_VEHICLE`,
`TASK_WARP_PED_INTO_VEHICLE`, `ATTACH_ENTITY_TO_ENTITY`,
`DETACH_ENTITY`, `IS_ENTITY_ATTACHED_TO_ENTITY`,
`GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`,
`CREATE_PED_INSIDE_VEHICLE`, `GET_MODEL_DIMENSIONS`) — no other
new native was introduced. All native-bound Vector3 values are
composed through `MakeVec`. **TASK_ARREST_PED census: 0** call
sites in source and binary (no occurrences at all in `src/`).

## Build gates

1. **Incremental** `./build-inc.sh` — fingerprint audit **5/5**,
   signature audit **PASS**, post-checks **PASS**. Recompiled
   10 units: core.cpp, selftest.cpp, doorlock.cpp,
   traffic_manager.cpp, custody.cpp, callouts.cpp,
   backup_pursuit.cpp, pullover.cpp, ped_menus.cpp, menu.cpp;
   relink: yes.
2. **Clean** `./build.sh` — fingerprint audit **5/5**, signature
   audit **PASS**, post-checks **PASS**, and its NRO is
   **BYTE-IDENTICAL** to the incremental NRO (`cmp` direct):
   both SHA-256
   `e1fa2c6a8523da205275a36fd0c5637be29415375ae54cc3f23f4a7ca08962f5`,
   946,176 B, ModuleId `75ae39a32273700889641d3dde96c449fac804fd`.
   After the clean build, `build/tests/lspdnx-drawsoff-cr03.nro`
   was restored from the pre-build backup (SHA-256
   `82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`,
   verified after restore).
3. **Manifest diff:** before/after 48-file `src/` manifest —
   exactly `src/custody.cpp`, `src/custody.h`, `src/selftest.cpp`
   differ; the other 45 files are byte-identical.

**Deliverables (verified on disk):**
- Candidate: `~/workspace/lspdnx-e1fa2c6a.nro` — 946,176 B,
  SHA-256 `e1fa2c6a8523da205275a36fd0c5637be29415375ae54cc3f23f4a7ca08962f5`.
- Source zip: `~/workspace/lspdnx-src-e1fa2c6a.zip` — 743,778 B,
  SHA-256 `94322cf27f6042028a8879b4766f20af99c43ca9177819c3b3d587cfaa8a965a`;
  `unzip -t` clean; contains `src/` + `tools/` + `build.sh` +
  `build-inc.sh` + `build-inc.py`; the three changed files were
  extracted from the zip and hash-match the working tree, with
  the new code present.
- This report: `docs/TRANSPORT-OPTIONS12-REPORT.md` + root copy
  `~/workspace/TRANSPORT-OPTIONS12-REPORT.md` (hash-identical).

## Self-test census

**170 counted checks** (Check 9 / Check1 10 / Check2 **151**),
baseline 169 + 1. Boot headline **passed=8** stands (no stage
structure changed). The one new counted check is
`CustodyBusSelfTest()` (Check2, beside the other custody checks),
and it actually exercises, native-free: the `kStationBus` table's
exactness (2 entries; station indices 7/9; positions/headings
verbatim), `CustodyBusNearest` landing on its own points (and
MRPD → LSIA), the seat-order mapping (`PtxSeatFor`: van 1/2,
bus 0..3), the batch constants (threshold 2, scene radius 30 m,
**`kCustodyCap == 4` — D1(a)'s registry-not-raised asserted**),
the escort stage constants (8–11, clear of the shipped values),
the sampler constants, a reset machine's zero shape for every
new field, `PtxEscort()`'s van/bus resolution (driver 111 vs
second ped 222 on a poked machine), and the escort stages'
cancel shape (mid-escort with nobody boarded cancellable; with
a boarder confirmed, locked). The seat COUNT itself remains
hardware's verdict, logged at first bus spawn — not a self-test
print, per the prep.

## Hardware test rows (simple words)

Setup for all: candidate `lspdnx-e1fa2c6a.nro` on the SD card,
on duty. Boot should still show passed=8 and census 170 in
selftest.txt.

1. **Escort success (van).** Arrest 1 person. Request Transport.
   A van comes. The driver parks, gets out, walks TO the
   prisoner, the cuffs stay ON while he walks him to the van,
   the prisoner gets in the back, the driver gets back in,
   drives to the station, and the prisoner books (arrests +1
   for him in CompuTeLink).
2. **Escort with an uncuffed prisoner.** Arrest 1 person, use
   Cuff/Uncuff so he is uncuffed, then Request Transport. Same
   as row 1, but no cuffs appear on him during the walk.
3. **Single prisoner = van, as before.** Arrest only 1 person
   (nobody else arrested nearby). Request Transport. A van
   comes, never a bus, with the normal ETA line.
4. **Two or more = bus.** Arrest 2, 3 or 4 people at the same
   scene. Request Transport on each one. The feed says
   "Transport: prison bus dispatched from ..." naming a
   station. The bus comes from that station, with a blue blip.
   A second officer (prison guard) gets out — the driver stays
   in the bus — and walks each prisoner to the bus one at a
   time. All of them book when the bus arrives (arrests +1
   EACH). First time only: stations.txt should have a line
   "transport bus seats=" with a number.
5. **Which station.** Do row 4 near Paleto Bay: the bus should
   name Paleto Bay. Do it near LSIA (south end of the map): the
   bus should name Los Santos Intl. Airport. In the middle of
   the city, whichever of the two is closer comes — it may be
   far; the ETA line says how far. That is expected (no range
   limit by design).
6. **Join while the bus is coming.** Start row 4 with 2
   prisoners. While the bus is still driving to you, arrest
   one more person at the same scene and Request Transport on
   him. The feed says "Transport will take this prisoner too"
   and the same bus takes him — no second vehicle comes.
7. **Prisoner sitting in YOUR car.** Arrest 1 person, use Place
   in Vehicle to put him in the back of your police car, then
   Request Transport on him (open his custody page while
   standing by your car — he is the page subject when you are
   near him; if the page does not show him, stand closer to
   your car). The transport arrives, the officer walks to YOUR
   car, the prisoner gets out of your car into the officer's
   hold, and is walked to the transport and booked as normal.
8. **Escort blocked = fallback.** Arrest 1 person. Park a car
   or prop hard against the back/side of where the transport
   will load, so the officer cannot walk the prisoner to the
   door. Request Transport. The prisoner should still get in
   (he walks/gets in by himself, the old way) and book.
   stations.txt should show a "transport escort fallback"
   line. **Hard to stage exactly** — if the officer finds
   another way around, the escort just works and no fallback
   line appears; that is also a pass. **NOT FORCED.**
9. **Bus cannot come = van fallback.** Only if the bus model
   ever fails to load on the port (not expected — the bus is
   in the normal vehicle list): with 2+ prisoners, the feed
   would say "Prison bus unavailable - van dispatched", a van
   takes the first 2, and if there were more, the feed says
   "Remaining prisoners need a second transport". **NOT
   FORCED** — do not try to make this happen; just know the
   lines if they ever appear.
10. **Cancel with a batch.** Start row 4. While the bus is
    still coming, or while the guard is walking to the first
    prisoner (before anyone is inside the bus), open a
    prisoner's custody page and use Cancel Transport. The
    WHOLE job cancels: every prisoner is back standing in
    custody where he was, and the bus leaves. If the guard was
    holding a prisoner, that prisoner is standing free of the
    hold, still in custody.
11. **Cancel is gone after boarding.** In row 4, once the first
    prisoner is inside the bus, the Cancel Transport row no
    longer shows. The job runs to the station.

## Known limits / left unbuilt, plainly

- **The prep's `TASK_GO_TO_COORD` does not exist** — the
  walk-back uses the verified `TASK_GO_TO_COORD_ANY_MEANS`
  (see Natives). One name substitution, documented, no
  behaviour change intended.
- **Seat count is read once per session.** If the first bus
  spawn's read is wrong, every later bus job in that session
  uses the same value. If the probe misses, capacity falls
  back to the machine cap (8, registry-bound at 4) and no
  `transport bus seats=` line is logged.
- **The bus has never been spawned by this mod before.** First
  spawn is a hardware verdict (row 4): if `pbus` does not
  stream on this port, the §2.1 step-4 van fallback carries
  the job — watch for the row 9 lines on the first bus test.
- **A §3.2 un-commit while the exit task is mid-flight** can
  leave the ped standing beside the car while his entry reads
  Seated for one supervision scan; the Seated leg stands him
  down on the next scan (self-heals, no strand).
- **Escort-return seat:** first free passenger seat, not
  always his spawn seat 0 (see the seat-resolution note in
  Option 2). If no passenger seat is free (batch == seats),
  the bus drives on and the escort is released with the unit
  at job end — he is left standing at the scene.
- **Joins are scene-bound:** a prisoner more than 30 m from
  the job's anchor cannot join it (`Transport already
  pending`) — the prep's flagged v1 seam, kept.
- **All-or-nothing loading failure** is kept from the shipped
  machine (§2.5): one prisoner who cannot be seated even by
  warp fails the whole job clean; there is no partial
  departure in v1.
- Nothing else in the prep was left unbuilt. Option 3's shipped
  behaviour is preserved throughout (blip, ETA line, 18 s
  watchdog with re-routes, conditional Cancel row).
