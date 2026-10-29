# AUDIT — AREA J: LEAKS + LIFECYCLES

Read-only audit. No source edited, no build run.

## Pin

- Tree: `~/workspace/LSPDNX-on-SHVNX`
- `build/lspdnx.nro` SHA256 `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2` (re-verified by hash at audit start — matches the brief)
- `src/main.cpp`: 39,226 lines (re-verified by `wc -l`)
- Prior register re-verified in current source: **L-01** (pursuit roadblock cleanup) and **L-02** (blip graveyard) — see §2 and §3. Both register dispositions hold in source, with the coverage caveat in Finding J-01.

## Method

Mechanical census: every `CREATE_VEHICLE` / `CREATE_PED` / `CREATE_PED_INSIDE_VEHICLE` / `CREATE_OBJECT` / `ADD_BLIP_FOR_*` / `CREATE_CAM` / `REGISTER_PEDHEADSHOT` / texture-dict / IPL / DLS-write site grepped out of `src/main.cpp`, then each site's release function traced, then every exit path of the owning machine walked (normal end, fail, entity/officer death, duty drop, stop end, callout end/decline/expiry, all pursuit endings, scene clear, menu interruption, boot recovery).

---

## 1. Creation-site census

### 1a. Blips — 11 `ADD_BLIP_*` call sites (12+ logical blips)

| # | Site (file:line) | Blip | Release | Verified? | GraveyardForget at creation? | Exit-path verdict |
|---|---|---|---|---|---|---|
| B1 | `CreateStationBlip` 4507 | 11 station blips | none — session-intended; keeper `StationBlipsTick` (2 s cadence) re-checks `DOES_BLIP_EXIST`, re-creates only a dead slot, re-asserts sprite/colour/short-range | n/a (never removed) | **No** | PASS (by design). Keeper cannot double-create: a live handle is `continue`d, a 0 return leaves the slot 0 for retry. See J-01 for the recycled-handle exposure. |
| B2 | StopBegin 13840 | stop target blip (`g_stop.blip`) | `StopRemoveBlip` (13995): REMOVE + up-to-3 verified retries + graveyard park on refusal; called from `StopEnd` (14112) and sweep-before-overwrite in StopBegin | Yes | **Yes** (13848) | PASS — every stop end funnels through `StopEnd` exactly once; `StopBlipOrphanSweep` (14083) re-attempts at every later StopEnd. |
| B3 | `StopPlaceConfirm` 14698 | stop marker blip (`g_stop.markBlip`, coord) | `StopRemoveBlip` via `StopCpClearMarker` and `StopEnd` | Yes | **Yes** (14706) | PASS — re-mark clears the old blip through the verified remover before creating the new one. |
| B4 | `ChkMakeBlip` 20929 | checkpoint home blips ×2 (`g_chkHome.blip[]`) + temporary deployment blip (`g_chk.blip`) | homes: none — keeper-owned fixtures (`ChkHomeTick`), session-intended. Temp: `ChkClose` (21336) single unverified `REMOVE_BLIP` | **Temp: No** | **No** | **FAIL — temp blip: Finding J-03.** Homes PASS (keeper re-creates a dead handle, never duplicates: handle zeroed only when `DOES_BLIP_EXIST` says gone). |
| B5 | `CustodyBlipOn` 24936 | custody entry blip (`e.blip`, ≤4) | `StopRemoveBlip` via `CustodyBlipOff` / `CustodyClearEntry` (24641) | Yes | **No** | Release PASS on all entry exits (clear, booking handoff, release, duty-off sweep in `CustodyTick`). Creation-side graveyard gap: J-01. |
| B6 | `CustodyTransportBlipOn` 25884 | transport unit blip (`g_ptx.blip`) | `StopRemoveBlip` via `CustodyTransportBlipOff` → `CustodyTransportReleaseUnit` (25893) | Yes | **Yes** (25886) | PASS — spawn→job-end funnel; fail/cancel/despawn/deliver/depart all pass through ReleaseUnit or DespawnUnit (which calls BlipOff first). |
| B7 | `CustodyRouteTick` 27074 | custody route blip (`g_custodyRouteBlip`, `SET_BLIP_ROUTE` true) | `StopRemoveBlip` when no seated prisoner matches (route tick), also in the off-duty sweep condition in `CustodyTick` | Yes | **Yes** (27080) | PASS — one blip, re-targeted by `SET_BLIP_COORDS` (route state lives on the blip and dies with its verified removal); re-created only when the field is 0. |
| B8 | `ToolsAddBlip` 27940 | radar capture blips ×4 (`g_tools.captures[]`, 60 s) + ALPR alert blip (`g_tools.alertBlip`, 28396) | `StopRemoveBlip` via `ToolsCapturePrune` (expiry/death), `ToolsCaptureAdd` eviction, `ToolsClearFlag`, `ToolsClearAlert` | Yes | **No** | Release PASS — every table exit removes the evicted/expired entry's blip before overwriting the slot. Creation-side graveyard gap: J-01. |
| B9 | `CalloutMakeBlip` 30173 | callout scene blip (`s.blip`, routed, full-range) | `StopRemoveBlip` in `CalloutEndScene` (29396) | Yes | **No** | Release PASS — `CalloutEndScene` is the single funnel for complete/arrest/fled/timeout/officer-down/abandoned/duty-off/dispatch-cancel; decline/expiry happen pre-accept, before any blip exists. Creation-side graveyard gap: J-01. Route flag dies with the blip. |
| B10 | Backup spawn 33115 | backup unit blip (`u.blip`, ≤5 units) | `StopRemoveBlip` in `BackupFreeUnit` (32837) | Yes | **No** | Release PASS — dismiss → Leaving → release-at-range/timeout → `BackupFreeUnit`; death/supervision, stop-end dismissal, pursuit transfer (no release — ownership continues), and `BackupTeardownAll` (duty drop/death/boot) all terminate in FreeUnit. Creation-side graveyard gap: J-01. |
| B11 | `PursuitStart` 37141 | pursuit suspect blip (`g_pu.blip`) | `StopRemoveBlip` in `PursuitFinish` (37321) | Yes | **No** | Release PASS — all four endings + callout-forced give-up funnel through `PursuitFinish`, which removes the blip before zeroing the struct. Creation-side graveyard gap: J-01. |

