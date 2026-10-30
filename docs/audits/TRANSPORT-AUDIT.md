# TRANSPORT-AUDIT — Custody Transport Options 1+2 desk audit (2026-10-30)

Scope: the dedicated **source** review of the Transport Options 1+2
candidate. Hardware is **NOT TESTED** throughout — every verdict below
is source-level design coverage from the snapshot sources, never
executed proof. D-4-analogues and all other subsystems are out of
scope.

## Subjects and method

- **Candidate:** NRO `e1fa2c6a…`, source ZIP
  `~/workspace/lspdnx-src-e1fa2c6a.zip` (all citations below are to
  this ZIP's files unless named otherwise).
- **Immediate predecessor:** `2a8411bb` (v0.9.1 badge), source ZIP
  `~/workspace/lspdnx-src-2a8411bb.zip`.
- **Spec:** `docs/TRANSPORT-OPTIONS12-PREP.md` (667 lines, decision
  points D1–D8). **Builder's claims:** `docs/TRANSPORT-OPTIONS12-REPORT.md`
  — treated as hypotheses, verified against the sources.
- **Tree-state claim — VERIFIED by me:** the whole-tree snapshot diff
  (predecessor vs candidate) differs in **exactly 3 files**
  (`src/custody.cpp`, `src/custody.h`, `src/selftest.cpp`), matching
  the report's manifest claim; and `custody.cpp`/`custody.h` are
  **byte-identical in every later snapshot** (`47f55301`, `d80db97f`,
  `04416291`, `b851d675`, `b599a078`, `e968aaca`, `124924b6`,
  `4ce790ce`, `d4b65bd1`, `64a72872`, `4a62ea51`) and in the live tree.
  Candidate-ZIP quotes are therefore also the current text.

## Verdicts (summary)

| Part | Verdict |
| --- | --- |
| Option 2 — escorted handoff (state machine, sampler, fallback) | **PASS** |
| §3.2 — seated-in-player-car collection | **FAIL** (F-1: un-commit tail fails completable batch jobs) |
| Option 1 — prison bus (dispatch, seats, batch, fallback) | **PASS** (minor findings F-3, F-4) |
| Self-test (`CustodyBusSelfTest`) | **PASS** (design-level; see §7) |
| Regression surface | **PASS** |

---

## 1. Snapshot diff

Verified mechanically (see Subjects). `custody.h` gains exactly: the
`CustodyBusSelfTest` declaration, two probe flags (`goToCoord`,
`maxPass`), the machine arrays `idx[8]`/`ped[8]`/`seatOf[8]`, and the
Option 1/2 state fields (bus/busStation/seats/scene anchor; escort,
escStep/escAt/escSampleAt/escLastD/escRetried/holding/escNext/
escMiss/escSeat/escFromCar). `selftest.cpp` gains exactly one
`Check2(CustodyBusSelfTest())` call (selftest.cpp diff, one hunk).
Everything else in the candidate is `custody.cpp`.

## 2. Decision compliance — D1–D8

| # | Decision (as prepped) | As built | Match |
| --- | --- | --- | --- |
| D1 | (a) batch = live entries ≤ 4; machine arrays sized 8; registry NOT raised | `kCustodyCap` stays 4 (asserted in `CustodyBusSelfTest`, custody.cpp:4312 ff.); `idx[8]`/`ped[8]`/`seatOf[8]` (custody.h); join capacity and spawn trim bound the batch by the seat read (§5) | **Match** |
| D2 | Bus at batch ≥ 2 | `kPtxBatchMin = 2` (custody.cpp:235); count at first commit, `batch >= kPtxBatchMin` → bus (custody.cpp:2436–2465) | **Match** |
| D3 | No range gate | `CustodyBusNearest` (custody.cpp:238) picks the nearer of the 2 by squared 2D distance; no range test exists anywhere on the bus path | **Match** |
| D4 | Delivery = nearest drop (today's rule) | `g_ptx.drop = CustodyNearestDrop(...)` set once at request, before the bus/van branch; both kinds deliver there | **Match** |
| D5 | Cancel with a batch = whole job | `CustodyTransportCancel` detaches, then returns **every** committed prisoner (`CustodyTransportReturnPrisoner` loop, custody.cpp:2267 ff.); no per-entry cancel exists | **Match** |
| D6 | Escort fallback silent in feed, logged | `PtxEscortFallback` posts no feed line; `CustodyTransportEscortFallbackLog` writes `transport escort fallback ped=<model> leg=<n>`; the only feed on total failure is the shipped `Transport unavailable` | **Match** |
| D7 | Bus escort = second prisguard ped; driver stays | Prisguard created in passenger seat 0 at bus spawn (§5); the arrival exit tasks `PtxEscort()` and `PtxCollectionDone`'s bus branch never tasks the driver (§3) | **Match** |
| D8 | Include §3.2 seated collection | Widened gate + exit-into-the-grab + 6 s un-commit built (§4) — but the un-commit tail deviates (F-1) | **Implemented, with F-1 defect** |

Two further prep-vs-build items, both disclosed in the report and
verified here:

- **Van kind line (prep §2.4 item 1):** the prep lists a request-time
  van line (`Prisoner transport dispatched`); the build posts none —
  the van's announcement remains the shipped spawn-time ETA line, as
  in the predecessor (whose code carries the same "no feed line at
  request time" comment the candidate retains). Behaviour-preserving
  resolution in favour of shipped behaviour; disclosed in the report.
- **Bus escort return seat (prep §3.3 vs §2.2 collision):** prep puts
  the escort in seat 0 at spawn *and* assigns prisoners from seat 0;
  at re-entry the build takes the **first free passenger seat**
  (`PtxCollectionDone`, custody.cpp:2842 ff.; `escSeat` is a separate
  field — `seatOf[]` prisoner mapping is never rewritten by the
  return). Disclosed in the report; verified as built.

### The disclosed native substitution — verified

Prep §3.1/§6 name `TASK_GO_TO_COORD` for the walk-back; no such
native exists in dev_ng / SDK header / host index. The build uses
`TASK_GO_TO_COORD_ANY_MEANS`, and the substitution checks out:

- **Probe gate:** `g_cun.goToCoord` is latched in
  `ProbeCustodyNatives` from hash `0x9603c0ec536c6425`
  (custody.cpp:131), the flags declared in custody.h beside the
  shipped custody probe set.
- **Call shape:** `TASK_GO_TO_COORD_ANY_MEANS(esc, door, 1.0f, 0,
  false, 0, -1.0f)` in `PtxEscortTake` — (Ped, VECTOR, blend,
  VEHICLE_INDEX 0, BOOL, DRIVINGMODE, FLOAT), matching dev_ng
  `commands_task.sch:1281`; `door` is a `Vector3` variable returned
  by `PtxDoorPoint()`, never a brace-init.
- **Fallback:** probe miss → `TASK_GO_TO_ENTITY(esc, g_ptx.veh, …)`.
  Equivalence is **partial, and safe**: for the van the door point
  sits near the hull and the entity-walk lands within the 1.6 m door
  read; for the bus the rear-left point can sit ~5 m behind the
  hull centre, so an entity-target walk may stop outside the door
  read — in that case the progress sampler / 15 s cap fires and the
  prisoner degrades to the direct load (§3). The fallback can
  degrade the escort; it cannot stall it. This is a probe-miss-only
  path (the native is registered=true), so the caveat is a
  documented limit, not a defect.

## 3. Option 2 — escorted handoff state machine

**Stages.** `kPtxEscortTo/Back/Load/Ret = 8/9/10/11` inserted without
renumbering (candidate custody.cpp, `PtxStage` enum); `kPtxWalkup`
is the arrival bridge; `kPtxLoading` is retired with a defensive
case routing any stale entry into `PtxEscortDirectLoad` rather than
stalling. The escort stages are cases inside
`CustodyTransportTick` (custody.cpp:3267/3365/3422/3457) on the
tick's existing call — no new top-level tick (prep §3.6).

**Take — verbatim, verified.** `PtxEscortTake` (custody.cpp:2767)
runs the shipped grab's exact sequence — `CLEAR_PED_TASKS` first,
then `CustodyGrabAttach(e, PtxEscort())`, then
`CustodyPresent(e, true)` + `presented = 1` when
`CustodyCuffWanted(e)` — the same three steps in the same order as
`CustodyGrab` (custody.cpp:1175 ff.). `CustodyGrabAttach` itself
(custody.cpp:559) is the shipped call (bone 0, offset (0.55, 0, 0),
detach-on-dead/ragdoll TRUE, collisions off, probe-gated on
`g_cun.attach`, returns false on a miss → take falls back). An
attach probe miss in the take is treated as an escort failure →
fallback, never a fake grab. Uncuffed prisoners present nothing;
the attach alone carries them.

**Entry state / supervision.** The entry stays `kCustTransport`
through the whole job; the grab is a raw attach + the `holding`
flag, never `kCustHeld`. Supervision cannot steal him:
`CustodySupervise`'s transport branch (custody.cpp:~3795) maintains
only the cuff package (`CustodyPresent(e, false)` when wanted) and
`continue`s before any task-issuing leg — the machine owns his
tasks, exactly as prep §3.1 step 2 / §3.5 require. Player verbs
cannot grab him mid-escort either: the shipped busy gates refuse
transport-owned entries (custody.cpp:1165, 1267, 1329 region —
unchanged predecessor code).

**One detach site — verified by census.** `DETACH_ENTITY` call
sites in candidate custody.cpp: :410 (`CustodyDetachGrab` —
state-gated to `kCustHeld`, cannot fire on a transport entry; in
the fail/cancel funnels it runs only *after* the escort detach,
via `CustodyToStanding`), :447/:530 (the cuff **prop**, not a ped),
and :1998 — `PtxEscortDetach()`, the chain's single ped-detach
site. Load point, §3.4 fallback, fail funnel
(`CustodyTransportFail`, custody.cpp:2145) and cancel funnel
(custody.cpp:2267) all route through it, per prep §4's census rule.
No `CustodyStripCuffs` / `CustodyUnpresent` call exists in the
escort chain (grep-verified) — the prisoner is never un-presented
by the escort.

**Walk-back point.** `PtxDoorPoint()` offsets the vehicle to its
rear-left in its own frame (`GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`
with (−1.2, −back)), `back = modelLength/2 − 0.8` (floor 1.0) from
`GET_MODEL_DIMENSIONS` — model-length-scaled rear-left, as claimed;
the bus's point is at the bus's rear, not its middle.

**Progress sampler + caps — bounds are honest.** `PtxEscortStuck`:
stuck = no net closing ≥ 1.0 m (`kPtxEscProgressM`) over a 4 s
window (`kPtxEscStuckMs`, tracked against best distance) while
still outside the sub-leg's arrival radius — the prep §3.4
definition, implemented as written. Independently of the sampler,
**every leg has an absolute cap**: walk-to 20 s (shipped
`kPtxWalkTimeoutMs`), walk-back 15 s, §3.2 exit 6 s, load ladder
6 s + 3 s, escort return 6 s + 3 s (see F-5), Walkup bridge 20 s.
A slowly-closing escort (≥ 1 m per 4 s, never arriving) is bounded
by the caps; a moving-but-not-closing escort trips the sampler.
**No leg can spin forever.** The attach watchdog rides walk-back
on a 500 ms beat (`escNext`): two consecutive
`IS_ENTITY_ATTACHED_TO_ENTITY` misses spend the one re-attach
(`escRetried`, reset in `PtxEscortBeginTo` and `PtxEscortLoaded`
— per prisoner, per prep); a second loss is a sub-leg failure →
fallback (one deviation of form: F-2).

**Fallback — every failure exit traced.** `PtxEscortFallback`
(custody.cpp:2752) = detach (one site) → log (D6) → direct load
for the **current prisoner only**; remaining prisoners continue
with the escort chain (`PtxEscortLoaded` → `PtxEscortBeginTo`).
Failure entries into it: take-attach miss (leg 0), walk-to
stuck/cap (0), walk-back stuck/cap + second attach loss (1),
Walkup-bridge timeout / bus escort invalid before collection /
escort invalid in EscortTo (2). If the revert's direct load also
fails, the EscortLoad ladder fails the **job** clean
(`CustodyTransportFail`) — the shipped all-or-nothing shape. No
traced path leaves a prisoner attached, tasked-out, or
state-orphaned: fail and cancel both detach first and return
every committed prisoner via `CustodyTransportReturnPrisoner`.

**Sequential ladder.** Load = the shipped enter/warp/confirm
ladder in `kPtxEscortLoad` against the prisoner's assigned seat
(`seatOf[loading]`; warp uses `seatOf[i]` too), confirm via the
generalized `CustodyTransportSeated` (assigned seat reads him —
and, per prep §2.2, any passenger seat reading him confirms, the
warp's landing seat being the game's choice). Confirm →
`loading++` → next prisoner's walk-to starts from the vehicle.
Sequential, in commit order, as specced.

## 4. §3.2 — seated-in-player-car collection

**Gate.** `CustodyTransportRequest` (custody.cpp:2341 ff.): a
`kCustSeated` entry commits only when `e.veh == OfficerVehicle
(officer)` — the Route to Jail read's own test; any other seated
entry, and every entering entry, keeps the shipped refusal. The
entry's veh/seat are **not** cleared at commit (verified in the
commit block: state + job arrays + `seatOf` only) — they are the
collection's address, and the fail/cancel funnels restore him
from them (`CustodyTransportReturnPrisoner`, custody.cpp:~2015:
still physically in `e.veh`/`e.seat` → back to `kCustSeated`,
else `CustodyToStanding`).

**Exit-into-the-grab.** At his turn, `PtxEscortBeginTo` marks
`escFromCar` (entry's veh set and ≠ the unit); the EscortTo leg
walks the escort to him at the car; within 2.5 m it issues
`TASK_LEAVE_VEHICLE(prisoner, e.veh, 0)` (escStep 1, deadline
`kPtxExitMs` = 6 s); on `!IS_PED_IN_ANY_VEHICLE` the escort takes
him at the car door (`PtxEscortTake`) and the normal chain
resumes; if he lands out but away from the escort, the leg
re-arms as a standing take. A leave-probe miss degrades to the
6 s deadline → un-commit, never a stall, never a warp out of the
player's car.

**Commit stand-down — verified by construction.** The supervision
Seated leg keys on state; the commit sets `kCustTransport` in the
request call itself, before any supervision scan can run on him,
and the transport branch (package-only) is what he gets from then
on. The Seated leg cannot re-seat him mid-collection.

**Self-heal claim — verified.** The disclosed mid-exit un-commit
case (entry reads Seated while the ped is already standing beside
the car) heals on the next supervision scan: the Seated leg
(custody.cpp:3991 ff.) converts to `CustodyToStanding` when the
vehicle is gone or the ped is not in any vehicle. One scan of
lag, no strand — the report's claim is accurate.

**Batch context.** When he is not the job's only prisoner, an
un-commit removes him from the job arrays (compaction incl.
`seatOf`), restores his seated entry, and the job continues with
its remaining prisoners (`PtxEscortBeginTo` for the next) —
**except** the tail case in F-1.

### F-1 — FAIL: un-commit tail fails completable batch jobs

`PtxEscortUncommitCar` (custody.cpp:2813–2841), tail:

```cpp
    if (g_ptx.count == 0 || g_ptx.loading >= g_ptx.count) {
        Notify("Transport could not collect the prisoner");
        CustodyTransportFail(true);
        return;
    }
    PtxEscortBeginTo(now);
```

The second disjunct fires whenever the un-committed prisoner was
the **last un-loaded one** — including when earlier prisoners are
already loaded aboard (`loading == count > 0` after removal). The
job then fails outright: the boarded prisoners are returned to
standing custody by the fail funnel, and the
`Transport could not collect the prisoner` feed posts. Both
contradict prep §3.2 step 3 — *"the job continues with its
remaining prisoners; if he was the only one, the job fails clean
with the feed"* — and the function's own header comment
(custody.cpp:2806–2812), which states the prep rule correctly.
The correct continuation for the `loading == count > 0` case is
`PtxCollectionDone`. Reachability: a batch whose last collection
in commit order is a §3.2 prisoner whose exit times out (or whose
car the escort cannot reach — the EscortTo step-0 stuck path
calls the same un-commit). Consequence is bounded — no strand,
no orphan, no leaked slot: everyone lands in standing custody
via the shipped fail shape and can be re-requested — but a
completable job is discarded and the feed misreports why.
**§3.2 verdict: FAIL** on this prep-compliance defect; every
other §3.2 element above is verified as built.

## 5. Option 1 — prison bus

**Data.** `kStationBus[2]` (custody.cpp:224): {7, −458.76,
6019.04, 31.60, 314} and {9, −861.22, −2346.49, 14.21, 86} —
verbatim against the prep's stations.xml census, and the indices
check against the tree's own table: `kStations[7]` =
"Paleto Bay Sheriff Station", `kStations[9]` = "Los Santos Intl.
Airport Field Office" (data_tables.h) — the names the dispatch
feed line speaks. Not a StationDef widening; the other nine
stations carry no bus fields. Bus model `pbus` 0x885F3671.

**Dispatch.** Decided **once**, in the request's idle branch: the
expected batch = the committing prisoner + every other eligible
entry (arrested base; not transport/seated/entering/tackled/
releasing; ped exists; record link landed — `CustodyEntryLink` +
seed test, custody.cpp:2444–2454) within `kPtxSceneRadius`
(30.0 m) **of the committing prisoner**. The count only decides;
committing stays an explicit verb press per prisoner, nobody is
pre-marked. (Nuance: F-4.) The anchor `sceneX/sceneY` is captured
from the committing prisoner's position at job creation
(custody.cpp:2462–2463).

**Staleness — count vs load time.** The count is a *vehicle-kind*
decision, not a commitment: prisoners who release/die between
commit and arrival are compacted out by the tick's validation
pass (§6); prisoners who commit later join under the anchor rule
below; if fewer commit than counted, the bus simply carries
fewer (no mid-job downgrade — the kind, once decided, never
re-decides; verified: the dispatch block exists only in the idle
branch). If the seat read trims the batch at spawn (§below), the
overflow is un-committed at spawn, before anything moves.

**Joins.** A later request joins the same job while it is in
Load/Enroute/collection stages, capacity permitting (van 2; bus
= seat read once it stands, else machine cap — the registry caps
any batch at 4 regardless), **iff** the joining prisoner is
within 30.0 m of the **anchor** (custody.cpp:2405–2415 — measured
subject-to-anchor, not to the officer); beyond it, refused with
the shipped `Transport already pending` (prep §2.3's flagged v1
seam, kept). Joins are refused in Reenter/ToDrop/Depart and in
EscortRet (collection already done).

**Seats.** `GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS` — hash
`0xadd893bd545be5fc`, probe-gated (`g_cun.maxPass`,
custody.cpp:132), called once at the first bus spawn
(custody.cpp:3097) and latched (`g_ptxBusSeatsRead`), logged
`transport bus seats=<n>`. Read == 0 → §2.1 step-4 van fallback.
Read > 0 → `g_ptx.seats` = the read, and any committed overflow
is trimmed at spawn back to pre-commit form. **Probe miss:** the
read never lands; `g_ptx.seats = kPtxMachineCap` (8) stands in —
but the batch is registry-capped at 4, so seat assignment can
name at most seats 0–3. **The fallback number can never overload
the real bus in effect:** if the vehicle physically had fewer
seats than a prisoner's assigned seat, his enter task and warp
both fail against a nonexistent seat, the confirmation never
reads him, and the ladder fails the job clean — the failure
mode is a lost job, never a prisoner seated in a seat that
doesn't exist. (For `pbus` itself the question is academic —
but it is hardware's verdict, §9.) All capacity math is
`min(batch, seats)` as prepped.

**Seat assignment.** `PtxSeatFor(bus, order)`: van → 1, 2
(shipped rear seats); bus → 0, 1, 2, … sequential, skipping
none (custody.cpp:252). Assignment is by commit order into
`seatOf[]`, written once at commit and once at the van-fallback
re-mapping; the escort's return seat is a separate field and
never touches it (verified — §2).

**Booking.** Delivery books **per passenger** through the same
`CustodyBookRecord(idx, 2)` at both booking sites (arrival and
deliver-in-place, generalized `idxs[kPtxMachineCap]` loops). The
candidate descends from frozen `9a992f69`, and the truthfulness
fix is present in its source: `CustodyBookRecord` gates
`EV_BOOKED` and the "<name> booked" line on `wrote`
(custody.cpp:877–928), posting exactly `Booking not recorded.`
(:918) on failure, with `wrote=` in the stations log. The
transport path adds **no** second confirmation path — booking
truthfulness is inherited whole.

**Van fallback (bus failure).** `CustodyTransportBusFallback`
(custody.cpp:2525) triggers only at the load leg, before
anything has moved: bus (or guard) model fails its staged 5 s
load, or the seat read returns 0. It posts `Prison bus
unavailable - van dispatched` (:2526); if `count > 2`, also
`Remaining prisoners need a second transport` (:2528) and the
overflow returns to pre-commit form; the unit despawns and the
job re-loads as the shipped van flow (models re-requested,
`seatOf` re-mapped to 1/2). **The "second transport" is
advisory only** — no second job is auto-requested; the returned
prisoners stay in standing/seated custody for a follow-up
request, which is the prep's §2.1 step-4 wording ("stay … for a
follow-up request; the feed says so"). **F-3 (minor):** a guard
*create* failure at spawn (`CREATE_PED_INSIDE_VEHICLE` returns
0 after the model loaded) calls `CustodyTransportFail(false)`
instead of this re-dispatch — outside §2.1 step 4's two named
triggers, but the same spawn-failure family; it fails clean
(prisoners standing, retryable), it does not strand.

**Re-route.** The arrival watchdog's re-route replaces the unit
only before first arrival (bus empty by construction); on a bus
job the replacement spawns **at the bus station** (prep §4) and
re-requests the guard model — the crew (driver + escort) is
recreated by the load leg, the old unit released by
`CustodyTransportDespawnUnit`. After collection, the delivery
leg's shipped relocate moves the bus **with** its loaded
prisoners — never a fresh empty unit. The new code composes
with the G-05 machinery rather than bypassing it: fail, cancel,
despawn and re-route all funnel through the predecessor's
`CustodyTransportFail` / `CustodyTransportCancel` /
`CustodyTransportDespawnUnit` / validation pass, extended —
not replaced (§6, §8).

**Cancel = whole job (D5), per phase.** Cancellable stages:
Load, Enroute, Walkup (shipped) + EscortTo/EscortBack (always,
pre-boarding) + EscortLoad only at `loading == 0 && step == 0`
(custody.cpp:2236–2255) — i.e. cancel exists until the first
prisoner is confirmed aboard, then the row locks (matching the
report's row 11). Cancel during Enroute/Load: all committed
returned, models released (guard model included, added in this
diff). Cancel mid-escort: detach through the one site first,
then every prisoner returned — a §3.2 prisoner who never left
the car goes back to his seat; one who already exited goes to
standing (`CustodyTransportReturnPrisoner`'s physical-seat
test). Cancel during EscortRet/ToDrop/Depart: not offered —
the job completes; no prisoner is left in `kCustTransport`
with no machine, because the machine runs to delivery/reset.

## 6. Ownership / lifetime — cross-cutting

New entities: the bus (a `g_ptx.veh` like any unit), the
prisguard escort (`g_ptx.escort`), the escort state fields.

- **Release points.** `CustodyTransportReleaseUnit` gained the
  escort (custody.cpp:2054 ff.: same no-longer-needed treatment
  as the driver, handle zeroed) and is reached by fail, cancel,
  despawn/re-route and job-end reset paths. The fail funnel
  additionally clears the escort's tasks / keep-task / event
  blocking before release (custody.cpp:~2183), as it does the
  driver's; the cancel funnel does the same in its non-Load
  branch and releases the guard model in its Load branch.
- **Prisoner death mid-job.** The tick's validation pass
  (custody.cpp:2900 ff.) clears a dead/cleared prisoner's entry
  (E-01), compacts the arrays incl. `seatOf`, and — when the
  removed prisoner is the one the escort sub-state describes —
  detaches him if held and restarts the collection for the
  shifted prisoner (escStep-99 re-issue; the E-03 generalization
  to the escort stages). An emptied job fails silently. A
  prisoner who dies *aboard* is compacted out the same way;
  the rest still book.
- **Officer death / off duty.** Off duty, `CustodyTick` unwinds:
  `CustodyTransportFail(true)` — which now detaches the held
  prisoner **first** — then clears all entries. While the
  officer has no live handle, the transport tick simply does
  not run; the machine state and the escort's game-side task
  persist and resume (or unwind off-duty) — no orphaned entry
  is creatable from that pause, since commits require a live
  request call.
- **Custody clear of a batched prisoner mid-job** (booking
  hand-over, release, clear): the entry stops matching the
  validation pass's `state == kCustTransport && ped ==` test
  and is compacted out like a death, with the same escort
  sub-state restart when he was the current prisoner. If he
  was the held prisoner, the detach runs before compaction
  completes (validation order: clear-check → detach → compact).
- **Escort death.** Van: `PtxEscortValid()` fails → the current
  prisoner degrades to direct load (leg 2); subsequent
  prisoners hit the same check on their turns. Bus: same, and
  the driver still delivers. A lost escort in EscortRet never
  strands the batch — the job drives on and the escort is
  released with the unit. If no passenger seat is free at
  return (batch == seats), the escort is left standing at the
  scene and released at job end (report-disclosed; verified:
  `escSeat = -1` → drive-on branch, custody.cpp:3457 ff.).
- **Bus driver.** Never tasked out of the bus on any traced
  path: the arrival exit and all escort tasks address
  `PtxEscort()`; the only driver taskings are drive / re-enter
  (van shape). D7 holds in the code, not just the report.

No state was found that outlives its owner or orphans a
prisoner entry, beyond the graded findings.

## 7. Self-test

`CustodyBusSelfTest` (custody.cpp:4312; one new Check2 →
census 169 → 170 at this candidate) asserts, native-free:
`kStationBus` exactness (2 entries; indices 7/9; positions and
headings verbatim); `CustodyBusNearest` landing on its own two
points and MRPD → LSIA; `PtxSeatFor` (van 1/2, bus 0..3);
`kPtxBatchMin == 2`; `kPtxSceneRadius == 30.0f`; escort stage
constants 8–11; sampler constants (4 s / 1.0 m);
**`kCustodyCap == 4` — D1(a)'s registry-not-raised, asserted
exactly as required**; a reset machine's zero shape for every
new field incl. `idx[7]`/`seatOf[7]`; `PtxEscort()` resolution
(driver 111 vs second ped 222 on a poked machine); and the
escort stages' cancel shape (mid-escort cancellable, locked
once a boarder is confirmed). It does **not** exercise the
dispatch count or the spawn trim (both read live entity state;
native-free by design, per prep §6) — those are covered by the
code trace in §5, not by the test. **Verdict: PASS** at the
design level the prep specified for it.

## 8. Regression surface

The diff's hunks outside the Options 1+2 machinery are exactly
the generalizations the options require, each traced:

- `CustodyTransportSeated`: rear-seats-1/2 → assigned seat +
  any passenger seat (prep §2.2). For a van job the assigned
  seats are still 1/2.
- Booking loops at both delivery sites: `idxs[2]` →
  `idxs[kPtxMachineCap]` over `count` — same calls, wider bound.
- Depart release loop: `i < 2` → `i < kPtxMachineCap`.
- Validation pass: E-03 sub-state reset extended from
  Loading/Walkup to the escort stages (same rule, new stages).
- `CustodyTransportFail` / `Cancel`: prisoner return re-expressed
  through `CustodyTransportReturnPrisoner` — for non-§3.2
  prisoners it performs the predecessor's exact test
  (`state == kCustTransport && ped ==`) into the identical
  `CustodyToStanding`; the seated-restore branch is new and
  reachable only for §3.2 commits. Fail also gained the
  escort task-clearing block, mirroring the driver's.
- Request gate: the old `count >= 2` refusal is replaced by the
  capacity rule (van 2 / bus seats) + the anchor rule + the
  EscortRet refusal — the option-1 generalization itself; the
  arrested-base, record-ready, tackled/releasing and
  Reenter/ToDrop/Depart refusals are unchanged.

The single-prisoner van job's **unchanged path** — request →
load leg → enroute → delivery → per-prisoner booking → depart —
runs through predecessor code except where listed above; its
collection span is the escort chain *by design* (prep §3.6: the
escort stages run instead of Walkup/Loading whenever option 2
is active — always, once built; there is no toggle), with the
shipped per-prisoner timeout/fail semantics carried inside
`kPtxEscortLoad`. Nothing in `custody.*` was found that is not
traceable to Options 1+2, §3.2, or these named generalizations.
TASK_ARREST_PED: no call sites (report claim consistent with
the source).

## 9. Findings register

| # | Grade | Finding |
| --- | --- | --- |
| F-1 | **FAIL** (prep compliance; consequence moderate, bounded) | §3.2 un-commit tail fails completable batch jobs and posts the sole-prisoner feed for them — custody.cpp:2835–2839 vs prep §3.2 and the function's own comment (§4). No strand/leak; completable collections are discarded. |
| F-2 | Minor (log fidelity) | EscortBack: if the one re-attach *call itself* fails, `holding` is cleared and the leg continues to the door, then direct-loads — the §3.4 fallback log line is skipped and the terminal ladder runs from the door instead of from the failure point (custody.cpp, EscortBack watchdog ~:3390). Outcome converges with the fallback; the record doesn't show it. Prep's "second loss = sub-leg failure" is met for a second *loss*, not for a failed re-attach. |
| F-3 | Minor (form) | Guard-ped create failure at bus spawn fails the job instead of §2.1 step-4 van re-dispatch (§5). Fails clean, retryable. |
| F-4 | Minor (exactness) | Dispatch count's record test is `CustodyEntryLink` + seed ≠ 0, not the commit gate's `CustodyRecordReady`. A boundary miscount can only pick the bus for a batch that then commits fewer — prep §2.3 explicitly tolerates carrying fewer; no harmful path found. |
| F-5 | Observation (no consequence) | `kPtxEscortRetMs` (15 s) is assigned to `escAt` in `PtxCollectionDone` but the EscortRet case resolves on `g_ptx.at` (6 s enter + 3 s confirm ≈ 9 s) — the leg is bounded *tighter* than its named cap; the 15 s value is dead. |
| F-6 | Observation (inherited shape) | Loss of `g_ptx.veh` mid-collection: the door point is frozen at the take, and the load ladder fails the job clean at its deadline — the shipped Loading exposure, unchanged in kind. |

## 10. Hardware-reserved rows (NOT TESTED — source cannot settle these)

1. **First-ever `pbus` spawn on the port** — the model has never
   been spawned by this mod; if it never streams, the load-leg
   van fallback (F-3's sibling path) carries the job. (Report
   rows 4/9.)
2. **The actual seat count** — `transport bus seats=<n>` on real
   hardware; every capacity consequence of a small or odd read.
3. **Escort attach in motion** — the grab attach carrying a
   prisoner at the escort's side over real pathing (cuffs
   visible through the walk; uncuffed variant identical).
4. **Bus crew behaviour** — prisguard exits, driver stays,
   sequential escorts, escort re-entry (incl. the no-free-seat
   case leaving him at the scene).
5. **§3.2 collection in practice** — exit-into-the-grab from the
   officer's own car door, incl. F-1's scenario (batch, §3.2
   last, exit stalls) which hardware will now meet as a failed
   job until F-1 is corrected.
6. **Escort fallback under real blockage** — door geometry /
   prop blockage producing the sampler verdict and the direct
   load (report row 8; NOT FORCED by design).
7. **`TASK_GO_TO_COORD_ANY_MEANS` pathing quality** for the
   walk-back on the port (registered=true is desk evidence
   only), and the go-to-entity fallback's door-read behaviour
   on the bus if the probe ever misses.
8. **Cancel with a batch mid-escort** — whole-job unwind with a
   held prisoner standing free of the attach (report row 10).

---

*Audit basis: snapshot sources only (candidate ZIP vs predecessor
ZIP diff, prep, report, in-tree tables). No builds were run and
no code was changed. Census and gate figures quoted from the
report are builder evidence, not independently reproduced here.*
