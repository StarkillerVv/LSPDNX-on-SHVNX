# AUDIT B — State Machines + Functions (LSPDNX)

Read-only audit, Area B of the 11-area parallel audit. Nothing under `src/` was
edited; nothing was built. This document is the only write.

## Pin

- Tree: `~/workspace/LSPDNX-on-SHVNX`
- `build/lspdnx.nro` SHA256 `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2` (matches pin)
- `src/main.cpp`: 39,226 lines. `src/` total per pin: 42,065 lines. (A raw
  `wc -l` over every file under `src/` gives 42,545; the difference is the
  parked header `src/parked/outfits_parked.h` (463) and `src/svc.s` (17),
  i.e. counting scope, not tree drift.)
- All line numbers below are from this pinned tree.
- This audit supersedes `docs/AUDIT-P2-DYNAMIC.md` (old tree, 16 machines)
  for state-machine coverage.

## Method

Function inventory was built mechanically (single-pass tokenizer over
`src/main.cpp`, column-0 definition parse, name-level call census), then
every machine was read stage-by-stage at its tick, its reset funnel, and its
start path. Each strand verdict below names the code path that proves the
exit; where no exit exists, it is a graded finding with the exact scenario.

Headline result: **no machine has a terminal strand.** Every stage of every
machine reaches an exit under subject death/deletion, officer death, duty
drop, menu open/close, stop begin/end, and vehicle enter/exit — with four
conditional exceptions graded as findings (B-03, B-04, B-05, B-06) and one
cross-cutting behaviour defect (B-02: officer-down endings are unreachable
in three machines, so on death those machines pause and resume instead of
ending — bounded, never stuck).

---

## 1. Function inventory

- **1,022 unique top-level function names defined** in `src/main.cpp`, plus
  ~35 genuine struct/class methods (store `Load/Save/Get/Set`, `StrBufT`
  `Add/Num/Hex`, store constructors, `SelfTest::Step` at main.cpp:11857) —
  ≈1,057 function definitions total.
- **70 forward declarations** in the header block (main.cpp:204–323). All 70
  are defined. (One apparent orphan, `PursuitStartFromStop` decl :309, is
  defined at :37173 with a wrapped signature.)
- **Call-graph sanity:** roots are `Run()` (main.cpp:38969, the cooperative
  `for(;;)` loop), the descriptor entry (`shvPluginQuery` / `kDescriptor`
  referencing `Initialize`), menu page hooks, and the API native table.
  Every top-level function is called by name from somewhere **except 15, all
  justified**:
  - 14 API handlers `H_*` (main.cpp:1013–1107: `H_ApiVersion`, `H_IsOnDuty`,
    `H_SetDuty`, `H_GetAgency`, `H_GetStation`, `H_SetAgency`,
    `H_GetLoadout`, `H_GetSnapshotState`, `H_PersonaEnsure`, `H_PersonaGet`,
    `H_PersonaSet`, `H_PersonaSetPullable`, `H_EventCount`, `H_EventGet`) —
    registered in the `kNatives[]` table inside `Initialize`
    (main.cpp:1124–1135), hashes from `src/api.h` (frozen API v0–v2,
    LSPDNX01–14). Reachable only through the native dispatcher, by design.
  - `Initialize` itself — referenced by `kDescriptor` and the entry point.
- **30 `*SelfTest` functions** (TmSceneSelfTest :19332, ChkSelfTest :21853,
  RecordsSelfTest :22487, five Custody :27202–27308, three Tools
  :27451–27627, four Callouts :31868–31989, five Backup :36384–36538, three
  Ems :36635–36687, five Pursuit :38348–38464, WelcomeSelfTest :38931,
  WriteSelfTestFile :12705) — reachable only from the boot self-test stage
  machine in `Run`. Justified.
- **Dead code: zero** top-level functions are defined-never-reachable.
- **Provably unreachable branches:** exactly three, all the same shape —
  officer-death branches sitting behind `PlayerReady`, which already
  guarantees a living ped (finding B-02). Plus one retired value: DLS memory
  locator phase 1 is never assigned (`DmWalkStep` writes phase 2 directly);
  it is a retired enum value, not a live branch.
- **Loops:** 70 `while` loops, all bounded by fixed caps (string buffers,
  store scans, table sizes, retry counts ≤3). Exactly three `WAIT(` sites in
  the tree: `Run` pause-menu `WAIT(100)` (:39036), `Run` main `WAIT(0)`
  (:39215) — and `CalloutModelReady` (:29532), the only WAIT outside `Run`
  (finding B-01).
- **Duplicated logic:** no behavioural drift found. Identical-body distance
  helpers and five private string helpers are cosmetic duplication (B-10).
  The tow/insurance (Svc) and prisoner-transport (PTX) progress watchdogs
  are documented parallel implementations with intentionally different
  constants, not drift.

### Tick order in `Run` (context for every strand proof below)

WelcomeTick (gate) → menu tick/draw or menu-open chords (LB+Up main page,
LB+Left Pullover page 3 if a stop is active, LB+Right Backup page 17 if on
duty) → MrpdIpl / StationAccess / StationBlips / MrpdWanted → DutyPhone →
CompuLiteTick → ToolsTick → DoorLock → DlsMemTick → DlsTick → Headlight →
FleetTest → Pullover → ChkTick → Custody → Callouts → Pursuit → Backup →
Garage → DutyFlow → LockerScene → GarageScene → Traffic → ApplyPendingAgency
/ ApplyPendingDuty → DutyStageTick → boot-recovery leg → persona generation
→ SelfTest step → dirty-save (1 s check) → CornerHintDraw → `WAIT(0)`.

---

## 2. Machines

28 primary machines (M1–M28) plus an auxiliary group (AUX). Per machine:
stages, transitions incl. timers, strand verdict.

### M1 — Core duty staging + boot recovery
State: `dutyStage` 0 idle / 1 applying / 2 restoring (in `CoreState`),
`pendingDuty`, `pendingAgency`, `recoveryPending`, `dutyDeadline`.
- 0→1: `ApplyPendingDuty` (refused if `dutyStage != 0` or state already
  matches); stage 1 applies model/loadout when the model lands.
- 1→0: completion, or `DutyStageTick` (:1561) timeout at **5,000 ms** →
  abort, `onDuty=false`, notify.
- 0→2: boot with persisted duty ON forces duty OFF and sets
  `recoveryPending`; stage 2 runs on the first ready tick and restores the
  civilian snapshot. 2→0: restore done, or 5,000 ms timeout (snapshot kept).
