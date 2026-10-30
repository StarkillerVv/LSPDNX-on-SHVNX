# Gameplay Audit — Live-Tree Triage

**Date:** 2026-10-28. **Subject:** Deep Gameplay Audit progress snapshot
2026-10-28 (`~/workspace/user/files/LSPDNX-Deep-Gameplay-Audit-Progress-2026-10-28_0_k5vg.md`),
findings G-01…G-14. **Method:** every finding re-verified clause by clause
against the live tree (post-dependency-campaign + Phase 1 self-test fix +
Phase 2 defensive fix; candidate `f930299b`). The auditor worked from the
pre-Phase-1-fix source ZIP; all line numbers below are LIVE. No source
files were modified by this triage.

**Verdict vocabulary:** CONFIRMED / CONFIRMED-WITH-CORRECTION /
NOT REPRODUCED / LATENT-AS-CLASSIFIED (G-13 only).

**Headline:** no finding was NOT REPRODUCED. Thirteen of fourteen stand
substantially as audited; the material corrections are: G-09's ticket path
lives in `ped_menus.cpp`, not `pullover.cpp`; G-05's fail path *does* call
the release function (the defect is narrower); G-10's "global" is a field
of `g_ems` and its overwrite is gated, not unconditional; G-14's dispatch
counts were already half-fixed under an earlier defect tag; and **G-13 is
upgraded: the callout half is REACHABLE through a formal traffic stop** —
the auditor's "not yet shown reachable" no longer holds.

---

## G-01 — Scene save can overwrite a complete slot with a partial load

**Verdict: CONFIRMED** (one mechanism stated more precisely than the
audit, plus a second, stronger defect in the same path that the audit
did not note).

- No guard: `TmSceneSave()` (traffic_manager.cpp:632) checks only
  `placedCount <= 0`. It never tests `g_tm.loading`. The flag exists
  (traffic_manager.h:89) and a sibling function *does* honour it —
  `TmPlaceStart` refuses with "a scene is still loading"
  (traffic_manager.cpp:984-987). Save and Load do not.
- Menu reachable mid-load: page-10 rows dispatch unconditionally —
  `case 8: TmSceneSave(); case 9: TmSceneLoad();`
  (traffic_manager.cpp:1644-1650) — and `TmSceneLoad` does not close the
  menu (only placement does, :1026). `TrafficTick`/`ChkTick` run from
  `Run()` regardless of menu state (core.cpp:1929,1947).
- Newest-wins, stated precisely: each slot is a journalled A/B file pair
  (`tm-scene<slot+1>-a/b.bin`, 4 slots). A save writes the file that does
  NOT hold the newest valid record, with `seq = slotSeq + 1`
  (traffic_manager.cpp:679-683), so a mid-load save to the same slot
  becomes the newest record and the complete original survives only as
  the stale journal entry. Load itself does not re-compare sequence
  numbers: it reads the cached-newest file first and the other file only
  as a parse-failure fallback (:720-728).
- Save serializes the live registry: it walks `placed[0..placedCount)`
  (skipping callout/pursuit/chkpt-owned entries) and writes *live*
  coordinates (:643-677) — during a load, exactly the spawned-so-far
  subset.
- **Stronger defect the audit missed:** save and load share one scratch
  buffer, `TmSceneRec g_tmRecs[kTmMaxPlaced]` (traffic_manager.cpp:218).
  The load tick reads its remaining records from `g_tmRecs[loadPos]`
  (:776); a mid-load save overwrites that array from index 0 (:647). So
  the save does not merely persist a partial scene — it corrupts the
  in-flight load's remaining records in memory too.

**Exposure:** one menu sequence (Load, then Save on the same slot before
the load finishes) destroys the slot's saved scene on disk. P1 stands.

**Minimal fix shape:** reject `TmSceneSave()` while `g_tm.loading`
(one guard + Notify, mirroring `TmPlaceStart`). That single guard also
closes the scratch corruption, because the save can then never run
during a load. ~3 lines, 1 file. (Guarding Load/Clear the same way is
G-03's question, not this one's.)

**Self-test feasibility:** partial. The guard predicate is trivially
checkable in the tree's idiom if expressed as state (`loading` set ⇒
save refused), but the menu-sequence reachability is a flow property —
hardware-side only.

---

## G-02 — TM load can create unregistered, hardened props beyond capacity

