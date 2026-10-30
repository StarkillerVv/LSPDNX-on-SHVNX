# Tier 3/4 Callout Ownership — Desk Audit (2026-10-30)

**Scope (authorized, read-only):** Tier 3 candidate `47f55301` vs predecessor `e1fa2c6a` (Transport); Tier 4 Build 1 candidate `d80db97f` vs predecessor `47f55301`. Builder claims: `docs/TIER3-CALLOUTS-REPORT.md`, `docs/TIER4-CHOREOGRAPHY-REPORT.md`; design authority `docs/CHOREOGRAPHY-PREP.md` (D1–D8; D6 slicing = Director + Hostage Situation + Drug Transaction pilots only).

**Method:** whole-tree diffs of the snapshot ZIPs (`lspdnx-src-e1fa2c6a.zip`, `lspdnx-src-47f55301.zip`, `lspdnx-src-d80db97f.zip`, extracted to scratch); every citation below is quoted from the named snapshot's source. The live tree was used only where byte-identity was proven (`d8` `callouts.cpp`/`callouts.h` are byte-identical to the live tree; all other audited files differ in the live tree and were **not** used). This is a desk audit: it is design-coverage and code-trace evidence only. **No hardware evidence exists for anything in this report**; hardware-reserved rows are listed in §9.

**Snapshot labels:** `e1` = e1fa2c6a, `47` = 47f55301, `d8` = d80db97f.

---

## 0. Headlines

