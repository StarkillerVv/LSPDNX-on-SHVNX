# G-11 Investigation — Callout construction is fail-open (2026-10-28)

**INVESTIGATION + DESIGN ONLY — zero source edits, zero builds.** Authorized by
StarkillerVv 2026-10-28 (investigation/design only; **no G-11 implementation is
authorized**). Method: the construction surface was censused in the current tree
(accepted candidate `2928172b`), every failure step traced through the executor,
the scene tick, the action layer and the release funnel, with file:line evidence
throughout. The 48-file `src/` manifest was hashed before and after this work
and is byte-identical. FEATURES.md NOT touched.

**Finding (as triaged):** the callout build can fail open — per-step and overall
model-load timeouts skip failed steps but continue to accept the callout; there
is no final validation that required subject/vehicle roles were created; and a
failed vehicle step can reach the hazards effect with a zero handle, because
that effect lacks the handle guard its sibling effects carry.

**Framing, preserved in the report's own words (his ruling):** *a missing
entity handle does not automatically mean construction failed, if the existing
callout design intentionally permits that condition.* This tree permits it in
several documented places (§1.4, §6), and the investigation classifies rather
than condemns. Where intent cannot be established from code, comments or
history, the class is marked **UNRESOLVED** and carried to the decision list
(§8) as an open decision — intent is never inferred here.

**Source note:** the in-tree `docs/GAMEPLAY-AUDIT-TRIAGE.md` copy ends at G-10;
the G-11 finding text above is quoted from the deep-audit snapshot
(`~/workspace/user/files/LSPDNX-Deep-Gameplay-Audit-Progress-2026-10-28_0_k5vg.md`,
§G-11) and his brief. The prior callout audit `docs/AUDIT-C-CALLOUTS.md` is used
as history evidence where cited.

---

## 1. The construction surface

### 1.1 The architecture: plan → staged executor → finisher

Construction is a three-stage pipeline (the "B-01" staged build), shared by
three build kinds — the archetype scene, the duty props, and the service tow:

1. **Planner.** `CalloutPlanScene(cls)` (callouts.cpp:1502) transcribes the
   chosen archetype/variant into a plan of ≤ 8 steps (`kCoBuildMaxSteps`,
   callouts.h:14) in a fixed order: vehicles, seated drivers (`kCoStepSeat`,
   referencing their vehicle step), standing peds, then per-step effects
   (≤ 3 per step) recorded with `CalloutPlanFx` (:943). All model dice are
   rolled in the planner, once (`CalloutPlanBegin`, :910 — the executor never
   re-rolls). `CalloutPlaceDutyProps` (:2074) plans the prop build the same
   way; `CalloutTowStart` (:1033) plans the two-step tow build.
2. **Executor.** `CalloutDriveBuild` (:1384) walks the plan. Each step's model
   is requested once and the walk parks on the first unloaded model; the
   executor is driven per-frame from `CalloutsTick` (:4311) and once
   synchronously at plan time. Deadlines: **2,000 ms per step**
   (`kCoModelLoadMs`, :197) and **20,000 ms overall** (`kCoBuildOverallMs`,
   :198). A step that resolves creates its entity in `CalloutBuildCreateStep`
   (:1171) — registry at creation — then runs its recorded effects in
   `CalloutBuildApplyFx` (:1263).
3. **Finisher.** When the plan is exhausted, the executor dispatches by phase
   (:1456–1466): scene → `CalloutFinishAccept` (if the accept is pending),
   tow → `CalloutFinishTow` (:1349), props → nothing (no finisher exists).

### 1.2 The commit points — where a scene becomes live

There are two distinct commitments, and the gap between them is the finding's
habitat:

- **State commitment — `CalloutAccept` (:2256).** After the spot is found
  (§2.2), the scene struct is reset (`s = CalloutScene{}`, :2286),
  `s.used = true`, the 12-minute deadline is armed, and `g_co.state` becomes
  `kCoActive` — **before a single entity exists**. The scene is live for the
  registry, the deadline, off-duty teardown and the live dispatch box from
  this line on.
- **Player-visible commitment — `CalloutFinishAccept` (:2318).** Blip creation
  (`CalloutMakeBlip`, :2129), the `accepted` counter, the `EV_CALLOUT`
  journal event, the Backup auto-dispatch seam
  (`BackupOnCalloutAccepted`), the panel title, the "En route:" line and the
  beep. This runs when the plan exhausts — **on whatever the plan produced**.

**No validation exists between plan exhaustion and `CalloutFinishAccept`.**
Nothing anywhere reads `buildHandles` after a scene build except the
executor's own seat-step lookups, the effect dispatcher, and the tow finisher
(grep-verified across callouts.cpp). There is no required-role check, no
non-empty check, no per-archetype completeness test, at any point in the
lifecycle.

### 1.3 The registry discipline — what cleanup can see

Every created entity is registered at creation: peds into `s.peds[4]` with
roles (`CalloutRegPed`, :209), vehicles into `s.vehs[2]` (`CalloutRegVeh`,
:217), props into `s.props[8]` (`CalloutRegProp`, :224). `CalloutEndScene`
(:720) walks exactly this registry on every exit — TM props, the service pair
(from `s.svcVeh`/`s.svcPed`), scene peds, scene vehicles, the blip burial —
then resets the struct. The file header states the contract: *"EVERY exit
path … walks the same registry release, so nothing a scene spawned can
outlive it."*

Two deliberate exceptions to registration, both load-bearing later:

- **Tow steps never register.** The tow truck is not `CalloutRegVeh`'d
  (`CalloutBuildCreateStep`, :1188 — only `kCoStepVeh` registers), and the
  tow driver is never `CalloutRegPed`'d (:1218, reproducing the old helper's
  "registry written then undone — net effect: never registered"). Their only
  home is `s.svcVeh`/`s.svcPed`, **assigned only in `CalloutFinishTow`**.