**Verdict: CONFIRMED-WITH-CORRECTION.** Correction: the audit describes
`TmClearSet(false)` as preserving fixtures via a flag; in live code the
bool is only the announce toggle — preservation is *unconditional*:
every entry with `home >= 0` survives every clear
(traffic_manager.cpp:439-453). All numbers verified exactly:

- Registry capacity **250**: `kTmMaxPlaced = 250`
  (traffic_manager.h:14), `placed[250]` + `placedCount` (:69-70).
- Saved-scene record capacity **250**: record buffers sized
  `kTmMaxPlaced` records; the parser rejects `count > 250`
  (traffic_manager.cpp:214-218, :248-249).
- DUI home fixtures **62, exactly as audited**: template 0 "Great Ocean
  Hwy" 25 props + template 1 "Route 68" 37 props (dui_tables.h:39,67;
  propCount fields :108-109). Template 2 is free placement (0 props).
  The tree's own self-test asserts the same 62
  (traffic_manager.cpp:2932-2939).
- `TmRegisterPlaced` returns **void** and silently no-ops at cap:
  `if (g_tm.placedCount >= kTmMaxPlaced) return;` (:401-402). Refusal is
  only detectable by comparing `placedCount` before/after — the pattern
  the *checked* callers use (Close Road :590-599, ChkHomeEnsure
  :1960-1967, ChkDeployTick :2243-2252, PursuitDeployProp).
- `TmLoadTick` does none of that: it creates the object, hardens it,
  calls `TmRegisterPlaced` unchecked, and increments `loadSpawned`
  unconditionally (:803-826). On refusal the hardened object is orphaned
  in-world — untracked, so no Clear/Delete path can ever remove it —
  while the completion count claims it.
- `TmPlaceConfirm` has the identical hole (:1101-1117): registers
  unchecked, no delete on refusal, and the feed still reports "placed
  (N/250)".

**Exposure:** with the 62 home fixtures standing, a scene saved with
more than 188 ordinary props overflows deterministically on load; the
overflow props are permanent world clutter for the session (mission
entities, hardened). Real but requires a large saved scene + fixtures
deployed.

**Minimal fix shape:** in `TmLoadTick` and `TmPlaceConfirm`, capture
`placedCount` before registering; on no-change, `DELETE_OBJECT` and
count as skipped, not spawned. ~10 lines across 2 sites, 1 file — the
checked-caller pattern already exists in the same file to copy.

**Self-test feasibility:** yes for the counting contract (registry is
plain state; the before/after pattern is assertable in the dry-run
idiom). The orphan-in-world consequence is hardware-side.

---

## G-03 — TM save/load/checkpoint/roadblock operations are not isolated

**Verdict: CONFIRMED — all four clauses.**

- **(a) Checkpoint deploy vs load:** the checkpoint stage machine
  (`DuiOp.stage`: 0 closed, 1 deploying, 2 open; `kChkDeployMs = 5000`)
  ticks every frame from `ChkTick` (traffic_manager.cpp:2680-2685); its
  only menu gate covers the detain/release *prompt* (:2724), not
  deployment. `TmSceneLoad` contains no `g_chk.stage` reference and no
  `ChkClose()` call. Its `TmClearSet` deletes a stage-1 deployment's
  props (they are `home == -1`) but leaves `g_chk.stage/objs/objCount`
  untouched, and there is no stage-1 reconcile — the deploy tick goes on
  placing the template into the loading scene. (A stage-2 reconcile
  exists: `ChkSupervise` closes with "scene cleared" when its props are
  gone, :2628-2648. Stage 1 has no equivalent.)
- **(b) Pursuit roadblock during load:** `backup_pursuit.cpp` contains
  **zero** references to `g_tm.loading`. `PursuitDeployStart`
  (:5714-5718) guards only unit state; `PursuitDeployProp` (:5846-5865)
  registers into the TM registry with a correct *cap* check (deletes on
  refusal) but no loading check. The manual spike strip
  (`PursuitStripTick500`, :5557-5565) is the same.
- **(c) Clear removes pursuit props silently:** `TmClearSet` deletes
  every `home < 0` entry, "owner-flagged or not" (its own comment,
  :447-450), and makes no pursuit call — `depStage/depPropCount/
  depStripObj` (backup_pursuit.cpp:5036-5047) stay stale until the
  pursuit itself ends and `PursuitDeployCleanup` fails to find the
  handles (:5381-5392).
