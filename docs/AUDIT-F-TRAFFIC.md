# AUDIT F — TRAFFIC SYSTEMS (read-only)

**Pin.** Tree `~/workspace/LSPDNX-on-SHVNX`; `build/lspdnx.nro`
SHA256 `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2`
(verified by `sha256sum` at audit start — matches the brief);
`src/main.cpp` 39,226 lines (verified by `wc -l`).
Specs read: `PHASE3-PULLOVER.md` §§1–29 (incl. §13.7, §18.7,
§20.1, §29 addenda), `TRAFFICMANAGER.md`, `RADAR-ALPR.md`,
`docs/DUI-CHECKPOINT-PREP.md`, `docs/CR3-DRAW-CENSUS.md`.
Method: source-only. No file under `src/` was edited, nothing
was built, nothing was fixed. Line numbers are `src/main.cpp`
unless another file is named.

**Verdict key.** PASS = shipped code matches the claim.
FAIL = it does not (→ Findings). NOTE = compliant, with a
recorded nuance the parent should know.

---

## 1. Pullover conformance (§§1–16, §22)

| Claim | Verdict | Evidence |
|---|---|---|
| Cone ±45°, 15 m | PASS | `StopCandidate` :13520 — `fwdC <= 0.5f` rejected; `latC > fwdC \|\| latC < -fwdC` rejected (tan45°=1); `d > kStopRange` rejected, `kStopRange = 15.0f` :13071. Acquisition fan `StopAcquire` :13560 (3×3 probes, `GET_CLOSEST_VEHICLE(pt, 6.0, 0, 71)`) funnels every candidate through the same `StopCandidate`. |
| Filters — driver seated/live, not player's car | PASS | :13523–13530: `v == officerVeh`, seat −1 via `GET_PED_IN_VEHICLE_SEAT`, driver ≠ player, exists + not dead. |
| Emergency filter = siren-**state** test at `StopCandidate` | PASS | :13537 `IS_VEHICLE_SIREN_AUDIO_ON(v)` (probe `g_sn.sirenAudioOn`, hash `0xfd37e16f7768e05a`). A silent police car remains a candidate — the original's rule, kept knowingly (§7.4). |
| Sticky targeting, 1.5 s grace | PASS | `kStopTargetGraceMs = 1500`, `kStopAcquireMs = 250` :13101–13103; fan re-runs on cadence in the idle branch of `PulloverTick` :18040ff; held target dropped only after the grace; latch revalidates via `StopCandidate` on the window tick. |
| 3 s gesture window | PASS | `kStopWindowMs = 3000` :13104; horn edge (`StopHornJust`) or siren rising edge opens `windowUntil`; first valid held target inside it calls `StopBegin`. |
| Initiation gates: on duty + driving DLS-configured police vehicle + menu closed + DLS stage == 3 | PASS | `PulloverTick` idle `ctx` :18030–18038: `driving && g_core.onDuty && !FleetTestActive() && !g_menu.open && !CtrlDown(kCtrlLb) && g_dls.veh == cur && g_dls.cfg && g_dls.stage == 3 && g_sn.park && g_sn.closestVeh` (fail-closed on natives). Below stage 3 the gesture is consumed by edge tracking and latches nothing; the running stop never re-reads the stage. |
| **§14 NO-GRACE DOCTRINE — the stop never writes the officer's lights/sirens** | **PASS** | Full-file census of `SET_VEHICLE_SIREN` / `SET_VEHICLE_INDICATOR_LIGHTS` / `SET_VEHICLE_LIGHTS` / `g_dls.stage =`: inside the entire stop path (`StopBegin` :13750 → `StopEnd` :14112, `PulloverTick` active block, follow/mimic/marker code) the **only** writes are the *target's* hazards — `StopBegin` :13852–13853 (on) and `StopEnd` :14174–14175 (off), both on `veh`/`s.veh`, never `officerVeh`. `StopBegin` carries the explicit no-snapshot/no-engage comment block; `StopEnd` carries the matching "No lighting restore" block. Every other write in the file belongs to another owner: the DLS engine itself (:8172–8214, driven by the player's own stage), garage/DLS preview (:9854, :11092, :11295), the §20 service handover area (:29949 is a callout scene, not the stop), Backup units' own sirens (:33155, :33192, :33291). No DLS stage write, no `DlsMemSync`, no siren write is reachable from `StopBegin`/`StopEnd`/`StopCpTick`/`StopScenarioRoll`. |
| Cancel's only residue = `kStopCancelArmMs` 2000 | PASS | `kStopCancelArmMs = 2000` :13094 — the sole surviving artifact: inside the arm delay an off-sample clears `sirenSeenOn` instead of counting; after it, 2 consecutive off samples (`kStopSirenOffChecks`) at the 500 ms supervision cadence against a latched on-sample end the stop (`kStopSirenOff`, :18155–18182). Reads state only. |
| Parking = `TASK_VEHICLE_PARK` delegation + hint | PASS | `StopTaskParkAt` :13614 — park type 1, tolerance 20.0, keepLightsOn true; hint 18 m ahead / 3 m right of the target. Supervision 500 ms, one re-task after 6 s no-progress with > 8 m to go, hard-stop fallback, 25 s cap (`kStopTimeoutMs`). |
| Hazards = two-call indicator pattern | PASS | On: `(veh, true, true)` then `(veh, false, true)` :13852–13853. Off: same pair with `false` :14174–14175. MG's verified pattern (AGENTS.md semantics: one call = one side). |
| Arrival < 0.5 m/s sustained ~1 s | PASS | :18230ff — `spd < 0.5f`, `++stillChecks >= 2` at 500 ms cadence, and never inside the first 2 s (`now - s.parkAt > 2000`). Marker kind additionally requires `d <= kMarkerArriveDist` or the stillness does not count. |
| Marker type 3 | PASS | `kStopMarkerType = 3` (MARKER_ARROW_FLAT) :13062; `StopDrawMarker` :14492 reproduces the original's call argument-for-argument (offset +2.2 m, rot 180/0/0, scale 0.22, alpha 90, faceCamera true, EULER_YXZ=2), target = vehicle while driver in any vehicle, else the ped (port-correct `IS_PED_IN_ANY_VEHICLE` test, §21.8). |
| All ends funnel through `StopEnd` | PASS | Caller census (complete): flee-by-car :14408, flee-on-foot :14434 (both inside `StopScenarioRoll`, handles captured before the funnel), service handover :17092, target lost :18126, duty dropped :18130, siren-off :18180, abandoned :18213 + :18306, Pullover page End Stop :18440, Traffic Stop Let Go :18624, `ChkClose` :21340, checkpoint Release :21784. No bypass: the only `s.phase = 0` write in the file is inside `StopEnd` itself (:14242); no other code zeroes the stop's phase. |
| §22 Mark Position — `StopDriveToMarker`, 3.0 m arrival gate, 25 s timeout | PASS | `StopDriveToMarker` :13633 — `TASK_VEHICLE_DRIVE_TO_COORD` to the point (`kMarkerDriveSpeed`, mimic flags, stop range 2.0/4.0), park-delegation fallback if the native is unprobed. `kMarkerArriveDist = 3.0f` :13168 gates arrival in supervision; the shared `kStopTimeoutMs = 25000` runs from `parkAt`, reset by `StopEnterParking` on every (re-)send. Standing pillar/ring visual retires at arrival (drawn only while `phase == 1`). |
| §13.7 formation model — offset captured once at first Stopped cycle | PASS | `StopCpTick` mimic block :14956ff — on the first Stopped cycle `mimicOffX/Y` are captured once from the target's offset in the officer vehicle's frame (`mimicForm` latch + `cp=mimic form` log) and re-applied per 500 ms cycle (`s.cpAt` cadence, shared with follow) to the vehicle's *current* pose via `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`. |
| §13.7 drive issued only while officer ≥ 0.3 m/s and target > 2.0 m out; speed = officer's capped 2.5, NO floor | PASS | `kMimicMoveThreshold = 0.3f`, `kMimicArriveDist = 2.0f`, `kMimicCreepSpeed = 2.5f` :13147–13159. Issue condition :14993 — `oSpd >= threshold && dPt > arriveDist`; speed `min(oSpd, 2.5)` with no substitution/floor. Officer still → nothing new issued; the outstanding task brakes into its 2.0 stop range. Heading settle only when arrived + target < 0.5 m/s + officer also still. |
| §13.7 inert on foot | PASS | The block anchors on `OfficerVehicle(ped)` only; no vehicle → no issue. §13's ped-anchor fallback is gone. |
| §13.7 `mimicForm` cleared at StopBegin / StopEnd / toggle / order-out | PASS | All five sites present: `StopBegin` :13782, `StopEnd` :14254, `StopCpSetMimic` on :14633 (fresh capture) and off :14642, `StopOrderOut` :16003 (with `cpMode` cleared). |
| Retired Mimic Side knob unread by the drive | PASS | `CpMimicLeft()` / `mimicSide` survive only in the store, the stations.txt line (:12964) and the Pullover page's display/adjust rows (:18421, :18457). No read exists in `StopCpTick` or any drive call — the formation is the captured offset, side-free. |
| §15 roll placement — once per Stopped arrival, 90 / 7 / 3 | PASS | `kScenarioFleeVehPct = 7`, `kScenarioFleeTotalPct = 10` :14364–14365 (roll < 7 car / 7–9 foot / ≥ 10 comply). `StopScenarioRoll` has exactly two callers: `StopArrived` :14483 and `StopHardStop` :14469 — the only two entries into the stopped hold. Reposition arrivals re-roll (the original's rule); nothing rolls under Follow/Mimic driving (no arrival occurs). |
| §16 TimesStopped +1 exactly once at first arrival, BEFORE the roll | PASS | `StopCountStopped` :14318 — `countedStopped` latch set before the write; called first in both `StopArrived` and `StopHardStop`, ahead of `StopScenarioRoll`, so a flee counts. Unlinked stop (slot −1 / pool full) counts nothing; slot re-validated against the driver handle before the write; `RecMirrorStops` mirrors to the durable record. |
| §16 CAN_BE_PULLED_OVER opt-out | PASS | `StopCandidate` :13531ff — `FindPersona` **lookup only** (targeting never creates a record); an existing record with `pullable == false` rejects the candidate. No record = pullable by default. |

**Section 1 verdict: PASS — no findings.** The §14 doctrine
is clean under a whole-file write census, not just the stop
functions: there is no officer-lighting write anywhere in
the stop's call graph.

---

## 2. STP + Traffic Policer (§§18–19, §26, §27, §18.7)

| Claim | Verdict | Evidence |
|---|---|---|
| §18 impairment rolled once per stop, 70/15/15 BAC bands | PASS | `StopRollImpairment` :16019 — `SubImpairRolled()` latch; one roll: `a >= 85` → BAC 8–15 (over), `a >= 70` → BAC 3–7 (under), else 0. Lazy at first question/test; fails sober without the RNG probe. Repeat tests/questions read the same fields and cannot disagree. |
| Drugs independent 20% | PASS | Same roll, separate draw: `GET_RANDOM_INT_IN_RANGE(0,100) < 20` → `impairDrugs`. |
| Frisk 25% per press until a find | PASS | `StopFrisk` :16165ff — each press rolls `< 25` only while `!SubFriskFound()`; a find latches (`friskFound`/`friskItem` from the Lucianboi Red+Yellow draw pool) and later presses report the same find. |
| §19 offence table: 15 offences, 8 asserted / 7 detected | PASS | `kOffences[15]` :16358 — indices 0–7 `kOffAsserted` (3 speeding tiers, red light, careless, reckless, seatbelt, phone); 8–14 detected (DUI-alcohol, DUI-drugs, unlicensed, expired licence, suspended, no insurance, expired registration). `kOffenceCount == 15`. |
| Detected offences refuse without evidence | PASS | `StopToggleOffenceCore` :16460 — adding a detected offence with `!StopOffenceDetected(id)` refuses with a line naming the missing evidence (breathalyzer first / not over limit; swab first / negative; Request ID first / not on his licence; record shows cover / in date). Removal of a selected offence is always allowed. `StopOffenceDetected` reads this stop's own state only (test done + BAC ≥ 8; swab done + positive; ID in + persona licence state; ID in + record rolled + invalid). |
| ONE citation per stop | PASS | `StopIssueTicketCore` :16518 — `ticketIssued` guard on both toggle and issue ("Citation already issued this stop"); issue fires Citations +1, one `EV_TICKET`, one `EV_OFFENCE` per selected offence, one durable court case per offence (`RecFileCitation`), then spends the selection (`offenceMask = 0`). |
| Vehicle record rolled once at Request ID; insurance ~85% / registration ~90% | PASS | `StopRollVehRecord` :16308 — `vehRecRolled` latch, called from `StopRequestIdCore`; fresh roll `>= 15` invalid-insurance complement (85% valid) and `>= 10` (90% valid), independent draws; fails clean without RNG. |
| Record shared with the CompuTeLink plate cache | PASS | Same function: `RecVehicleAdoptFor(v, …)` first — a plate the computer already knows supplies the truth and the roll is skipped; otherwise the fresh roll is published back with `RecVehiclePublishFor`. Stop flow, Vehicle page and computer cannot disagree about a car. |
| §26 Q1/Q2 origin/destination — hash-derived, re-ask identical | PASS | `StopQuestionAnswer` :18749ff — `seed = SubjectLogModel() ^ GET_ENTITY_MODEL(SubjectPed())`; `kTsFromAnswers[seed % 5]`, `kTsToAnswers[(seed >> 4) % 5]`. Both models are fixed for the stop's life; **no RNG call exists in the composer**. (Computed live per ask rather than stored at `StopBegin`, but from values that cannot change mid-stop — the observable contract, word-for-word identical re-asks, holds.) |
| §26 drinking = impairment truth | PASS | Case 4 reads `SubImpairBac()` with §18's exact three answers; the ask path calls `StopRollImpairment()` first (:18875), so asking rolls the truth once, exactly like a first test. |
| §26 drugs = rolled truth | PASS | Case 5 reads `SubImpairDrugs()`; positive concedes only once `SubSwabDone()`, otherwise evasive; negative is a plain denial. No fresh roll. |
| §26 why-stopped chain | PASS | Case 2, in order: `offenceMask` non-empty → "Yeah... I know why"; else any detected §19 offence whose evidence stands → vague guess; else wanted → dodge; else "No idea". Reads only. |
| §26 illegal-items chain incl. PF_CONTRABAND over-denial | PASS | Case 3, in order: `SubjectVehFoundMask()` (coupled = stop's mask; contact = bound car's / plate-memory's) → "You found it in the car already"; `friskFound` → "You found it on me"; persona `contraband != 0` (`PF_CONTRABAND`, api.h field read at :18795) with nothing found yet → the over-denial ("No. Why would there be?..."); wanted → dare; else plain denial. |
| §26 ownership via plate-cache slot path | PASS | Case 6 → `StopQuestionVehicleOwner` :22722 — plate via `VehPlateOf(SubjectVeh())`, record via `VehRecSlotFor(plate, model)` (the cache's own create/resolve path; it never returns −1 — a full cache recycles slot 0 — so the unguarded `g_vehRecs[slot]` reads are safe), stolen flag → "borrowed it from a friend", owner name == driver persona name → "It's mine", else names the owner. Pure ped contact (no car) falls back to "It's mine" by the `VehPlateOf` failure return. |
| §26 `askMask` lifecycle — zeroed at StopBegin/StopEnd | PASS | Stop struct field zeroed `StopBegin` :13801 and `StopEnd` :14266; the contact mirror is zeroed by `ContactClear()` (`ContactBind{}`) at every bind. Set only by the ask (`SubAskMask() |= 1u << q`). |
| §26 feed queue — 8-line ring, one line per frame at PulloverTick head, cleared at StopEnd | PASS | `kAskFeedCap = 8` :13383, ring with drop-oldest on overflow; `StopAskFeedTick` posts exactly one `Notify` per call and is called at `PulloverTick`'s head (:17982, beside the blip janitor); `StopAskFeedClear` is called from `StopEnd` :14135. Both Q&A lines are composed at press time, so the derivation reads the truths as asked. NOTE: the contact record has no queue of its own — contact asks ride the same global ring, and a formal `StopEnd` clearing it mid-contact-conversation is the only cross-talk; bounded to unposted lines of a conversation whose stop never existed. Cosmetic at worst; not graded. |
| §27 order-out switch — rising edge, family-5 pages 11/12/23 → page 4 in place; closed menu stays closed | PASS | `PulloverTick` tail :18323ff — placed after every `StopEnd` path in the tick; `drvOut = phase == 2 && StopDriverOut()` (order given **and** driver physically out via `IS_PED_IN_ANY_VEHICLE`); fires only on `drvOut && !g_stopOutMenuPrev && g_menu.open && MenuFamilyOf(page) == 5`, setting `page = 4, row = 0` in the same session. `MenuFamilyOf` :2238 maps exactly {11, 12, 23} → 5. The contact mirror in `ContactTick` (:15572ff) is identical in shape. |
| §18.7 Info page 24 — 7 readouts passthrough to `StopReadoutRow` | PASS | `kPedInfoRows = 7`; `PedInfoRow` is a pure passthrough `StopReadoutRow(row, …)`. `StopReadoutRow` :16220 maps 0 Driver / 1 License / 2 Wanted / 3 Citations / **4 → default → Times Stopped** / 5 Insurance / 6 Registration — the documented order (the `default` arm *is* row 4; verified, not an off-by-one). All behind the same "Not requested" reveal; page 12 renders the identical block. |
| §18.7 page 4 = 7 action rows in the documented order | PASS | `kPedMenuRows = 7` :17781 — 0 Request ID · 1 Question · 2 Ask Questions · 3 Frisk · 4 Tests & Citation · 5 Custody · 6 Info, with activate/adjust dispatch remapped to match (Question slider on row 1). Matches §18.7's "after" map exactly. |

**Section 2 verdict: PASS, with one minor Logic finding
(F-02, §18's cycling Question — outside §26's seven, recorded
for completeness).**

**Finding F-02 — Logic (minor).** `StopAskQuestion`
(:16055ff), the ped page's cycling Question row: its
Destination answer (q == 1) is picked **fresh per press** —
`GET_RANDOM_INT_IN_RANGE(0, 5)` into the 5-line flavor table —
so the same driver, in the same stop, can name two different
destinations on two presses, and can disagree with his own
§26 "Where are you headed?" answer (hash-stable) asked
moments later at the window. This is *not* a §26 breach: §18's
own spec text documents the destination as "a five-line flavor
table picked with the verified RNG," so the code conforms to
its section. The inconsistency is cross-page only. Scenario:
order the driver out, ask Question→Destination twice at the
ped (two different answers possible), then ask §26 Headed —
a third derivation of the same fact. No state, record or test
can be corrupted by it; flavor only.

---

## 3. §29 doctrine + §20 decoupling

| Claim | Verdict | Evidence |
|---|---|---|
| Contact binds ONLY at `g_stop.phase == 0` | PASS | `ContactTick` :15542 gates acquisition, prompts and openers behind `g_stop.phase != 0 → return`; supervision clears a live binding the tick a stop appears (`dead` includes `g_stop.phase != 0`). The coupled ticks' contexts are phase-2 states, unreachable at phase 0. |
| `StopBegin` calls `ContactClear` | PASS | First statement of `StopBegin` :13757 (after the timer read), with the doctrine comment. Belt-and-braces over the bind gate. |
| Exclusion list INTACT (no partial removal of the cancelled "interact with anyone" widening) | **PASS** | `ContactPedExcluded` :15415 = CustodyHasEntry + BackupPedOwned + CalloutPedOwned + EmsPatientOwned + PursuitPedOwned. `ContactVehExcluded` :15423 = BackupVehOwned + CalloutVehOwned + PursuitVehOwned. Every predicate was read at its definition: BackupPedOwned covers crews (driver/pax/dog) **and the partner** (`g_bk.partnerPed`); CalloutPedOwned covers the 4 scene actors **and the service pair's ped** (`scene.svcPed`); CalloutVehOwned covers both scene vehicles **and `scene.svcVeh`**; EmsPatientOwned covers registered patients (medics are Backup units, caught by the Backup term); Pursuit covers suspect ped + car. Both candidate paths enforce them: `ContactPedCandidate` (ped side) and `ContactDriverCandidate` (driver + vehicle sides). The §20 responder truck is excluded inside the shared probe itself (`StopVehicleCandidate` :17629 rejects `g_svc.veh`), which the driver-candidate path consumes — the §20 term the spec names. No predicate is stubbed, commented out or bypassed; the cancelled change left no residue. |
| Contacts: records rolled once (PersonaEnsureSlot / LXP7 overlay; plate-cache vehicle record; impairment lazy) | PASS | `ContactBindTo` :15226 — fresh `ContactBind{}` + `PersonaEnsureSlot(ped)` (the store's one create path, same as StopBegin; generation + durable-persons LXP7 overlay are the core tick's, shared). Vehicle record resolves at Request ID through the same `StopRollVehRecord` adopt/publish pair (§2). Impairment rolls lazily once into the contact record via the shared `StopRollImpairment` on §18 weights (subject accessors switch the storage). |
| NO flee roll, NO TimesStopped on contacts | PASS | No `StopScenarioRoll` / `StopCountStopped` call is reachable from any contact path (both are called only from `StopArrived`/`StopHardStop`); contact Order Out is the bare `TASK_LEAVE_VEHICLE` with no hold/tasking behind it. |
| Let Go releases binding only | PASS | `ContactLetGo` :15236 — log line + `ContactClear()`; no stop exists to end, nothing was tasked. Menu closure follows through the pages' availability lapse rules. |
| Custody claim retires binding | PASS | `ContactTick` supervision: `CustodyHasEntry(g_contact.ped)` is a `dead` term → `ContactClear()` the tick the claim lands; page 14 stays available on the custody entry itself. |
| Vehicle page binds via `VehPageBindTo` at combo resolution; coupled = bound == live stop car | PASS | `VehPageBindTo` :16730 is called only from the three combo resolutions (coupled `StopVehicleTick`, standalone `StopVehicleSoloTick`, contact `ContactTick`) at the A-inside-window moment. `VehBindCoupled()` derives `veh && phase != 0 && veh == g_stop.veh` per call — never stored. Standalone state loads from the plate-keyed session memory at bind. |
| Standalone arm — Right+A, 250 ms window, nearest vehicle ≤ 3.0 m, `GET_CLOSEST_VEHICLE` flags 71 | PASS | `kStopComboWindowMs = 250` :13461; `StopVehicleCandidate` :17629 — `GET_CLOSEST_VEHICLE(pp, 4.0f probe, 0, 71)` (the original's call shape; 4.0 m probe is a margin so the deciding test is the 2D verify), then `StopDist2D <= kPedRange` (3.0 m). §20 responder excluded inside the probe. |
| Standalone arm is the LAST Right claimant | PASS | `StopVehicleSoloTick` :17659 runs at PulloverTick's head but stands down, in order, for: menu/shell/placement/fleet test, the coupled arm, `StopWalkupContext` / `StopPedContext` (whose ticks fire later the same frame and must see the press untouched), then `DutyPointHolds \|\| GaragePromptHolds \|\| CustodyHolds \|\| CalloutHolds \|\| ChkPromptHolds`. Its lapse retires silently (no plain opener was deferred). Binding release: pages 5/6 not open ⇒ binding cleared at the tick's head. |
| `VehSearchMem` — 8 cars by plate, session-only | PASS | `kVehSearchMemCap = 8`, plain array, no journal. `VehSearchMark` :16828 writes through on every mark; allocation takes a free slot or recycles the **oldest by `usedAt`**; bind refreshes `usedAt`. Coupled searches never touch it (they write the stop's fields). |
| Tow/insurance standalone gate — no driver seated | PASS | `StopServiceRequestFor` :17129 — coupled branch keeps the shipped `StopDriverOut()` gate; standalone branch gates on `VehDriverSeated(target)` :17121 = seat −1 occupied (`GET_PED_IN_VEHICLE_SEAT`) **and** that ped `IS_PED_IN_ANY_VEHICLE` — both halves of the claim, refusing with "the driver is still in the vehicle". |
| `g_svc.target` captured at request | PASS | `g_svc.target = target` at request :17166; handover, re-route and watchdog all read the captured field (comments at :17081, :17294 state the reason: the handover may outlive the naming context). |
| `StopEnd` never tears down standalone | PASS | `StopServiceTeardown` :17041 — returns unless `g_svc.coupled`; a standalone call (and any departing responder, either kind) survives every `StopEnd`. A standalone handover takes the car without ending anything (`StopServiceHandover` calls `StopEnd` only when coupled). |

**Section 3 verdict: PASS — no findings.** In particular the
§29 exclusion list is byte-for-byte the shipped doctrine:
the cancelled widening left no partial removal in either
candidate path or in any owned-predicate.

---

## 4. DUI Checkpoint

Source tables: `src/dui_tables.h` (generated).

| Claim | Verdict | Evidence |
|---|---|---|
| Templates: Great Ocean 74 → 25 props; Route 68 65 → 37 | PASS | `kDuiTpl0Props[25]`, template 0 `propCount 25, droppedProps 14` (74 source placements = 25 kept + 14 dropped props + 19 peds + 16 vehicles dressing); `kDuiTpl1Props[37]`, template 1 `propCount 37, droppedProps 5` (65 source objects = 37 kept + 5 dropped + dressing). Matches `docs/DUI-CHECKPOINT-PREP.md`'s corrected source counts. |
| Totals props = 62, dropped = 19 | PASS | 25 + 37 = 62 (asserted in the boot self-test's `homes` check); 14 + 5 = 19 dropped **props** (peds/vehicles are dressing, counted separately in the table fields). |
| Great Ocean Δ = −83.5° → `srcHeading` 49.9° | PASS | Template 0 `srcHeading = 49.9f` in `kDuiTemplates`; the prep's fix-round account (source axis 133.4° rotated by −83.5° onto the traffic-derived road axis) is the shipped value. Route 68 stands at 136.0° as authored (checked, not changed — prep gives the evidence). Frame-local tables are otherwise the rotated arrangement's, anchor (−1723.91, 36.29, 65.91) unchanged. |
| Boot standing setups — `chkpt` flag + home mark; Clear Scene skips home | PASS | `ChkHomeEnsure` :20963 registers each fixture via `TmRegisterPlaced` then stamps `chkpt = true, home = <0/1>`. `TmClearSet` deletes only `placed[i].home < 0` entries. Scene save also skips them (they carry `chkpt`). |
| Materialize ≤ 300 m + keeper heal | PASS | `kChkHomeRange = 300.0f`; `ChkHomeTick` (2 s cadence, `kChkHomeTickMs`) calls `ChkHomeEnsure(i)` only when the officer is within range; Ensure purges stale records and re-places any missing prop from the template at its authored frame. Not gated on duty or on an operation being open. |
| Adoption within 60 m of home | PASS | `kChkAdoptRange = 60.0f`; `ChkAdoptLayout` (nearest home within range) compared against the selected layout in `ChkStart` :21113ff — adopting runs the operation on the standing setup (authored frame, `objCount` stays 0, home blip flashes) instead of deploying a temporary copy. |
| Home blips sprite 60 / colour 5 / short-range TRUE via `ChkMakeBlip` | PASS | `kChkBlipSprite = 60`, `kChkBlipColour = 5` :20760–20761; the single creation `ChkMakeBlip` :20925 sets sprite, colour, display, `SET_BLIP_AS_SHORT_RANGE(b, true)` and the "DUI Checkpoint" name. Home blips, the temporary live blip and the keeper's recreations all go through it. The keeper's heal branch re-asserts sprite/colour/flashes only — it has no range term and can never restore full-map. (Whole-tree note: the one remaining short-range FALSE in the file, :30177, is a pursuit-panel blip — a different subsystem, untouched by this claim.) |
| Detain/Release on D-pad LEFT via `StopPadJust` (LB stand-down); prompts name Left | PASS | `ChkTick` prompt block :21777ff — `"~INPUT_FRONTEND_LEFT~ Detain vehicle"` / `"~INPUT_FRONTEND_LEFT~ Release vehicle"`, both read through `StopPadJust(kCtrlLeft)`, whose LB term (:13494) stands plain Left (and Right) down while LB is held, so LB+Left remains the Pullover menu's opener over a detained stop. Prompts also stand down behind menu / CompuTeLink shell / placement / fleet test. |
| Loop — StopBegin + marker drive | PASS | `ChkDetainPress` :21490 — candidate revalidated through `ChkVehicleOk` (StopCandidate's driver terms + mission-entity, custody and frame-alignment terms), then a real `StopBegin(..., "checkpoint")`, the stop's marker fields set to the inspection point, `cpMode = kCpModeMarker`, `StopEnterParking(kParkMarker)` — i.e. the §22 drive, not a teleport or a park delegation. A refused StopBegin leaves the checkpoint idle. |
| Impairment pre-seed 15% day / 25% night (20:00–06:00) | PASS | `ChkImpairPct(hour) = (hour >= 20 \|\| hour < 6) ? 25 : 15` :20839. `ChkSeedImpairment` :21529 pre-empts the stop's lazy roll at the complying arrival (fast path in `ChkTick` the same frame as the arrival, supervision watch as fallback), writing the stop's own truth fields with the §18 BAC bands; kind split 70 alcohol-only / 20 drugs-only / 10 both. Seeded once (`seeded` latch + `impairRolled`). |
| Verdict off the stop's flags: BAC ≥ 8 or swab+ | PASS | `ChkVerdictDui` :21553 = `(breathDone && impairBac >= 8) \|\| (swabDone && impairDrugs)` — the stop's own test state, read once both tests are in (`ChkSupervise` gate); no checkpoint-private roll exists. |
| Clean → Release drive-away | PASS | Release context (at the point, away from the window context, never over a DUI verdict) → `StopEnd(kStopLetGo)` — §24's seated-driver release issues the DRIVE_WANDER drive-away after teardown. Counts as released in `ChkStopWatch` only when no DUI verdict stood. |
| DUI → Order Out → Custody + checkpoint calls §20 tow directly | PASS | On a DUI verdict the phase moves to 3 with the "order the driver out and arrest him; the car will be towed" feed; when the driver is custody-claimed **and** `StopDriverOut()` **and** no service is in flight, `ChkSupervise` calls `StopServiceRequest(1)` directly (the coupled §20 tow on the detained car), latched by `towAsked`. DUI counting requires the custody claim, so an officer's own Let Go override counts neither DUI nor released. |
| Flee → §15 roll → `PursuitStartFromStop` | PASS | No checkpoint flee wiring exists or is needed: the detained car is a formal stop sent by the §22 marker drive, so its arrival runs the §15 roll inside `StopArrived`, whose car-flee path ends through `StopEnd(kStopFled)` and calls `PursuitStartFromStop` on the captured handles. `ChkStopWatch` only classifies the ending (pursuit active, or driver out of the car en route) into `nFled`. |
| One close path `ChkClose` for every exit | PASS | `ChkClose` :21336 (stage-0 early return is the single release) is the funnel for: row press at stage 2, deploy abort (zero props streamed, both adopted and temporary branches), duty drop in `ChkSupervise`, and the scene-cleared reconcile. It ends a live detained stop through `StopEnd` first, removes the funnel zone, removes the temporary blip / stops the home flash, and deletes deployed props by handle through the registry (adopted operations delete nothing — fixtures are keeper-owned). |
| Stage-1 press no-op (spam fix) | PASS | `ChkPress` :21400 — stage 0 → `ChkStart`; **stage 1 → return (inert)**; stage 2 → `ChkClose`. Deployment is atomic under the latch; no press can re-anchor or re-run a deploy. The reconcile half of the spam defect is also fixed: `ChkSupervise` skips the cleared-scene reconcile for adopted operations outright (their `objCount` is 0 by design and would have read "scene cleared" on the first beat). |

**Section 4 verdict: PASS — no findings.**

---

## 5. Traffic Manager

Catalog: `src/tm_tables.h` (generated).

| Claim | Verdict | Evidence |
|---|---|---|
| Catalog 48 props; `prop_mp_cone_04` at index 47 | PASS | `kTmCatalogCount = 48`; `kTmCatalog[47] = {"MP Traffic Cone", 0x05985d75, Cones, 45}` (`prop_mp_cone_04`). Header documents the appends-only discipline (indices are load-bearing for DUI templates). Route 68's cone field references cat 47 throughout `dui_tables.h`. |
| Placement — ghost preview | PASS | `TmSpawnPreview` — real object, `SET_ENTITY_COLLISION(false)`, `SET_ENTITY_ALPHA(180)` ghost; confirm restores alpha (`RESET_ENTITY_ALPHA` / 255) and hardens the placed prop. |
| Repeat | PASS | `TmPlaceConfirm` :20116 — with Repeat on and room left, the session continues with a fresh preview inheriting the last confirmed position (seed-once is not re-run); off (or scene full) returns to the Scene page. Persisted in TmStore w0. |
| Ground Snap | PASS | `TmPlaceSeedZ` — snap on: `GET_GROUND_Z_FOR_3D_COORD` re-grounds the preview on seed and on every slide; off: the preview keeps its seeded height (the height nudge went with the camera decoupling). Persisted w1. |
| No-punch | PASS | `TmPlaceCapture` :19878 disables the full melee set (canonical 140/141/142 + legacy aliases) for the whole placement session, on the §25 discipline — an A press in placement cannot reach the game as a punch. |
| Camera decoupled to left stick | PASS | Seed-once at the open (`TmCamTarget` raycast, `TmPlaceStart`); after that the preview moves **only** on the left stick (merged MOVE/VEH_MOVE axes, camera-*rotation* used solely as the slide's direction reference). INPUT_LOOK_LR/UD (1/2) are deliberately **not** in the capture set; the Y re-aim behaviour was removed, not rebound; no right-stick height. LB/RB rotate in 5° steps. |
| Delete Last / Clear Scene / slots 1–4 journaled | PASS with finding F-01 | Slots: `kTmSceneSlots = 4`, each an A/B journal pair (`LXTM` header, seq + CRC32, write the non-newest file, load newest valid with fallback) — `TmSceneSave/Load/Discover`. Clear Scene: §4 above (skips homes). Delete Last: see F-01. |
| Cap 250 | PASS | `kTmMaxPlaced = 250` enforced at placement start, at register (`TmRegisterPlaced` no-ops full), at Close Road (+4 check), at checkpoint deploy, and in the scene file parser (`count > 250` rejected). |
| Obstacle braking — 175 ms corridor scan | PASS | `kTmScanMs = 175`; `TmTrafficTick` runs on that cadence: obstacle props ≤ 120 m (cap 128) × vehicles ≤ 140 m (cap 96 walked, ≤ 16 interventions/scan), forward-corridor test (half-width 1.15 m + prop radius, −0.75 m to awareness distance), driving-style 183 re-assert ≤ 1/s per vehicle, temp-action 1 (creep, 1200 ms) / 24 (900 ms) ≤ 1 per 650 ms. Ambient-traffic eligibility only (human NPC driver, not player's car, not mission, not fleeing/combat). |
| Speed zones — 5 m barriers / 2 m others | PASS | `TmZoneRadius` :19394 — family 2 (Barriers) → 5.0 m; every other obstacle family → 2.0 m; non-obstacles (radius 0) get no zone. Zones created at register, removed at delete, re-applied by the Zones toggle; target speed 0. |
| Close Road — 4 barricades ≤ 60 m node, own zones, reopen | PASS | `TmCloseRoadPress`/`TmCloseTick` :19532ff — nearest node with heading probed 25 m ahead, refused beyond 60 m or when no node answers; 4 Police Barricades at laterals −4.5/−1.5/+1.5/+4.5 across the road, each registered through `TmRegisterPlaced` (so each carries its own 5 m Barriers zone under the Zones toggle); second press reopens by deleting the tracked handles; a 500 ms reconcile forgets the closure if the line was removed by hand. Props are deliberately **not** owner-flagged (they save into scenes as the player's own). |
| Spike strip tyre-burst pass | PASS | `TmStripTick`, riding the 175 ms scan cadence as its own layer (not gated on the Braking toggle): strip footprint ±2.4 m along / ±1.2 m across / ±1.5 m vertical in the strip's own frame; vehicles at speed > 1.0 m/s get wheels 0/1/4/5 burst (`SET_VEHICLE_TYRE_BURST`, InstantBurst 1000.0), once per (vehicle, strip) pair via the 32-entry pair table; already-burst wheels are not re-burst. No eligibility filter by design (the officer can spike himself — documented behaviour). |
| Placement car-deletion census — NO vehicle-deleting call reachable from placement | **PASS (re-verified)** | Whole-file grep: `CLEAR_AREA*` — **zero occurrences in the file**. `DELETE_VEHICLE` sites: :8981, :9012, :9238, :9498, :9520, :9830 (garage/fleet vehicle management), :17106 (§20 insurance delete-in-place handover), :25972, :29449, :29489, :29722 (callout/service machines) — none in the placement graph. `SET_VEHICLE_AS_NO_LONGER_NEEDED` sites: stop teardown, service release, garage, callouts — none in placement. `DELETE_ENTITY` — zero occurrences. The placement graph (`TmPlaceStart → TmPlaceTick → TmSpawnPreview / TmPlaceConfirm / TmPlaceCancel / TmPlaceToMenu`, plus `TmPlaceCapture`) contains exactly one deletion: `DELETE_OBJECT` on the **preview object** in `TmPlaceCancel` — an object deletion of the editor's own ghost, not a vehicle. The README-level claim stands. |

**Finding F-01 — Logic (minor).** `TmDeleteLast` (:19485ff)
deletes `placed[placedCount − 1]` unconditionally: it does
not skip DUI home fixtures (`home >= 0`) and does not skip
owner-flagged props (`chkpt` / `callout` / `pursuit`) — unlike
its two siblings, `TmClearSet` (explicit home skip, §4) and
`TmSceneSave` (skips `callout || pursuit || chkpt`).
Scenario: at a checkpoint home with nothing else placed, the
placed set's tail *is* standing-setup fixtures; Delete Last
reports "removed … (N placed)" and deletes one — the keeper
silently re-places it on the next 2 s pass while the officer
is within 300 m, so the row appears to lie, and outside
materialization range the fixture stays missing until the
officer returns (self-healing, never corrupting — the keeper
owns the truth). At a live callout/pursuit/checkpoint the same
press can delete an owner-flagged prop whose owner will
reconcile a vanished handle. No crash, no leak; an ownership
inconsistency between the three set-mutating rows.

**Section 5 verdict: PASS with F-01 (Logic, minor).**

---

## 6. Radar / ALPR — optimization contract + draw accounting

| Claim | Verdict | Evidence |
|---|---|---|
| Polls timer-based, 250 ms | PASS | `kToolsPollMs = 250` :27806. `ToolsTick` runs `ToolsPoll` only when `now >= pollAt`, then re-arms +250 ms. ALPR's scan schedule rides the poll (2 s floor `kToolsAlprMinScanMs`, 10 m displacement earn, 15 s backstop `kToolsAlprBackstopMs`) — no regime enumerates faster than the old fixed cadence. |
| Zero scanning idle | PASS | The poll runs only while `radarOn \|\| alprOn`; with both off the tick's world-entity cost is the bounded housekeeping below and `ctxLive` is forced false. `ToolsPoll` itself exits at `ToolsContext` (off duty / not in a DLS-fleet police vehicle / suspended) before any enumeration. |
| Per-frame work = housekeeping + draws from poll-cached state only | PASS | `ToolsTick` :28560 per frame: `GET_GAME_TIMER` ×1, capture prune (≤ 4 existence checks), flag-claim check, alert expiry (≤ 1 existence check), the 1 s Radius ring timer — then draws. `ToolsDrawRadarReadout` reads only `g_tools` cache fields + store settings (no entity native at all). `ToolsDrawAlpr` calls `ToolsTxdReady()` (1 native) and otherwise renders stored ticker/alert strings. The CR-03 S-2 rule still holds: the flagged model is cached at capture time; no draw calls a native on a retained handle. |
| Speed Radar capture — fastest uncaptured speeder | PASS | `ToolsRadarSweep` (on the poll) tracks two winners in one walk: fastest overall (the readout target) and fastest `disp > threshold && !ToolsCapturedLive(v)` (the capture candidate). A captured car cannot re-capture inside its own window; a second speeder captures while the first stands. |
| 60 s blip; 4-entry capture table, oldest evicted; flag mirror to newest | PASS | `ToolsCaptureAdd` :28032 — `until = now + 60000`, own red blip per capture; at capacity the smallest `at` is evicted (its blip removed first). `ToolsFlagMirrorNewest` re-points `flagVeh/flagBlip/flagModel/flagUntil` at the newest live capture after every add/prune/clear; `ToolsFlaggedVehicle` (the pullover preference) reads the mirror and is unchanged for its consumer. |
| Capture card composition — CHAR_CALL911, threshold / captured / model / colour lines | PASS | `ToolsPostCaptureCard` :28139ff — `END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT("CHAR_CALL911", "CHAR_CALL911", …, "Speed Radar", "")` when the messagetext native probes in, plain-ticker fallback with a "Speed Radar" head otherwise. Body: `Speed Threshold: {n} {unit}` · `Captured Speed: ~r~{n} {unit}~s~` (value red) · `Model: {VehicleModelName}` (game name → fleet table → "unlisted", never null) · `Color: {name}` **only** when `ToolsColourName` resolves the paint id (27-id MG table; unlisted → line omitted, no guessed colour). One post per capture, at the capture event, with the strong beep. |
| Shared Radius row — 10–100 m step 5, LXP9 word 5, legacy 0 → 70; ALPR envelope = radius | PASS | Tools row 4; adjust clamps (no wrap) 10..100 in 5 m steps and arms the 1 s feedback ring only on an actual change. `ToolsSanitizeRadius`: ≤ 0 → 70, clamp 10..100, 5-step grid; pack/unpack put it in LXP9 word 5 (`ToolsStoreSelfTest` asserts the legacy migration leaves the other words untouched). Both consumers read the one value at their poll points: sweep range `rangeM = radarRadius` in `ToolsRadarSweep`, read envelope `rangeM = radarRadius` in `ToolsAlprScan`. No per-frame reads. |
| Emergency exclusion via `VehicleModelKey` at sweep + ALPR quadrant + read/alert | PASS | `ToolsEmergencyVehicle` :28108 = `VehicleModelKey(model) != nullptr` (the emergency-fleet table — deliberately **not** the pullover's siren-state test, per the 2026-10-19 station report). Three application points, all present: (1) `ToolsRadarSweep` walk — skipped before seat/speed work, so never target, never capture, never in the table; (2) `ToolsAlprScan` quadrant walk — skipped before position work, so it cannot even hold a quadrant slot against a civilian behind it; (3) the per-winner read loop re-checks before the plate read — the alert-path guard for records rolled before the fix. Pre-existing plate records are not edited; suppression lives at the only paths that could surface them as a read/HIT. |
| ALPR — 4 quadrants; BejoIjo roll 20%, weights 25/25/15/10/25 | PASS | `ToolsAlprScan` keeps the nearest vehicle per quadrant (`ToolsQuadrantOf`, FL/FR/RL/RR) and reads at most one per quadrant per scan. `ToolsAlprRollFresh` :27590ff — deterministic xorshift32 stream off the plate hash (stable across sessions): hit gate `% 100 >= 20` → clear (20% hit); category `% 100`: < 25 registration, < 50 insurance (25), < 65 stolen (15), < 75 owner wanted (10), else owner licence (25); paperwork subtypes none 30 / expired 70, licence none 20 / expired 50 / suspended 30 — with flag 10 (revoked) reachable only from a recorded truth, as shipped. The roll **writes the record** (paperwork/stolen booleans, durable person for owner flags), so ALPR, §19 and the computer share one truth. Standing-truth derivation (`ToolsAlprFlagFromTruth`) keeps priority stolen > registration > insurance > owner. |
| Dedupe 60 s in the plate store | PASS | `kToolsAlprDedupeMs = 60000`; the stamp lives in the record itself (`VehRec.alprReadAt`), checked by `ToolsPlateRecentlyRead` before any re-read/re-roll. A record the ALPR never read (stamp 0) never dedupes. |
| Readout bottom-centre, y 0.943, red over threshold | PASS | `ToolsDrawRadarReadout` :28440 — one `DrawTextC` at (0.5, 0.943), scale 0.45; colour (255, 70, 70) while the cached live target is over threshold, (235, 240, 245) otherwise; no target reads 0 (the sweep zeroes the cache — the standing line is the radar-live affordance). |
| HIT reason at 0.30 | PASS | `ToolsDrawAlpr` alert card: the flag-reason line draws at scale **0.30** (raised from 0.24 on the 2026-10-19 photo order; title/plate lines, box and draw count unchanged). |
| W-01 counters still printed | PASS | The stations.txt tools line (:4265ff) still prints, in order: reads, hits, overspeeds, sweeps, `enum calls`, `maxraw`, `maxbuf0`, `over`, `canary` — all fed by `ToolsEnumerate`'s CR-03 instrumentation (raw return and buf[0] recorded **before** the defensive clamp; canary slot [257] armed with `0x4C585043` before every call). The draws=OFF test stamp prints alongside when the test switch is set (it is `false` in this build). |
| **Draw accounting vs CR3 census post-replace numbers (radar 8; combined worst 143; cruise 45)** | **PASS — no surface grew** | Recounted from source with the census method (one `DrawText`/`DrawTextC` = 8 HUD natives; rect/sprite = 1): **Radar readout = 8** (one DrawTextC; no GRAPHICS, no TXD check) ✓. **ALPR = 1 idle** (TXD check only); alert card 26 (panel 1 + accent 1 + 3 texts × 8) + TXD 1; ticker 18/card (bg rect 1 + plate 8 + quadrant 8 + chip rect 1) × 6 max = 108 → **max 135** ✓. **Combined worst 8 + 135 = 143** ✓. **Cruise (both on, 2 reads, no alert/flag) 8 + (1 + 36) = 45** ✓. Every other per-frame surface reachable while driving was recounted: pursuit panel 19 (panel 1 + accent 1 + 2 texts × 8 + TXD 1 — the 2026-10-20 shrink changed geometry only, count unchanged as its comment claims); callout objective panel 27 (3 texts — same count as the census); stop marker 2; Mark-Position markers +2; custody route markers 3 (the one surface that can coexist with Tools — true arithmetic worst is now 143 + 3 = **146**, down from the census era's 208); duty-point marker 1; context prompts 3 each. Two deltas, both **shrinkage**: the census's callout-offer help prompt (3/frame) no longer exists — the offer is a one-shot feed post (`CalloutStageOffer`), no per-frame DISPLAY_HELP draw remains in the offer path; and the Radius feedback ring adds 1 DRAW_MARKER/frame but only inside its 1 s window, drawn ahead of the suspend gates from the Tools page (menu open = Tools draws suspended), so it never stacks onto the cruise/worst figures. |

**Section 6 verdict: PASS — no findings.**

---

## Findings summary

| ID | Grade | Section | Finding |
|---|---|---|---|
| F-01 | Logic (minor) | 5 — TM | `TmDeleteLast` deletes the placed set's tail entry unconditionally, without the home-fixture skip `TmClearSet` has or the owner-flag skip `TmSceneSave` has. It can delete a DUI standing-setup fixture (keeper heals it in range; the row's feed line is then wrong) or an owner-flagged callout/pursuit/checkpoint prop. Self-healing, no crash/leak. Evidence: `TmDeleteLast` vs `TmClearSet` / `TmSceneSave`, §5 table. |
| F-02 | Logic (minor) | 2 — STP | §18 cycling Question → Destination re-rolls per press (`StopAskQuestion` q == 1), so one driver can give different destinations across presses and disagree with his hash-stable §26 Headed answer. Conforms to §18's own spec text (RNG flavor pick); inconsistent only across the two question surfaces. Flavor only — no state or record affected. |

No Crash findings. No Leak findings. No Cosmetic findings
graded (the one cosmetic-grade observation — the shared
ask-feed ring being cleared by a formal `StopEnd` while a
contact conversation is queued — is recorded as a NOTE in §2,
not a finding).

## Per-section verdicts

1. **Pullover (§§1–16, §22): PASS.** §14 no-grace doctrine
   verified by whole-file write census; StopEnd funnel
   complete (11 call sites, no bypass).
2. **STP + Traffic Policer (§§18–19, §26, §27, §18.7): PASS**
   with F-02 (Logic, minor, §18 flavor surface only). All
   seven §26 derivations are roll-free and truth-read.
3. **§29 doctrine + §20 decoupling: PASS.** Exclusion list
   intact in both candidate paths and every owned-predicate;
   the cancelled widening left no residue.
4. **DUI Checkpoint: PASS.** Tables, rotation, homes,
   adoption, blips, loop, verdict, tow, close funnel and the
   stage-1 spam latch all match spec.
5. **Traffic Manager: PASS** with F-01 (Logic, minor,
   Delete Last ownership). Placement car-deletion census
   re-verified: no vehicle-deleting call is reachable from
   placement.
6. **Radar / ALPR: PASS.** Poll contract holds; draw
   accounting reproduces the post-replace census exactly
   (8 / 143 / 45); no per-frame surface grew — two shrank.