- **Registry overflow is a silent drop, by tested design.** `CalloutRegPed`
  beyond 4 peds (and `CalloutRegVeh` beyond 2, `CalloutRegProp` beyond 8,
  `CalloutPlanAdd` beyond 8 steps) simply does not record. The machine
  self-test asserts this ("Capacity discipline: the registry refuses a 5th
  ped", :4503). The planner census (§1.4) never reaches the caps, so the drop
  is unreachable from any shipped plan today — but it is a silent contract: a
  future planner branch that exceeded a cap would create an entity
  `CalloutEndScene` cannot see.

### 1.4 The planner census — and the documented zero-spawn designs

All 83 descriptors resolve into A1–A8 plans. Step-count peaks: 4 steps for
scene builds (A1 noise-band pair + vehicle; A2 v4 bar crowd; A4 two-car MVA),
7 for prop builds — inside every cap in §1.3. Role shapes per archetype
(planner, :1510–2070): A1 subject (+second/driver), A2 subject (+second),
A3 body/driver, A4 vehicle + driver/subject, A5 workers/driver or nothing,
A6 subject/driver/vehicle, A7 robber (+second).

**Documented designs in which missing entities are the intent, not a
failure** — the framing's home ground:

- **A8 (false alarm): the plan is empty.** `default: break; // A8: nothing
  spawns — that is the point` (:2064). The scene completes on an 8-second
  on-scene dwell (tick, :4180) or the Report False Alarm row.
- **A5 v3 (speed trap): no spawns by design** — the plan records only the
  overspeed baseline (`s.f[0]`, :1865); completion is stop/overspeed-driven.
- **Vehicle-only skins:** A4 v5 illegal parking ("car only, nobody home",
  :1792), A6 v3 parked car (:1961), A5 v4 desc 48 unoccupied blocker
  (:1873) — no ped is planned, and the action rows are vehicle verbs only.
- **Seat-into-failed-vehicle skip:** a seat step whose vehicle step produced
  no handle never requests its model and never spawns (:1392) —
  *"the old `if (v)` guard"*, preserved and commented.
- **Duty-prop skip:** *"a model that never loads skips only its prop"*
  (`CalloutPlaceDutyProps` header, :2073) — prop failure degrades dressing,
  never the scene.
- The prior audit records the same standard from the other side:
  *"the only zero-spawn scenes are the documented ones"*
  (AUDIT-C-CALLOUTS.md:149) — i.e., the project's own rule is that an empty
  scene is legitimate **when documented**. Failed-build emptiness is not
  among the documented cases.

### 1.5 The action layer's posture: fiction first

Consequences in §3 are graded against how the scene actually plays, so the
action layer's tolerance is part of the surface. `CalloutBuildActions`
(:2503) builds rows purely from arch/variant/stage — **never from whether
the role peds exist**. `CalloutDoAction` (:2798) resolves the subject once
(`CalloutSubjectPed`, :2409 — Subject → Robber → Driver, existence-checked)
and then:

- Most verbs are pure fiction posts that advance the stage without touching
  a ped: Question, Speak With Driver, Search Area, Check Driver, Wake,
  Speak With Holder. `CalloutBreath` (:2457) ignores its subject argument
  entirely — `(void)subject` (:2471) — the BAC is a dice roll with a feed
  line. Check ID's generic branch reports "no wants, no warrants" about a
  possibly nonexistent person; its cite path, by contrast, refuses
  truthfully on a zero seed ("No record available to file against", :2957).
- Verbs that must touch an entity guard it: Arrest
  (`if (subject && CalloutArrestPed(subject))`, :2961), Drop
  (`if (subject)`, :3073), Tow (`if (s.vehs[0])`, :2985 — and `CalloutTowStart`
  re-checks existence), Ticket/Run Plate (`if (v && DOES_ENTITY_EXIST(v))`).

The pattern is consistent and pervasive: **the scene is a tableau with
verbs; actor presence is assumed by the fiction and checked only where a
native must be aimed at the actor.** This is design evidence for §6 — a
missing actor degrades most scenes to a still-terminable fiction rather
than a dead end. The exceptions, where self-resolution is lost, are
enumerated in F1(c).

---

## 2. Lifecycle position 1 — OFFERED

**Question (his): can a construction failure leave an invalid offer, leaked
entities, or persistent manager state?**

**Answer: no — construction does not exist at offer time, and the offer
lifecycle is fully reversible.** At this position the finding has no
purchase; the section records why, and the one asymmetry force-start adds
(§4).

### 2.1 What an offer is

`CalloutStageOffer` (:623) — the single staging path for both natural
offers and manager force-starts — writes only bookkeeping: the offer
fields (`offerDesc/offerArch/offerVariant/offerZone`), `state = kCoOffer`,
the 30 s expiry, the anti-repeat ring, the prebuilt RP detail line, one
feed-post card (`CalloutPostCard` mode 0), and the lifetime `offered`
counter with its store save and journal event. **No model is requested, no
entity is created, the scene struct is untouched.** The archetype
resolution rolls (suspicious/alarm skins converting to A8, the bank roll)
also happen here — so an offer whose descriptor says "robbery" may be
*designed* to build an empty A8 scene. That conversion is documented
fiction (the false-alarm family), not a construction failure, and it is
decided before any construction exists.

### 2.2 Expiry, decline, withdrawal — all clean

Decline/expiry (`CalloutDeclineOffer`, :698) resets state to idle, clears
`offerDesc`, arms a 60 s cooldown, logs — there is nothing else to release
because nothing was built. Off-duty during an offer withdraws it the same
way (`CalloutsTick`, :4296). Neither path can leak an entity, a model
reference, or a blip. The `offered` counter's increment on a declined or
expired offer is the counter's intended semantics (lifetime offers
staged), not residue.

### 2.3 The one pre-commit failure — and it is fail-closed

Construction's first real step happens inside `CalloutAccept`, before any
commitment: `CalloutFindSpot` (:2142). Failure (no named place in band, no
MVA point in band, no road node in 6 tries, or the node native unprobed)
returns false and `CalloutAccept` refuses cleanly (:2262): "Dispatch:
unable to route that call", state idle, 60 s cooldown — **the scene struct
is not even reset** (the reset at :2286 sits after the early return).
This is the lifecycle's only fully fail-closed gate, and it is reached
identically by natural accept and force-start (§4).