- **(d) Stale-handle use:** `PursuitDeployOutcomes`
  (backup_pursuit.cpp:5966-5979) guards the strip test with only
  `u.depStripObj && !u.depSpiked && !u.stripHit` — **no
  `DOES_ENTITY_EXIST`** before `GET_ENTITY_COORDS(u.depStripObj)`. After
  (c), this dereferences a deleted object's handle every deploy tick.

**Exposure:** (d) is the sharpest clause — a Clear/Load during an active
roadblock leaves a stale handle being read at tick rate. (a)/(b) are
capacity/contention amplifiers for G-02 rather than independent harms.

**Minimal fix shape:** three small, independent pieces: an existence
check in `PursuitDeployOutcomes` (~2 lines); `TmSceneLoad` refusing (or
cancelling) while `g_chk.stage == 1`, mirroring G-01's guard (~4 lines);
and either a loading check in `PursuitDeployStart` or a pursuit notify
from `TmClearSet` — the latter is the more complete fix and the larger
of the three (~10 lines, cross-file). Total ≈15-20 lines, 2 files.

**Self-test feasibility:** (d)'s guard is a code property, not testable
in the dry-run idiom; the isolation guards are state predicates and are
feasible in the same limited way as G-01's.

---

## G-04 — EMS timeout/abort resets can strand EMS units

**Verdict: CONFIRMED**, with the backstop census the audit asked for —
and the census makes it worse in one respect: there is **no eviction
backstop at all**.

- `EmsResetIncident` (backup_pursuit.cpp:3248-3261) clears incident
  scalars only: zone, patient registrations, `active`, `phase`,
  `ambSlot/fireSlot = -1`, fire flags, counters. It never calls
  `BackupFreeUnit`/`BackupDismissUnit`; the units keep `used && ems`
  with their `emsRole/emsSerial` intact while the incident forgets their
  slot numbers. (It also leaves `serial` — the next incident increments
  it at :3362, after which a stranded unit permanently fails
  `EmsUnitLive`, :3086-3087.)
- Call sites, classified (7 total): the two timeouts strand —
  phase-0 response timeout, 180 s, *silent* (no Notify, no log)
  (:3877-3880), and phase-1 work timeout, `kEmsWorkTimeoutMs = 180000`
  (:3933-3935), whose own comment admits it: "the bare incident reset,
  nothing freed or reported beyond what that reset does." The
  ambulance-stood-down path (:3871-3874) strands the **fire unit**
  specifically: by construction the ambulance is already gone, the fire
  unit is neither checked nor dismissed. The remaining sites are safe:
  both phase-3 exits free or dismiss their units first (:3948-3967),
  and the normal clearing path `EmsBeginClearing` dismisses both units
  (:3834, :3836-3841). The defect is precisely the three abort exits,
  as audited.
- Supervisor strand: in `BackupSuperviseUnit`'s on-scene branch, a
  service unit with `u.ems` hits `break` at :1608-1614 — "the incident
  machine drives this crew" — skipping the generic work timer whose
  expiry is the ordinary self-dismissal (:1626, :1662). Worse, at
  deploy time an `ems` unit is never even *given* a work timer
  (:1213-1215). Once the incident is reset, `EmsTick` returns early
  (`if (!e.active) return;`, :3866) — nobody drives the crew, no timer
  exists, and the only pre-break exit is whole-crew death (:1604-1606).
- **Backstop census** (every unit-removal path in the tree):
  - Manual dismiss, single or all (menu p.21, :4390-4403): **catches
    it** — `BackupDismissUnit` has no `ems` guard. Player-initiated
    only.
  - Unit-cap eviction on new dispatch: **does not exist.**
    `BackupFindSlot` returns -1 at the 4-ground cap and the request is
    denied — "at capacity (4 ground) - dismiss one first" (:410-415,
    :835-843). The stranded unit doesn't just linger; it *blocks new
    dispatches* for the rest of the shift.
  - Duty-end / player-death `BackupTeardownAll` (:3990-3994, :1328,
    :1354): **catches it** — the only automatic path, and it fires only
    at off-duty/death.
  - Scene-scoped cleanups (stop units, roadblock units): exclude EMS
    units by construction (:1274-1278, :5395-5397). No callout, pursuit,
    or stop ending touches one.
  - Supervisor loading/en-route states would resolve it, but a
    phase-0/1 timeout victim is long past them; on-scene is terminal.

