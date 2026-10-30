# F5 REMEDY — exit-confirmed gating (i) + comment corrections (iii) + PursuitBail coverage

**Candidate:** SHA-256 `4a62ea5129c73400459c51cf9d38dcbeecf706eed30dad93caff925c9c80ea13` — 987,136 B, ModuleId `b4409caa47dc8ce3b80955fb32b29a40846ad9d9`
**Stacked on:** `64a72872…` (F1/F2 reporting fix, GO at scoped source-review level 2026-10-30)
**Source zip:** `lspdnx-src-4a62ea51.zip` — SHA-256 `99410720e4a39113478ba4f051a6000a2b0eb5ccf80524dc9514232456ffbcb5`, 794,339 B, 66 entries, integrity-tested, the 4 changed files verified byte-identical inside
**Authorization:** StarkillerVv, 2026-10-30 07:15 (remedy (i) + (iii) approved; determination (c) accepted) + steering refinements 07:16. This is a source-change delivery for review, **not** an acceptance.

---

## 1. What was wrong (one paragraph)

Per the F5 investigation (`FLEEFOOT-ORDERING-INVESTIGATION.md`, determination (c)): every scripted task reaches a ped as a queued `CEventScriptCommand`, and `CScriptPeds::GivePedScriptedTask` flushes all still-queued script-command events before adding its own. Two script tasks issued back-to-back to the same ped therefore never run as a pair — the second delivery deletes the first. The shipped flee-foot funnel and the pursuit bail both issued `TASK_LEAVE_VEHICLE` then `TASK_SMART_FLEE_PED` back-to-back: the leave was always discarded, and a still-seated driver was left to `CTaskSmartFlee`'s own start decision — exit only if the vehicle is driverless or `ShouldFleeOurOwnVehicle()` holds (in practice, a per-model combat-behaviour data flag), otherwise he drives off. The code comments claimed the opposite ("the pair lands him out and running on either task resolution order").

## 2. The shared decision seam

Both supervisors ask one pure gate per beat — `FleeExitGate(alive, custody, out, elapsedMs, timeoutMs)`, declared `src/pullover.h:384–387`, defined `src/pullover.cpp:1418`:

| Inputs | Verdict |
| --- | --- |
| `!alive` (dead or gone) **or** `custody` | `kExitGateStop` — end, issue nothing |
| `out` (exit confirmed) | `kExitGateFlee` — issue the flee |
| `elapsedMs >= timeoutMs`, still seated | `kExitGateFleeLate` — issue the flee, degraded |
| otherwise | `kExitGateWait` |

Precedence is the safety order, and it is load-bearing for the custody steering item: **custody is tested inside the gate ahead of both the exit poll and the timeout**, so a claim stops the sequence even on the beat the exit confirms and even on the beat the window expires. The flee issue is unreachable past a claim by construction of the callers: each tick computes `custody` from live state, passes it to the gate, and the only `TASK_SMART_FLEE_PED` call sits below the `kExitGateStop` return.

## 3. Spec item 1 + 2 — the stop side (`src/pullover.cpp`)

**Before** — `StopScenarioFleeFoot` (:1449 pre-change): `StopEnd(kStopFled)`, then back-to-back `TASK_LEAVE_VEHICLE` + `TASK_SMART_FLEE_PED` on captured handles. The leave was discarded by the flee's delivery; outcome data-dependent.

**After** — `StopScenarioFleeFoot` (:1491) is the funnel only: `StopEnd(kStopFled)`, then `StopFleeFootArm(drv, veh)`. The sequence machine (`StopFleeFootSeq g_fleeFoot`, arm :1794, tick :1813):