**Blocking findings (StarkillerVv's classification) — all three checked, none found:**

- **(a) Reachable K9 Search soft-lock — NOT FOUND.** The K9 wait is bounded twice, traced state-by-state in §5.1: the action gate carries its own 120 s fallback anchored at accept, and the generic 12-minute scene deadline is re-evaluated on every 500 ms tick *in the exact waiting state* (scene stage 0).
- **(b) Custody ownership violation — NOT FOUND.** No sixth claim path, no Director claim path, no scene-end double-ownership. Claim-site census is unchanged (§3.1); the Director's custody read requires `base == kCustArrested` exactly as the G-13 gates do (§4.2).
- **(c) Director state leak across callouts — NOT FOUND.** Director state lives entirely inside `CalloutScene`; `CalloutEndScene` resets the whole struct and `CalloutAccept` resets it again and assigns `sheetIdx` unconditionally (§4.4).

**One FAIL (headline, not blocking-class):**

- **F-1 (FAIL) — The pilot sheets violate the beat-sheet format's own mandatory per-beat timeout ceiling, and the shipped sheet self-test must therefore fail on its own data.** Three beats (9 rows) carry timeouts of 80,000 / 90,000 / 105,000 ms against the format's asserted range [1000, 60000] (`d8` `callouts.h:139`, `callouts.cpp:5955–5956`). The Tier 4 build report's §3/§6 claim that "every timeout in [1000, 60000] … asserted by the self-test" is false against the shipped tables. The Director itself enforces whatever timeout a beat carries, so scenes still cannot hang on these beats (§5.2) — the failure is the format gate + the self-test's verdict at first boot, not a soft-lock.

**Verdicts (detail in §§2–7):**

| Axis | Verdict |
|---|---|
| Tier 3 ownership | **PASS** |
| Tier 3 custody / cleanup | **PASS** |
| Tier 4 Director / choreography | **FAIL** (F-1; Director mechanics themselves pass) |
| Tier 4 custody / cleanup | **PASS** (minor findings F-3, F-4) |
| Regression surface | **PASS** (minor finding F-2) |
| Self-test coverage | **FAIL** (F-1's test/data contradiction; Tier 3 side pass-grade, §7) |

---

## 1. Diffs first — claimed changed-file sets

Whole-tree diffs over all 62 files in each snapshot pair:

| Step | Claimed set | Observed diff set | Match |
|---|---|---|---|
| `e1` → `47` | core.h, callouts.cpp, backup_pursuit.cpp/.h, selftest.h/.cpp | exactly those 6 | ✓ |
| `47` → `d8` | callouts.h, callouts.cpp, core.h, selftest.h, selftest.cpp | exactly those 5 | ✓ |

Nothing outside the claimed sets moved in either step. `custody.cpp`/`custody.h` are byte-identical across all three snapshots (SHA-256 prefix `a2d67122ea15`, 188,122 B) — every custody behaviour cited below is the frozen lineage's, untouched by both candidates.

Hunk shape, `e1` → `47`: `backup_pursuit.cpp` has exactly **2 hunks** (the Tier 3 seam at +2832, the package assertions inside `BackupMatrixSelfTest` at +4628); `core.h` has exactly **2 hunks** (a table-header comment and the 9 descriptor rows). `47` → `d8` `callouts.cpp` has 24 hunks, each accounted for in §6.2.

---

## 2. Tier 3 — ownership — **PASS**

### 2.1 Registry discipline

All nine Tier 3 scenes are planned through the shipped planner/executor: planners call `CalloutPlanPed` / `CalloutPlanVeh` / `CalloutPlanSeat`, and the executor registers every created ped/vehicle into `CalloutScene::peds[4]` / `vehs[2]` via `CalloutRegPed` / `CalloutRegVeh` (`47` callouts.cpp:200–214) at creation. No Tier 3 code holds a scene actor outside the registry. Cast sizes respect the prep D2 cap (max 3 peds + 1 veh in any of the nine; e.g. Officer Shootout = 2 Robber peds + 1 veh, `47` callouts.cpp:1771–1786; traffic-stop family = veh + seated driver + Second + patrol veh, :2160–2175 — 2 peds, 2 vehs, inside the cap).

Spot-verified planners against the report's table:

- A6 v18–21 share the v8 supervisor-stop tableau via a widened branch condition with the body unchanged for v8 (`47` callouts.cpp:2151–2176); v19 alone adds the persona fx on the seat step (:2164–2166).
- A6 v22 K9: veh + Subject standing (`47` callouts.cpp:2118–2120).
- A1 v7 Prison Transport: `pbus` 0x885F3671 + seated Driver + Second (guard) + Subject prisoner with hands-up fx (`47` callouts.cpp:1613–1624). It does **not** start the custody transport machine — no custody file changed and no transport entry point is called; the disclosed approximation is accurate.
- A5 v5 Ambulance Escort: ambulance 0x45D56ADA, paramedic 0xB353629E as seated Driver + standing Worker (`47` callouts.cpp:2029–2034).
- A3 v3 Injured Cop: Subject with health fx 30 + Second partner + Stanier 0x79FBB0C5 (`47` callouts.cpp:1816–1825).
- A2 v8 Officer Shootout: two Robber-role peds, carbine 0x83BF0278 + armour 50 fx each, one civ veh (`47` callouts.cpp:1771–1786); engage combats every existing Robber and carries the G-11 missing-subject stage-1 fallback (`47` callouts.cpp:4053–4073).

### 2.2 System-owned binding (ped menu)

Scene actors bind read-only exactly like every other system-owned ped, through the **unchanged shipped predicates**: `CalloutPedOwned` scans the scene registry (`47` callouts.cpp:233–238); `ped_menus.cpp:264` excludes them from contact candidacy, `ped_menus.cpp:278` names "Callout" as owner, and the Custody subpage refuses with "Custody - Callout owns this ped" (`47` ped_menus.cpp:1066–1077). Neither candidate touched `ped_menus.cpp` (not in either diff set), so Tier 3/4 actors inherit the binding by construction — they are registry peds, and the predicate is registry-based, not descriptor-based.

### 2.3 Persona-owner revalidation (Gate C pattern)

Tier 3 adds exactly one persona-writing path: the v19 warrant guarantee. It is the shipped guarantee **widened by one variant number** (variant list `0 || 7 || 16 || 19`, `47` callouts.cpp:4401–4404) with the Gate C owner validation intact in the same block: the persona slot from `s.f[0]` is written only if `ps.used && ps.ready && ps.ped == owner`, where `owner` is re-derived from the scene's stored role handles (Subject first, then Driver) (`47` callouts.cpp:4418–4432). No Tier 3 path holds a raw persona slot across beats without that revalidation; the only other persona touch in the audited code is the shipped threat sweep's fled-subject write, which goes through `PersonaEnsureSlot(p)` at the moment of use (`47` callouts.cpp:4008) — the Gate A ensure-at-use shape.

### 2.4 Recycled handles / existence checks

Scene ticks never dereference a registry handle blind: the threat sweep skips `!p || !DOES_ENTITY_EXIST(p)` (`47` callouts.cpp:3960–3961), the A2 v8 engage re-checks existence per Robber (:4061–4062), and `CalloutEndScene` re-checks existence before every release branch (:831, :848). The Tier 3 arrival note reads only Backup registry slots through `BackupTier3Arrived()` (§2.5), which re-validates `used` + type + anchor per call.

### 2.5 The BackupTier3 seam

- **Anchoring — proven.** `BackupTier3Dispatch` requests each package unit through `BackupRequestUnitAt(type, code, ax, ay, az, ah)` (`47` backup_pursuit.cpp:2882–2884), which is the anchored variant of the shared impl: "a plain registry unit whose anchor is an explicit scene point, not the officer" (:985–993). Package composition from the pure table (`47` backup_pursuit.cpp:2847–2858) matches the build report's per-callout table exactly: counts {1,1,2,2,1,1,1,2,2} for 83–91; 86 = StatePatrol C3 + LocalPatrol C2; 87 = K9 C3 ×1; 91 = SWAT C3 + LocalPatrol C3. The seam replaces the generic mapping **only** for tier field 4, branched on `d.tier == 4` in `CalloutFinishAccept` (`47` callouts.cpp:2520–2527); `s.f[4]` records the actual sent count.
- **Arrival semantics.** `BackupTier3Arrived()` (`47` backup_pursuit.cpp:2902–2913): a recorded slot counts only if the unit is still `used`, its type still equals the type recorded at dispatch, its anchor still equals the recorded scene anchor, and its state is `kBkOnScene` or `kBkAirborne`. A slot recycled by a later unrelated dispatch stops counting (type/anchor mismatch) — the seam cannot be fooled by slot reuse. Arrival is evaluated live at each read (not latched), so a unit that arrives and is then dismissed stops satisfying the gates — the gates' own fallbacks (§5.1) cover that.
- **What gates on arrival:** the K9 Search verb (action handler, §5.1), the desc-86 observe dwell (tick, §5.1), and the one-shot "Dispatch: backup unit on scene" note (`47` callouts.cpp:4383–4387, latched by `s.f[5]`). Nothing else in Tier 3 waits on arrival.

---

## 3. Tier 3 — custody / cleanup — **PASS**

### 3.1 No new claim path

Claim-site census over the whole `47` tree (identical in `d8`): `CustodyClaim` is *called* at exactly the five shipped sites — Detain (custody.cpp:1043), Arrest (custody.cpp:1143), Tackle (custody.cpp:3653), `CalloutArrestPed` (callouts.cpp:1038), `PursuitClaimSuspect` (backup_pursuit.cpp:5604) — plus its definition (custody.cpp:573). Tier 3 added no call site and no custody code. Tier 3 scene actors enter custody only through `CalloutArrestPed`, whose G-13 shape is byte-identical to the frozen lineage: existing entry → `CustodyUpgradeArrest`, success only on `kCustArrestUpgraded`/`kCustArrestAlready`; no entry → `CustodyClaim(ped, kCustArrested)` (`47` callouts.cpp:1027–1051). The threat sweep's G-13 sibling gate is likewise intact: custody resolves a threat only when an entry with `base == kCustArrested` exists (`47` callouts.cpp:3986–3997), and the sweep never upgrades anyone itself.

The two non-menu claim routes were checked against scene actors specifically:

- **STP Detain/Arrest verbs** reach a subject only through `CustodySubjectPed`, which explicitly skips a read-only owned contact: "a read-only owned subject is skipped here so a claim can never steal him from his owning system" (`47` custody.cpp:698–704).
- **Tackle** (`47` custody.cpp:759–786) has no `CalloutPedOwned` exclusion — but its context requires the target to be *fleeing* (`IS_PED_FLEEING`, or speed > 2.5 m/s as the fallback) inside 2 m of a sprinting officer. That is a pre-existing shipped surface, byte-identical in `e1`; the findings register (§8) grades its Tier 4 exposure. A tackle claim is in any case one of the five sanctioned sites, and every downstream gate reads its `kCustArrested` base correctly.

### 3.2 Scene end — no double ownership

`CalloutEndScene` (`47` callouts.cpp:724–905) is the single funnel for every Tier 3 exit (completion, deadline outcome 5, abandon outcome 4, officer-down outcome 6, build failure outcome 8). For scene peds: "custody keeps its own (a claimed prisoner is the Custody subsystem's now)" — `if (CustodyHasEntry(p)) continue;` (:832) before any release; the dead are marked no-longer-needed, the living get blocking off + `CLEAR_PED_TASKS` + no-longer-needed (:834–841). Scene vehicles carrying a custody prisoner in seats 1–2 are likewise skipped (:849–854). EmsNoteCasualties runs **before** release (:781), props are deleted through the TM placed set (:793–801), the in-flight tow pre-release (G-11 D4) precedes `CalloutCancelBuild()` (:745–769), the blip is buried via `g_co.buryBlip` + `StopRemoveBlip` (:872–876) — the shipped one-owner blip discipline (create at the accept finisher `CalloutMakeBlip`, `47` callouts.cpp:2508; keep/re-assert at the head of every scene tick, :4304) — and the function ends with the full struct reset `s = CalloutScene{}` (:901). Tier 3 scenes compose with every element of this funnel unchanged; both candidates' diffs leave the funnel's Tier 1/2 behaviour untouched (§6).

### 3.3 Injured Cop / EMS composition

`BackupTier3Dispatch` starts the EMS incident for desc 90 only, once, at accept (`47` backup_pursuit.cpp:2893–2898). Double-registration is impossible by the shipped substrate: `EmsStartAt` returns false immediately if an incident is already active (`47` backup_pursuit.cpp:3477), so the scene's second route (Log & Clear, `47` callouts.cpp:3313–3320) truthfully reports "Scene logged with dispatch." instead of starting a second incident. The injured officer is a valid patient for that incident: the patient scan merges the live scene's peds into its candidate set (`47` backup_pursuit.cpp:3283–3285), and the exclusion filter `EmsIsCrewOrOwned` removes only Backup crews, the partner, and custody prisoners (:3228–3239) — the hurt Subject (health 30) classifies as treatable, the unhurt Second does not. The G-10 coroner-body exclusion rides the same shared filter (:3291–3298). The incident's own bounds are inherited from the G-04 lineage (phase-0 180 s, work-phase timeout, phase-3 300 s — `47` backup_pursuit.cpp:4055, :4117, :4142); see §5.3.

### 3.4 Build-substrate composition (G-11)

The nine descriptors' planner branches emit only ordinary ped/veh/seat steps plus fx, so the G-11 machinery covers them unchanged: per-step 2,000 ms model deadline + 20,000 ms overall (`47` callouts.cpp:188–189), the total-failure gate (`buildCount > 0 && !anyCreated` → "Dispatch: unable to raise that call." + `CalloutEndScene(8, false)`, :1546–1556), the hazards `h &&` guard in `CalloutBuildApplyFx` (:1349), and the driverless-tow abort path (:1398–1427) — none of the nine uses tow steps, and none modifies the executor (its hunks are not in the `47` diff outside the planner/action/tick additions).

---

## 4. Tier 4 — Director / choreography — **FAIL** (F-1); custody / cleanup — **PASS**

### 4.1 Director mechanics vs the prep — verified conformant

- **Stage band.** `kChoreoStageBase = 30` (`d8` callouts.cpp:2952); sheet scenes enter stage 30 on arrival (:5271–5277) and the band fork sits ahead of the chase fork (:5215–5236 vs :5241). **No collision:** in the `47` snapshot every stage assignment in the callout machine is ≤ 9 or in {20, 21, 22}; nothing shipped reads 30–39. Tier 3 added no stage values either (its gates ride stages 0/1/9 and the action handler).
- **Cadence + issuance.** The Director rides `CalloutSceneTick500`; `ChoreoEnterBeat` issues a run's rows **once** at entry (`d8` callouts.cpp:4852–4934) — no per-tick re-issue.
- **Interruption before advance — verified in code.** `CalloutChoreoTick500` runs, in order: sync-death fallback (:5044–5054), the per-actor interruption loop (handle invalid → principal `EndScene(0,false)` :5063–5066 / supporting slot retired :5068; principal dead → the beat's `onAbort` :5072–5082; principal > 300 m → `EndScene(2,true)` :5089–5093; health below the beat-entry snapshot or melee with the officer → degrade :5098–5111), the struck-slot-needed check (:5115–5137), **then** advance (:5139–5149), **then** the beat clock (:5151–5180). The prep's mandatory ordering holds.
- **Sync family gating.** Probes exist only for the six registered commands (create/task/running/phase/looped/detach, `d8` callouts.cpp:550–555); a sync beat with missing probes, a cold dictionary, or creation ≤ 0 re-enters as its twin in the same tick (:4916–4927). The designed-out pair and the two absent later-gen names occur **nowhere** in the `d8` source — the grep for `SYNCHRONIZED_SCENE_ABSOLUTE`, `CREATE_SYNCHRONIZED_SCENE_WITH_ORIENTATION`, `PLAY_SYNCHRONIZED_PED_ANIM` over `src/` returns zero hits, not even a probe.
- **Twins discipline.** Hostage beats 0 and 3 (the only sync beats) each carry a full twin run (`d8` callouts.cpp:204–213, :239–244); the self-test asserts sync rows appear only in primary runs with a twin present (:5970–5972, :6018–6027) and asserts the D7 outcome (exactly one sync sheet, :6033–6036). Drug Transaction's table contains **no sync row** — its exchange beats are the promoted `mp_common` anims (:275–288).
- **D7 census — spot-verified against the game tree.** `Prologue1.sc` (build 2699 script source) tasks Brad (`idle_loop_brad`) and the female hostage (`idle_loop_femalehostage`) into the **same** created scene and loops it (Prologue1.sc:6040–6046, `SET_SYNCHRONIZED_SCENE_LOOPED(..., TRUE)`), and the `main_brad` / `main_femalehostage` pair is tasked into one scene at Prologue1.sc:5650/:5657. The Hostage grade-2 claim is real. For Drug, the game's exchange pair `givetake2_a`/`givetake2_b` appears as paired `TASK_PLAY_ANIM` in `re_gangfight.sc:1368` ff. — and notably the sync-scene usages in that ambient script are commented out — consistent with the EMPTY census and the grade-1-only ship.
- **Role-casting deviation (disclosed) — consequences verified sound.** Taker = Subject (slot 0), hostage = Worker, accomplice = Robber (`d8` callouts.cpp:304). The threat sweep counts Robber always, and Subject/Second only for A2 (`47` callouts.cpp:3962–3965, unchanged in `d8`): the Worker hostage is never counted a threat, the taker and accomplice are. `CalloutSubjectPed` therefore resolves the taker, and the band's Arrest door (§4.2) targets him. With the prep's literal casting the verb would have targeted the accomplice — the deviation is the correct call, as the build report states.
- **Blend deviation (disclosed) — smaller than reported (F-5, observation).** The Director passes blend deltas 8.0f / −8.0f to `TASK_SYNCHRONIZED_SCENE` (`d8` callouts.cpp:4904–4907). From the game source: `NORMAL_BLEND_OUT` **is** −8.0 (commands_entity.sch:692: "−1.0 / NORMAL_BLEND_OUT → −1.0 / −8.0") — the shipped blend-out *matches* the story pair exactly; the story pair's blend-in is `INSTANT_BLEND_IN = 1000.0` (commands_task.sch:1110), so the only real delta is blend-in: 8.0 (0.125 s) instead of instant. The build report's §5 claim that "the story scripts' script calls pass −1.0 / 1.0 for this command" is not supported by the source. Behaviour consequence: a 125 ms blend into the hold instead of a snap — cosmetic; the hardware probe row (§9) still settles the interlock visually.

### 4.2 Custody discipline and ReleaseSlot timing (both sheets quoted)

**The Director contains no custody-claim path.** Its only custody interaction is a read: `ChoreoCustodyClaimed` returns true only for an entry with `state != kCustFree && ped == p && base == kCustArrested` (`d8` callouts.cpp:4936–4943) — the G-13 predicate, read-only. `kBeatReleaseSlot` does not claim anyone; it sets a bit: `s.choreoReleased |= (1u << r.slot)` (:4832–4835). Custody entry for a sheet actor is possible only through the Callout page's Arrest verb (`CalloutArrestPed`, §3.1), and the band's action builder offers that verb only through the resolution door:

> `d8` callouts.cpp:2984–2994 — "once the principal is RELEASED (a ReleaseSlot beat ran) the officer may claim him, and on the sheet's FINAL beat the Arrest / Let Go rows are the sheet's designed ending": `door = ChoreoSlotReleased(s, kSlotPrincipal) || beatIdx + 1 >= beatCount`; only then are `Arrest` / `Let Go` added; all other band beats return **no verbs at all**.

**Hostage Situation — beat sequence** (`d8` callouts.cpp:191–254; timeouts in ms):

| Beat | Issuance (primary / twin) | Advance | Timeout → answer |
|---|---|---|---|
| 0 | sync tableau: taker+hostage in `missprologueig_1` loops; accomplice stand-still / twin: taker aims at hostage, hostage hands-up | Phase ≥ 0.05 / twin Time 3000 | 6000 → Skip |
| 1 | taker aim-at-player; hostage anim loop | DistLt 12 m (officer↔taker) | **80000 → Degrade** |
| 2 | taker face-player | DistLt 6 m | 30000 → Skip |
| 3 | sync release `main_*` / twin: taker hands-up, hostage go-to-officer | Phase ≥ 0.98 / twin Time 3000 | 8000 → Skip |
| 4 | **ReleaseSlot on slot 1 (hostage) — first row of the beat**; taker hands-up 60000 | Event: custody claim on slot 0 | **105000 → Degrade** |

ReleaseSlot timing, Hostage: the release is on the **hostage (slot 1)**, sits in the **final beat**, and is issued at that beat's entry, in the same issuance pass as the taker's hands-up. The hostage has **no subsequent beats** — no row after beat 4 tasks slot 1, so nothing assumes Director ownership of her after the release; `ChoreoDegrade` also skips released slots when clearing tasks (:4669–4672), so the completion hand-off never re-tasks or clears her. The principal (slot 0) is never ReleaseSlot-released in this sheet; the Arrest door opens for him via the final-beat rule in the same beat the hostage is released. Custody therefore cannot be granted before beat 4 through any sheet mechanism: earlier beats expose no verbs (§4.2 door), the ped-menu custody entry is inert for owned peds (§2.2), `CustodySubjectPed` skips owned contacts (§3.1), and the Director itself never claims. After the claim, the final beat's advance fires on the custody event and the sheet completes into a silent degrade (:5140–5147) — A2 stage 1 — where the shipped threat sweep owns the ending (arrested taker resolves; the Robber accomplice must also be resolved, by design).

**Drug Transaction — beat sequence** (`d8` callouts.cpp:265–297):

| Beat | Issuance | Advance | Timeout → answer |
|---|---|---|---|
| 0 | both stand-still | DistLt 15 m (officer↔dealer) | 60000 → Skip |
| 1 | paired anims `givetake2_a`/`_b` | Time 4000 | 10000 → Skip |
| 2 | paired anims again | DistLt 5 m | 45000 → Skip |
| 3 | both hands-up 60000 | Event: custody claim on slot 0 (dealer) | **90000 → Degrade** |

ReleaseSlot timing, Drug: **the sheet contains no ReleaseSlot row at all.** Neither actor is ever Director-released; the Arrest door opens only via the final-beat rule at beat 3, and the claim the beat waits on is the ordinary Arrest verb on the dealer. No earlier beat exposes a verb, so custody cannot precede beat 3. After the claim, completion degrades silently to the A6 machine at stage 0; the buyer (slot 1) is freed to the archetype by the degrade's task clear (he was never claimed and never released — the degrade *is* his release). Termination after the claim is then player-driven (the A6 default rows — Question / Check ID / Let Go) or by the 12-minute deadline (§5.2) — see F-6.

### 4.3 Findings on this axis

- **F-1 (FAIL) — sheet data violates the format's mandatory timeout ceiling; the sheet self-test must fail.** Format contract: "timeoutMs — MANDATORY, in [1000, 60000] (prep 3.5)" (`d8` callouts.h:139); the test enforces it row by row: `if (r.timeoutMs < 1000 || r.timeoutMs > 60000) ok = false;` (`d8` callouts.cpp:5955–5956). Violating rows: Hostage beat 1 (3 rows, 80000), Hostage beat 4 (3 rows, 105000), Drug beat 3 (3 rows, 90000). The timeout *sum* cap does hold (Hostage 6000+80000+30000+8000+105000 = 229,000 ≤ 240,000; Drug 205,000), and the machine test even hard-codes beat 1's 80 s (`d8` callouts.cpp:6094: `t + 80000 + 500`) — the data and the machine test agree with each other and jointly contradict the format test. Consequence: at first boot, `CalloutChoreoSelfTest` returns false (wired as a Check2, §7), and the PHASE9 choreo line reports the sheet test as FAIL. Gameplay is not soft-locked by this (§5.2), but the build report's sizing claims (§3 "every timeout in [1000, 60000]", §6 likewise) are disproven by the shipped tables.
- **F-3 (minor) — generic `CalloutEndScene` exits from the band never detach a live synchronized scene.** `ChoreoStopSync` is called by the degrade path, the abort path, and the Director's own principal-gone/fled exits — but `CalloutEndScene` itself (`d8` callouts.cpp:905 ff.) contains no sync handling, so a scene ended from the band by the generic bounds (deadline outcome 5, abandon outcome 4, officer-down outcome 6, off-duty teardown) with a sync beat live (Hostage beats 0/3) zeroes `syncScene` in the struct reset without `DETACH_SYNCHRONIZED_SCENE`. LSPDNX-side state does not leak (§4.4); the actors' tasks are cleared by the funnel's ped loop, which is expected to end their sync participation — but the engine-side scene object's cleanup on this path is not provable from source. Hardware-reserved (§9).
- **F-4 (minor) — completion/degrade clears tasks on a just-claimed principal.** `ChoreoDegrade` clears tasks on every non-released slot (:4669–4672), including the principal in the same tick-chain after the Arrest verb claimed him (the claim's advance fires → degrade). The custody *entry* is untouched (registry state, not task state) and `CalloutEndScene` will skip him (§3.2), so ownership is correct; only the claim's hands-up presentation can be cut short. Presentation-grade.
- **F-6 (minor) — the two pilots end differently after a successful claim.** Hostage hands off to A2 stage 1, whose threat sweep closes the scene (outcome 1) once all threats resolve. Drug hands off to A6 stage 0 with variant 90, which no sweep reads: the scene then ends only via the player's Let Go / Leave or the 12-minute deadline. Bounded, but asymmetric with its sibling pilot and with the "resolution" framing of its final beat.

### 4.4 Director state reset — no cross-callout leak

All Director state (`sheetIdx`, `beatIdx`, `beatAt`, `syncScene`, `choreoTwin`, `choreoStarted`, `choreoRetired`, `choreoReleased`, `choreoHealth[4]`, `choreoObjective`) is fields of `CalloutScene` (`d8` callouts.h:243–254). Every exit funnels through `CalloutEndScene`, which ends `s = CalloutScene{}` (47:901, unchanged in `d8`); degrade clears `sheetIdx` and `choreoStarted` explicitly before that (:4675–4676); and `CalloutAccept` begins from `s = CalloutScene{}` and assigns `s.sheetIdx = d.sheet` unconditionally (`d8` callouts.cpp:2706–2711) — −1 for every non-sheet descriptor (the field's default in the other 92 rows). The one global the Director-adjacent Tier 3 seam keeps (`g_bkT3Slots`/`g_bkT3Types`/anchor) is reset at every Tier 3 dispatch (`47` backup_pursuit.cpp:2876–2879) — but see F-1 for its read-side exposure. **Blocking finding (c): NOT FOUND.**

---

## 5. Bounded-wait classification (StarkillerVv's method)

For every wait: **BOUNDED** = a deadline enforced on every path, not resettable; **RESET-PRONE** = a path re-arms the timer; **EVENT-ONLY** = no effective deadline. A timeout constant alone was not accepted as evidence — each entry names its enforcement points and traces the exact waiting state.

### 5.1 Tier 3 waits

| Wait | Class | Evidence |
|---|---|---|
| **K9 Search gate** (desc 87, A6 v22) | **BOUNDED** (twice) | The wait state is not a handler loop: the gate is evaluated at press time in `CalloutDoAction` (`47` callouts.cpp:3286–3292) and the scene otherwise sits in stage 0. (i) *Seam-level bound:* `gateOpen = s.f[4] <= 0.0f \|\| BackupTier3Arrived() \|\| CalloutNow() − startedAt > 120000` (:3286–3288). `startedAt` is written exactly once, at accept (:2481) — no path re-arms it. After 120 s from accept the verb opens regardless of arrival. (ii) *Generic bound, exact-state coverage:* while the scene waits it is stage 0; every 500 ms beat of `CalloutSceneTick500` walks: used → blip keep → build gate (landed) → officer checks → `stage >= 20`? no → **`if (now > s.deadline) CalloutEndScene(5)` (:4328–4332)** → abandon 650 m/10 s (:4337–4343). The deadline (accept + 12 min, :2482 in `47` numbering from the accept block) is therefore re-evaluated on every beat *in this state* — coverage path (a) of the steering question, cited state-by-state. A permanently false `BackupTier3Arrived()` is resolved by both. **Blocking finding (a): NOT FOUND.** |
| **Required dwell gate** (desc 86) | **BOUNDED** | The dwell block suppresses accumulation while `t3GateClosed` (`47` callouts.cpp:4463–4467), whose terms are the same shape: `f[4] > 0 && !Arrived && now − startedAt <= 120000` — after 120 s, or immediately if nothing was sent, the dwell runs. The scene sits in stage 9 during the wait; stage 9 < 20, so the same tick's deadline check (:4328) precedes the dwell block on every beat. |
| **Arrival note** (all Tier 3) | not a wait | One-shot latch (`s.f[5]`, `47` callouts.cpp:4383–4387); nothing blocks on it. |
| **Observe / escort dwells** (v18–21 stage 9; A1 v7 stage 9) | **BOUNDED** | Dwell accumulates only in-range, but the scene remains under the same tick loop: deadline (:4328) and abandon (:4337) are evaluated ahead of the dwell block on every beat regardless of dwell progress. |
| **Officer Shootout post-engage** (A2 v8, stage 3) | **BOUNDED** (event resolution under a generic bound) | Resolution is the threat sweep (event-dependent), but stage 3 < 20 keeps the scene under the deadline/abandon checks in the same tick; a never-resolving sweep ends at outcome 5/4, not never. |
| **Injured Cop EMS incident** | **BOUNDED** (inherited) | The incident's own G-04 bounds: phase-0 180 s (`47` backup_pursuit.cpp:4055), work-phase timeout (:4117), phase-3 300 s (:4142), each exiting through dismissal + reset. |
| **Staged build (all callouts)** | **BOUNDED** | 2,000 ms per model / 20,000 ms overall (`47` callouts.cpp:188–189; gate :1546–1556). Exact-state note: while `buildPhase` is set, `CalloutSceneTick500` returns before its deadline check (:4312–4314) — but the executor is driven from `CalloutsTick` (:4637), outside that stand-down, and resolves or fails the build within its own 20 s overall bound, after which the deadline (anchored at accept) is evaluated on the next beat. The build state cannot persist past its own bound. |

No **RESET-PRONE** or **EVENT-ONLY** wait was found in the Tier 3 machinery.

### 5.2 Tier 4 Director beats

`beatAt` is written at exactly one place — beat entry (`d8` callouts.cpp:4857) — and the beat clock is checked on every Director tick after advance (:5151). The only re-entry that re-arms it is the twin fallback, which can happen **at most once per beat** (the sync-death check requires `!s.choreoTwin`, :5044; the struck-slot path likewise enters the twin only from the primary run, :5125–5128), and the twin carries the same timeout — so a beat's worst case is 2× its timeout, not an indefinite reset. Generic-bound coverage for the band state is exact-state: the band fork re-checks the 12-minute deadline (:5217–5221) and the 650 m/10 s abandon (:5225–5234) **before** calling the Director, on every tick while stage ∈ 30–39; officer-down (outcome 6) is checked ahead of the fork (:5205–5208). Director-internal waits therefore sit under two independent bounds.

| Sheet / beat | Advance event | Timeout → answer | Class |
|---|---|---|---|
| Hostage 0 (sync tableau) | Phase ≥ 0.05 / twin Time | 6000 → Skip | BOUNDED |
| Hostage 1 (approach) | officer within 12 m of taker | **80000 → Degrade** | BOUNDED (format-noncompliant, F-1) |
| Hostage 2 (demand) | officer within 6 m | 30000 → Skip | BOUNDED |
| Hostage 3 (release) | Phase ≥ 0.98 / twin Time | 8000 → Skip | BOUNDED |
| Hostage 4 (resolution) | custody claim on taker | **105000 → Degrade** | BOUNDED (format-noncompliant, F-1) |
| Drug 0 (meet) | officer within 15 m of dealer | 60000 → Skip | BOUNDED |
| Drug 1 (exchange) | Time 4000 | 10000 → Skip | BOUNDED |
| Drug 2 (deal done) | officer within 5 m | 45000 → Skip | BOUNDED |
| Drug 3 (resolution) | custody claim on dealer | **90000 → Degrade** | BOUNDED (format-noncompliant, F-1) |

Every beat's timeout answer terminates the wait (Skip = advance, Degrade = hand to the archetype, which is itself deadline-bound). No beat is EVENT-ONLY; none is RESET-PRONE beyond the single bounded twin re-entry.

---

## 6. Regression surface — **PASS** (one minor finding)

### 6.1 Tier 3 step (`e1` → `47`)

- Shared-function changes are exactly the named seams: `CalloutMgrPass` tier mapping (shipped tiers 1/2/3 map to the same slots 1/2/3 as before; tier field 4 newly maps to slot 4 — `47` callouts.cpp:3531–3545) and `CalloutMgrPassLocked` (locked roster Tier 3 rows no longer exist to be passed). The warrant guarantee gains variant 19 only. The A6 v8 planner/action branches are widened to v18–21 with bodies verbatim for v8. Everything else is new-variant branches (7/8/3/5/18–22), new-descriptor gating (`descIdx >= 83`, `d.tier == 4`), or self-test wants. Tier 1/1.5/2 descriptors, stages, and funnels are behaviour-identical.
- `backup_pursuit.cpp`: two hunks only (seam + its test assertions). The generic auto-dispatch mapping still serves every non-Tier-3 descriptor (finish-accept branch, §2.5).

### 6.2 Tier 4 step (`47` → `d8`)

The 24 `callouts.cpp` hunks classify as: sheet tables (new), sync probes (new fields on the existing probe struct), RP lines for 92/93 (new cases), planner sheet branch (early return before the archetype switch, `d8` callouts.cpp:1784–1836 — shipped variants never enter it, since `sheetIdx` is −1 for them), accept binding (`s.sheetIdx = d.sheet`, :2711 — −1 for shipped descriptors), dict pre-request in the finisher (sheet-gated, :2743–2755), band gating in the action builder (stage 30–39 only, §4.2), the objective-line override (band-only, :4158–4162 in `d8` numbering from the diff), the Director block (new), the band fork + arrival engage guards (`sheetIdx < 0` conditions added to the A2/A7 engage calls, :5285–5290 — shipped scenes take the identical calls), `CalloutMgrPass` tier-5 slot (shipped tiers map identically), and self-test wants/tests. No shipped funnel (offer/accept/end) changes behaviour for a non-sheet descriptor; the chase fork's stage ≥ 20 claim is preserved behind the band fork, and stage 22's G-13 lineage code is untouched (not in the diff).

- **F-2 (minor) — stale Tier 3 arrival-note cross-talk into Tier 4 scenes.** The arrival note's condition is `s.descIdx >= 83` (`d8` callouts.cpp:5310–5313), which includes the Tier 4 pilots (92/93). Tier 4 dispatch never writes the Tier 3 slot record (it uses the generic mapping), so during a Hostage/Drug scene — after a degrade returns the scene to the archetype flow, where this tick block runs — `BackupTier3Arrived()` reads the **previous** Tier 3 dispatch's slots; if that unit is still on scene at its recorded anchor, the Tier 4 scene posts a spurious "Dispatch: backup unit on scene" (once; `s.f[5]` latch). Cosmetic, feed-only, no gating depends on it — but it is a genuine cross-scene read of stale seam state, introduced by the `d8` step (in `47` every descIdx ≥ 83 *was* a Tier 3 scene).

### 6.3 Descriptor / count recount (from source, both snapshots)

| Measure | `e1` | `47` | `d8` |
|---|---|---|---|
| Descriptors in `kCalloutDescs` (core.h) | 83 | **92** | **94** |
| Tier fields 1/2/3/4/5 | 60/9/14/–/– | 60/9/14/**9**/– | 60/9/14/9/**2** |
| Archetypes A1–A8 | 22/9/4/12/6/25/4/1 | **23/10/5/12/7/30/4/1** | 23/**11**/5/12/7/**31**/4/1 |
| Locked roster rows | 59 (9 T3 + 50 T4) | **50** (all T4) | **48** |
| Manager total (descs + locked) | 142 | **142** | **142** |
| Manager Tier 3 view | 9 locked | **9 startable** | 9 startable |
| Manager Tier 4 view | 50 locked | 50 locked | **2 startable + 48 locked** |
| Tier 3 indices / tier / variants | — | 83–91, field 4, A6 18–22, A1 7, A5 5, A3 3, A2 8 | unchanged |
| Tier 4 pilots | — | — | 92 Hostage (field 5, A2, v90, sheet 0), 93 Drug (field 5, A6, v90, sheet 1) |

Every figure in both build reports' count tables reproduces from the snapshot sources. Offer behaviour: the nine Tier 3 descriptors and both pilots are ordinary rows in the weighted pick with normal offer cards; force-start skips only the offer stage (shipped `CalloutForceStart` path). No descriptor is accidentally locked or unlocked: the locked-table diffs remove exactly the 9 + 2 shipped names.

---

## 7. Self-test coverage — **FAIL**

- **Tier 3 (pass-grade, narrow).** Census arithmetic: `Check2(` occurrences in selftest.cpp are identical in `e1` and `47` (152 = 151 counted + definition), so census 170 stands, as claimed. The Tier 3 assertions were folded into existing tests as claimed: package table counts/types/codes + K9/SWAT spot-checks inside `BackupMatrixSelfTest` (`47` backup_pursuit.cpp:4631–4654), descriptor tier/arch wants in `CalloutsTableSelfTest` (`t3 != 9` fails, `47` callouts.cpp:4788), Manager-side locked/tier partition in `CalloutMgrSelfTest` (`lt3 != 0 || lt4 != 50` fails, :4909). **Coverage limit, stated plainly:** these exercise shapes and data only — no Tier 3 ownership, arrival, EMS-composition, or cleanup seam is exercised by any test; those axes rest on the code trace in §§2–3 alone.
- **Tier 4 (FAIL).** Census arithmetic: +2 `Check2(` in `d8` selftest.cpp (154 vs 152), wired at selftest.cpp:2055–2059 (`CalloutChoreoSelfTest`, `CalloutChoreoMachineSelfTest`) — census 172 as claimed. The machine test genuinely exercises the Director's start/timeout/degrade path on a synthetic scene (with the disclosed data-level fallback when no live officer ped exists). **But the sheet test contradicts the shipped data (F-1):** `CalloutChoreoSelfTest` asserts every row's timeout ∈ [1000, 60000] (`d8` callouts.cpp:5955–5956) while three beats carry 80000/90000/105000 — the test as shipped returns false on this candidate's own tables, and the PHASE9 choreo line will print the sheet test as FAIL at first boot (boot headline passed=8 is a different stage and is unaffected). A test that cannot pass on its own build is a coverage failure regardless of how much else it checks.
- Neither candidate's tests exercise scene-end custody retention, the ReleaseSlot door timing, or the K9/Required gate fallbacks; those remain code-trace + hardware matters (§9).

---

## 8. Findings register

| ID | Grade | Finding |
|---|---|---|
| F-1 | **FAIL** | Pilot sheet timeouts (Hostage b1 80000, Hostage b4 105000, Drug b3 90000; 9 rows) violate the format's mandatory [1000, 60000] ceiling asserted by the shipped sheet self-test (`d8` callouts.h:139; callouts.cpp:5955–5956). Build report sizing claims disproven. No soft-lock results (§5.2). |
| F-2 | minor | Stale Tier 3 arrival-note cross-talk into Tier 4 scenes via `descIdx >= 83` + previous dispatch's slot record (`d8` callouts.cpp:5310–5313). Spurious one-shot feed note only. |
| F-3 | minor | Generic `CalloutEndScene` exits from the band skip `DETACH_SYNCHRONIZED_SCENE` for a live sync beat (`d8` callouts.cpp:905 ff. vs :4652–4658). No LSPDNX-side leak; engine-side cleanup unprovable from source. |
| F-4 | minor | `ChoreoDegrade` clears tasks on a custody-claimed principal at completion (`d8` callouts.cpp:4669–4672). Ownership correct; presentation can be cut. |
| F-5 | observation | Blend deviation is smaller than the build report states: blend-out −8.0 matches the story pair's `NORMAL_BLEND_OUT` exactly; only blend-in differs (8.0 vs `INSTANT_BLEND_IN` 1000.0). Report §5's "−1.0 / 1.0" claim is unsupported by the game source. |
| F-6 | minor | Drug Transaction's post-claim ending is player/deadline-driven only (no sweep reads A6 v90); asymmetric with Hostage's sweep-closed ending. Bounded (§5.2). |
| F-7 | observation | Tackle context (custody.cpp:759–786, unchanged since before `e1`) has no callout-ownership exclusion, but its fleeing/speed gates are not met by any band actor as tasked (stationary/aim/hands-up; the hostage twin's go-to runs at task speed 2.0 < the 2.5 fallback threshold and is not `IS_PED_FLEEING`). Theoretical only; any claim would still land through a sanctioned site. |

**Blocking findings (a)/(b)/(c): none found** — §0, §5.1, §3.1, §4.4.

---

## 9. Hardware-reserved rows (desk audit cannot settle these)

1. **Hostage sync interlock on the port** — the taker actually holding the hostage as one scene (beats 0/3), incl. the 8.0 blend-in's visual effect; fallback twins make either outcome playable, and `stations.txt` (`choreo fallback` lines) is the evidence.
2. **Tier 3 force-start rows ×9** — packages visibly arriving, the arrival note, Injured Cop's ambulance treating the downed officer.
3. **K9 arrival behaviour in practice** — the real K9 unit reaching `kBkOnScene` at the anchor; the Search gate's feel (its bounds are desk-proven, §5.1).
4. **Tier 4 interruption row** — shooting/tackling an actor mid-sheet degrading to the archetype with the `choreo degrade` log line.
5. **F-1 confirmation at boot** — the PHASE9 choreo line is *predicted* by this audit to show the sheet test as FAIL; the boot log is the executed proof.
6. **F-3 consequence** — whether an orphaned engine sync scene has any visible residue after a generic-bound exit during beats 0/3.
7. **F-2 observability** — a Tier 4 scene run immediately after a Tier 3 scene in one session (spurious arrival note).

## 10. What was NOT audited

Build reproduction / NRO identity for either candidate (artifact identity is the parent record's, not re-verified here); Tier 4 batches 2+ (locked rows only, verified as such); the flee package / F1/F2 / F5 changes stacked after `d8` (later snapshots) except where byte-identity of `d8` callouts files to the live tree was used as a cross-check; DLS (untouched by both candidates and out of scope).