**Exposure:** after either timeout (3 minutes without arrival / without
work completion) or a stood-down ambulance with fire attached, the
player silently loses one of four ground slots for the rest of the
shift unless they think to dismiss the crew manually. The units sit
on-scene, crewed, inert.

**Minimal fix shape:** in the three abort exits, dismiss the incident's
units before resetting — `EmsUnitLive`-checked `BackupDismissUnit` on
`ambSlot`/`fireSlot`, mirroring `EmsBeginClearing`. ~6 lines, 1 file, 3
sites (or one shared abort helper).

**Self-test feasibility:** partial — the reset's postcondition ("no
`used && ems` unit survives an abort reset") is a state assertion the
dry-run idiom can express against the unit table; the supervisor
inertness is a flow property.

---

## G-05 — Custody transport failure can release a unit with a prisoner aboard

**Verdict: CONFIRMED-WITH-CORRECTION.** Correction: the audit's framing
implies the fail path skips the release call; it does not —
`CustodyTransportFail` calls `CustodyTransportReleaseUnit()`
(custody.cpp:1904). The defect is that ReleaseUnit alone doesn't unwind
anything, and the prisoner extraction is missing entirely:

- `CustodyTransportFail` (custody.cpp:1896-1907) runs
  `CustodyToStanding` on each committed prisoner (guarded by
  `state == kCustTransport`), then ReleaseUnit, then Reset.
- `CustodyToStanding` (custody.cpp:927-944) is pure bookkeeping:
  `state = base`, `veh = 0`, `seat = -1`, tasks cleared, cuff
  presentation re-issued. It contains **no vehicle exit** — no
  `TASK_LEAVE_VEHICLE`, no warp. (The prisoner's only leave-vehicle
  path in the file is `CustodyRelease`, :1284-1289, which ToStanding
  does not use.)
- The fail can fire with a prisoner physically seated, in two clean
  windows: loading, when prisoner 1 is confirmed seated and prisoner
  2's boarding times out even after the warp fallback (:2437-2490);
  and driver re-entry, which is only reached once all prisoners are
  aboard (:2492-2527).
- Driver asymmetry, clause by clause vs `CustodyTransportCancel`
  (:1961-1990): prisoners→ToStanding — identical (Cancel's own comment
  says "the Fail path's entry handling, word for word"); driver
  `CLEAR_PED_TASKS` — Cancel yes (:1980), **Fail no**; driver
  `SET_PED_KEEP_TASK(false)` — Cancel yes (:1981), **Fail no**; driver
  `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(false)` — Cancel yes
  (:1982-84), **Fail no**. What Fail gets from ReleaseUnit
  (:1849-1866) is only blip-off + `SET_PED_AS_NO_LONGER_NEEDED` /
  `SET_VEHICLE_AS_NO_LONGER_NEEDED` — while the driver was spawned with
  keep-task and event-blocking set true (:2293-2296) and may hold a
  live drive task. None of that is unwound.
- Sharpening the audit: Cancel can *never* face a seated prisoner — it
  is only available at loading step 0 (`CustodyTransportCancellable`,
  :1941-1951). Fail is the **only** path that ToStandings already-seated
  prisoners, and it is also the path missing both unwinds.
- No later correction exists: after Reset the transport tick is dead
  (`stage == kPtxIdle` return, :2189); `CustodySupervise`'s standing
  cases (Detained :2794, Arrested :2847) contain no seat/vehicle check;
  the only seat-consistency checks are keyed to states the victim no
  longer holds (`kCustEntering` :2936-2946, `kCustSeated` :2970-2983).
  A victim whose entry reads standing while he sits in the released van
  stays inconsistent until a player verb or an entry clear touches him.

**Exposure:** a two-prisoner transport whose second boarding fails (or
whose driver re-entry fails) strands prisoner 1 physically in a van the
game now treats as ambient, with his custody entry claiming he is
standing beside the officer. Custody verbs against him then operate on
a false premise.

**Minimal fix shape:** in `CustodyTransportFail`, before ToStanding,
extract any committed prisoner who is in the transport vehicle
(`TASK_LEAVE_VEHICLE` or warp-to-coords, following `CustodyRelease`'s
pattern), and add Cancel's driver block verbatim before ReleaseUnit.
~15 lines, 1 file.