**Position verdict:** OFFERED carries no G-11 defect. No failure class is
opened here; the classes below all live after the accept.

---

## 3. Lifecycle position 2 — ACCEPTED AND BUILDING

**Question (his): which steps can fail after acceptance, what has already
been created at each, and whether cleanup covers EVERY partial-construction
state.**

**Answer in one line:** every step can fail, the executor resolves each
failure as *continue*, the accept commits unconditionally on whatever
survived — and cleanup covers every partial state **except one**: a scene
that ends while its tow build is still in flight leaks the tow pair (F7).

Each class carries his four evidence items: (a) reachability,
(b) the zero-handle policy for the path, (c) the resulting state,
(d) the smallest safe recovery mechanism.

### F1 — Step model-load timeout: resolve as failed, continue, commit anyway

**Mechanism.** A step whose model has not loaded within 2,000 ms of its
request — or any step still pending at the 20,000 ms overall deadline —
resolves identically (`CalloutDriveBuild`, :1420–1445): the model is
released, `buildHandles[step] = 0`, the step's effects run (F4's habitat),
and the walk continues. When the plan exhausts, `CalloutFinishAccept`
fires with no inspection of the results (§1.2). A create that returns a
handle registers it; a failed step registers nothing — so the registry
always matches reality, and the *scene* is the thing that may not.

**(a) Reachability — reachable in principle; plausibly reachable on
hardware; not demonstrated.** Spawns are planned at accept, for a spot
250–560 m from the officer (`CalloutFindSpot` bands, :2142). The 2 s
budget per model runs from the request, concurrently with nothing but the
officer's first seconds of travel. Whether this port's streaming always
lands a requested model inside 2 s at that distance is not derivable from
source — labelled as such. Two harder sub-cases: (i) a model hash absent
from the port build would take this path *deterministically, every time*,
for its descriptor — no shipped descriptor is known to be in that state
(AUDIT-C traced all 83 spawn designs; the staged executor exists precisely
because its synchronous predecessor's in-tick busy-wait on the same 2 s
bound was a hardware-era defect, AUDIT-B B-01 — loads exceeding the wait
were a lived behaviour, not a hypothesis); (ii) the overall 20 s deadline
converts a generally stalled streaming system into a total build failure —
the whole plan resolving as failed at once.
**(b) Zero-handle policy — DELIBERATE at the continuation layer;
UNRESOLVED at the commit layer.** The executor's header states the
continuation semantics are inherited on purpose: on timeout the step
*"resolves as the old false return did"* (:1378), and the planner's
header states the transcription *"reproduces the synchronous build
exactly"* (:1501). Continuing past a failed step is therefore documented,
deliberate preservation. Whether the *accept* should then commit an
incomplete scene as a full success — blip, accepted counter, journal
event, Backup seam, "En route" — is stated nowhere in code, comments, the
prep, or the prior audit. **UNRESOLVED → decision D1.**
**(c) Resulting state — graded by what the plan lost.** Because the
fiction layer is actor-tolerant (§1.5), the common shapes remain
terminable: a missing second/worker/victim is invisible; a missing
subject in A1/A3/A6 degrades the scene to fiction verbs that still end it
(Question → Warn/Cite/Let Go; Search → Log and Clear). The shapes that
lose their self-resolution and persist until a generic exit (12-minute
deadline / 650 m abandon / End-current / off-duty — all always available,
so **no hard soft-lock exists**) are:
- *Threat scenes with no threat:* A2/A7 engaged at stage ≥ 1 with zero
  threat peds — `CalloutThreatSweep` (:3677) ends a scene only when a
  threat *resolves*; an absent threat is never resolved
  (`if (!anyResolved) return false`), so the sweep never fires.
- *A2 v7 (armored gunman) with no gunman:* `CalloutA2Engage` (:3759)
  returns without setting a stage when the subject is missing (its
  sibling branches degrade to stage 1; v7's does not) — stage 0 forever,
  no sweep eligibility.
- *Chase skins with no driver or no vehicle:* `CalloutChaseFlee` (:3873)
  returns on `!drv || !veh` with stage still 0; the pursuit never
  latches, stage 21/22 machinery never engages. (If the vehicle exists,
  A6 v ≤ 15 has already flagged it stolen — a driverless stolen car as
  set dressing.) A6 v17 (HSP) whose `kCoFxWander21` never set stage 21
  (F3/F5 mechanics) is the same shape one level up.
- *Tow-dependent auto-close:* A4 v5 / A6 v3 / A3 v2 scenes whose closing
  tow never completes (F6) keep their manual rows (Ticket/Leave/Log) —
  degraded, not stuck.
- *Cosmetic fiction:* the objective panel asserts the missing actor
  throughout ("Speak with the driver", "Arrest the robber" —
  `CalloutObjectiveRefresh`, :3588), and Backup auto-dispatch, when on,
  rolls real units to an empty point.
**(d) Smallest safe recovery.** Two sizes, honestly distinguished:
- *Smallest (total-failure only):* at the scene-phase finish, before
  `CalloutFinishAccept`, test "the plan planned at least one entity step
  AND the registry is empty" (the registry test already exists —
  `CalloutRegEmpty`, :227 — less its blip term, which is unset pre-finisher).
  On failure, take the silent-abort path instead of the finisher
  (registry release via `CalloutEndScene(8, false)` shape + a stations-log
  line + his choice of a Notify — see D1). This catches the
  streaming-collapse case — the scene that is *nothing* — with zero
  per-archetype knowledge. It does not catch partial loss (subject gone,
  second present).