### 1b. Entities — vehicles / peds / objects

| # | Site (file:line) | Entity | Release | Exit-path verdict |
|---|---|---|---|---|
| E1 | Selector preview spawn 9121 | preview vehicle | `GarageDeletePreview` (8976, DELETE_VEHICLE + model release) / `GarageClaimPreview` (8996, claim = transfer to tracked, exactly once) | PASS on all reconciler paths: highlight change (deferred swap — standing preview deleted only when the replacement has loaded), duty edge, menu/scene exit, entity-stolen-by-world (existence check zeroes the fields). Claim retires the previous tracked vehicle (DELETE, with DLS shutdown first). One model-release nit: J-06. |
| E2 | Garage Take 9224 | tracked LSPDNX vehicle | Replaced Take / Store delete the old vehicle (`DELETE_VEHICLE`, DLS shutdown first, 9238); `GarageTick` zeroes tracking if the world takes it | PASS — exactly one tracked vehicle at any time; no per-Take accumulation. |
| E3 | Fleet test spawns 9486, 9951 | test vehicles | `FleetDeleteVehicle` (9512): DLS shutdown → untrack → DELETE; previous car deleted before the next spawn; misplaced spawns deleted in the spot loop (9498/9520) | PASS. |
| E4 | Tow/insurance service 17332 + driver 17346 | responder truck + driver | `StopServiceRelease` (16998, SET_*_AS_NO_LONGER_NEEDED pair) + `StopServiceReset`; depart leg releases at >130 m or 40 s cap | PASS — load-timeout, target-gone, responder-dead (surviving handle released before forget), watchdog fallback handover, and coupled `StopEnd` teardown (`StopServiceTeardown`, in-flight only; a departing responder survives by design and still self-releases) all covered. Standalone (uncoupled) calls are correctly *not* torn down by StopEnd and finish under their own tick. Models released at spawn and on load-fail. |
| E5 | Custody transport 26273 + driver 26288 | transport van + driver | `CustodyTransportReleaseUnit` (no-longer-needed pair) or `CustodyTransportDespawnUnit` (DELETE pair on re-route, with release fallback) | PASS — load fail, enroute fail, cancel (pre-boarding only), delivery, depart-at-distance/cap, duty drop (`CustodyTick` off-duty branch → `CustodyTransportFail(true)`) all funnel to release/despawn + reset. Models released on spawn, load-fail and load-stage cancel. Prisoners (≤2, `idx[2]`) return to standing custody on every fail/cancel path. |
| E6 | Callout scene peds 29565 / vehicles 29577 | scene registry: 4 peds, 2 vehicles | `CalloutEndScene`: peds — custody-claimed skipped (ownership transferred), dead/living released no-longer-needed; vehicles — deleted <80 m, else no-longer-needed; a vehicle carrying a custody prisoner is *not* released (route-to-jail owns it) | PASS — registry-at-creation (`CalloutRegPed`/`CalloutRegVeh`), total cleanup in the single end funnel; the "total cleanup" claim holds. Model nit on the staged-load timeout path: J-05. |
| E7 | Callout service tow 29665 | callout tow truck (+ driver via E6 registry/`svcPed`) | In `CalloutEndScene` and the tow tick's own completion: crewed → no-longer-needed pair; uncrewed near → DELETE vehicle | PASS. |
| E8 | Callout duty props 30132 (via `CalloutPlaceDutyProps`) | TM props, owner-flagged `callout` | `TmDeletePlacedAt` walked by handle in `CalloutEndScene`; also `TmClearSet` | PASS — lambda pre-checks the 250 cap, registers immediately, records the handle in the scene registry. |
| E9 | Backup units 33069 + crew 33088/33103 + K9 dog 33227 | unit vehicle, driver, passenger, dog | `BackupFreeUnit`: crew (all 3 slots incl. dog) tasks cleared + no-longer-needed, vehicle no-longer-needed, both models released, slot zeroed | PASS — spawn-refusal paths (no vehicle / no driver) call FreeUnit immediately; dismiss is a *state* (Leaving), release happens in supervision at range/timeout; `BackupTeardownAll` frees every used slot + partner. Dog model: see J-07 note. |
| E10 | Partner 33917 | partner ped | No-longer-needed on toggle-off arrival, death, and `BackupTeardownAll` | Entity PASS. Model request never released: J-05. |
| E11 | Booking guard 25616 | prison guard ped | `CustodyBookTick` idle cleanup leg: no-longer-needed when officer >120 m or 60 s (`cleanAt`) | **FAIL on one path — duty drop during the Hold stage: Finding J-02.** Cells prisoners: 4-slot ring (`cellPeds`), oldest released (unfrozen + no-longer-needed) on wrap; leave-area cleanup in the same tick leg — PASS. |
| E12 | Custody cuff props 24481 | cuffs object per entry (`e.cuffsProp`) | `CustodyStripCuffs` (detach + DELETE_OBJECT) via `CustodyUnpresent`, called by `CustodyClearEntry` for **both** releasePed values; mid-custody uncuff verb shares the same strip | PASS — `CustodyPropVerify` also deletes a provably-detached prop and re-lands it; a gone prop's stale handle is dropped, not leaked. Every strip/release/book path deletes the prop; the booking handoff keeps only the handcuffs *flag*, never the object. |
| E13 | TM placed props 19611 (Close Road), 19833 (scene load), 20078 (placement), 21003 (checkpoint home), 21282 (checkpoint deploy), 37442 (spike strip), 37737 (pursuit deploy prop) | objects in the 250-entry placed set | `TmDeletePlacedAt` (19452): speed zone removed first, then DELETE_OBJECT, array compacted | PASS for Close Road / scene / placement / checkpoint / pursuit-deploy-prop: every creator checks `placedCount` before-vs-after registration and DELETEs an unregistered object on the spot. **FAIL for the spike strip at-cap: Finding J-04.** `TmClearSet` deletes every non-home entry; home props (`home >= 0`) are keeper fixtures by design. |
| E14 | Stop target / driver; contact subjects | **never created** — ambient entities claimed by handle | Stop: `StopEnd` unwinds mission/keep-task/block-events and marks both no-longer-needed (skipped entirely for a custody-owned driver — the 2026-10-19 seated-suspect fix, verified in source). Contact: `ContactClear` (15221) is a pure struct zero | PASS — verified no release obligation is created for contacts: no mission flag, no task, no entity creation on the contact path; custody claim is the only ownership transfer and it routes through `CustodyClaim`/`CustodyClearEntry`. |
| E15 | EMS patients / units / coroner | patients are *found* peds (registry ≤8); ambulance/fire/coroner are Backup-registry units (E9) | `EmsReleasePatient` (no-longer-needed; player and coroner-body exempted), `EmsResetIncident` / `EmsTeardown` (zone removed, patients released, coroner body released in Teardown) | PASS — EMS creates no vehicles/peds of its own; loaded patients are deleted only in the no-free-bunk handoff (a deliberate vanish, not a leak); the coroner body is held across ResetIncident deliberately and released by Teardown (BackupTeardownAll calls it). Speed zone: `EmsZoneRemove` on reset — PASS. |
| E16 | Pursuit suspect ped/vehicle | **never created** — ambient/stop/callout entities adopted by handle | `PursuitFinish` deliberately does not delete them: arrested → custody owns the ped; lost/given-up → wanted flag filed, ambient life continues; wrecked → EMS suggestion armed | PASS (no obligation created; `SET_ENTITY_RECORDS_COLLISIONS` set at latch is never unset — game-state nit, not an accumulation). |

