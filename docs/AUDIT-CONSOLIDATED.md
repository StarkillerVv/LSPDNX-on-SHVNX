# LSPDNX — EXHAUSTIVE AUDIT, CONSOLIDATED (2026-10-20)

Ordered by StarkillerVv 2026-10-20 09:06 ("a full exhaustive audit of every
function, every scenario, callouts, backup, etc.. the whole mod"). Read-only:
no source was edited, nothing was built, no fix is included — recommendations
only (§5). This audit SUPERSEDES the 2026-10-19 4-phase audit
(AUDIT-P1-STATIC / AUDIT-P2-DYNAMIC) for the current tree; the old flaw
register is re-graded in §4 rather than carried blind.

## 0. Tree pin

- `build/lspdnx.nro` — 798,720 B, SHA256
  `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2`,
  ModuleId `ce33de9e…` (the tow-watchdog build, successor to b93bc2c1).
- `src/main.cpp` 39,226 lines; `src/` 42,065 lines compiled scope
  (parked `outfits_parked.h` excluded everywhere).
- CR-03 draws-off test NRO intact: `build/tests/lspdnx-drawsoff-cr03.nro`,
  SHA256 `82d2bda5…`, production switch `kToolsDrawsOffForCr03Test=false`.
- Method: 11 parallel area audits (A–K), each pinned to the hashes above,
  each written to its own doc (§6). Findings below are merged across areas:
  **96 raw findings → 92 register entries** (4 cross-area merges, marked ⇄).

## 1. Headline

- **Zero Crash-grade findings in the whole mod.** The native census is
  clean (257 distinct / 1,990 call sites, 255/257 three-way verified, the
  2 exceptions probe-gated), the padded-Vector3 defect class is at census
  **0**, TASK_ARREST_PED is at **0**, and **no state machine can strand
  terminally** (32 machines strand-audited; two conditional stalls, both
  with external bounds — entries B-03/B-04).
- The defect mass is what a mature tree should show: **15 Leak, 51 Logic,
  26 Cosmetic** — mostly one-line or one-site defects, dead code paths that
  never fire, stale documentation, and two genuinely player-visible logic
  defects (Manhunt never chases; warrant callouts can idle with no arrest
  verb).
- **Register totals (new): Crash 0 · Leak 15 · Logic 51 · Cosmetic 26 = 92.**

## 2. Per-area verdicts

| Area | Verdict |
|---|---|
| A Natives + types | PASS — census/signatures/types clean; 2 dead probe hashes kill two features silently (A-01/A-02) |
| B State machines + functions | PASS — 1,022 functions, 0 dead, no terminal strand in 32 machines; one high Logic (WAIT(0) busy-wait in callout scene build) |
| C Callouts | PASS-WITH-FINDINGS — 79/83 descriptors fully clean; Manager + offer + stage-20 all PASS; 4 descriptors carry Logic defects |
| D Backup + Pursuit | PASS-WITH-FINDINGS — matrix 66/66 non-empty, lifecycles/denials sound; L-01 re-verified ZERO creations in the pursuit section |
| E Custody + Transport + Services | PASS-WITH-FINDINGS — verbs + cuff package + transport watchdog + G-14 all verified to spec; 2 real leaks at the booking/transport edges |
| F Traffic | PASS — cleanest area: §14 no-grace proven by write census, questions roll-free, §29 exclusions intact post-cancellation, draw recount exact (143/45) |
| G Core flows | PASS-WITH-FINDINGS — snapshot/gate/locker/selector/stations verified; DoorLock PARTIAL (not sole authority); duty-point doc table diverges from code for 10/11 stations |
| H Stores | PASS-WITH-FINDINGS — zero word collisions, journal engine fail-safe, 64 KiB cap fails safe; one real defect (uninitialized `hasLoaded`) |
| I Input + UI | PASS — combo ownership exact, alias blocks complete post-RB-fix, topology/fit/draws all verified; G-02 confirmed still open |
| J Leaks | PASS-WITH-FINDINGS — per-repetition ×3 returns to baseline on all 5 repeatable actions; the L-02 graveyard remedy is incomplete tree-wide (J-01) |
| K Self-test + docs | PASS — read-but-never-assigned = ∅ over 104 TestReport fields; FEATURES.md 2 non-holds only; register re-grade in §4 |

## 3. NEW FLAW REGISTER (2026-10-20)

Grades: Crash / Leak / Logic / Cosmetic. Evidence (file:line) lives in the
area doc named per entry; the scenario is the exact player-visible trigger.

### 3.1 Leak (15)

| ID | Defect — scenario |
|---|---|
| J-01 | **Graveyard incomplete tree-wide (latent L-02 recurrence).** `BlipGraveyardForget` missing at 7 of 11 blip creation sites (station, ChkMakeBlip, custody entry, ToolsAddBlip, callout, backup, pursuit); `BlipHandleIsLive` knows only stop+route handles → a recycled parked handle lets the janitor `REMOVE_BLIP` a *live* backup/capture/suspect blip. Scenario: long session, handle recycling after a graveyard park. (AUDIT-J) |
| E-01 | **Dead transport prisoner never cleared.** Supervision's transport branch `continue`s before the dead/gone clear; PTX validation compacts the corpse out of `g_ptx` without clearing the custody entry (Fail iterates the new count). Custody slot + cuff prop on the corpse leak until duty drop. Scenario: prisoner dies in the van en route. (AUDIT-E) |
| J-02 ⇄ E-02 | **Booking guard pair orphaned.** `CustodyBookTeardown` zeroes `g_book.guard` without releasing it (duty drop inside the ~700 ms booking Hold), and a second booking inside the pair's 60 s/120 m window overwrites `g_book.guard/prisoner` unreleased. +1 stranded mission guard per repetition. Scenario: back-to-back bookings at MRPD / duty drop mid-booking. (AUDIT-J, AUDIT-E) |
| B-05 | **Roadblock deployment survives a bail.** `PursuitDeployTick500` early-returns when the suspect vehicle is gone and `PursuitBail` skips `PursuitDeployCleanup` — props/units persist until `PursuitFinish`. Scenario: suspect bails while a block is deployed/rolling. (AUDIT-B; L-01's cleanup is otherwise complete — see §4) |
| J-03 ⇄ B-08 | **Checkpoint temp blip removed unverified.** `ChkClose` uses a single raw probe-gated `REMOVE_BLIP`, handle zeroed, never parked/retried — a refused removal leaks +1 permanent map blip per refused close, untracked by the graveyard. (AUDIT-J, AUDIT-B) |
| J-04 | **Spike strip strands at the placed cap.** The pursuit spike creator (37442) skips the before/after `placedCount` check every other creator performs: at cap 250 the strip object is unregistered and stranded forever, and the last pre-existing prop is wrongly flagged `pursuit`. (AUDIT-J) |
| D-F06 | **Roadblock prop model refs leak on failure/endings.** Models requested at deployment are released only inside `PursuitDeployPlaceProps`; stage-1 failures and pursuit endings while rolling leak the streaming refs (no entities). (AUDIT-D) |
| D-F07 | **K9 dog model never released.** `0x431FC24C` requested per K9 request; `BackupFreeUnit` releases only vehicle/ped models. One streaming ref per K9 call, cumulative. (AUDIT-D) |
| J-05 | **Partner + callout model refs unreleased (minor).** Partner `REQUEST_MODEL` (33901) has no release on any path; `CalloutModelReady`'s timeout return skips its release. (AUDIT-J) |
| J-06 | **Preview swap model leak (minor).** `GarageClaimPreview` zeroes an in-flight swap's `previewWantModel` without the release `GarageDeletePreview` performs. (AUDIT-J) |
| J-07 | **`commonmenu` dict held for the session (bounded).** Requested by Tools and by the welcome screen, freed by neither; CompuTeLink pairs its dicts correctly in CompClose. One dict, session lifetime. (AUDIT-J) |
| C-F6 | **Tow-attached callout target orphaned (low, conditional).** At attach the target is deregistered (`vehs[0]=0`); if the scene ends with the tow uncrewed, EndScene deletes the tow and the detached target remains in the world in no registry. (AUDIT-C) |
| I-F2 | **Placement sessions leak DLS/headlight actions (latent).** Neither placement capture suppresses 189/190/74 and the DLS/Headlight classifiers don't stand down in placement; both placements are reachable seated (the normal case per StopPlaceTick's own comment) → D-pad Left/Right while placing cycles DLS stage / toggles headlights under the editor. (AUDIT-I) |
| I-F3 | **MenuCaptureInput lacks melee aliases 263/264 (latent).** The placement captures and StopComboSuppressMelee carry them on "undecidable binding" reasoning; the menu capture doesn't — a leak only if the port binds melee to 263/264 (G-13 shape). (AUDIT-I) |
| I-F8 | **SceneOpen's opening frame is uncaptured (minor).** The only opener that doesn't call MenuCaptureInput on its opening frame; capture starts next frame — one frame of Right-alias exposure. (AUDIT-I) |

### 3.2 Logic (51)

**Callouts / scenarios**

| ID | Defect — scenario |
|---|---|
| B-01 | **(high) `CalloutModelReady` busy-waits.** `WAIT(0)` up to 2 s per model, ~6 calls per scene build → up to ~12 s where no other machine ticks while `GET_GAME_TIMER` runs; deadlines burst-fire on resume. The only WAIT outside Run. Scenario: accepting a callout = multi-second hitch class. (AUDIT-B) |
| C-F2 | **Manhunt (desc 77) never chases.** The warrant-guarantee tick flips stage 0→1 when the persona readies — during the drive-in — defeating the arrival chase gate; degenerates to a parked talk scene, pursuit never latches. (AUDIT-C) |
| C-F3 | **Warrant callouts (descs 49/50) can idle unactionable.** Check ID's 45% flee sets stage 3, but BuildActions yields zero rows at stage 3 and the A6 threat sweep never runs — no escape outcome, no arrest verb; scene idles to End/abandon/12-min deadline (cleanup total). (AUDIT-C) |
| C-F4 | **Callout offer can fire + be accepted mid-pursuit.** `CalloutOfferGate`, the A/B read gate and Manager force-start all omit `PursuitActive()` (the radar suspend predicate has it). Scenario: a fled stop latches a pursuit while Available → offer lands mid-chase. (AUDIT-C) |
| C-F1 | **Bank Needs Assistance (desc 66) can never be the A1 half.** The BankRoll 50/50's branches converge on A7 v3 (the descriptor itself is A7/3) — always a bank robbery. (AUDIT-C) |
| C-F8 | **Region gate skipped at zone class 0 (low).** PROL/Cayo/lookup-miss zones let county/city-only skins roll anywhere. (AUDIT-C) |
| C-F5 | **11 generic A1 skins have no Arrest row (low)** vs CALLOUTS.md's stated A1 verb set. (AUDIT-C) |
| B-09 | **Callout tow stage 3 has no time cap (low)** — bounded externally by the 12-min scene deadline. (AUDIT-B) |

**Machines / lifecycle**

| ID | Defect — scenario |
|---|---|
| B-02 | **Officer-down endings unreachable ×3.** `PlayerReady` already excludes dead peds, so callout outcome 6, pursuit GivenUp-on-death and the BackupTick teardown death term are dead code — on player death all three pause and resume instead of standing down. (AUDIT-B) |
| B-03 | **EMS phase 1 (working) has no backstop.** Phase 0 has 180 s, phase 3 has 300 s; phase 1's treat-distance loop can push `treatAt` +2 s/beat forever → penned patient + live medic loop indefinitely and block new EMS incidents (conditional strand). (AUDIT-B) |
| B-04 | **Felony-stop occupant exit has no timeout.** Leave-task issued once per occupant, no per-occupant deadline; a seated occupant who never exits stalls the felony stop for the stop's lifetime (conditional strand). (AUDIT-B) |
| B-06 | **Locker snapshot-recapture race (narrow).** Reopening the locker during a pending restore (`restoreStage=1`, no gate in LockerOpen) re-captures the preview-dressed ped as the "civilian" snapshot. (AUDIT-B) |
| E-03 | **Transport compaction inherits warp state.** Removing the loading index doesn't reset `step`/`at` — the next prisoner gets no enter/warp task and the whole job fails at the stale deadline. Scenario: first committed prisoner dies/clears mid-Loading. (AUDIT-E) |
| E-04 | **`CustodyToStanding` never clears tasks.** (a) Follow exit for an uncuffed arrested ped leaves `TASK_FOLLOW_TO_OFFSET` running ownerless; (b) Cancel during Loading step 0 leaves `TASK_ENTER_VEHICLE` in flight — the prisoner boards the dismissed van while his entry reads standing, `veh==0`. (AUDIT-E) |
| E-05 | **Mid-treatment deaths get no coroner.** Only the first scan-dead body qualifies; a patient who dies under treatment (cls stays Treat) never reaches the clearing body pick. (AUDIT-E) |
| B-07 ⇄ E-06 | **`BackupTeardownAll` leaves stale state across shifts.** `reportPending/reportAt` (a coroner autopsy armed <40 s before duty drop fires unprompted next shift), `stopEndPendingAt/Stamp`, `k9Dog/Subject/Veh`, `felonyVeh/Occ[]` survive; non-coroner consequences verified benign. (AUDIT-B, AUDIT-E) |
| E-09 | **`fireSent` latches after an en-route clear (low).** A second EMS call can never re-escalate to fire ("full response already rolling"). (AUDIT-E) |

**Natives / probes**

| ID | Defect — scenario |
|---|---|
| A-01 | **Truncated probe hash kills TM's reversing filter.** Probe `0xc35fbd95659582c` for GET_ENTITY_VELOCITY (real …82c4) at main.cpp:18980 → the "not reversing away" filter at 20473 never executes. (AUDIT-A) |
| A-02 | **Orphan probe hash kills the callout relationship pin.** Probe `0x60570658b60feb9a` gates the SET_PED_RELATIONSHIP_GROUP_HASH HATE pin (real `0xff4beb6cff55a013`) → never applied in CalloutCombatPed; callout combat peds fight unpinned. (AUDIT-A) |
| A-03 | **Callout tow attaches at bone 0, not −1.** `ATTACH_VEHICLE_TO_TOW_TRUCK(..., false, ...)` passes bool false for INT VehicleBoneIndex in CalloutTowTick vs the documented MG-verbatim −1 hook used by the §20 tow. (AUDIT-A) |

**Core flows / duty**

| ID | Defect — scenario |
|---|---|
| G-F1 | **Snapshot `maxHealth` is captured, serialized and self-tested — never restored.** No `SET_ENTITY_MAX_HEALTH` exists in the tree; FinishRestore omits the field it saved. Off-duty/recovery restore silently returns the ped at the model default max. (AUDIT-G) |
| G-F3 | **DoorLock is not the sole door authority.** `ApplyMrpdDoors` re-asserts unlock on the same native every 1 s within 300 m of MRPD, fighting a player's DoorLock lock on the two lobby doors — violates his sole-authority policy. (AUDIT-G) |
| G-F7 | **`loadoutAgency` goes stale.** Not cleared at duty-off and not persisted while `loadoutIdx` is → mis-resolved loadouts on non-locker duty-on and after reboot. (AUDIT-G) |
| G-F2 | **Weapon restore is lossy by design.** Capture scans only the fixed 89-weapon list, caps at 32, records no components/tints; restore is remove-all + re-give. Anything outside the list is gone after a shift. (AUDIT-G) |
| G-F4 | **Duty-point PAPER diverges from code for 10/11 stations.** PHASE4-DUTYFLOW.md §1's table vs `kDutyPoints`/`kStations` (LSIA ~260 m off; Beaver/LSIA indices swapped). The code is self-consistent; one of the two "stations.xml verbatim" claims is wrong — needs his ground truth, not a code change by inference. (AUDIT-G) |
| G-F6 | **Selector path (b) drops dialled extras.** Relocate-delivery doesn't call `SceneApplyPendingExtras` (paths (a)/(e) do). (AUDIT-G) |
| G-F8 | **Model-load timeouts drop pending restores with no in-session retry** (boot recovery + locker). (AUDIT-G) |
| G-F5 ⇄ I-F9 | **Locker Face Camera R3 read is G-11-shaped (watch).** `CtrlJust(26)` — group-2-only for non-189/190 actions; may never fire in the locker context. No hardware evidence either way; the soak's locker script decides it. (AUDIT-G, AUDIT-I) |

**Backup / pursuit**

| ID | Defect — scenario |
|---|---|
| D-F01 | **Dead Chiliad zone rows.** Case-insensitive `BackupZoneEq` + first-match makes the `MTChil→4` / `PalFor→4` rows dead; both resolve Blaine (2) — summit/Paleto backup is sheriff, never SAPR. Self-test checks only `CMSW`. (AUDIT-D) |
| D-F02 | **Surrender isn't sustained.** `boxedSince` isn't reset when the suspect moves while still boxed, and the 4 s trigger doesn't re-check speed → discontinuous stationary fragments accumulate; a suspect can be surrendered (engine off, pinned) while driving away with 2 officer cars ≤12 m. (AUDIT-D) |
| D-F03 | **Roadblock preference loop spams denials.** Each Patrol→State→K9 fallback attempt posts its own named denial — a cap-full tap yields 3 cap lines + a deployment denial; a successful deploy can still post a false staffing denial. (AUDIT-D) |
| D-F04 | **Panic/auto-panic misreport results.** The panic package posts "all available units rolling" even if all 5 were denied; auto-panic escalation ignores the request result, always notifies/logs, cooldown already consumed. (AUDIT-D) |
| D-F08 | **K9 SIT indication is dead code.** The sitting anim dict is probed but never requested → always falls back to stand-still. (AUDIT-D) |
| D-F13 | **EMS clearing can field a second coroner (minor)** — bypasses the Services row's one-coroner rule, competes for the single autopsy slot. (AUDIT-D) |
| D-F14 | **Lost-pursuit wanted write can silently no-op (minor).** `PursuitWriteWanted` writes nothing if persona not ready + seed 0, while the ending feed still claims "wanted flag filed" (the evading-charge path logs its skip; this one doesn't). (AUDIT-D) |
| D-F05 | **Air auto-join has no failure backoff (latent).** Unlike ground's 8 s; a picker-empty refusal would re-fire `BackupDenyFeed` every frame. Unreachable with shipped tables. (AUDIT-D) |
| D-F09 | **All 11 Cayo division cells are LocalPatrol fallback data (latent).** An ambulance/air request there would field patrol cars; regions unreachable on this port. (AUDIT-D) |
| D-F10 | **Stop-park exhaustion breaks the documented guarantee (edge).** Officer vehicle gone at spawn → fallback to generic `BackupParkPoint` (side-alternating + node snap), silently violating BACKUP.md's "no snap / officer's side by construction" stop-path rule. (AUDIT-D) |

**Stores**

| ID | Defect — scenario |
|---|---|
| H-01 | **`CalloutStore::hasLoaded` is uninitialized.** No `= false` (Backup/Pursuit stores have it); the store is a Run() stack local, Load() sets the flag only on success, first CalloutsTick adopts `loaded` unvalidated. First/corrupt boot + nonzero stack byte → garbage frequency/counters, bypassing Unpack's range checks. One-line fix. (AUDIT-H) |
| H-02 | **`CivStore::Invalidate()` discards Save's result (minor).** A failed invalidate write leaves the consumed snapshot in the other slot, re-restored once at next boot — post-duty-off appearance changes revert. (AUDIT-H) |
| H-09 | **Boot marker is load-fatal (minor).** `Initialize()` returns the marker write's result; an SD hiccup rejects the whole plugin over a 4-byte file nothing reads. (AUDIT-H) |
| H-03 | **Persons LRU touch isn't always saved (minor)** — a crash leaves eviction order one session stale; no corruption. (AUDIT-H) |
| H-04 | **TM scene seq sits outside the header CRC (minor, crafted corruption only)** and `TmPickNewest` compares non-wrap-aware — a 4-byte bit-flip can make a stale scene win. SavedSettings stores are immune. (AUDIT-H) |
| H-06 | **DLS slot probe can't distinguish oversize from missing (minor)** — the "broken config" indication never fires for the norwalk-class case (fail-safe direction). (AUDIT-H) |

**Input / UI / traffic**

| ID | Defect — scenario |
|---|---|
| I-F1 (= register G-02) | **Booking-confirm press still flips the headlights.** Seated booking-confirm Right (27171) also fires the headlight tap; HeadlightTick's gate has no custody term and runs earlier in the frame. Confirmed open in this pin — see §4. (AUDIT-I) |
| I-F4 | **Cells/tackle Right-presses and the callout scene opener don't yield to each other (latent)** — contrived overlap geometry could double-fire book/tackle + Callout page on one press. (AUDIT-I) |
| F-01 | **TM Delete Last ignores ownership (minor).** Deletes the placed tail unconditionally — no home-fixture skip (Clear Scene has one), no owner-flag skip (Scene Save has one); at a checkpoint home it can delete a standing fixture (keeper heals it; the feed line is then wrong). (AUDIT-F) |
| F-02 | **§18 Question→Destination re-rolls per press (minor)** — one driver gives different destinations across presses and can disagree with his hash-stable §26 Headed answer. Conforms to §18's own spec text; flavour only. (AUDIT-F) |
| K-02 | **Self-test weak pins.** Values correct but unpinned: `kMenuPageCount=25`, `kCustodyCap=4`, persons 40 / docket 48, duty points 11 (no count assert), transport window asserted as a 15–20 s band behind the printed 18 s, PIT 25/40 as inequalities only. A future constant edit could drift silently. (AUDIT-K) |
| K-03 | **G-03 coverage gaps persist and widened** — DoorLock/headlight/service self-test lines still absent; G-14's constants and the LXP tags are now also uncovered. (AUDIT-K; register §4) |

### 3.3 Cosmetic (26)

- A-04 — `TASK_VEHICLE_FOLLOW(..., 12.0f)` float literal for INT FollowDistance; truncates to exactly 12, no behaviour change.
- B-10 — Duplicated helpers (`StopDist2D`/`PursuitDist2D`, five string helpers, repeated log ring-advance); no drift found.
- C-F7 — Public Peace Disturbance's stage-0 Question/Warn rows are dead code (A2Engage sets stage 1 at arrival first).
- D-F11 — Stop-unit deploy heading squares at 9 m, not the 3 m arrival point; a unit 5 m short rotates in place mid-lane.
- D-F12 — Felony row text says "Needs backup + a stopped car" but `BackupFelonyStart` requires no backup (player-as-gunpoint is the documented design).
- E-07 — `CustodyDetachGrab` in `CustodyBookGuardStart` is dead code; its comment overstates.
- E-08 — Services Load-stage target loss is the only silent exit in the G-14 logging set (no stage line).
- G-F9 — Station blip keeper doesn't re-assert display/name on surviving blips.
- G-F10 — "DoorLock same-floor tolerance" comments cite 2.5 m vs DoorLock's actual 1.6 m.
- G-F11 — Snapshot self-test weapon check compares only weapon [0].
- H-05 — TM scene save Notify prints placedCount instead of the compacted saved count; TM saves lack read-back verify.
- H-07 — Tools menu saves on clamped no-op presses.
- H-08 — STORAGE-LAYOUT.md / STORAGE-BUDGET.md describe a never-built design (`court-a/b.bin`, tier-2 `config.txt`, ELS VCF files, civ at 105 words); the shipped 13 journals + TM journals + boot marker are undocumented there.
- H-10 — Stale comments call TM w6 a "spare" (it carries the checkpoint layout).
- I-F5 — Adjust-without-chevrons on 3 rows: TM row 13 (DUI layout cycles via the adjust handler but `MenuRowIsSlider` omits it), Locker row 1, selector extras.
- I-F6 — Sub-floor fit shrinkage on 4 labels ("Call Vehicle Insurance" 0.242, "Request Tow Service" 0.254, "Responded (lifetime)" 0.261, "Search The Vehicle" 0.276) + person-card DOB marginal 0.293; DLS footers 0.197/0.207 are the documented MENU-CHROME compromise.
- I-F7 — `docs/CR3-DRAW-CENSUS.md` is pre-diet (worst 205 / cruise 99, retired surfaces); source is the better state (143/45, recounted exactly by areas F + I).
- I-F11 — CompuTeLink shell keeps the blue selection band while the menu family uses the light band; each internally consistent + documented. Observation, not a defect.
- K-01 — Register + FEATURES.md mis-state G-01 (see §4): the "group-2-only toggle" text survives in FEATURES' DoorLock note and BACKUP.md's vicinity while the mechanism is gone. Documentation defect with a real cost: it invites a redundant "fix".
- K-04…K-10 (grouped) — FEATURES.md's second non-hold (transport options 1+2 absent from "Not in this build" — omission, not a false claim); CR-03 register chapter stale (§4); W-04/W-09 stale; `coT2` is the one assigned-but-never-read TestReport field; register triage summary "6+11" doesn't reconcile (deviations are 4); doc drift D-1…D-14 (largest: CALLOUTS.md archetype example 22/8/4/9/6/14/4/2 vs current 22/9/4/12/6/24/4/2; RADAR-ALPR.md header rows; MENU-CHROME.md never recorded the light-band reversal; PHASE3 §12 Mimic unmarked as superseded); register line citations drifted throughout.

## 4. OLD REGISTER RE-GRADED (docs/AUDIT-FLAW-REGISTER.md, entry by entry)

| Entry | Verdict in this pin | Evidence |
|---|---|---|
| CR-01 | **CLOSED** | `VehicleModelName` never returns null (main.cpp:5835ff); the register's own "grep = 0" census is stale (count is 1, and safe) |
| CR-02 | **CLOSED** | Same root/fix as CR-01 |
| CR-03 | **STALE text; open item narrowed** | Register says 4 firings — there were 5 logged; the draws-off run completed clean at 622 sweeps; radar diet shipped (62→8/frame, worst 205→143); test NRO re-pinned. The only open item is the two-leg acceptance drive in docs/CR3-ACCEPTANCE.md (draws-on, stage 3, 622+ sweeps) |
| L-01 | **CLOSED in source** (soak retest still open by register rule) | `PursuitDeployCleanup` walks both kinds from every exit; pursuit section has ZERO CREATE_VEHICLE/CREATE_PED (grep-verified by areas D + J); bail-path deferral is new entry B-05 |
| L-02 | **CONFIRMED-OPEN** | Sweep + recycling guard shipped; the 8-slot bound is unchanged and the remedy is incomplete tree-wide — new entry J-01 (+ J-03/B-08) |
| G-01 | **STALE — mechanism gone** | Triple-confirmed (areas G, I, K): DoorLock's toggle reads `CtrlJust(kCtrlRight)`; the G-11 fix widened `CtrlJust` to read group 0 for 189/190, so the toggle already sees groups 0+2. No DoorLock-specific fix ever landed and none is needed; only the logged-toggle hardware retest remains. Closing it is the user's call; the register + FEATURES text should be corrected either way (K-01) |
| G-02 | **CONFIRMED-OPEN** | HeadlightTick gate (8664) still has no booking/custody term; booking press 27172; Run order 39157. Live once-per-booking headlight flip, as graded. Phase 4 item, his call |
| G-03 | **CONFIRMED-OPEN, widened** | DoorLock/headlight/service lines still absent from the self-test; G-14 constants + LXP tags now also uncovered (K-02/K-03) |
| G-04, G-05, G-07 | **CONFIRMED-OPEN** | Documented and accurate as written |
| G-06, G-08, G-09, G-10, G-11, G-12 | **CLOSED** | Register accurate |
| G-13 | **CLOSED** | Both rounds (wheel family + full bumper alias blocks) verified in both placement captures by area I |
| G-14 | **CLOSED in source** | Register text matches the shipped fix in every particular (18 s/5 m, ≤2 relocates, fallback at handover point, 120 s backstop, stage logging); independently verified by area E |
| C-01, C-02 | **CONFIRMED-OPEN** | C-02 = `coT2` write-only field, re-found by area K |
| C-03 | **STALE in detail** | Retired page set is now 1, 2, 7, **9** |
| C-04 | **CONFIRMED-OPEN** (watch) | — |
| W-01 | **CLOSED** | Counters still print clean (area F re-verified) |
| W-02, W-03, W-05, W-06, W-07, W-08 | **CONFIRMED-OPEN** (watches) | Uncontradicted; W-06 values verified (35°/0.4/25/40) |
| W-04 | **STALE** | A accepts / B refuses at 31782; no Y surface remains |
| W-09 | **STALE in part** | Left/Right half resolved by the G-11 fix |

## 5. RANKED FIX LIST (recommendations only — nothing built)

Ordered by (severity × reach) ÷ effort. Items marked ◆ need his decision,
not just a build.

1. **H-01** — initialize `CalloutStore::hasLoaded = false`. One line; removes
   the audit's only uninitialized read.
2. **J-01 + J-03/B-08** — complete the blip graveyard: `BlipGraveyardForget`
   at the 7 missing creation sites, widen `BlipHandleIsLive` beyond
   stop+route handles, and route `ChkClose`'s removal through the verified
   path. Closes the L-02 recurrence class for good.
3. **E-01 + E-03** — transport prisoner lifecycle: clear dead/cleared
   `kCustTransport` entries in supervision, and reset `step`/`at` when
   compaction removes the loading index.
4. **J-02/E-02** — booking guard: release the guard in
   `CustodyBookTeardown`; refuse/queue a second booking while a pair is live.
5. **B-01** — take `WAIT(0)` out of `CalloutModelReady`: stage model loads
   across ticks like every other machine (removes the scene-build hitch and
   the deadline burst-fire).
6. **C-F2 + C-F3 + C-F4** — callout scenario pack: Manhunt's guarantee tick
   after the arrival gate; stage-3 action rows (or a flee outcome) for the
   warrant skins; `PursuitActive()` in the offer gate, A/B gate and
   Manager force-start.
7. **A-01 + A-02 + A-03** — two probe-hash literals corrected, callout tow
   bone −1. Three one-token fixes restoring two dead features + MG parity.
8. ◆ **G-F3 + G-F1** — DoorLock authority + snapshot completeness:
   `ApplyMrpdDoors` must respect DoorLock's recorded state on its two doors
   (his sole-authority policy); add the `SET_ENTITY_MAX_HEALTH` restore for
   the already-captured field.
9. **B-03 + B-04** — backstops: an overall timer for EMS phase 1 (mirror
   phase 0's 180 s) and a per-occupant timeout in the felony stop.
10. **B-05 + D-F06 + D-F07 + J-04 + J-05 + J-06** — cleanup pack:
    `PursuitDeployCleanup` on the bail path; roadblock/K9/partner model
    releases on every exit; spike-strip cap guard; preview-swap release.
11. **D-F01 + D-F02** — backup matrix + surrender: fix the dead Chiliad
    rows (or the first-match order), and make surrender require sustained
    boxed stillness (reset `boxedSince` on movement; re-check speed at the
    trigger).
12. **E-04 + E-05 + D-F03 + D-F04** — behaviour pack: clear tasks in
    `CustodyToStanding`; coroner eligibility for mid-treatment deaths;
    denial de-duplication in the roadblock preference loop; panic packages
    report actual sent counts.
13. ◆ **G-F4** — duty-point ground truth: his call on which table is
    stations.xml-true for the 10 divergent stations; then one doc/code
    alignment pass.
14. **G-F7 + G-F6 + H-02 + H-09** — small correctness pack: clear/persist
    `loadoutAgency` with `loadoutIdx`; `SceneApplyPendingExtras` on path
    (b); honour `CivStore::Invalidate`'s result; make the boot marker
    non-fatal.
15. **I-F2 + I-F3 + I-F8** — capture pack: stand down DLS/Headlight in
    placement (or suppress 189/190/74 in both placement captures), melee
    aliases 263/264 in MenuCaptureInput, capture on SceneOpen's first frame.
16. **Register/FEATURES/doc corrections** — G-01 text (register + FEATURES),
    CR-03 chapter (5 firings, diet, acceptance pointer), C-03 retired set,
    W-04/W-09, FEATURES "Not in this build" (transport 1+2), CALLOUTS.md
    archetype counts, RADAR-ALPR.md header, MENU-CHROME.md light band,
    PHASE3 §12 superseded mark, STORAGE-LAYOUT/BUDGET rework (H-08).
17. **Self-test pin hardening (K-02/K-03)** — pin page count 25, custody
    cap 4, persons 40, docket 48, duty points 11; tighten the transport
    band + PIT inequalities to equalities; add the missing DoorLock /
    headlight / service / LXP-tag lines.
18. **Cosmetic batch** — chevrons for the 3 adjust rows (I-F5), K9 SIT dict
    request (D-F08), felony row text (D-F12), sub-floor labels (I-F6), and
    the §3.3 remainder. G-02 stays where it has always been: **his Phase 4
    call**, listed here only so the list is complete.

## 6. Area docs

- [AUDIT-A-NATIVES.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-A-NATIVES.md) — 366 lines
- [AUDIT-B-STATE-MACHINES.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-B-STATE-MACHINES.md) — 790 lines
- [AUDIT-C-CALLOUTS.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-C-CALLOUTS.md) — 365 lines
- [AUDIT-D-BACKUP-PURSUIT.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-D-BACKUP-PURSUIT.md) — 537 lines
- [AUDIT-E-CUSTODY-TRANSPORT.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-E-CUSTODY-TRANSPORT.md) — 226 lines
- [AUDIT-F-TRAFFIC.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-F-TRAFFIC.md) — 251 lines
- [AUDIT-G-CORE-FLOWS.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-G-CORE-FLOWS.md) — 174 lines
- [AUDIT-H-STORES.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-H-STORES.md) — 652 lines
- [AUDIT-I-INPUT-UI.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-I-INPUT-UI.md) — 645 lines
- [AUDIT-J-LEAKS.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-J-LEAKS.md) — 173 lines
- [AUDIT-K-SELFTEST-DOCS.md](sandbox://workspace/LSPDNX-on-SHVNX/docs/AUDIT-K-SELFTEST-DOCS.md) — 340 lines