**Self-test feasibility:** partial — the state postcondition ("no
committed entry reads standing while its ped is in the transport
vehicle") is expressible; the physical seating is hardware-side.

---

## G-06 — Live persona slots have no visible reclamation path

**Verdict: CONFIRMED**, every clause, and the retention census
substantiates the audit's "needs an ownership rule" caution.

- Pool size **16**: `PersonaRec personas[16]` (core_state.h:58);
  `used`/`ready` flags at core_types.h:18.
- `PersonaEnsureSlot` (core.cpp:108-121): only guard is a nonzero
  handle. No existence validation before reserving. The generation loop
  checks existence later (`p.used && !p.ready && DOES_ENTITY_EXIST`,
  core.cpp:1965-1967) — which makes a despawn-before-generation slot
  *permanently* leaked rather than prevented: never generated, never
  freed.
- Reclamation — the negative is proven: an exhaustive grep for writes to
  persona `used`/`ready` across all of `src/` finds only allocation
  (core.cpp:113-115) and `ready = true` in `GeneratePersona`
  (duty.cpp:345). No site anywhere sets `used = false`, clears a slot,
  or memsets the array after boot. Once 16 distinct handles have been
  ensured in a session, every later ped gets -1 (unlinked) for the rest
  of the session.
- `FindPersona` (core.cpp:96-99) keys on handle equality alone — no
  serial, model, or existence check. A recycled handle inherits the
  previous ped's seed, names, licence, wanted, and citations intact
  (`ready` stays true, so no regeneration).
- **Slot-index retention census** (the ownership problem is real):
  traffic stop (`Pullover.personaSlot`, pullover.h:118), Stop-The-Ped
  contact (`ContactBind.personaSlot`, pullover.h:190-193), custody
  (`CustodyEntry.personaSlot`, custody.h:40 — read by direct index at
  custody.cpp:276), EMS patients (`EmsPatient.personaSlot`,
  backup_pursuit.cpp:2962-2963), pursuit (`PursuitState.personaSlot`,
  backup_pursuit.cpp:4991), and callouts — which store the slot as a
  *float* in the scene's fx array (`kCoFxPersonaF0`, callouts.h:233;
  written callouts.cpp:1281, read back by cast at :4020). Because slots
  are never freed, a retained index can never be silently reallocated —
  the failure mode is exhaustion + stale identity, not index aliasing.
  Any reclamation design must retire all six retainers' indices safely.

**Exposure:** session-lifetime degradation, exactly as audited: after
16 ensured peds (a busy shift reaches this through stops, contacts,
callout subjects, EMS patients), new interactions proceed unlinked —
degraded records and identity-dependent behaviour, not a crash.

**Minimal fix shape:** none that is "minimal" in good faith. The safe
version is a lifetime rule (e.g. free a slot when its ped no longer
exists AND no retainer references it — requiring a retainer scan or
refcount across the six holders above), plus existence validation in
`PersonaEnsureSlot` (that half is ~3 lines and safe alone). This is a
design item, not a patch. Estimate for the full rule: 40-80 lines
across core + retainer audits, and it wants the G-07 identity decision
first (below).