### 1c. Non-entity resources

| # | Resource | Acquire | Release | Verdict |
|---|---|---|---|---|
| R1 | Locker camera (`CREATE_CAM` 10634, the tree's only camera) | `LockerOpen` | `LockerCamDown` (10464: render off → deactivate → DESTROY_CAM) via `LockerSceneEnd` (confirm), `LockerAbort` (B / LB+Up / menu-close tick), ped-lost leg (2 s, death/cutscene) | PASS — every locker exit traced: duty confirm, abort, lapse, ped lost. On-duty locker open creates no camera (status readout only); a failed snapshot save creates none. |
| R2 | Headshot (`REGISTER_PEDHEADSHOT` 22843) | `CompHeadshotWant` | `CompHeadshotRelease` (22831, `UNREGISTER_PEDHEADSHOT`): called on subject change and from `CompClose` | PASS — at most one live handle; every shell exit passes `CompClose`. (If the unregister native were unprobed the handle would be dropped unreleased — the probe is registered on this target, so the verified path runs.) |
| R3 | Texture dict `commonmenu` | CompuTeLink: `CompOpen` 23602 | `CompClose` 23607: `SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED` when `txdAsked` | CompuTeLink PASS. **Tools/welcome: Finding J-07** — requested, never freed. |
| R4 | IPLs / interior pins (`PIN_INTERIOR_IN_MEMORY` 3617; `REQUEST_IPL` sheriff forms; MRPD) | station triggers | none — session-intended: the sheriff/MRPD interiors stay open for the session by design; the cap IPL is *removed* at trigger (3558) as part of opening | PASS — classified session-intended, not a leak. No per-repetition accumulation: each station's machine is a one-shot stage latch (`stage` 2/3 = done). |
| R5 | DLS memory writes (siren-setting blocks) | `DlsMemApplyMode` (7905) snapshots the original block before writing | `DlsMemWriteSnapshotBack` / `DlsMemRestoreApplied` (7823), driven by `DlsMemSync` restore triggers (stage→0/detach, id change, config change, default-siren takeover) and `DlsMemReleaseAll` (8025) from `DlsShutdownInstance` and the vehicle-gone leg in `DlsTick` (8291: "the written block outlives the car") | PASS — every traced exit restores before any new write: stage changes on the same id+config rework in place (no restore needed, all owned words overwritten); vehicle change, vehicle gone, instance shutdown, selector-scene handover (`SceneClose` syncs inactive, 11096) all restore-first. White lamps are never written, so no restore obligation exists for them. Plugin unload itself carries no obligation: SHVNX plugins are never unmapped and the process ends the session. |
| R6 | Models (`REQUEST_MODEL`, 86 request/load sites) | per spawn site | `SET_MODEL_AS_NO_LONGER_NEEDED` pairing | Sampled census: paired at garage preview/Take, fleet, tow service (spawn + fail), transport (spawn/fail/cancel), backup units (FreeUnit), callout props, TM props, checkpoint deploy (incl. cancelled-deploy release in `ChkClose`), custody props, spike strip, pursuit props. **Unpaired sites: Finding J-05** (partner, callout staged-load timeout). |
| R7 | Speed zones (`ADD_ROAD_NODE_SPEED_ZONE`) | TM props (`TmZoneCreate`), checkpoint funnel (`ChkOpenFinish`), EMS (`EmsZoneCreate`) | `TmZoneRemove` inside `TmDeletePlacedAt`; checkpoint zone removed in `ChkClose`; `EmsZoneRemove` in `EmsResetIncident` | PASS — every zone is owned by a struct field with a `zoneLive` flag and removed by its owner's teardown. |
| R8 | Screen fade / frozen prisoners (booking) | booking choreography | fade-in on Hold completion and in `CustodyBookTeardown`; cells prisoners thawed by the leave-area leg or ring wrap | PASS except as subsumed by J-02 (a Hold-stage duty drop fades back in via Teardown — only the guard handle is lost). |

---

## 2. Graveyard completeness verdict (L-02 re-verification)

The L-02 remedy is present and as registered: graveyard of 8 slots (`kBlipGraveyard`, 13922), `BlipGraveyardPark` (dedup, silent when full — the bounded saturation the register accepts), janitor `BlipGraveyardTick` on the `kStopSuperviseMs` cadence called from the stop supervision tick (17978), the orphan sweep `StopBlipOrphanSweep` at every `StopEnd`, and the recycling guard `BlipHandleIsLive` (13949) consulted by both janitor and sweep.

Three completeness gaps against the brief's standard:

1. **Verified removal is a stop-system privilege, not a tree-wide one.** Only removals routed through `StopRemoveBlip` are verified (REMOVE + `DOES_BLIP_EXIST` + up-to-3 retries + park). Sites that *do* route through it: stop (both blips), custody entry, custody route, transport, radar captures/alert, backup, callout, pursuit. Sites that do **not**: the checkpoint temporary blip (raw single `REMOVE_BLIP` in `ChkClose` — J-03). Station/home blips are keeper-owned and never removed, so verification does not apply.
2. **`BlipGraveyardForget` is called at only 5 of 11 creation sites** (B2, B3, B6, B7 — and the stop's sweep-before-overwrite). Missing at B1, B4, B5, B8, B9, B10, B11 → Finding J-01.
3. **`BlipHandleIsLive` knows only 3 live handles** (stop blip, marker blip, custody route blip). Even a site that *did* call Forget would be the only protection for the other eight blip families; there is no second line of defence.

**Verdict: the L-02 remedy is complete for the stop's own blips (the convicted repro), incomplete as a tree-wide invariant.** L-01 re-verified separately in §4.

---

## 3. Findings

### J-01 — Leak (latent, L-02 recurrence class) — graveyard recycling guard does not cover 7 of 11 blip creation sites
- Evidence: `BlipGraveyardForget` call sites are only 13848 (stop), 14706 (marker), 25886 (transport), 27080 (custody route). No Forget at: station 4507, `ChkMakeBlip` 20929, `CustodyBlipOn` 24936, `ToolsAddBlip` 27940, `CalloutMakeBlip` 30173, backup 33115, pursuit 37141. `BlipHandleIsLive` (13949) recognises only `g_stop.blip`, `g_stop.markBlip`, `g_custodyRouteBlip`.
- Scenario: a stop blip's removal is refused and its handle parked. The game recycles that handle value into, e.g., a backup unit blip or a radar capture blip. Neither the creation site (no Forget) nor the janitor/sweep (handle not in the live set) can tell the parked condemnation is stale — the janitor's next cadence pass `REMOVE_BLIP`s a **live** blip. The owning machine still holds the handle and will later "remove" a dead (or again-recycled) handle through `StopRemoveBlip`, whose verified loop can then park the *new* owner's handle in turn.
- Accumulation: none (handles are not consumed) — the damage is wrongful deletion of a live blip, repeatable once per parked-handle recycling. User-visible as a unit/capture/suspect blip vanishing mid-job. This is exactly the latent recurrence the brief defines: a creation site without Forget.

### J-02 — Leak — booking guard orphaned by a duty drop during the booking Hold stage
- Evidence: `CustodyBookGuardPlace` (25616) spawns the guard into `g_book.guard`; the only release is the idle cleanup leg of `CustodyBookTick` (25722ff), which fires only while `g_book.guard || g_book.prisoner` is non-zero. `CustodyBookTeardown` (25778) — called from `CustodyTick`'s off-duty branch — zeroes `g_book.guard = 0` (25783) **without** releasing the ped, and sets the stage to Idle, so the cleanup leg can never fire afterwards.
- Scenario: officer books a prisoner at the guard dropoff; during the ~700 ms Hold (fade-in window) duty drops (or the off-duty branch otherwise runs). The prisoner is saved by the caller (`CustodyClearEntry` in the same branch); the guard — a mission entity with keep-task set — is forgotten in the world permanently.
- Accumulation: **+1 mission guard ped per repetition** of duty-drop-during-booking-Hold. Narrow window, unbounded count.

### J-03 — Leak — checkpoint temporary blip removed unverified, handle zeroed, never retried
- Evidence: `ChkClose` (21336ff): `if (g_chkn.blipRemove) REMOVE_BLIP(&h); g_chk.blip = 0;` — no `DOES_BLIP_EXIST` verification, no graveyard park, no sweep. Contrast `StopRemoveBlip` (13995), built after the same failure class was convicted on hardware for stop blips (L-02).
- Scenario: the game refuses the single removal (the documented refusal mode: bursts inside one tick share one refusal — the temp blip's close can coincide with the detained stop's own end removals in the same tick via `ChkClose` → `StopEnd`). The coord blip stands at the inspection point forever; the field is 0, so no keeper, janitor or sweep will ever retry it.
- Accumulation: **+1 permanent map blip per refused close**, repeatable across checkpoint operations for the session.

### J-04 — Leak — spike strip strands its object (and mis-flags another prop) when the placed set is full
- Evidence: spike placement (37442ff) calls `TmRegisterPlaced` without the before/after `placedCount` check every other creator performs (contrast `PursuitDeployProp` 37737, `ChkHomeEnsure`, `CalloutPlaceDutyProps`). It then unconditionally flags `g_tm.placed[g_tm.placedCount - 1].pursuit = true` when `placedCount > 0`. `PursuitStripCleanup` (37263) deletes the strip *by searching the placed set* for `u.stripObj`.
- Scenario: placed set at the 250 cap (a big saved scene + checkpoint + callout props). `TmRegisterPlaced` no-ops; the strip object exists in the world but in no registry; the *last pre-existing prop* is wrongly flagged `pursuit` (it will be deleted by pursuit cleanup / skipped by scene saves). At the pursuit ending, StripCleanup's search misses, `stripObj` is zeroed, and the strip object stands in the road permanently.
- Accumulation: **+1 stranded spike-strip object per roadblock/spike attempt at cap**, plus one wrongly-flagged bystander prop per attempt.

### J-05 — Leak (minor, model pins) — two `REQUEST_MODEL` paths never release the model
- Evidence: (a) Partner: `REQUEST_MODEL(model)` at the partner toggle (33901) with the model stored in `g_bk.partnerModel`; no `SET_MODEL_AS_NO_LONGER_NEEDED(g_bk.partnerModel)` exists anywhere in the tree — neither the successful spawn (33917), the load-timeout stand-down, nor partner release releases it. (b) Callout staged loads: `CalloutModelReady` (29550ff) requests the model and busy-waits up to 2 s; on timeout it returns false with no release, and its callers (`CalloutSpawnPed` 29565, `CalloutSpawnVeh` 29577, the duty-prop lambda 30132) return without releasing either. Success paths in all these functions *do* release.
- Accumulation: one pinned model per partner toggle and per failed callout spawn attempt; the streaming refcount keeps those models resident for the session. Bounded in variety, unbounded in count of repetitions (same models re-requested).

### J-06 — Leak (minor, model pin) — garage claim drops an in-flight preview load without releasing its model
- Evidence: `GarageDeletePreview` (8976) releases `previewWantModel` when `previewStage == 1`; `GarageClaimPreview` (8996) zeroes `previewStage`/`previewWantModel` directly without that release. A deferred swap can be in flight (stage 1, replacement model requested) while a standing preview exists to be claimed.
- Accumulation: one pinned model per claim-during-swap. Narrow, repeatable from the selector.

### J-07 — Leak (bounded, session) — `commonmenu` texture dict requested by Tools and the welcome screen, never freed
- Evidence: `ToolsTxdReady` (28410) requests the dict on first radar/ALPR panel use and sets `g_tools.txdAsked`; no `SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED` exists for the tools or welcome paths — the tree's only free calls are `CompClose` (23610, CompuTeLink's own flag) — while the welcome screen requests the same dict again at 38842. The dict, once loaded for any of the three consumers, is never released by two of them.
- Accumulation: none beyond the first load — one dictionary held for the rest of the session. Cosmetic-grade in impact; recorded because the release obligation exists and CompuTeLink demonstrates the intended pairing.

### Non-findings checked and cleared
- **No Crash-grade leak found.** No path grows an unbounded *entity* count per repetition except J-02/J-04, both conditional (Hold-window duty drop; placed-set at cap).
- Contact subjects (E14): no ownership, no obligation — PASS as briefed.
- `SET_BLIP_ROUTE` state: never explicitly unset anywhere, but every routed blip (custody route B7, callout B9) is destroyed by removal; route state does not survive its blip. PASS.
- Officer-death exits: custody grabs are swept to standing (`CustodyTick` not-ready leg), backup/EMS torn down via `BackupTeardownAll`, locker camera destroyed via the ped-lost leg. PASS.

---

## 4. L-01 re-verification (pursuit roadblocks)

**Register disposition holds in current source.** The deployment path contains no `CREATE_VEHICLE`/`CREATE_PED` (grep-verified over the pursuit section — the only object creation is `PursuitDeployProp` 37737 and the spike strip 37442). `PursuitDeployCleanup` (37293) walks both registries — `depProps[]` via `TmDeletePlacedAt`, `depSlot[]` via `BackupDismissUnit` (guarded by `used && roadblock`) — and is called from: `PursuitFinish` (all four endings: arrested/lost/given-up/wrecked, 37329), the deployment failure path `PursuitDeployFail` (37824), the bypass despawn (37962), and the routed-away stand-down (37973). `PursuitStripCleanup` runs beside it in `PursuitFinish`. Every pursuit exit enumerated (4 endings, callout-forced give-up via `PursuitEndFromCallout` → `PursuitFinish`, deploy fail, bypass, stand-down, duty drop via the supervision endings at 38115–38273 → `PursuitFinish`) reaches a cleanup. **L-01: PASS in source** (soak retest remains the register's own closing condition). The one hole in this area is not L-01's cruisers but the spike strip's at-cap registration (J-04).

---

## 5. Caps vs pools

| Pool | Cap | At-cap behaviour | Eviction releases resources? |
|---|---|---|---|
| Custody entries | 4 (`kCustodyCap` 24251) | Refuse (`CustodyClaim` → -1) | n/a (no eviction) |
| TM placed set | 250 (`kTmMaxPlaced`) | Refuse; creators DELETE an unregistered object on the spot | n/a — except the spike strip (J-04) |
| Radar captures | 4 (`kToolsCaptureCap` 27843) | Evict oldest | **Yes** — evicted entry's blip removed via `StopRemoveBlip` before overwrite |
| VehSearchMem | 8 (`kVehSearchMemCap` 16722) | Evict oldest (`usedAt`) | n/a (pure data) |
| Records persons | 40 (`kRecPersonCap` 22029) | LRU evict by `touch` (`RecEnsure`) | n/a (durable data; eviction is data loss by design) |
| Docket cases | 48 (`kRecCaseCap` 22030) | Evict oldest *decided* case; refuse (-1) when wall-to-wall pending | n/a (data) |
| Plate/vehicle records | 24 (`kVehRecCap` 22607) | **Overwrite slot 0 unconditionally** (`VehRecSlotFor`) — not LRU | Logic nit only: an arbitrary (possibly live) plate record is silently replaced; no entity/blip resources involved. Not graded as a leak. |
| Persona pool | 16 (`personas[16]`) | Refuse (`PersonaEnsureSlot` → -1); records never recycled once used | n/a |
| Backup units | 4 ground + 1 air (`kBkSlotCount` 5, 32252) | Refuse with a named feed line ("at capacity") | n/a |
| EMS patients | 8 (`kEmsMaxPatients` 34835) | Refuse registration | n/a |
| Transport prisoners | 2 (`idx[2]`/`ped[2]`) | Refuse (job gate `count >= 2`) | n/a |
| Booking cells ring | 4 (`cellPeds[4]`) | Wrap: oldest released (unfreeze + no-longer-needed) before overwrite | **Yes** |
| Blip graveyard | 8 | Park silently dropped when full (log only via the stuck line) | Bounded by design — accepted in L-02 |
| CompuTeLink subjects / vehicles | 20 / 4 | Refuse adds beyond cap | n/a (handles borrowed, never owned) |

---

## 6. Per-repetition accumulation test (static, 3 consecutive repetitions each)

| Action | Rep-by-rep walk | Counts return to baseline? |
|---|---|---|
| **Traffic stop** | Begin: +1 target blip (+1 marker blip if placed), driver/vehicle mission-flagged (ambient, not created). End (any of the 8 `StopEndWhy`): `StopEnd` removes both blips verified (+orphan sweep), unwinds driver (unless custody-owned), service teardown, stop-context backup dismissed. Rep 2/3 identical; StopBegin's sweep-before-overwrite covers a hypothetical surviving handle. | **PASS** — baseline after each rep, except a game-refused blip handle parked in the graveyard (≤8, janitor-retried — the accepted L-02 bound). |
| **Tow call** (coupled or standalone) | Request: +1 truck +1 driver at spawn. Handover: target deleted (insurance / failed tow) or attached to the truck (tow). Depart: both released at >130 m / 40 s. Fail paths release the pair before reset. A second call is refused while `g_svc.stage != kSvcNone`. | **PASS** — baseline after each rep on every traced path (arrive, watchdog fallback, timeout, target-gone, responder-dead, stop-ended-mid-flight). |
| **Transport request** | Request: +1 van +1 driver +1 blip at spawn. Delivery/cancel/fail: ReleaseUnit (no-longer-needed pair + blip verified removal) or DespawnUnit (DELETE pair), prisoners back to standing custody or booked. Re-request immediately after cancel is explicitly supported. | **PASS** — baseline after each rep. |
| **Callout accept** | Accept: scene registry +≤4 peds, ≤2 vehicles, ≤6 props, 1 blip, maybe 1 tow truck. End (any outcome incl. officer-down, abandon, duty-off, dispatch cancel): `CalloutEndScene` deletes/releases every registered item, removes the blip verified, zeroes the scene struct. Decline/expiry create nothing (offer stage only). | **PASS** — baseline after each rep; custody-claimed peds/vehicles are the one deliberate exception (ownership transferred, released by Custody's own exits). |
| **Backup request** | Request: +1 vehicle +≤2 crew (+1 dog for K9) +1 blip per unit, ≤5 units. Dismiss/death/teardown: Leaving → `BackupFreeUnit` releases crew + vehicle + blip and zeroes the slot; models released. | **PASS** — baseline after each rep. (Partner toggle is the exception in model terms only: J-05a.) |

---

## 7. Verdict summary

- Census totals: **11 blip sites, 16 entity groups (9 vehicle-create sites, 4 ped-create + 3 inside-vehicle sites, 7 object-create sites, 1 camera), 8 non-entity resource classes** — all traced to a release or a session-intended classification.
- Graveyard: complete for stop-owned blips; **incomplete tree-wide** (J-01, J-03).
- L-01: **PASS in source** (all pursuit exits reach `PursuitDeployCleanup`).
- L-02: remedy present as registered; recurrence surface remains at 7 creation sites (J-01) and one unverified removal (J-03).
- Findings: **0 Crash, 7 Leak (J-01 latent, J-02, J-03, J-04 substantive; J-05, J-06, J-07 minor/bounded), 0 Logic, 0 Cosmetic** beyond the notes inline. No finding requires a soak to convict; J-02 and J-04 are conditional on their stated triggers.