- `ApplyPendingAgency`: off-duty only.
- **Strand verdict: NO STRAND.** Both working stages are deadline-driven;
  duty drop is itself the machine's output, not an interruption it can miss.

### M2 — Pullover stop (`Pullover g_stop`, struct :13242)
Phases: 0 idle / 1 pulling-over / 2 stopped. Single exit funnel
`StopEnd(why)` (:14114) — the only `phase=0` write in the tree; 8 reasons
(`StopEndWhy` :13889: LetGo / SirenOff / Lost / Abandoned / Duty / Fled /
Towed / Insured).
- 0→1: `StopBegin` (:13734) on a validated candidate (idle targeting is
  revalidated per candidate via `StopCandidate`; stale idle fields are
  harmless).
- 1→2: park complete under supervision (500 ms cadence `kStopSuperviseMs`).
- 1 exits: park timeout **25,000 ms** (`kStopTimeoutMs`); one re-task at
  **6,000 ms** (`kStopRetaskMs`) then `StopHardStop`; abandon >80 m;
  siren-off (2-sample debounce); target vehicle/driver gone → `kStopLost`;
  duty drop → `kStopDuty`; re-entry via `StopEnterParking` (core / marker /
  behind).
- 2 exits: officer-driven by design (let-go, flee → pursuit seam, tow /
  insurance handover, custody claim, duty drop, abandon >45 m, target
  gone). **Phase 2 has no max duration — deliberate** (LSPDFR-shaped: a
  stopped stop ends on an officer action or an interruption, all of which
  are handled).
- Other timers: acquire 250 ms, target grace 1,500 ms, window 3,000 ms,
  lockout 2,500 ms, cancel-arm 2,000 ms; §20 combo arm window 250 ms
  (`kStopComboWindowMs`), resolved in `StopVehicleTick`/`ContactTick`,
  cleared by both `StopBegin` and `StopEnd`.
- Reset discipline: `StopEnd`'s reset list was checked field-by-field
  against the struct. Fields not zeroed (park coords, startedAt, taskedAt,
  superviseAt, stillChecks, holdAt, sirenCheckAt, target fields, windowUntil,
  mark coords) are all either re-stamped at `StopBegin`, revalidated before
  use, or past-dated-harmless. `markBlip` is removed via `StopRemoveBlip`
  (by-reference, zeroes the handle) in `StopEnd` and zeroed at `StopBegin`.
- **Strand verdict: NO STRAND** under every interruption in scope.

### M3 — Custom Pullover layer (placement + follow/mimic/marker + horn)
State: `MarkerPlace g_place` (active/armA/armB), `cpMode`
(none/marker/follow/mimic), `followState` 0 driving / 1 parking / 2 parked,
`hornHoldAt/hornFired`.
- Placement: aborts on stop end, menu reopen, or `!ready`
  (`StopPlaceTick`); A confirms, B returns to menu page 3. No timer needed —
  every exit is an event that is checked per tick.
- Follow: 500 ms supervision; officer-still ×2 samples → endpoint parking;
  officer pulls away ≥1.0 m/s → resume follow. The core phase-1 abandon
  check (>80 m) runs **before** the follow suspension, so driving away ends
  the stop rather than stranding the follower.
- Mimic: inert on foot (officer-vehicle anchor only); issues only while the
  officer moves; no state persists past the stop.
- Horn reposition: one fire per 800 ms hold, seated in the officer vehicle,
  menu closed, not placing.
- **Strand verdict: NO STRAND.** The whole layer is subordinate to M2 and
  dies with `StopEnd`.

### M4 — Contact binding (`ContactBind g_contact`, :15219)
State: active + ped/veh binding; `ContactClear` / `ContactBindTo` /
`ContactLetGo`; `ContactTick` (:15542) runs every phase from `PulloverTick`.
- Supervision lapses the binding on: off duty, stop phase ≠ 0 (the stop
  owns the subject), ped gone/dead, `CustodyHasEntry` (custody owns him),
  officer >30 m (once ready).
- Subject accessors are dual-source (contact vs stop fields), so pages keep
  working across the contact→stop and contact→custody handoffs.
- **Strand verdict: NO STRAND.** Officer entering a vehicle and driving off
  is covered by the 30 m lapse; staying in-vehicle within 30 m keeps the
  binding, and every contact context independently requires on-foot.