- **Arm** captures ped / vehicle / officer + arm time, and issues `TASK_LEAVE_VEHICLE` **alone** — the funnel's last act in that frame.
- **Tick** (per frame, from `StopScenarioTick` :1984, beside the shoot-foot tick): computes `alive` (`DOES_ENTITY_EXIST` + `!IS_PED_DEAD_OR_DYING`, the shoot tick's own reads), `custody` (`CustodyHasEntry(q.ped)` — custody.h:148, the same read the shoot-foot and standoff ticks stand down on), and `out` (`g_p2n.inAnyVeh && !PED::IS_PED_IN_ANY_VEHICLE(q.ped, false)` — the tree's exit test, the shoot-foot stage-0 poll verbatim). It asks the gate; on `Flee` / `FleeLate` it issues `TASK_SMART_FLEE_PED(ped, officer, 100.0f, -1, false, false)` — the shipped arguments unchanged, officer re-resolved if the captured handle died — and logs the path.
- **Window:** `kFleeFootExitTimeoutMs = 3500` — the existing exit precedent (`kShootFootExitTimeoutMs`, the shoot-foot sequence's budget for this same exit).

## 4. Spec item 4 — PursuitBail (`src/backup_pursuit.cpp`)

**Before** — `PursuitBail`: drive-by clear, then back-to-back `TASK_LEAVE_VEHICLE` (:5897 pre-change) + `TASK_SMART_FLEE_PED` (:5900). Same flush, same defect; in practice mitigated only because a bailing suspect's car is often stuck.

**After** — `PursuitBail` (:5987) keeps its full shape (deployment cleanup, `bailed` flag, drive-by clear, seam re-assert, the "Suspect bailing on foot!" line) and replaces the pair with `PursuitBailExitArm(u.ped, u.veh)` (:5922). The supervisor (`PursuitBailExitSeq g_puBailExit`, tick :5940):

- **Arm** records ped / vehicle / arm time and issues the leave alone, under the shipped bail's own probe gates (`g_sn.leaveVeh`, vehicle exists). If a window is already open on the same ped it returns without re-issuing — the leave is never issued twice.
- **Tick** is hosted on Backup's 250 ms supervision beat (`BackupTick` :4234, beside the car-fire observation watch — forward declaration :4166). Per beat: `alive` (`DOES_ENTITY_EXIST` + `!ENTITY::IS_ENTITY_DEAD`, this file's idiom), `custody` (`PursuitCustodyOf(q.ped) >= 0` — the exact read `PursuitTick500`'s own custody endings gate on, :5455), `out` (same exit test as the stop side). Same gate, same window (`kPuBailExitTimeoutMs = 3500`). On resolution it issues the shipped smart-flee call (officer via `PlayerReady`, as the old bail did) and logs the path.
- **No parallel owner:** the pursuit's own structures are untouched — `PursuitState` gains no fields, `PursuitBail`'s teardown calls are unchanged, and the supervisor never writes pursuit or custody state; it only reads the custody array and, at resolution, issues one flee task.

## 5. Spec item 3 — comment corrections

- `StopScenarioFleeFoot` (comment at pullover.cpp:1466 ff.): the "lands him out and running on either task resolution order" claim is gone. The replacement states the true mechanism: queued `CEventScriptCommand` delivery, the second delivery flushing the first, the pair's actual shipped behaviour (leave discarded, seated driver left to smart flee's start decision, vehicle-capable drivers drove off), and the new one-task-at-a-time-under-supervision shape.
- `StopShootFootFlee` (pullover.cpp:1679): the echo — "smart flee's own start deals with the seat, as at the bail" — is gone. The replacement says what is true of that site: on the confirmed path he is already out (stage 0's poll saw him clear), so the flee's start takes its on-foot branch; on the timeout path he is still seated, no leave is paired with the call (tasks cannot be sequenced by back-to-back issue — the F5 finding), and the seated smart flee may drive — the documented degradation the timeout accepts, not a guaranteed foot flee. **Behaviour at this site is unchanged**: it never issued a pair; its confirmed path was already supervised. No internals of any shoot branch were redesigned.

## 6. Lifetime proofs

**Stop side.** State: `StopFleeFootSeq g_fleeFoot` — a file-scope struct in pullover.cpp, **not** stop state. `StopEnd` zeroes `g_stop` (phase, driver, vehicle, blips) and never touches `g_fleeFoot`; the funnel arms the sequence *after* `StopEnd` returns, on handles captured before it. The tick rides `StopScenarioTick`, which `PulloverTick` calls in every phase including phase 0 (the shoot-foot machine's outliving route, unchanged). The sequence therefore survives the stop object's teardown by the same construction the shipped shoot-foot sequence already proves. Relinquish: death/disappearance (existence + dead-or-dying read every frame → `kExitGateStop`, silent, the shoot tick's precedent), custody claim (`CustodyHasEntry` every frame → `kExitGateStop`, logged, flee never issued).

**Bail side.** State: `PursuitBailExitSeq g_puBailExit` — file-scope in backup_pursuit.cpp, beside `g_puOutcome`, the file's other outliving mailbox. It is **not** a member of `PursuitState`: `PursuitFinish` ends with `g_pu = PursuitState{}` (:5872) and `PursuitStart` does the same on latch (:5481) — neither touches `g_puBailExit`, so the window, the ped handle and the arm time survive every pursuit teardown path (arrested / lost / given-up / wrecked / callout end), and a *new* pursuit's latch cannot clear it either. The host beat confirms the design: `PursuitTick` returns early when no pursuit is active, so the tick is **not** hosted there — it sits in `BackupTick`'s 250 ms supervision beat, whose call is gated on duty/readiness only, never on `g_pu.active`. Pursuit cleanup (`PursuitStripCleanup`, `PursuitDeployCleanup`, `BackupSetPursuit(false,…)`) neither reads nor writes the supervisor. Relinquish: death/disappearance (existence + `IS_ENTITY_DEAD` every beat → stop, silent), custody claim (`PursuitCustodyOf >= 0` every beat → stop, logged `pursuit: bail exit aborted - custody claim`, flee never issued). One honest limit: the host beat freezes while off duty or officer-down (BackupTick's early returns) — the safe direction: no issue can fire from a frozen beat, and the first resumed beat re-runs the full gate (custody and death checked before the exit poll and the timeout), so a claim that landed during a freeze still outranks the resolution.

## 7. Per-site issuance audit

Framing (steering item 2): for each supervisor, the leave must be **provably unflushable** — issued alone, with no other scripted-task delivery able to reach the ped from the changed paths until the ped has processed it and the exit poll resolves — and the flee is issued exactly once, on a later beat, gated by the poll. Every `TASK_*` delivery in the touched functions is enumerated.

### Stop side — issues to the driver

| # | Issue | Where | Frame separation |
| --- | --- | --- | --- |
| 1 | `TASK::CLEAR_PED_TASKS(driver)` | `StopEnd`, inside the funnel call | **Not a delivery** — clears the task tree synchronously; it queues no script-command event, so it cannot flush or be flushed. Runs *before* the leave, same frame, harmlessly: the leave event queued after it is the only one pending. |
| 2 | (none) | `StopEnd`'s seated-driver release `TASK_VEHICLE_DRIVE_WANDER` | Explicitly **excluded for `kStopFled`** (StopEnd's own condition list) — no wander is queued on the fled path. |
| 3 | `TASK_LEAVE_VEHICLE` | `StopFleeFootArm`, after `StopEnd` returns | **Alone.** It is the funnel's last act; nothing in the changed paths issues any scripted task to the driver after it in that frame. The ped's next intelligence update processes it as the sole pending script-command event. |
| 4 | `TASK_SMART_FLEE_PED` | `StopFleeFootTick`, on gate resolution | A later frame by construction (per-frame tick; the exit takes ~1–2 s; even the earliest confirmed resolution is a subsequent `StopScenarioTick`). Only ever issued after the poll has resolved — by then the leave event has long been processed (he is physically out, or 3,500 ms have elapsed). |

Nothing else in the changed paths delivers a task to this ped during the window: the stop is ended (its ticks no-op on the released handles), and any *other* system that tasks him — a custody verb — creates a custody entry, which the tick reads before any issue (see Cancellation).

**Four cases — stop side:**

| Case | Path through the code |
| --- | --- |
| Normal | Arm issues leave (alone) → ticks read `out` false, gate `Wait` → exit completes, `out` true → gate `Flee` → flee issued, log `scenario=fleefoot (exit confirmed)`, sequence ends. |
| Timeout | Exit never completes (blocked door, wedged car) → at `elapsed >= 3500`, gate `FleeLate` → flee issued seated, log `scenario=fleefoot (exit timeout - vehicle escape possible)`, sequence ends. He is never left seated with no task. |
| Cancellation | Tackle/Detain lands mid-window → `CustodyHasEntry` true on the next frame's tick → gate `Stop` (custody is checked before `out` and before the timeout, and inside the gate ahead of both) → sequence ends, **no flee issued**, log `scenario=fleefoot (exit aborted - custody claim)`. Death/disappearance → `alive` false → gate `Stop`, silent, nothing issued. |
| Teardown | `StopEnd` is the teardown and it runs *before* the arm — the sequence is born post-teardown, in file-scope state `StopEnd` cannot zero. During the window there is no stop object left to tear down; a *new* stop beginning inside the 3.5 s window does not touch `g_fleeFoot` (separate state), and the tick keeps its own captured handles. No duplicate issue is possible: the flee call exists at exactly one site, behind the gate, and firing it clears `active`. |

### Bail side — issues to the suspect

| # | Issue | Where | Frame separation |
| --- | --- | --- | --- |
| 1 | `TASK::CLEAR_DRIVEBY_TASK_UNDERNEATH_DRIVING_TASK` | `PursuitBail`, before the arm | **Not a delivery** — clears the underneath drive-by synchronously; queues no script-command event. (It is also *protective*: the drive-by is a task, not an event, and clearing it cannot flush the leave.) |
| 2 | `TASK_LEAVE_VEHICLE` | `PursuitBailExitArm`, called from `PursuitBail` | **Alone.** After the arm, `PursuitBail`'s remaining acts are the seam re-assert (`BackupSetPursuit` — bookkeeping, no task delivery) and a `Notify`. No scripted task reaches the suspect after the leave in that frame. Re-entry cannot duplicate it: `PursuitBail` only runs from vehicle-mode beats (foot mode returns early in `PursuitTick500`), and the arm itself refuses a second window on the same ped. |
| 3 | `TASK_SMART_FLEE_PED` | `PursuitBailExitTick`, on gate resolution | ≥250 ms later by host-beat construction (in practice ~1–2 s at exit completion), only after the poll resolves — the leave event has been processed. |

The pursuit's other suspect deliveries during the window are accounted for: the car-fire tick stands down once `bailed` (`PursuitCarFireTick500` early-returns), the drive-issue path is vehicle-mode only (foot mode returns before it), and the surrender claim path (`PursuitClaimSuspect`) creates a custody entry — which the supervisor reads as a claim and stops (below). A custody verb from the officer creates the same entry through the same array.

**Four cases — bail side:**

| Case | Path through the code |
| --- | --- |
| Normal | Bail arms, leave alone → beats read `out` false → exit completes → gate `Flee` → flee issued, log `pursuit: bail exit confirmed - fleeing on foot`, sequence ends. The pursuit continues in foot mode throughout; nothing about its supervision changes. |
| Timeout | Exit never completes → at 3,500 ms, gate `FleeLate` → flee issued seated, log `pursuit: bail exit timeout - vehicle escape possible`, sequence ends. Live escape preserved; not a guaranteed foot flee (see §8). |
| Cancellation | Custody claims him mid-window (tackle, or the pursuit's own claim path) → next beat: `PursuitCustodyOf >= 0` → gate `Stop` — the check runs before the exit poll and the timeout, so even a claim landing on the resolution beat wins → **no flee issued**, log `pursuit: bail exit aborted - custody claim`. The pursuit's own custody endings proceed exactly as shipped (the supervisor neither accelerates nor blocks them). Death/disappearance → `alive` false → stop, silent. |
| Teardown | `PursuitFinish` (any ending, incl. officer-down given-up and the callout end) zeroes `g_pu` only; `g_puBailExit` is separate file-scope state and `BackupTick` keeps calling the tick across the finish — the window survives with its state intact, resolves on its own gate (custody/death still checked first: a finish *by arrest* is a custody claim and stops it; a finish by loss leaves a gone ped, stopped by the existence read; a given-up finish leaves the exit to complete and the flee to issue — he bailed, and the escape the bail began is not stranded by the pursuit's bookkeeping ending). No duplicate issue: one issue site, behind the gate, `active` cleared on resolution; `PursuitBail` cannot re-arm the same ped twice. |

**Steering item 1 trace (custody during the window), both supervisors, in one place:** stop side — `StopFleeFootTick` (pullover.cpp:1813) reads `CustodyHasEntry(q.ped)` every frame *before* computing `out`, passes it into `FleeExitGate`, whose first line returns `kExitGateStop` on `custody` ahead of the exit and timeout branches; the sole `TASK_SMART_FLEE_PED` in the sequence sits below the `kExitGateStop` return. Bail side — `PursuitBailExitTick` (backup_pursuit.cpp:5940) reads `PursuitCustodyOf(q.ped) >= 0` every 250 ms beat with the identical arrangement. In both, custody on *any* beat of the window — first, middle, resolution beat — makes the flee unreachable.

## 8. Timeout degradation — verbatim comment text

At the stop tick (pullover.cpp, `StopFleeFootTick`):

> TIMEOUT DEGRADATION, stated plainly: when the gate reads kExitGateFleeLate he is STILL SEATED at the window's expiry. The flee is issued anyway — a live escape beats a suspect stranded in a released car with no task — and smart flee's own start then decides vehicle-vs-foot on the seat he is in: it may choose vehicle escape. The fallback is NOT a guaranteed foot flee; the stations line below records which path ran, at a glance.

At the bail tick (backup_pursuit.cpp, `PursuitBailExitTick`):

> TIMEOUT DEGRADATION, stated plainly: when the gate reads kExitGateFleeLate he is STILL SEATED at the window's expiry. The flee is issued anyway — a live escape beats a suspect stranded in a wrecked car with no task — and smart flee's own start then decides vehicle-vs-foot on the seat he is in: it may choose vehicle escape (the wreck may still roll). The fallback is NOT a guaranteed foot flee; the stations line below records which path ran, at a glance.

## 9. Log lines (stations.txt) — the glance distinction

The arrival/bail lines are unchanged (`scenario=fleefoot`, the bail's feed line). Each sequence adds exactly one close-out line, in the F1/F2 close-out discipline:

| Site | Exit confirmed | Timeout degraded | Custody cancellation |
| --- | --- | --- | --- |
| Stop flee-foot | `scenario=fleefoot (exit confirmed)` | `scenario=fleefoot (exit timeout - vehicle escape possible)` | `scenario=fleefoot (exit aborted - custody claim)` |
| Pursuit bail | `pursuit: bail exit confirmed - fleeing on foot` | `pursuit: bail exit timeout - vehicle escape possible` | `pursuit: bail exit aborted - custody claim` |

Death/disappearance close-outs are silent on both sites (the shoot-foot sequence's precedent). `EV_SCENARIO` semantics are untouched: `a = 2` still journals the flee-foot *outcome* at the roll; the close-outs are stations-log lines, not journal events — the same split F1/F2 established for the shoot outcome.

## 10. Files, census, gates

**Files changed — 4 of 48** (manifest before/after): `src/pullover.cpp`, `src/backup_pursuit.cpp`, `src/pullover.h` (the shared gate's declaration — both supervisors and the self-test include it; the brief's file scope plus this one header, named here), `src/selftest.cpp` (the gate's counted check). Nothing else: the scenario roll/classify logic, the shoot branches' internals, the gate formula, the split constants, and `EV_SCENARIO` are byte-identical.

**Census: 180** (Check 9 / Check1 10 / Check2 **161**) vs baseline 179 — delta **+1 Check2**, exactly one new counted check: the `FleeExitGate` decision matrix in selftest.cpp (:2650), in the flee block's own style (one `Check2` call, conjuncts covering wait / confirmed / confirmed-past-deadline / degraded / dead-stop / custody-over-exit / custody-over-timeout). Justified: the gate is a genuine pure seam both supervisors share, and its precedence (custody over everything) is the steering item's core property — it is pinned where it can be tested without natives. No other check added, removed, or edited; passed=8 headline untouched (builder evidence).

**Recompiled units (incremental): 13** — core.cpp, selftest.cpp, doorlock.cpp, tools.cpp, records_computelink.cpp, traffic_manager.cpp, custody.cpp, callouts.cpp, backup_pursuit.cpp, duty.cpp, pullover.cpp, ped_menus.cpp, menu.cpp. This is the `pullover.h` fan-out (the seam declaration), disclosed; the two behaviour files are pullover.cpp + backup_pursuit.cpp.

**Gates:** incremental and clean `./build.sh` **byte-identical** (`cmp` direct, both `4a62ea51…`) · fingerprint audit **5/5** · signature audit **PASS** · post-checks **PASS** on both · size **+8,192 B** over baseline (987,136 vs 978,944 — two page-alignment pages; no segment was measured for this delta, stated as alignment only) · `TASK_ARREST_PED` census **0** · tests NRO restored and verified `82d2bda5…` · frozen `9a992f69`, weekend sheet, FEATURES.md, repo clone untouched.

**Steering items 1–4 (2026-10-30 07:16): all four landed as specified** — (1) custody-during-window check on both supervisors, traced in §7; (2) issuance-gate audit framed as leave-unflushable, §7 tables; (3) four-case audit per site, §7; (4) glance-distinct log lines, §9. No stop point was hit: both supervisors found legitimate outliving homes in existing structures (the shoot-foot machine's file-scope shape; the bail mailbox beside `g_puOutcome` + the duty-gated Backup beat), so no new subsystem was invented.

## 11. Hardware rows (simple words; none executed — NOT TESTED)

1. **Flee-foot stop (the fix's headline):** force or wait for a flee-on-foot stop outcome. Watch the driver: the door opens, he gets **out**, and only **then** runs. stations.txt shows `scenario=fleefoot` then `scenario=fleefoot (exit confirmed)`. (Before this build, vehicle-capable drivers simply drove away at that log line.)
2. **Standoff break:** let a standoff's hold expire so he breaks into the same funnel — same expectation: out first, then running, `(exit confirmed)` in the log.
3. **Bail-out:** run a pursuit until the suspect bails (wreck / pinned / spiked crawl). He gets out of the car, then runs; stations.txt shows `pursuit: bail exit confirmed - fleeing on foot`. Tackle him mid-exit if the moment offers: the log should show `pursuit: bail exit aborted - custody claim` and he must **not** flee afterward.
4. **Custody mid-exit at a stop:** tackle a flee-foot driver while he is climbing out — he must stay claimed; no flee after; log shows the custody-claim close-out.
5. **Timeout path: NOT FORCED** — it needs an exit that physically cannot complete inside 3.5 s (a door blocked hard against a wall may do it); if it ever appears naturally, the log line is `… (exit timeout - vehicle escape possible)` and he may drive — that is the documented degradation, not a failure of the row.