**Self-test feasibility:** yes for the mechanics (allocation,
exhaustion, and any future free-rule are plain-state assertions in the
existing idiom — the Phase 2 fix's crafted-word tests are the model).
The policy is not testable, only decidable.

---

## G-07 — Persona seeds collide by construction

**Verdict: CONFIRMED**, formula exact, with the collision arithmetic
stated honestly.

- `GeneratePersona` (duty.cpp:330-338):
  `h = RoundToInt(pos.x) + RoundToInt(pos.y); if (h < 0) h = -h;
  p.seed = uint32_t(h);` — the sum of the *separately rounded*
  coordinates, then abs (a small precision on the audit's phrasing:
  not `round(x + y)`). Name and record identity all derive from the
  same `h`: `firstIdx = h % 100`, `lastIdx = (h / 100) % 100`,
  `license` and `wanted` from `h`'s divisibility (:336-338).
- Records key by seed, purely: `RecFind` matches `seed` equality across
  the durable person table (records_computelink.cpp:127-132), and the
  live lookup `RecLivePersona` is likewise seed equality (:184-188) —
  so two colliding live peds share one durable record *and* one live
  persona resolution.
- Seed 0 conflict is real and two-sided: seed 0 is producible (any ped
  whose rounded coordinates sum to ~0 — the x+y≈0 diagonal crosses the
  map), and records treat 0 as "no seed" everywhere it matters:
  `RecFind` returns -1 for 0 (:128), filing refuses 0 (:267, :291),
  mirroring skips 0 (:227), and the loader skips seed-0 records with
  the comment "a seed is never 0 on a record" (:66). Nuance the audit
  didn't note: `RecEnsure` itself has no seed-0 guard (:159ff), so a
  seed-0 persona can allocate a durable record that every find/file
  path then treats as nonexistent.
- Collision structure, without exaggeration: greater Los Santos spawn
  coordinates span roughly x ∈ [-3700, 3700], y ∈ [-3800, 8700], so
  x+y spans roughly [-7500, 12400] — on the order of **20,000 distinct
  sums** for the entire map, and the distribution is triangular (sums
  near the middle are produced by vastly more positions than sums at
  the extremes). Every ped standing anywhere on the same rounded
  x+y diagonal — a line crossing the whole map — shares a seed, a name,
  a licence state, and a wanted state, and pools their citation/charge
  history into one durable record. With 16 live slots and 40 durable
  person records, collisions between simultaneously-relevant peds are
  not exotic; they are the expected case over a long shift. The honest
  limit: ambient peds have no durable identity across despawn on this
  port at all, so *some* synthetic key is unavoidable — the defect is
  that this key is this coarse and this shared, not that a key exists.

**Fix shape:** an identity-policy decision, not a patch (the auditor
says the same). Any change to the seed formula orphans existing durable
records keyed by the old seeds, so it needs a migration/versioning call
from StarkillerVv. No estimate until the policy is chosen.

**Self-test feasibility:** the formula is pure — a census/regression
check on any *new* formula is feasible in the existing idiom. The
current formula needs no test; it needs a decision.

---

## G-08 — Vehicle scanners cap the global list before proximity filtering

**Verdict: CONFIRMED** for all four named scans, with one refinement:
the counters increment after the cheapest skips (null / player's own
vehicle / nonexistent) but **before every substantive filter** —
distance included. The audit's `TmTrafficTick` exception is also
confirmed, and the pullover scan — checked as a possible fifth site —
uses a different pattern and is *not* part of this finding.

- **Tools radar:** `walked < 128`, `++walked` after the null/cruiser/
  existence skips, radius test only afterwards (tools.cpp:798-819).
- **Tools ALPR:** identical shape, cap 128 (tools.cpp:913-928).
- **TM spike strip (`TmStripTick`):** cap 96, `++walked` before any
  vehicle-distance test (traffic_manager.cpp:1299-1302; proximity is
  only evaluated in the inner strip loop, :1318ff). (The strip *list*
  is pre-filtered to 120 m; the vehicle list is not.)
- **TM DUI checkpoint (`ChkScanCandidate`):** cap 96, `++walked` before
  `ChkVehicleOk` and before the distance compare against the 16 m
  candidate radius (traffic_manager.cpp:2417-2426; `kChkCandRadius =
  16.0f`, :1730).
- **`TmTrafficTick` exception confirmed:** it computes coords and
  rejects beyond 140 m *before* `++walked` (traffic_manager.cpp:
  1413-1419) — its 96 counts only vehicles already within 140 m. This
  is the correct shape, present in the same file.
- **Pullover candidate scan — different pattern, not a fifth site:**
  there is no pool walk at all; `StopAcquire` probes a fixed 3×3 fan of
  `GET_CLOSEST_VEHICLE` calls (9 candidates max, pullover.cpp:
  392-431). Its limitation is probe-disc coverage, not prefix
  consumption — a different trade-off, correctly excluded by the audit.

**Exposure:** in dense traffic (downtown, pile-ups, a checkpoint queue),
the enumeration order — which the code does not establish as
proximity-ordered — decides which 96/128 vehicles are even considered.
A nearer vehicle beyond the prefix is invisible to radar/ALPR/strip/
checkpoint for that scan cycle. Frequency in real play is a measurement
question, and the caps presumably exist for frame cost — the audit's
"measure before changing" stands.

**Minimal fix shape:** adopt `TmTrafficTick`'s shape — compute the
cheap distance reject *before* incrementing the walked counter — in the
four scans. ~4 lines per scan, 2 files; but the frame-cost consequence
on Switch is exactly what the caps were bought with, so this fix should
be gated on a dense-scene frame-time measurement, not landed blind.

**Self-test feasibility:** no — this is a live-pool + performance
property. Hardware/diagnostic measurement only.

---

## G-09 — Citation actions ignore durable filing failures

**Verdict: CONFIRMED-WITH-CORRECTION.** Correction: the traffic-stop
ticket path the audit assigns to `pullover.cpp` actually lives in
`ped_menus.cpp` — `StopIssueTicketCore` (:1837-1861), shared by the
Pullover window form and the Stop-The-Ped form. Everything else stands:

- `RecFileCitation` / `RecFileCharge` (records_computelink.cpp:
  265-310) return `bool` and fail on: seed 0, index out of range,
  person-record capacity, and docket capacity. Caps verified:
  `kRecPersonCap = 40`, `kRecCaseCap = 48` (records.h:17,19).
  Person-cap failure is narrow (LRU eviction of pending-free records
  first; failure only when all 40 hold pending cases); docket failure
  likewise (decided cases evicted first; failure only when all 48 are
  pending). So the ignoring sites misreport only at genuine saturation
  — rare, but exactly the state a long shift accumulates toward.
- Full call-site census: **2 checked, 4 ignored.**
  - Checked (the contrast, both in CompuTeLink): citation
    (:1415-1422) and charge (:1429-1436) branch on the result and
    Notify "Docket full — citation not filed" on failure.
  - Ignored — stop ticket (`ped_menus.cpp:1845-1848`): result discarded
    per offence inside the loop; "Citation issued - $N" posts
    unconditionally afterwards (:1856-1859).
  - Ignored — callout citation (`callouts.cpp:2917-2921`): guarded only
    on seed/index, then `RecFileCitation(...)` discarded, "Citation
    filed in CompuTeLink." posted and the scene ended, unconditionally.
  - Ignored — callout vehicle ticket (`callouts.cpp:2960-2967`): same
    shape; "Ticket filed on the vehicle owner." unconditional in the
    filed branch.
  - Ignored — pursuit evading charge (`backup_pursuit.cpp:5272-5283`):
    result discarded with no notification at all; the caller proceeds
    to "suspect in custody" regardless (:5418-5422).
- Live counter divergence — true, with a precision: the ticket path
  increments `p->citations += 1` and sets `dirty` *before* the filing
  loop (ped_menus.cpp:1837-1838), with no rollback. But a *successful*
  filing re-syncs the live counter from the durable count
  (`RecSyncLiveCitations`, records_computelink.cpp:196-199, called from
  :286), so the phantom +1 survives only when *every* filing in the
  ticket fails — at which point the live counter and the interaction
  log (which prints the live count, ped_menus.cpp:1861) claim a
  citation the court record does not hold. The callout sites have no
  live increment; their defect is purely the unconditional "filed"
  confirmation (and scene end).

**Exposure:** at docket/person saturation, the player is told a
citation was filed when no court case exists — a visible-vs-durable
lie, and the Phase 1 lesson's cousin (feedback must not claim what the
state doesn't hold). Frequency is bounded by the eviction headroom:
this needs a genuinely full docket of *pending* cases.

**Minimal fix shape:** at the four ignoring sites, capture the result
and mirror the CompuTeLink wording on failure ("Docket full — citation
not filed"), without changing any offence/fine mapping; at the ticket
site, only increment the live counter on at least one successful filing
(or let the existing re-sync own the count entirely). ~15 lines across
3 files. The auditor's boundary — distinguish "action completed" from
"case filed" — is exactly this.

**Self-test feasibility:** yes — `RecFile*` against crafted docket
states (fill pending cases synthetically, assert refusal + message
selection) fits the crafted-state idiom the Phase 2 tests established.

---

## G-10 — EMS coroner body is a global cross-incident target

**Verdict: CONFIRMED as a source-supported risk** — every clause is a
code fact; what remains genuinely open is only whether the
cross-incident behaviour is *intended* serialization or a defect. Two
corrections to the audit's phrasing:

- **Correction 1 (location):** there is no standalone global
  `coronerBody`; it is a field of the single incident struct `g_ems`
  (backup_pursuit.cpp:3027-3029), alongside `coronerSlot` and
  `coronerBodyAt`.
- **Correction 2 (overwrite is gated, not unconditional):**
  `EmsBeginClearing`'s assignment (:
...[truncated 11864 chars]