- *The size that answers the finding (required-role validation):* the
  planner records which steps are required (one bit per step, set where
  the role is assigned — Subject/Driver/Robber/Body steps, plus the
  vehicle step any required seat depends on); at finish, any required
  handle == 0 takes the same abort path. Documented zero-spawn designs
  (A8, A5 v3) and vehicle-only skins plan no required *ped* step, so
  their shapes pass by construction. This is a behaviour change: scenes
  that today degrade to fiction would instead be refused at accept. It
  is his call whether the fiction degradation is a feature (the tableau
  survives a streaming hiccup) or the defect the finding names.

### F2 — Creation returns 0 with the model loaded

**Mechanism.** `CREATE_PED` / `CREATE_VEHICLE` / `CREATE_OBJECT`
returning 0 after a successful load: `CalloutBuildCreateStep` returns 0
(per-branch `if (!h) return 0`, :1176–1255), nothing registers, effects
run on the step, the walk continues — F1's continuation by another door.
The prop branch is the partial exception: a `TmRegisterPlaced` refusal
(the G-02 bool) deletes the created object and returns 0 (:1244) — a
checked, cleaned failure, shipped under G-02.

**(a) Reachability — reachable in principle.** Engine-side create refusal
(pool pressure at a 250–560 m spawn, entity limits) cannot be bounded
from source; no in-tree evidence demonstrates or excludes it. Labelled
in-principle.
**(b) Policy — same split as F1:** continuation deliberate (the create
helpers' 0-return convention is the "old false return" the executor
inherited); commit-without-validation UNRESOLVED → rides D1.
**(c) Resulting state** — identical to F1(c), per role lost.
**(d) Smallest safe recovery** — none separate: F2 flows through the
same commit point, so D1's mechanism (either size) covers it unchanged.

### F3 — Seat step into a failed vehicle: the designed skip, and its shadow

**Mechanism.** If a vehicle step produced no handle, its seat steps are
skipped before any model request (:1392): handle 0, effects run. The
driver role therefore vanishes *with* the vehicle, atomically — no
driver stands beside a missing car. The executor comment preserves the
reason: *"Effects still run their guarded forms — the A4 hazards effect
targets the (failed) vehicle step and ran unguarded in the synchronous
build."*

**(a) Reachability** — exactly F1/F2's vehicle-step failure rate; it is
the designed consequence of them.
**(b) Policy — DELIBERATE, documented twice** (executor comment above;
create-step comment: "the old `if (v)` guard", :1196). The skip itself
needs no decision. Its *effects shadow* is F4.
**(c) Resulting state** — chase/MVA/seated-warrant shapes degrade per
F1(c); the seated subject of A6 v0 desc 50 or A3 v2's slumped driver
simply never exists.
**(d) Smallest safe recovery** — none for the skip. Under D1's
required-role size, a required seat step's 0 handle is already the
validation input; nothing further is needed.

### F4 — The hazards effect executes on a zero handle