### M5 — Vehicle page binding (`VehPageBind g_vehBind`, :16698)
State: bound vehicle + plate + session search memory slot (8 slots,
plate-keyed, oldest-first recycle).
- Coupled form is **derived, never stored** (`VehBindCoupled`: bound veh ==
  live stop's veh while phase ≠ 0), so a stop ending under a binding leaves
  the binding standalone — no stale coupling is possible.
- Every read path re-checks `DOES_ENTITY_EXIST`; a deleted bound vehicle
  degrades to "no subject", it cannot strand a page.
- **Strand verdict: NO STRAND.** Session persistence of search memory is by
  design (plate-keyed, like the plate cache).

### M6 — Custody entries (`CustodyEntry g_custody[4]`, :24301)
States (:24252): Free / Detained / Arrested / Held / Follow / Entering /
Seated / Transport / Tackled / Releasing; base state Detained/Arrested
underlies the presentation states. Supervision: `CustodySupervise` (:26769)
on a 500 ms cadence (`kCustodyScanMs`); `CustodyTick` (:27125).
- Dead/gone ped → `CustodyClearEntry(idx,false)` from supervision.
  `CustodyClearEntry` (:24641) resets **every** field and removes the blip
  via `StopRemoveBlip` — verified complete.
- Entering: warp deadline **6,000 ms** (`kCustodyEnterMs`); `holdAt` is a
  hard deadline → standing.
- Tackled: completes at `e.at`. Releasing: exits on out-of-vehicle **or**
  deadline (teleports beside the car if still seated at the deadline).
- Held: attach watchdog — 2 failed scans → one re-grab → standing.
  Officer entering a vehicle forces Held/Follow → standing.
- Seated in a deleted vehicle → standing (existence check per scan).
- Off duty: full unwind in `CustodyTick` — `BookTeardown` +
  `TransportFail` + `ClearEntry` on all slots + route blip removed.
- Standing states (Detained/Arrested/Held/Follow/Seated) have **no time
  backstop by design** — they end on officer verbs, booking, transport,
  death, or duty drop, all present.
- **Strand verdict: NO STRAND.**

### M7 — Booking sequence (`CustodyBooking g_book`, :25534)
Stages: Idle / FadeOut / Hold. Record written in `Place` (modes 0 guard /
1 cells / 2 transport); start refuses without `CustodyRecordReady`
(checked **before** the fade).
- FadeOut → Place on `faded || now ≥ at` where `at = start + 3,500 ms`;
  the guard-model wait is `loaded || timeout` — both legs time-bounded.
- Hold → Idle at +700 ms with fade-in.
- Post-Idle cleanup: guard+prisoner pairs release at 120 m **or** at
  `cleanAt` (+60 s, timer-based, officer-independent). Cell peds (ring of
  4) thaw+release when the officer is >120 m from the cells — **distance
  only, no time backstop**; an officer who stays at MRPD keeps them frozen
  indefinitely, but the ring wraps and releases the oldest on the next
  booking, so the state is bounded in count and self-healing. Noted as an
  observation, not a defect.
- Duty drop: `CustodyBookTeardown` fades in and returns to Idle. (Teardown
  does not clear `cellPeds`; the distance leg in `CustodyBookTick` still
  runs while ready and owns them — verified, no leak.)
- **Strand verdict: NO STRAND.**

### M8 — Prisoner transport PTX (`CustodyTransport g_ptx`, :25810)
Stages: Idle / Load / Enroute / Walkup / Loading / Reenter / ToDrop /
Depart. **Best backstop coverage in the tree** — every stage has both an
event exit and a timer exit:
- Load: **5,000 ms** (`kPtxLoadMs`) model deadline → fail/reset.
- Enroute: progress watchdog — 18,000 ms window / 5 m progress
  (`kPtxWdWindowMs`/`kPtxWdProgressM`), max 2 reroutes
  (`kPtxMaxReroutes`), then a 25 m fallback placement.
- Walkup: **20,000 ms** (`kPtxWalkTimeoutMs`) → Loading anyway.
- Loading: enter deadline 6,000 ms (`kPtxEnterMs`) + 3,000 ms warp-confirm.
- ToDrop: **90,000 ms** (`kPtxDropTimeoutMs`) → one relocate retry →
  deliver-in-place.
- Depart: **60,000 ms** (`kPtxDepartMs`) or 120 m despawn.
- Committed prisoners are revalidated every tick; dead/cleared entries are
  pruned, and count reaching 0 → `CustodyTransportFail` (prisoners back to
  standing). Cancellation is offered only in Load/Enroute/Walkup and in
  Loading before the first boarder — after that the machine always
  completes, by design.
- `destX/Y/Z` are not cleared by `CustodyTransportReset` but are written by
  `CustodyTransportDrive` before every read on every job — verified
  write-before-read, no stale leak.
- **Strand verdict: NO STRAND.**

### M9 — Vehicle services, tow/insurance (`VehicleService g_svc`, :16958)
Stages: None / Load / Enroute / Pause / Depart. Standalone (contextual,
any vehicle) and stop-coupled forms; coupled calls are torn down by
`StopEnd` via `StopServiceTeardown` (Depart exempt — it is already
leaving); standalone calls survive a stop end by design and finish under
`StopServiceTick`, which runs in every `PulloverTick` phase.
- Load: **5,000 ms** (`kSvcLoadMs`).
- Enroute: stuck watchdog 18,000 ms / 5 m (`kSvcStuckMs`), max 2 relocations
  + 1 fallback placement, absolute drive timeout **120,000 ms**
  (`kSvcDriveTimeoutMs`) → handover-in-place.
- Pause: **2,500 ms** (`kSvcPauseMs`). Depart: **40,000 ms**
  (`kSvcDepartMs`) or 130 m.
- Responder or target death/deletion → release + reset. Same verified
  write-before-read pattern for `destX/Y/Z` as M8.
- **Strand verdict: NO STRAND.**

### M10 — Callouts (`CalloutsState g_co`, :28949; scene registry :28968)
States: Idle / Offer / Active. Offer expires at **30,000 ms** (set :29357);
expiry is checked before accept; A accepts / B refuses with an
`offerBtnBlock` UI latch so the accepting press cannot leak into the scene.
- Scene: deadline = start + **12 min** (:30268); abandon = 650 m held 10 s;
  off duty → `CalloutEndScene(8)` from `CalloutsTick`. Officer-dead outcome
  6 exists but is unreachable — see B-02.
- `CalloutEndScene` (:29396) is the single funnel and walks the whole
  registry on **every** exit: props via the TM placed set, service tow,
  peds (skipping custody-claimed), vehicles (skipping custody rides), blip.
  Chase stages 20/21/22 delegate endings to `CalloutChaseTick500` / the
  pursuit and are exempt from deadline/abandon — the pursuit's own endings
  (M16) bound them.
- Tow sub-machine (:29693): stage 1 **90 s** → depart empty; stage 2 attach
  /delete at +1,500 ms; stage 3 releases only when the officer is >120 m —
  no time cap, but `CalloutEndScene` releases `svcVeh`/`svcPed` regardless,
  so the 12-min scene deadline bounds it (B-09, low).
- **Strand verdict: NO STRAND** (with B-01 on the spawn path and B-09).

### M11 — Backup units (`BackupState g_bk`; units[5], :32257)
Unit states: Free / Loading / Enroute / OnScene / Leaving / Airborne
(:32257–32262); ground cap 4 + air slot. Supervision `BackupSuperviseUnit`
(:33480) on 250 ms (`kBkSuperviseMs`).
- Loading: deadline → free slot.
- Enroute: deadline **90 s** → one retry (+60 s) → dismiss. Pursuit-hunt
  branch has no deadline while `pursuitActive` — bounded by pursuit
  lifetime (M16 always ends).
- OnScene: **no timeout, by design** — exits are dismiss (per-unit and
  dismiss-all), teardown, crew death.
- Leaving: freed at range (130 m ground / 250 m air / releaseFar) **or**
  stageAt + 90 s — except departMode 1 (EMS hospital run), exempt from both
  until `depArrived`; the EMS phase-3 300 s timeout (M28) is its
  cross-machine backstop.
- Airborne: vehicle/driver death → free; orbit re-task beyond 60 m.
- Teardown: `BackupTick` (:35915) — when anything is active and
  (`!onDuty` || officer-dead-term) → `BackupTeardownAll` (:33381) frees
  units, partner, felony, K9-busy, the pursuit seam, and EMS. The
  officer-dead term is unreachable (B-02); the duty-drop term carries the
  teardown in practice.
- **Strand verdict: NO STRAND** (B-02, B-07 apply).

### M12 — Partner (in `g_bk`; `BackupPartnerTick` :33907)
Stages: 0 none / 1 loading / 2 active / 3 leaving.
- 1→off: model loaded, or **6 s** timeout.
- 2: ped gone → clear; ped dead → "Partner is down" + release + clear.
  No session timeout — by design (a partner is dismissed, not expired).
- 3: release at >60 m or at `partnerAt` (+30 s, stamped at toggle-off).
  Seat-warp fallback at `partnerSeatAt` + 6 s.
- **Strand verdict: NO STRAND.**

### M13 — Felony stop (in `g_bk`; `BackupFelonyTick` :34125)
Stages: 0 boxing / 1 ordering-out / 2 complete (`End(true)`).
- Ends on: stop not active / phase ≠ 2 / vehicle mismatch, vehicle gone,
  vehicle speed >3.
- 0→1 at `felonyAt` = start + 4,000 ms.
- 1: per-occupant advance on dead / gone / custody / fleeing. **A seated
  occupant is issued `TASK_LEAVE_VEHICLE` once (`felonyAt = now` doubles
  as the issued flag) and the tick returns while he is in any vehicle —
  there is no per-occupant timeout** (B-04). The procedure stalls for the
  stop's lifetime; phase 2 has no max duration (M2), so the only exits are
  external (stop end, vehicle move, custody by another path).
- **Strand verdict: CONDITIONAL STRAND (B-04)** — bounded by the stop, not
  self-terminating.

### M14 — K9 search (in `g_bk`; `BackupK9Tick` :34306)
Stages: 0 to-subject / 1 indicating / 2 returning. `k9At` caps:
**12 s / +4 s / +6 s**. Dog or target gone → `k9Busy=false`;
`BackupTeardownAll` clears `k9Busy`.
- **Strand verdict: NO STRAND.**

### M15 — Backup dispatch aux: suggestion, coroner report, auto-panic
- Suggestion: `suggLive` expires at `suggAt` (**30 s**); accept/decline are
  menu actions; expiry is unconditional.
- Coroner report: `reportPending` fires at `reportAt` (**+40 s**).
- Auto-panic (`BackupAutoPanicTick` :34619): stateless detector over
  vitals deltas + weapon-damage attribution, cooldown **120,000 ms**
  (`kPanicCooldownMs`); probe failure disarms (`panicArmed=false`) rather
  than guessing.
- **Strand verdict: NO STRAND.** (Staleness of the report fields across a
  duty drop is B-07, cosmetic.)

### M16 — Pursuit (`PursuitState g_pu`, :36952)
Phases 1–3 (at 30 s / 90 s, `PursuitPhaseAt`), levels 1–5 (90 s clock +
events, capped), vehicle mode and foot (bailed) mode. 500 ms beats;
`PursuitTick` (:38330) returns while `!PlayerReady` (see B-02).
Endings (`PursuitTick500`), all funnelled through `PursuitFinish` (:37321 —
seam clear, strip cleanup, deploy cleanup, blip, stats/records,
`g_pu = PursuitState{}`):
- off duty → GivenUp; suspect ped gone → Lost; custody claim → Arrested;
  ped dead → Wrecked; no visual for **30 s** → Lost (a helicopter within
  250 m pauses the visual clock). Officer-dead → GivenUp exists but is
  unreachable (B-02); the practical death exit is Lost, because the visual
  clock keeps running during death and fires on the first beat after
  respawn if death lasted >30 s.
- Bail (vehicle gone / wrecked / pinned 8 s / strip crawl 5 s) → foot mode;
  all endings still apply on foot.
- Surrender: boxed by ≥2 officer vehicles <12 m + still 4 s → claim,
  retried per beat.
- **Strand verdict: NO TERMINAL STRAND** (B-02, B-05 apply).

### M17 — Pursuit spike strip (in `g_pu`, `stripStage`)
Stage 1: model-load deadline **4 s** → place or fail. Placed prop is in the
TM placed set and is deleted at `PursuitFinish` (`PursuitStripCleanup`) —
documented lifecycle.
- **Strand verdict: NO STRAND.**

### M18 — Pursuit roadblock deployment (in `g_pu`, `depStage`)
Auto-trigger: first at 90 s, then 60 s gaps. Stage 1: timeout **90 s** /
suspect-past-block → fail. Stage 2: suspect routed >250 m away → cleanup.
Stage 3: resolved >150 m → cleanup. All other exits via
`PursuitDeployCleanup` from `PursuitFinish`.
- **Defect (B-05):** `PursuitDeployTick500` (:37895) returns early when the
  suspect vehicle is gone, and `PursuitBail` does not call
  `PursuitDeployCleanup` — on a bail, deployment props stay in the TM
  placed set and deployment units stay roadblock-flagged for the whole
  foot pursuit, cleaned only at `PursuitFinish`.
- **Strand verdict: NO TERMINAL STRAND; deferred-cleanup leak (B-05).**

### M19 — DUI checkpoint (`DuiOp g_chk`, :20777; homes `ChkHomeState`)
Op stage 0 closed / 1 deploying / 2 open; phase 0 idle / 1 driving-to-point
/ 2 checking / 3 DUI-pending. Supervision 500 ms (`kChkTickMs`).
- Deploy: **5,000 ms** deadline (`kChkDeployMs`) → place with what loaded;
  0 props → `ChkClose` abort.
- Open: **no timer — persistent deployment by design.** Exits: menu close
  (`ChkClose`), off duty → `ChkClose`, non-adopted reconcile (all props
  eaten by Clear Scene → close).
- `ChkStopWatch` classifies detained-stop endings (phase resets, counters
  kept). Phase 3 requests the tow exactly once (driver custody-claimed +
  out + service free).
- `ChkClose` (:21336) ends a detained stop via `StopEnd` (LetGo or Duty),
  removes the speed zone and the blip — the blip via a single raw
  `REMOVE_BLIP` gated on the `g_chkn.blipRemove` probe, handle zeroed
  regardless (B-08).
- Homes: keeper re-creates/adopts home blips on a slow cadence; adoption is
  positional and one-shot per home.
- **Strand verdict: NO STRAND** (B-08 is a blip-leak risk, not a strand).

### M20 — TM placement (`TrafficMgr g_tm`, :19079; `TmPlaceTick` :20157)
State: `placing` + `loadStage` 0/1/2; obstacle scan and strip tick on a
175 ms cadence.
- Placement aborts on menu open / `!ready` / scene active
  (`TmPlaceCancel`). Load stage 1 has a deadline (`kTmLoadTimeoutMs`
  family) → drop the catalog prop + cancel. A confirms, B returns to menu.
- **Strand verdict: NO STRAND.**

### M21 — TM placed set + scene loader + Close Road
Placed set: cap 250 (`kTmMaxPlaced`), session-persistent **by design**;
exits are Delete Last / Clear Scene / owner cleanups (callout, pursuit,
checkpoint flags ride the same set).
- Scene loader (`TmLoadTick` :19789): per-record `ldDeadline` → skip the
  record; the load always terminates.
- Close Road (`TmCloseTick` :19590): stage 1 deadline → stays open; stage 2
  reconcile on 500 ms forgets a line deleted by hand.
- **Strand verdict: NO STRAND.**

### M22 — Vehicle selector (`SceneState g_scene`, :10879; `GarageState g_garage`, :8877)
`GarageSceneTick` (:11571), `GaragePreviewTick` (:9023).
- Active scene closes on: `!ready` held >2 s (`lostAt`), officer >30 m
  from the garage, or off duty (`SceneClose`).
- Preview load: deadline **5,000 ms** → blocked flag + latch release;
  duty edge deletes the preview; changing the highlight abandons the load.
- Garage spawn: deadline **5,000 ms** → fail notify. `wantClaim` completes
  when the garage `spawnStage` returns to 0.
- **Strand verdict: NO STRAND.**

### M23 — Police locker + duty-point flow (`LockerState g_locker`, :10171; `DutyFlowState`)
`LockerSceneTick` (:10727), `LockerOpen` (:10571).
- `stageModel`: timeout **5,000 ms** → keep the current preview.
- `restoreStage` 1: model loaded → `LockerFinishRestore`; deadline
  (**5,000 ms**, `stageDeadline`) → unfreeze, snapshot KEPT, hold dropped,
  notify. While `!PlayerReady` the tick returns before the deadline check —
  the deadline fires on the first ready tick after respawn, so it is
  delayed, never lost.
- Active scene: `!menu.open` → `LockerAbort`; `!ready` >2 s → scene down
  WITHOUT touching the snapshot (boot recovery owns the civilian restore),
  `lockerSnapHeld=false`.
- `LockerOpen` refuses while `dutyStage != 0`; on-duty open is
  readout-only; snapshot capture+save failure → no scene.
- **Defect (B-06, narrow):** `LockerAbort` leaves `restoreStage=1` pending
  with the ped frozen, and `LockerOpen` has no `restoreStage` gate —
  reopening at the duty point inside the restore window re-captures the
  preview-dressed ped as the civilian snapshot and saves it.
- **Strand verdict: NO STRAND** (B-06 is a snapshot-integrity race).

### M24 — CompuTeLink shell (`CompUi g_comp`, :22779; `CompuLiteTick` :23951)
State: open/closing, shell 0 computer / 1 tablet, pages `kClHome…kClResult`
(:22770).
- Closing animation is dt-clamped (60 ms) → `CompClose` at anim ≤ 0
  (~150 ms). B → `CompBack` → close. Both exits are unconditional.
- Subject ped despawning on the PedCard page releases the headshot and
  rebuilds rows — no dangling subject state.
- Opener gates: on duty; MG-menu pad gate; LB held blocks; menu / placing
  / scene / place / fleet contexts block; in-car requires a DLS-fleet
  police model (`VehicleModelKey`).
- **Observation:** the open branch has no duty/death gate — the shell
  survives a duty drop and officer death while open. Exits still work, so
  this is not a strand; it is a behaviour note for the parent audit.
- **Strand verdict: NO STRAND.**

### M25 — Welcome screen (`WelcomeState g_welcome`, :38571)
Phases: 0 pending / 1 up / 2 tail / 3 done.
- 0 waits for selfTestDone + `PlayerReady` + menu closed.
- 1 dismisses on any census Just (59 ids) or the **30,000 ms** life timeout
  (`kWelcomeLifeMs`).
- 2 (tail) waits **only** on the buttons down at the dismiss frame
  (`tailMask`), hard cap **2,000 ms** (`kWelcomeTailCapMs`) → force-lift +
  log the holding id.
- **Strand verdict: NO STRAND.** The 2026-10-19 latch defect (tail waiting
  on all 59 ids at once, one permanently down) is designed out in this
  tree: the tail set is the dismiss-frame mask, and the cap is absolute.

### M26 — DLS engine + instance (`DlsInstance g_dls`, :8129; `DlsTick` :8276)
Instance stage 0–3 + `settingId` / `indState`; D-pad Left tap/hold
classifier, hold threshold **600 ms** (`kDleftHoldMs`).
- Bound vehicle gone → `DlsMemReleaseAll` + instance cleared; an in-flight
  D-pad Left press is dropped (documented as the sole dropped press).
- Entering a vehicle **without** a config does NOT detach — the pattern
  keeps running on the left vehicle, by design.
- Classifier: exactly one action per press; a context drop classifies at
  the drop, except the welcome-gate drop (cleared unclassified) and the
  vehicle-gone drop (above).
- The headlight classifier (`g_hl`, `HeadlightTick` :8642) mirrors this
  shape with the same 600 ms threshold and the same drop semantics —
  verified same discipline, no drift.
- **Strand verdict: NO STRAND.**

### M27 — DLS memory locator + reconciler (`DlsMemState g_dlsMem`, :6986)
Locator phases 0 walk / 2 scan / 3 done (phase 1 retired, never assigned).
Reconciler: snapshot-before-write, readback verify, fail latch
(`failId/failStage/failCfg`) held until the desire changes; restore on
stage 0 / detach / vehicle-gone / id change.
- `DmScanStep` is time-boxed (~2 ms past a 4-chunk minimum, 64-chunk hard
  cap per tick); `scanPos` advances even on a `DmQueryRange` failure (the
  chunk is abandoned and counted); regions are finite (≤8,192) — the scan
  **terminates without an overall timeout**, and no infinite loop exists
  here or anywhere else in the tree (see §1 loop census).
- **Strand verdict: NO STRAND.**

### M28 — EMS incident (`EmsState g_ems`, :34968; `EmsTick` :35799, from the Backup beat)
Phases: 0 responding / 1 working / 3 clearing (2 unused). Patients[8]:
Wait / Treat / Load / Loaded / Done / Left.
- Phase ≤1 with the ambulance unit not live → reset incident.
- Phase 0: **180 s** timeout → reset; deployed → scan patients + zone →
  phase 1.
- Phase 3: hospital arrival (`depArrived`) → report + unload + free +
  reset; **300 s** timeout → free + report + reset; transported == 0 →
  report + reset immediately.
- Coroner body watch: slot freed or **300 s** → release.
- Per-patient: Treat completes at `treatAt` (5–20 s by health); Load
  completes at the `loadAt` watchdog; Wait resolves on death / despawn /
  >75 m walk-away / medic-death reshuffle.
- **Defect (B-03): phase 1 has NO overall timeout.** While the medic is
  >4 m from the patient, `treatAt` is pushed +2 s per beat indefinitely
  (distance is 2D, so only horizontal separation matters). A live patient
  penned where the medic can never get within 4 m horizontally, with a
  live medic and a live ambulance, loops phase 1 forever; exits are only
  patient resolution, ambulance loss, or duty-drop teardown
  (`BackupTeardownAll` → `EmsTeardown`, verified :33402). While stuck,
  `g_ems.active` also blocks any new EMS incident.
- **Strand verdict: CONDITIONAL STRAND (B-03)** — event-exits exist, the
  timer exit every sibling phase has is missing.

### AUX — Auxiliary machines (verified, brief)
- **Fleet test** (`FleetTestState` :9307; phases Idle/Load/Attach/Stage/
  Stage0/EndSettle/EndLoad :9298): every phase deadline-driven — load
  5,000 ms, attach 3,000 ms, dwell 1,200 ms, stage0 700 ms, settle 600 ms,
  out-of-car pause abort 10,000 ms (deadline frozen via `pauseRemaining`),
  menu-close abort except in end phases, EndLoad retries capped (<2) then
  finalize regardless. Index 16 (riot2) expects LOADFAIL. NO STRAND.
- **Radar/ALPR pollers** (`ToolsState g_tools` :27844; poll 250 ms
  `kToolsPollMs`): not stage machines but lifecycle state — captures expire
  at 60 s (`ToolsCapturePrune`, per frame), `flagUntil` mirrors the newest
  capture, alert clears at `alertUntil` (+60 s) or when the alert vehicle
  is gone (checked per frame even while suspended). ALPR scans are
  displacement-earned: min gap 2,000 ms, backstop 15,000 ms, per-plate
  dedupe 60,000 ms. Suspension contexts: stop/menu/shell/placing/scene/
  place/fleet/callout/pursuit. NO STRAND.
- **Station access one-shots:** Sheriff stations (`SheriffTick` :3550)
  stage 0→1 on trigger, forms retried at 5 s intervals, **60 s** deadline,
  stages 2/3 terminal-by-design (IPL loaded / failed-logged). MRPD doors
  (:3691) stage 0/1/2 one-shot with the same terminal shape. MRPD IPL:
  one-shot at first ready tick. Blip keeper 2 s cadence; blip graveyard
  janitor: 8 slots, 500 ms cadence, recycled-handle guard
  (`BlipHandleIsLive`). NO STRAND.
- **Self-test sequencer** (`test.stage` 0–4 in `Run`): stage-gated,
  feeds M25's phase 0. A hung stage would suppress the welcome screen
  only; gameplay gates do not depend on it. NO STRAND.

---

## 3. Timeout / backstop census

| Machine | Timers / failsafes (values) | No-timeout waits | Single-exit risk |
|---|---|---|---|
| M1 duty staging | stage deadline 5,000 ms ×2 | none | no (event + timer) |
| M2 pullover | park 25,000; re-task 6,000; supervise 500; acquire 250; grace 1,500; window 3,000; lockout 2,500; cancel-arm 2,000; abandon 80 m / 45 m; siren-off 2-sample debounce | phase 2 duration (by design; 6+ event exits) | no |
| M3 CP layer | horn hold 800; follow supervision 500; still ×2 samples | placement (event exits only, per-tick checked) | no |
| M4 contact | 30 m lapse (distance) | none — supervision every tick | no |
| M5 veh binding | none (derived coupling, existence-checked reads) | n/a | no |
| M6 custody | scan 500; enter warp 6,000; hold hard deadline; tackled `at`; releasing deadline; held watchdog 2 scans + 1 re-grab | standing states (by design; verb/death/duty exits) | no |
| M7 booking | fade 3,500; hold 700; pair cleanup 60 s / 120 m | cell ring: distance-only (bounded ring, wraps) | no |
| M8 PTX | load 5,000; watchdog 18,000/5 m, ≤2 reroutes, 25 m fallback; walkup 20,000; enter 6,000 + 3,000 confirm; drop 90,000 + 1 retry; depart 60,000 / 120 m | none | no — model machine |
| M9 services | load 5,000; stuck 18,000/5 m, ≤2 reloc + 1 fallback; drive cap 120,000; pause 2,500; depart 40,000 / 130 m | none | no |
| M10 callouts | offer 30,000; scene 12 min; abandon 650 m × 10 s; tow 90 s / +1,500 | tow stage 3 (bounded by scene deadline) — B-09 | no |
| M11 backup units | loading deadline; enroute 90 s + 60 s retry; leaving 90 s / 130 m / 250 m | OnScene (by design; dismiss/teardown/death exits); pursuit-hunt enroute (bounded by M16) | no |
| M12 partner | load 6,000; leaving 30 s / 60 m; seat warp 6 s | active stage (by design) | no |
| M13 felony | boxing 4,000 | **occupant exit: NO timeout — B-04** | **yes (stage 1)** |
| M14 K9 | 12 s / +4 s / +6 s caps | none | no |
| M15 dispatch aux | suggestion 30 s; report +40 s; panic cooldown 120,000 | none | no |
| M16 pursuit | phases 30/90 s; level clock 90 s; no-visual 30 s (heli ≤250 m pauses); pinned 8 s; strip crawl 5 s; surrender still 4 s | none | no |
| M17 spike strip | load deadline 4 s | prop lifetime = pursuit (documented) | no |
| M18 roadblock | stage1 90 s; routed-away 250 m; resolved 150 m; auto-trigger 90 s / 60 s | **bail path skips cleanup — B-05** | no |
| M19 DUI checkpoint | deploy 5,000; supervision 500 | open stage (by design; menu/duty/reconcile exits) | no |
| M20 TM placement | load deadline (`kTmLoadTimeoutMs` family); scan 175 ms | none | no |
| M21 TM placed set | per-record `ldDeadline`; close reconcile 500 ms | placed set persistence (by design) | no |
| M22 selector | preview 5,000; spawn 5,000; lost 2 s; range 30 m | none | no |
| M23 locker | stageModel 5,000; restore deadline 5,000; lost 2 s | restore deadline deferred while `!ready` (fires first ready tick) | no |
| M24 CompuTeLink | closing anim ~150 ms (dt-clamped) | open state (B always live) | no |
| M25 welcome | life 30,000; tail cap 2,000 | none | no |
| M26 DLS engine | hold classifier 600 ms | none | no |
| M27 DLS locator | per-tick time-box ~2 ms / 64 chunks; finite regions ≤8,192 | no overall timeout — termination proven by construction | no |
| M28 EMS | phase0 180 s; phase3 300 s; coroner 300 s; treat 5–20 s; load watchdog | **phase 1: NO overall timeout — B-03** | **yes (phase 1, timer leg)** |
| AUX fleet test | 5,000 / 3,000 / 1,200 / 700 / 600; pause abort 10,000; retries <2 | none | no |
| AUX tools | poll 250; captures 60 s; alert 60 s; ALPR gap 2,000 / backstop 15,000; dedupe 60,000 | none | no |
| AUX stations | form retry 5 s; deadline 60 s; keeper 2 s; graveyard 500 ms | terminal stages are one-shot outcomes | no |

**Flagged waits with no timeout:** B-01 (busy-wait, has a deadline but
blocks the cooperative loop), B-03 (EMS phase 1), B-04 (felony occupant
exit), B-09 (callout tow stage 3, bounded externally). No other wait or
loop in the tree lacks a bound.

---

## 4. Global-state census

~197 file-scope mutable `g_*` globals (column-0 declaration census), plus
struct-internal state. Categories:

- **Store pointers** (~14: `g_dutyStore`, `g_backupStore`, persona/court/
  pursuit stores…): set once in `Run` from stack stores; journaled
  persistence is by design.
- **Core:** `g_core`, `g_civ` (civilian snapshot), `g_menu`.
- **Machine singletons:** `g_stop`, `g_contact`, `g_vehBind`, `g_svc`,
  `g_tm`, `g_chk`/`g_chkHome`, `g_comp`, `g_custody[4]`, `g_book`, `g_ptx`,
  `g_tools`, `g_co`, `g_bk`, `g_ems` (+`g_emsSerial`), `g_pu`
  (+`g_puOutcome`), `g_dls`, `g_dlsMem` (+ scan tables), `g_garage`,
  `g_scene`, `g_locker`, `g_dutyFlow`, `g_fleetTest`, `g_welcome`,
  `g_place`, `g_hl`.
- **Caches:** `g_vehNameCache`, `g_dlsCache[8]`, `g_dlsSlotMaps[8]`,
  `g_recPersons`/`g_recCases`, `g_vehRecs`, `g_compSubj`/`g_compVeh`,
  `g_vehSearchMem[8]`. Persona records (16) are intentionally
  session-persistent.
- **Probe structs** (~10: `g_sn`, `g_p2n`, `g_cun`, `g_tn`, `g_con`,
  `g_bkn`, `g_emsn`, `g_chkn`, `g_tmn`, `g_vnn`, station natives): probed
  once, read-only thereafter in practice.
- **Log rings:** `g_stopLog`, `g_doorLog`, `g_compGateLog`, `g_hlLog`,
  station log structs — append-only rings, no cross-job semantics.

**Reset discipline (verified):** per-job structs are reset by their single
funnels — `StopEnd` (M2, field-checked), `CustodyClearEntry` (complete),
`CustodyTransportReset`, `StopServiceReset`, `CalloutEndScene`
(`s = CalloutScene{}`), `PursuitFinish` (`g_pu = PursuitState{}`),
`EmsResetIncident`, `BackupFreeUnit` (`u = BackupUnit()`).

**Stale-state leaks across jobs:** exactly one cluster — B-07 (backup
teardown leftovers). Two apparent cases verified clean: PTX and Svc
`destX/Y/Z` (write-before-read every job, M8/M9); booking `cellPeds`
surviving `BookTeardown` (owned by the still-running distance leg in
`CustodyBookTick`, M7). `g_stop`'s non-zeroed fields are revalidated or
re-stamped before use (M2).

---

## 5. Findings

### B-01 — Logic (high): busy-wait inside the cooperative tick
`CalloutModelReady`, main.cpp:29527–29536 spins
`while (!HAS_MODEL_LOADED) { if (now > deadline) return false; WAIT(0); }`
with a 2,000 ms deadline, and is called per model from `CalloutSpawnPed`
(:29564), `CalloutSpawnVeh` (:29576), the callout tow spawn (:29664), and
the A5 duty-props `place()` (:30131). A scene build invokes it up to ~6×
sequentially.
**Scenario:** accepting a callout in an unstreamed area with cold models
freezes the whole plugin for up to ~12 s worst case. `WAIT(0)` yields the
script thread, but no other LSPDNX machine ticks during the spin, while
`GET_GAME_TIMER` keeps running — on resume, supervision deadlines across
the stop/custody/pursuit machines fire in a burst (acquire windows,
custody scans, pursuit visual clock all measure the frozen interval as
elapsed). It is the only WAIT outside `Run` (:39215/:39036) and
contradicts the staged-load discipline every other machine in the tree
uses (deadline + retry next tick).

### B-02 — Logic: officer-down endings are provably unreachable in 3 machines
`PlayerReady` (main.cpp:1144) already guarantees the ped exists and
`!IS_ENTITY_DEAD(ped, true)`. Three machines check death again behind it:
- `CalloutSceneTick500` (:31563–31568): returns early on `!PlayerReady`,
  then `IS_ENTITY_DEAD(officer,false)` → `CalloutEndScene(6,"officerdown")`
  — outcome 6 can never fire.
- `PursuitTick500` (:38116–38121): officer-dead → `PursuitFinish(GivenUp)`
  — unreachable; `PursuitTick` (:38330) returns while `!PlayerReady`.
- `BackupTick` (:35932–35935): the teardown term
  `anyActive && (ready && IS_ENTITY_DEAD(ped,false))` can never be true;
  teardown happens only via the `!onDuty` term.
**Scenario/consequence:** when the officer dies, all three machines pause
and resume after respawn instead of standing down as their comments
describe. Bounded, never stuck — pursuit still ends (Lost, because the
30 s visual clock runs through death), the callout's absolute 12-min
deadline keeps running during death, backup state simply persists. A
behaviour-vs-design mismatch, graded Logic, not a strand.

### B-03 — Logic: EMS phase 1 (working) has no backstop timer
`EmsTick` (:35799): phase 0 has a 180 s cap (:35852), phase 3 a 300 s cap
(:35905); phase 1 has none. In `EmsWorkBeat` (:35538) a Treat patient
whose medic is >4 m away gets `treatAt += 2 s` per beat, indefinitely
(:35653–35657; distance is 2D).
**Scenario:** patient alive and present but penned (props/railing) so the
medic can never close within 4 m horizontally; medic and ambulance both
alive. Phase 1 loops forever. Exits are only patient resolution,
ambulance loss, or duty-drop teardown. While stuck, `g_ems.active`
blocks any new EMS incident. See M28.

### B-04 — Logic: felony-stop occupant exit has no timeout
`BackupFelonyTick` stage 1 (:34183–34205): a seated occupant is issued
`TASK_LEAVE_VEHICLE` once (`felonyAt = now` doubles as the issued flag)
and the tick returns while `IS_PED_IN_ANY_VEHICLE`. No per-occupant
deadline exists; if the leave never completes — or the `g_sn.leaveVeh`
probe is false so no task is ever issued — the occupant never advances.
**Scenario:** felony stop on a vehicle whose occupant cannot exit
(blocked door, task refusal); the ordering-out stage stalls for the
entire stop, and phase 2 (M2) has no max duration, so the only exits are
external: stop end, vehicle gone, vehicle speed >3, custody via another
path. See M13.

### B-05 — Leak: pursuit roadblock deployment is not cleaned up on bail
`PursuitDeployTick500` (:37895) returns early when the suspect vehicle is
gone, and `PursuitBail` (:37382) never calls `PursuitDeployCleanup`.
**Scenario:** roadblock deployed (stage 1/2), suspect bails on foot —
deployment props remain in the TM placed set and deployment units remain
roadblock-flagged for the whole foot pursuit. `PursuitFinish` (:37321)
does clean them, so the leak is bounded by pursuit end; it is a
deferred-cleanup leak, not a terminal strand. (The spike strip's
identical persistence is documented as its lifecycle and is not counted
here.)

### B-06 — Logic (narrow): locker abort/restore re-entry can corrupt the civilian snapshot
`LockerAbort` (:10683) leaves `restoreStage=1` pending with the ped
frozen at the duty point. `LockerOpen` (:10571) gates on `dutyStage`
only — not on `restoreStage` — and its off-duty path captures the
**current** ped as the civilian snapshot and saves it.
**Scenario:** officer aborts the locker (menu close), restore is pending
(model unstreamed, window up to the 5,000 ms deadline), and reopens the
locker at the point before `LockerSceneTick` completes the restore —
`DutyFlowTick` runs before `LockerSceneTick` in `Run`, so a same-window
reopen is reachable. The preview-dressed ped is captured and **saved** as
the civilian snapshot; the real civilian look is lost, and boot recovery
would later "restore" the uniform as the civilian. Narrow window, real
consequence.

### B-07 — Cosmetic: `BackupTeardownAll` leaves stale fields across shifts
`BackupTeardownAll` (:33381) does not clear `reportPending`/`reportAt`,
`stopEndPendingAt`/`stopEndStamp`, `k9Dog`/`k9Subject`/`k9Veh`,
`felonyVeh`/`felonyOcc[]` (`felonyMoved[]` IS cleared via
`BackupFelonyEnd` :34110 and re-initialised at `FelonyStart` :34097).
Verified consequences, all benign but real:
- `reportPending` keeps `anyActive` true, so `BackupTick` takes the
  teardown branch every tick while off duty (harmless churn), and the
  coroner report **posts on the next shift** instead of being dropped.
- `stopEndPendingAt` can act on a later shift; a false dismiss needs the
  stale stamp to equal a new stop's `startedAt` game-timer value —
  practically impossible, but the field is provably stale.
- K9 fields are inert while `k9Busy=false`.

### B-08 — Leak (low): `ChkClose` blip removal bypasses the verified remover
`ChkClose` (:21336) removes the checkpoint blip with a single raw
`REMOVE_BLIP` gated on the `g_chkn.blipRemove` probe and zeroes the
handle regardless. Every other blip in the tree goes through
`StopRemoveBlip` (verify + retry + graveyard) precisely because removals
are known to stick (§23 graveyard). If this one removal sticks, the
checkpoint blip leaks for the session with no janitor able to find it —
the handle is already forgotten.

### B-09 — Logic (low): callout tow stage 3 has no time cap
Tow sub-machine (:29693): stage 3 releases only when the officer is
>120 m away. A tow unit wedged at the scene sits until the scene ends;
bounded by the 12-min scene deadline (`CalloutEndScene` releases
`svcVeh`/`svcPed` regardless), so worst case is a parked tow truck for
≤12 min. Noted for completeness; no strand.

### B-10 — Cosmetic: duplicated helpers, no drift
`StopDist2D` (:13466) and `PursuitDist2D` (:37045) are identical bodies;
five private string compare/copy helpers (`PlateEq`, `WlStrEq` :38915,
`BackupZoneEq`, the callout string helpers, `XmlStrEq`) implement
intentionally different case rules per call site. The StopLog ring-advance
block is repeated identically across the log composers (~:3868–4016).
No behavioural drift was found in any duplicated block.

### Observations (not defects)
- CompuTeLink shell has no duty/death gate while open (M24); B / closing
  animation always exits in ~150 ms.
- Booking cell-ped cleanup is distance-only by design (M7); the ring is
  count-bounded and wraps.
- The DLS instance intentionally does not detach on entering a
  config-less vehicle (M26); pattern state persists on the left vehicle.
- `g_stop` idle targeting fields intentionally persist past `StopEnd`
  (sticky targeting), revalidated per candidate (M2).

---

## 6. Verdict summary

- **32 machines enumerated** (28 primary + fleet test, radar/ALPR
  pollers, station one-shots, self-test sequencer in AUX): **no terminal
  strand anywhere.**
- Conditional strands: **M13 felony stop** (B-04, occupant-exit stall,
  bounded by stop lifetime), **M28 EMS** (B-03, phase-1 missing timer).
- Deferred leak: **M18 roadblock** (B-05). Snapshot race: **M23 locker**
  (B-06). Busy-wait: **M10 spawn path** (B-01). Unreachable officer-down
  endings ×3: **B-02**.
- Timeout census: every machine has at least one timer or a proven
  terminating construction, except the two flagged stage-level waits
  (B-03, B-04) and two externally bounded ones (B-09, cell ring).
- Global state: ~197 file-scope globals; reset discipline verified per
  funnel; one stale-field cluster (B-07, cosmetic).
- Functions: 1,022 top-level definitions, zero dead, 15
  table/entry-reachable exceptions all justified, all 70 forward
  declarations defined, no drifted duplicates.