**Mechanism (the audit's named path, confirmed verbatim).**
`kCoFxHazards` (:1296) is the only effect without a handle guard:

```cpp
case kCoFxHazards:
    // The A4 v3 call site was NOT handle-guarded in the
    // synchronous build (it ran with v possibly 0); the
    // probe gate is its only term, kept.
    if (g_con.hazards) {
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(Vehicle(h), true, true);
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(Vehicle(h), false, true);
    }
```

Every sibling guards: Weapon/Armour/Health/Persona/FlagStolen/HandsUp
`if (h)`, EngineHealth/TyreBurst/DoorOpen/LightsOff `if (h && probe)`.
Two routes reach it with `h == 0`: (i) **A4 v2** — hazards rides the
vehicle step itself; the step times out (F1) or creates 0 (F2) and its
effects run on handle 0; (ii) **A4 v3** — hazards rides the *seat* step
targeting the vehicle step (planner, :1733, preserving the old call
order); the vehicle step fails, the seat step is skipped per F3, and its
effects run on the vehicle's 0 handle. The counter-route proves the
targeting is intentional: in A4 v3 with the vehicle created and only the
*driver* lost, the same effect correctly lights the real vehicle — the
fx-target design is doing deliberate work.

**(a) Reachability — reachable in principle, gated twice:** the vehicle
step must fail (F1/F2 rates) **and** the native-probe flag `g_con.hazards`
must be on (the tree's standard probed-native gating; with the flag off
the effect is inert at any handle). What `SET_VEHICLE_INDICATOR_LIGHTS`
does with handle 0 on this port is **not established** — the audit's own
wording stands: the source proves the invalid-handle call path, not a
crash. Switch impact pending.
**(b) Policy — DELIBERATE PRESERVATION of an unguarded legacy call
site.** The comment says so in terms: the guard's absence is the legacy
behaviour and it was *kept*. Whether the pre-B-01 original was itself
deliberate is unrecorded — but the operative policy today is a conscious
preservation, recorded in the code. Changing it is therefore a
**behaviour change requiring his explicit authorization** (flagged in
the tasking for this investigation) → decision D2.
**(c) Resulting state** — none in mod state (the effect writes no scene
fields); the exposure is the invalid-handle native call itself, twice
per failed scene (both indicator sides), inside the build tick.
**(d) Smallest safe recovery** — one term: `if (h && g_con.hazards)`,
matching every sibling effect. On a created vehicle the behaviour is
bit-identical; on a failed vehicle the two calls simply do not happen.
Smallest possible — and still a behaviour change against a documented
preservation, which is why it is a decision and not a recommendation.

### F5 — The warrant persona: `f[0]` never written, or written −1

**Mechanism.** `kCoFxPersonaF0` (:1313): `if (h) s.f[0] =
float(PersonaEnsureSlot(Ped(h)))`. Three failure shapes: (i) the subject
step failed → `h == 0` → the effect is skipped and `f[0]` keeps its
fresh-struct value **0.0**; (ii) the subject exists but
`PersonaEnsureSlot` refuses (−1 — post-Gate-D: all 16 slots holding live
peds) → `f[0] = −1.0f`, an honest value; (iii) success → the slot. The
warrant guarantee in the scene tick (:4073) reads `slot =
int32_t(s.f[0])`, requires `0 ≤ slot < 16`, then Gate C's owner check
(`ps.ped == owner`, the scene's own Subject/Driver role handle).

**(a) Reachability** — (i) rides F1/F2; (ii) reachable in principle in a
long session (the pool pressure G-06 documented; Gate D reclaim makes
it rarer, not impossible).
**(b) Policy** — the `if (h)` guard is the tree's standard effect shape
(deliberate form). The guarantee's silent non-firing when no slot was
ever ensured is addressed by no comment → **UNRESOLVED → decision D6**.
One safety fact independent of intent: shape (i)'s 0.0 default *equals
valid slot 0*, and only Gate C's owner validation (shipped 2026-10-28)
prevents a wrong-person wanted write in that state — with no scene
subject, `owner` resolves to 0 and the check cannot pass. The hazard is
closed; the *fiction* ("wanted guaranteed") silently degrades instead.
**(c) Resulting state** — an A6 v0/v7 (or Manhunt v16) scene whose
subject is never marked wanted in persona or record; Check ID and the
arrest rows still function (the persona generates on demand at read
time, `CalloutPedSeed`, :2417). Fiction degradation only; no corrupt
state.
**(d) Smallest safe recovery** — none structural. Options: accept and
document (the guarantee is best-effort under pool exhaustion), or a
stations-log line when a warrant variant reaches the guarantee with no
ensurable slot (observability only, no behaviour change). If D1 takes
the required-role size, treating the PersonaF0 step as required for
A6 v0/v7/v16 subsumes the missing-subject half of this class; the −1
half (subject present, pool exhausted) is not a construction failure
and is not subsumed.

### F6 — The tow build's partials: one designed abort, one undocumented dispatch

**Mechanism.** The tow plan is two steps (truck, driver-seated-by-step).
`CalloutFinishTow` (:1349) branches on `buildTowAbort`, which is set
**only** by the truck step failing (timeout :1427/:1440, create-0
:1449). The driver step has no abort path.

- **F6a — driver fails, truck succeeds** (timeout or create-0):
  `buildTowAbort` is false, so the finisher assigns `svcVeh = truck`,
  `svcPed = 0`, arms stage 1 and posts **"Tow truck dispatched"**
  (:1367). No drive task can be issued (`if (drv && …)`). The truck sits
  at its spawn node (60 m behind the anchor, or the anchor) for the
  scene's life: stage 1's 90 s arrival timeout promotes it to stage 3
  ("depart empty"), whose release requires the truck to be > 120 m from
  the officer — a parked driverless truck at the scene never satisfies
  it. Tow-dependent auto-close scenes (A4 v5, A6 v3, A3 v2 — the
  stage-2 attach endings) never auto-close; their manual rows remain.
  At scene end, `CalloutEndScene`'s svc branch releases the truck
  correctly (uncrewed path: delete-if-near / no-longer-needed, :767) —
  **cleanup covers F6a fully; the cost is a phantom dispatch and a
  parked truck.**
- **F6b — truck fails:** `buildTowAbort` → finisher zeroes the svc
  fields, posts nothing. The old early return, reproduced
  ("the old early return, one tick later at worst", :1344).

**(a) Reachability** — F6a: in principle (the driver model is a second,
separate streaming request; TowStart's own comment notes both models
are "usually resident", in which case the tow completes inside the
dispatch call and neither partial can occur). F6b: same order.
**(b) Policy** — F6b DELIBERATE and documented (TowStart header :1066:
*"a truck model that never loads aborts the plan with svcStage still 0,
the old early return"*). F6a: the finisher's driver-blindness is
addressed nowhere → **UNRESOLVED → decision D3.** (The synchronous
build's tow spawned the driver through a helper whose failure handling
is not recoverable from this tree; no inference is drawn.)
**(c) Resulting state** — as above: a dispatched-in-fiction tow that
never arrives, a real parked truck at the scene, cleanup intact at
scene end.
**(d) Smallest safe recovery** — mirror the existing abort: in
`CalloutFinishTow`, treat `buildHandles[1] == 0` (driver) like the
truck abort, plus release the just-created truck at abort time
(`SET_VEHICLE_AS_NO_LONGER_NEEDED` on `buildHandles[0]` — it is in no
registry, so the abort path must name it). Behaviour change: no phantom
dispatch line, and the Tow row can be pressed again. Alternative
smaller-but-fiction-preserving variant — keep the dispatch, log the
driver failure — is listed for completeness; it leaves the parked
truck and the dead auto-close in place, so it is observability, not
recovery.

### F7 — Scene ends mid-tow-build: the tow pair is in no registry (cleanup gap)

**Mechanism.** During the tow load, `svcStage == 4` and the scene tick
**runs** — the build stand-down (:4007) covers only the Scene and Props
phases, deliberately, so deadline / abandon / officer-down / End-current
/ off-duty can all end the scene mid-tow-build. `CalloutEndScene` first
calls `CalloutCancelBuild` (:734), which drops the plan and zeroes
`svcStage` — then walks the registry. But a tow truck created on an
earlier executor pass lives **only** in `buildHandles[0]`: it was never
registered (§1.3) and `svcVeh` is still 0 because `CalloutFinishTow`
never ran. The svc release branch reads `s.svcVeh` (0) and skips; the
registry walk has no entry for it; the struct reset then erases the
last handle. **The truck — and the driver, if his step already created
and seated him — are orphaned permanently**: no mod path can release
them afterwards; the driver additionally keeps
`SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = true` forever. (Prior art of
the same family: AUDIT-C F6, the tow-*attached target* leaving every
registry on a different exit — recorded there, outside G-11's
construction scope, cited here only to show the "total release" claim
already carries one known exception.)

**Contrast (the coverage that does hold):** a scene ending mid-*scene*
build or mid-*props* build is fully covered — created steps are in the
registry, `CalloutCancelBuild` releases the one pending model
reference, and the finisher can never fire for the dead scene
(`buildAcceptPending` cleared, :1484). The tow build is the only
in-flight build whose created entities are registry-invisible.

**(a) Reachability — reachable in principle, narrow window.** Requires:
a tow dispatched; the truck model resident but the driver model not
(the build parks at step 2 with the truck already created — if both
are resident the build completes inside `CalloutTowStart` and no
window exists); and a scene-ending event inside the streaming window
(≤ 2 s to the driver's per-step deadline, after which the finisher
assigns the svc fields and coverage resumes). Every element is a
shipped behaviour; the conjunction is the narrow part. Labelled
in-principle, not demonstrated.
**(b) Policy** — **the intent is established, and this class violates
it.** The file header's contract ("nothing a scene spawned can
outlive it") and `CalloutEndScene`'s own B-01 comment ("Entities
already spawned are in the registry and walk the normal release
below", :730) both assert total coverage; the tow build's
unregistered-by-design steps are the one place that assertion is
false. This is a defect against documented intent, not a policy
question → it does not need an intent ruling; it needs a fix-shape
ruling (D4).
**(c) Resulting state** — one orphaned tow truck + possibly one
orphaned blocking-events driver, persisting as ambient entities for
the session; the scene itself ends cleanly in every other respect.
**(d) Smallest safe recovery** — one site: in `CalloutEndScene`'s svc
branch (or equivalently in `CalloutCancelBuild`, which EndScene calls
first), if a tow build is in flight (`svcStage == 4` / phase ==
kCoBuildTow), release `buildHandles[0]` and `buildHandles[1]`
through the same uncrewed-svc release shape before the plan is
dropped. ~6 lines, no behaviour change on any path that is not
currently leaking. (Registering the tow steps at creation instead
would be the thorough fix; it changes `CalloutRegEmpty` semantics
and the self-test's dry-run contract — explicitly not the smallest.)

### F8 — Plan clobber: a tow plan overwrites a parked duty-props plan

**Mechanism.** `CalloutPlanBegin` (:910) unconditionally resets the
build state — one build plan exists per scene, by construction. Three
callers: the planner (accept-gated), `CalloutPlaceDutyProps` (arrival,
tick-gated) and `CalloutTowStart` (menu action). The scene tick stands
down during a Props build, but the *menu* does not: the Callout page
opens on `CalloutHolds` (arrived + within 6 m + menu closed), with no
build-phase term. So during a parked props build (a cone/barricade
model streaming, ≤ 2 s per step), the officer can open the page and
press Tow (offered for A5 v0 and A4 v7, both prop archetypes with a
`vehs[0]`); `CalloutTowStart`'s `CalloutPlanBegin(kCoBuildTow)` erases
the props plan mid-flight. The erased plan's pending step keeps its
streaming reference — nothing ever calls
`SET_MODEL_AS_NO_LONGER_NEEDED` for it (the executor's bookkeeping is
gone; `CalloutCancelBuild` can only see the new plan) — and the
unbuilt props silently never spawn.

**(a) Reachability — reachable in principle, narrow:** prop archetype
+ a prop model unresident at arrival + the officer reaching the
anchor and pressing Tow inside the streaming window. All elements
shipped; conjunction narrow. Not demonstrated.
**(b) Policy** — the one-build-at-a-time assumption is implicit in
`CalloutPlanBegin`'s design ("resets the scene's build state for one
staged build"); no comment addresses concurrent plan requests, and
the two guarded adjacencies (tick stand-down for scene/props;
`svcStage != 0` re-entry guard on TowStart itself, :1035) show the
concurrency question was handled everywhere *except* this pair →
**UNRESOLVED → decision D5.**
**(c) Resulting state** — the tow proceeds normally (its plan is the
survivor); the scene loses its remaining duty props (dressing only)
and one model reference is held for the session (the model stays
resident — a memory-side leak, no entity leak).
**(d) Smallest safe recovery** — one condition: `CalloutTowStart`
refuses while `s.buildPhase != kCoBuildNone` (the press becomes a
no-op during the bounded props window; optionally with the tree's
existing "stand by" phrasing — a Notify is itself a small behaviour
addition, his choice). Queueing the tow behind the props build is
the thorough variant and is not needed for safety.

### F9 — Checked, handled, or unreachable-safe (itemized; no class opened)

- **Spot failure** — fail-closed before any commitment (§2.3). The
  lifecycle's one fully closed gate.
- **Blip creation failure** — `CalloutMakeBlip` tolerates a 0 blip
  (:2131); the scene proceeds unmarked and `CalloutBlipKeep` (:3977)
  retries on the scene cadence for the scene's whole life — the
  tree's own self-healing precedent, shipped after a hardware loss
  report. Handled by design.
- **Chase-tick missing pairs** — stage 21 with driver/vehicle missing
  or gone resolves `CalloutEndScene(2, true)` (:3899); stage 22 the
  same on a missing driver (:3940). Designed resolutions, not
  partial states. (Their outcome census is G-13's closed work;
  cited here only for the coverage matrix.)
- **Engage guards** — `CalloutA2Engage`'s armed-single branch
  (`if (!subject) { s.stage = 1; return; }`, :3815) and
  `CalloutA7Engage` (`if (!robber) { s.stage = 1; return; }`, :3839)
  prove the missing-actor arrival was *contemplated* and answered
  with a stage-1 degradation. Whether that degradation is the
  intended policy or a defensive reflex is not recorded →
  **UNRESOLVED → decision D6** (it decides how D1 should treat
  threat scenes). A2 v7's engage lacks the guard (F1(c)) — an
  inconsistency between sibling branches, noted without an intent
  claim.
- **Registry / plan caps** — silent drops, unreachable by the
  planner census (§1.3/§1.4), self-test-asserted as bookkeeping
  discipline. Unreachable-safe today; a standing contract for any
  future planner branch.
- **Officer-down / deadline during a scene or props build** — the
  tick stand-down (:4007) defers both until the build lands;
  bounded by the 20 s overall deadline against a 12-minute scene
  deadline. By the gate's stated design ("the gate costs the scene
  nothing"). No class.

### 3.1 Cleanup coverage matrix (partial state × does EndScene cover it)

| Partial state at scene end | Covered? | Mechanism / gap |
|---|---|---|
| Scene build in flight, some steps created | **Yes** | Registry walk + CancelBuild releases the pending model; finisher suppressed |
| Scene build complete, any steps failed | **Yes** | Failed steps registered nothing; created steps release normally (the *scene* is degraded — F1 — but nothing leaks) |
| Props build in flight / complete | **Yes** | Props register at creation (incl. the G-02 refusal delete) |
| Tow build complete (any driver state) | **Yes** | svc branch releases truck + driver (F6a's parked truck included) |
| **Tow build in flight, truck (± driver) created** | **NO — F7** | Pair lives only in `buildHandles`; svc fields unset; struct reset erases the handles |
| Tow attached its target, scene ends | (prior art) | AUDIT-C F6 — outside G-11's construction scope |
| Offer staged, not accepted | **Yes (nothing exists)** | §2 |

---

## 4. Lifecycle position 3 — MANAGER FORCE-STARTED

**Question (his): does bypassing the offer/accept sequence create
different initialization or rollback obligations? Compare the
force-start entry path against the accept path line by line.**

**Answer: no different obligations — by construction.** The force-start
is a *staging* shortcut, not a second construction path; every line of
initialization and every rollback obligation is shared. The divergences
are all above the accept, and none touches construction.

### 4.1 The path, line by line

`CalloutMgrActivateEntry` (:3405) → `CalloutForceStart` (:2364) →
`CalloutStageOffer` (:623) → `CalloutAccept` (:2256) → planner/executor/
finisher. Against the natural path (`CalloutsTick` cadence →
`CalloutOfferGate` → `CalloutMakeOffer` → `CalloutStageOffer` → 30 s
window → A/B reads → `CalloutAccept`):

| Element | Natural offer/accept | Force-start | Shared? |
|---|---|---|---|
| Entry gates | `CalloutOfferGate` (:476): on duty, **available flag**, idle, no stop/pursuit/transport/menu/shell/placement conflicts; cadence + cooldown timers | `CalloutMgrActivateEntry` re-imposes the load-bearing subset itself: on duty (:3419), `state == kCoIdle` (:3424 — blocks over a live scene **and** over a pending offer), no active pursuit (:3432). **Not required: the availability flag, the cadence/cooldown, the competing-context terms** | Partially — deliberately (below) |
| Descriptor choice | Weighted dice over region-eligible descriptors (`CalloutPickDesc`, :557) | The manager's chosen row, region tag bypassed | Divergent by design: *"the roster's test harness is the point of the page"* (ForceStart header) — the region bypass and the availability bypass are the harness's purpose |
| Staging | `CalloutStageOffer` — rolls, fields, stat, journal, card | **Identical call**, with the player's current zone | **Shared, byte for byte** |
| The offer window | 30 s card lifetime; A accepts / B declines under the offer input gate; expiry declines | The card posts and the accept fires **in the same press**; the state passes through `kCoOffer` instantaneously and the card is never answerable | Divergent above construction |
| Accept | `CalloutAccept` — FindSpot gate, scene reset, state commit, plan, drive | **Identical call** | **Shared, byte for byte** |
| Construction + finisher | Executor + `CalloutFinishAccept` | Identical | **Shared** |
| Rollback on spot failure | "Unable to route" + idle + 60 s cooldown | Identical landing; plus the manager's own exit rule returns to the Dispatch page either way (:3446, commented as deliberate) | **Shared** (+ a menu exit rule) |
| Rollback on construction failure | F1–F8, unchanged | F1–F8, unchanged | **Shared — force-start inherits every §3 class at the same rates, with one amplifier (below)** |

### 4.2 The two force-start-specific notes

1. **The staged-offer bookkeeping fires for a call the player never
   accepted-or-declined:** the `offered` counter, journal event and a
   dispatch card all post for every force-start, including one whose
   FindSpot then fails. The natural path books the same items at the
   same staging point, so the accounting semantics are consistent
   (offered = staged) — recorded here because it is the only
   *persistent* trace a failed force-start leaves that a failed
   natural accept does not leave *more* of. No entity or scene state
   is involved.
2. **Amplifier, not a new class:** the harness exists to start any
   descriptor on demand, in any zone — including descriptors whose
   models the player is far from, or (hypothetically) a descriptor
   whose model cannot load on this port. A §3 failure that natural
   play would meet rarely, the harness can be made to meet
   *repeatedly and on purpose*. That makes the manager the natural
   hardware-probe surface for F1/F2/F4 if he ever wants the
   in-principle rates measured — and it means a fail-closed commit
   gate (D1) would be exercised most visibly from the manager.
   Recorded as an observation; no obligation follows from it.

**Position verdict:** force-start creates **no** divergent
initialization and **no** divergent rollback obligation. Any G-11
recovery adopted for the accept path covers force-start for free;
anything rejected there is equally absent here.

---

## 5. Deliberate vs defective — the consolidated register

| Path / behaviour | Verdict | Evidence |
|---|---|---|
| A8 empty plan; A5 v3 no spawns; vehicle-only skins (A4 v5, A6 v3, A5 v4/48) | **Deliberate** | Planner comments (:2064, :1865, :1792, :1961, :1873); AUDIT-C:103/144/149 |
| Seat step skipped into a failed vehicle (F3) | **Deliberate** | Executor + create-step comments (:1392, :1196) — "the old `if (v)` guard" |
| Duty-prop model failure skips only its prop | **Deliberate** | PlaceDutyProps header (:2073) |
| Tow truck failure aborts the dispatch (F6b) | **Deliberate** | TowStart header (:1066); `buildTowAbort` plumbing |
| Build continuation past a failed step (F1/F2 mechanism) | **Deliberate** | Executor header (:1378) "resolves as the old false return did"; planner header (:1501) "reproduces the synchronous build exactly" |
| Hazards effect without a handle guard (F4) | **Deliberate preservation** (original intent unrecorded) | The effect's own comment (:1296) — the absence was seen and kept |
| Registry-cap silent drops; plan-cap −1 | **Deliberate bookkeeping, unreachable today** | Self-test assertion (:4503); planner census (§1.4) |
| Blip-0 tolerance + keeper retry | **Deliberate, self-healing** | MakeBlip (:2129); BlipKeep header (:3960) |
| Fiction-first action verbs (incl. Breath ignoring its subject) | **Deliberate design pattern** | Pervasive, consistent guarding exactly where a native needs a target (§1.5) |
| **Committing an incomplete scene as a full success (F1/F2 commit layer)** | **UNRESOLVED** | No source, comment, prep or audit text states it either way → D1/D6 |
| A2/A7 engage missing-actor stage-1 degradation | **UNRESOLVED** | Guards exist (:3815, :3839) — contemplation proven, purpose unrecorded → D6 |
| Driverless tow dispatched as success (F6a) | **UNRESOLVED** | Finisher is driver-blind; no text addresses it → D3 |
| Warrant guarantee silently unguaranteed (F5) | **UNRESOLVED** | No text → D6 |
| Plan concurrency, props vs tow (F8) | **UNRESOLVED** | Assumption implicit; the pair unguarded while siblings are guarded → D5 |
| **Mid-tow-build scene end leaks the tow pair (F7)** | **Defect — against documented intent** | Header contract + EndScene B-01 comment assert total coverage (:730); the tow corner falsifies it → D4 (fix shape only) |

---

## 6. Recovery options — packages (no winner)

Per-class smallest-safe mechanisms are given inside F1–F8. They
compose into the following packages; each is listed with its
behaviour change, since several touch deliberate preservations.

- **P-A — Commit validation only (F1/F2).** The D1 mechanism, at
  either size (total-failure or required-role). Behaviour change:
  refused-at-accept replaces degraded-fiction for the covered
  failures. Force-start covered for free (§4). Leaves F4's
  invalid-handle call, F6a, F7, F8 in place.
- **P-B — The named invalid-handle path only (F4).** The one-term
  `h &&` guard. Behaviour change: exactly two native calls not made,
  only in scenes whose vehicle already failed. Smallest package
  that closes the audit's *named* path; leaves the fail-open commit
  (and its fiction consequences) entirely as-is.
- **P-C — Tow corners (F6a + F7).** The FinishTow driver-abort +
  the EndScene/CancelBuild in-flight release. Behaviour changes:
  no phantom dispatch (F6a); none on non-leaking paths (F7).
- **P-D — Plan-concurrency refusal (F8).** The one-condition
  TowStart refusal during a foreign build phase. Behaviour change:
  a Tow press inside a ≤ 20 s props window is a no-op.
- **P-E — Accept and document.** No code: record F1–F6, F8 as
  accepted legacy behaviour (the deliberate register in §5 already
  carries most of them), with F7 either fixed under P-C or
  explicitly accepted as a known exception to the total-release
  contract, joining AUDIT-C F6 on that register. The finding is
  answered by classification, not by change.
- **P-F — Nothing.** Listed for completeness: it leaves F7 — a
  proven violation of the tree's own documented cleanup contract —
  unrecorded as accepted, which P-E exists to avoid.

Packages compose freely (P-B + P-C is a coherent "defects only,
no policy change" bundle; P-A is the only one that needs the D6
intent rulings first).

---

## 7. Decision list — his to rule

- **D1 — Commit validation (F1/F2).** Adopt or reject. If adopt:
  which size — total-failure only (registry-empty against a
  non-empty plan) or required-role (planner-marked required steps)?
  And the failure surface: silent abort (outcome-8 shape, log only)
  or a player-visible "Dispatch: unable to raise that call" line?
  *Depends on D6(i).*
- **D2 — Hazards guard (F4).** Authorize the one-term behaviour
  change against the documented preservation (`if (h &&
  g_con.hazards)`), or retain the legacy unguarded call as accepted
  behaviour? This is the pre-flagged deliberate-behaviour item: it
  does not move without his explicit word.
- **D3 — Driverless tow (F6a).** Abort-like-truck (no dispatch,
  truck released, Tow re-pressable), or retain the dispatched
  fiction (parked truck, dead auto-close) as accepted? Intent is
  UNRESOLVED (§5); the ruling *sets* the policy.
- **D4 — Mid-tow-build leak (F7).** Intent is established (defect);
  the ruling needed is only: fix in the smallest shape (§F7(d))
  in the G-11 implementation scope, or register as an accepted
  known exception alongside AUDIT-C F6?
- **D5 — Plan concurrency (F8).** Adopt the TowStart refusal
  during a foreign build phase, or accept the clobber (props
  loss + held model reference) as a known narrow corner?
- **D6 — UNRESOLVED intents, ruled as policy (not inferred):**
  (i) Is committing an incomplete scene as a full success the
  intended policy (fiction degrades, stats/Backup/blip fire), or
  an inherited accident D1 should close? (ii) Are the A2/A7
  engage guards' stage-1 degradations the intended answer to a
  missing threat — and should A2 v7 join them? (iii) Is the
  warrant guarantee's silent degradation under persona refusal
  (F5) acceptable as best-effort? Each answer binds the
  corresponding class's treatment in any implementation scope.
- **D7 — Hardware evidence (optional).** If any in-principle rate
  in §3 would change a ruling (chiefly F1/F2/F4), the manager
  harness (§4.2) can force the shapes on demand; whether to
  spend a hardware probe on rates before ruling is his call.
  No probe is proposed by this report.

---

## 8. Closing statements

- **No source was changed by this work** — the 48-file `src/`
  manifest is byte-identical before and after; the only file
  written is this report (`docs/G11-INVESTIGATION.md`).
- The accepted cumulative baseline remains **`2928172b`**
  (… + G-09 `1332bcbc` + G-08 `2928172b`). FEATURES.md NOT
  touched.
- **G-11 implementation is NOT authorized.** The classes above
  await his rulings (§7), including the open intent decisions —
  which, per his instruction, remain open rather than inferred.
- **G-12 follows G-11** in his queue and is untouched by this
  investigation; the custody-booking tracked defect and the
  G-14 register items were kept out of scope throughout.
