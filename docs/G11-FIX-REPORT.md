# G-11 Fix Report — Minimal implementation under decisions D1–D7 (2026-10-28)

**G-11 is implemented** under StarkillerVv's GO of 2026-10-28, with all
seven decisions ruled (D1 total-failure-only validation adopted,
required-role deferred; D2 hazards guard authorized; D3 driverless-tow
abort; D4 in-flight tow release; D5 plan-concurrency refusal; D6
policies set by him as policy — recorded as his decisions, NOT as
claims about the original author's intent; the investigation's
UNRESOLVED markings stand as the historical record, superseded by
policy, not rewritten; D7 no hardware probe). Six items, exactly as
scoped. Separately attributable candidate stacked on the accepted
baseline `2928172b`.

Candidate: **d120bd94**
Stack: … + G-09 (1332bcbc) + G-08 (2928172b) + G-11 = **d120bd94**.
**The accepted cumulative baseline REMAINS `2928172b` until this
candidate passes his source review** (stack discipline). FEATURES.md
NOT touched.

- NRO: `lspdnx-d120bd94.nro`, 929,792 B, SHA-256
  `d120bd94533e3ee98441bc260347b66d433a49b29b0a2115a03e664a1490f4f3`,
  ModuleId `e84a616303bfeb956dd4224a3a79cd3ac3401b31`
  (size + hash verified on disk at the delivery path after copying).
- Source ZIP: `lspdnx-src-d120bd94.zip` (66 entries,
  integrity-tested, no errors), SHA-256
  `3e270d8a4ab9f3ddf60696832d01ab015f95d2f8b85f878e285fc2254d2127cb`.
  The changed file extracted from the ZIP hash-matches the working
  tree exactly.
- Incremental build: exactly **1 unit recompiled** (`callouts.cpp`)
  — the touch set's full blast radius; no header changed, so no
  fan-in. Clean `./build.sh` **byte-identical** (direct `cmp`).
  Fingerprint audits 5/5 + signature audit PASS on both runs;
  post-checks PASS on both runs.
- Census: **169, unchanged** (Check 9 / Check1 10 / Check2 150,
  recounted with `.campaign/split/census.py`) — §7 states why no
  self-test was added and advances no proposal. TASK_ARREST_PED
  (ARR) recount: **0** in source, **0** in binary strings. Tests
  NRO restored (`82d2bda5…`).
- Touched files: exactly the one authorized — `src/callouts.cpp`.
  The other 47 of the 48 src files are byte-identical (§6 manifest).

---

## 1. What changed, per item

**1. Total-failure gate (D1/D6)** — `CalloutDriveBuild` plan-exhausted
dispatch (callouts.cpp:1524–1556). On the Scene phase only, before
`CalloutFinishAccept`: if `buildCount > 0` and **every** `buildHandles`
entry is 0, the accept aborts — one stations-log diagnostic
(`CalloutLog("buildfail", d, 8)` → `callout buildfail '<name>'
outcome 8`), exactly one player message (`Notify("Dispatch: unable
to raise that call.")`), then the existing release funnel
`CalloutEndScene(8, false)`. Partial construction (any handle set)
falls through to `CalloutFinishAccept` untouched.

**2. Hazards guard (D2)** — `CalloutBuildApplyFx`, `kCoFxHazards`
(:1345): the guard is now `if (h && g_con.hazards)`. The site comment
keeps the history (unguarded in the synchronous build; a deliberate
preservation) and records the dated D2 authorization that superseded
it. No other effect semantics change.

**3. Tow driver failure (D3)** — `CalloutFinishTow` (:1401–1425):
a failed driver step (`buildHandles[1] == 0`, truck created) now
takes an abort mirroring the truck abort: no "Tow truck dispatched"
notification, the truck released in place (the svc release's
uncrewed shape — `DELETE_VEHICLE` under `g_p2n.delVeh`, else
`SET_VEHICLE_AS_NO_LONGER_NEEDED`; the path names the handle
explicitly because the truck is in no registry), svc fields zeroed,
`svcStage` back to 0.

**4. In-flight tow cleanup (D4)** — `CalloutEndScene` (:732–766):
when `buildPhase == kCoBuildTow`, the pair in `buildHandles[0]/[1]`
is captured and released BEFORE `CalloutCancelBuild()` runs (and
long before the struct reset), through the svc branch's own release
shapes (crewed → both no-longer-needed; uncrewed → driver
no-longer-needed + the delVeh-shaped vehicle release; a driver
whose truck handle has vanished is released standalone — no other
path can reach him, since `svcPed` is still 0).

**5. Props/tow collision (D5)** — `CalloutTowStart` (:1078): one
term, `if (s.buildPhase != kCoBuildNone) return;`, behind the
existing `svcStage` re-entry guard. **The refusal is silent** — no
Notify was specified in the ruling and none was added; the press
simply does not start a tow build. Disclosed here as a choice made
under the ruling's silence, flaggable at review. No queue, no retry
scheduler, no new state.

**6. A2 v7 fallback (D6)** — `CalloutA2Engage` (:3849–3860): the v7
branch gains the siblings' missing-subject form verbatim
(`if (!subject) { s.stage = 1; return; }` — the armed-single branch
below and `CalloutA7Engage`). The successful-engagement body
(combat task, stage 3, "Shots fired" line) is byte-identical;
`CalloutRolePed` returns 0 exactly when no live ped holds the role,
so the new term fires only where the old code fell through with
stage still 0.

## 2. The exact diff

```diff
--- a/src/callouts.cpp
+++ b/src/callouts.cpp
@@ -729,6 +729,39 @@
     // the accept/tow finishers never fire for a dead scene.
     // Entities already spawned are in the registry and walk
     // the normal release below.
+    // G-11 (D4): the one exception to that registry sentence —
+    // a tow build in flight. Tow steps never register, and
+    // svcVeh/svcPed are assigned only by CalloutFinishTow, so
+    // a created truck (+ driver) lives ONLY in buildHandles,
+    // which CalloutCancelBuild + the struct reset below are
+    // about to erase. Capture and release the pair first,
+    // through the svc branch's own release shapes. The svc
+    // branch below then sees svcVeh == 0 (the finisher never
+    // ran) and releases nothing a second time.
+    if (s.buildPhase == kCoBuildTow) {
+        Vehicle tow = Vehicle(s.buildHandles[0]);
+        Ped drv = Ped(s.buildHandles[1]);
+        if (tow && ENTITY::DOES_ENTITY_EXIST(tow)) {
+            const bool crewed = drv &&
+                ENTITY::DOES_ENTITY_EXIST(drv) &&
+                VEHICLE::GET_PED_IN_VEHICLE_SEAT(tow, -1,
+                                                 false) == drv;
+            if (crewed) {
+                ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&tow);
+                ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&drv);
+            } else {
+                if (drv && ENTITY::DOES_ENTITY_EXIST(drv))
+                    ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&drv);
+                if (g_p2n.delVeh)
+                    ENTITY::DELETE_VEHICLE(&tow);
+                else
+                    ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(
+                        &tow);
+            }
+        } else if (drv && ENTITY::DOES_ENTITY_EXIST(drv)) {
+            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&drv);
+        }
+    }
     CalloutCancelBuild();
     // Pursuit ownership (PURSUIT.md): a chase-linked scene that
     // ends while its pursuit is still live (officer down,
@@ -1030,11 +1063,19 @@
 }
 
 // --- The scene tow (A4 service, section 20's pattern) ---------
+// G-11 (D5): one build plan exists per scene by construction,
+// and CalloutPlanBegin resets it unconditionally — a Tow press
+// during a foreign build phase (a streaming scene or props
+// build) would erase that plan mid-flight, orphaning its
+// pending model reference and its unbuilt steps. Refuse the
+// press while any build phase is active; the tow phase itself
+// is already re-entry-guarded by the svcStage term below.
 void CalloutTowStart(Vehicle target) {
     CalloutScene& s = g_co.scene;
     if (s.svcStage != 0 || !target ||
         !ENTITY::DOES_ENTITY_EXIST(target))
         return;
+    if (s.buildPhase != kCoBuildNone) return;
     Ped officer = 0;
     if (!PlayerReady(officer)) return;
     Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
@@ -1296,8 +1337,12 @@
         case kCoFxHazards:
             // The A4 v3 call site was NOT handle-guarded in the
             // synchronous build (it ran with v possibly 0); the
-            // probe gate is its only term, kept.
-            if (g_con.hazards) {
+            // probe gate was its only term, kept as a deliberate
+            // preservation until G-11/D2 (2026-10-28), when
+            // StarkillerVv authorized the h term: the two calls
+            // now run only on a handle the build actually
+            // produced, matching every sibling effect.
+            if (h && g_con.hazards) {
                 VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(
                     Vehicle(h), true, true);
                 VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(
@@ -1356,6 +1401,26 @@
     }
     Vehicle tow = Vehicle(s.buildHandles[0]);
     Ped drv = Ped(s.buildHandles[1]);
+    if (!drv) {
+        // G-11 (D3): the driver step failed with the truck
+        // created. The old finisher dispatched anyway — a
+        // driverless truck, the "dispatched" line, and a tow
+        // that could never arrive or auto-close. Mirror the
+        // truck abort instead: no notification, the truck
+        // released here (it is in no registry, so this path
+        // must name it — the svc release's uncrewed shape),
+        // and svcStage back to 0 so Tow can be pressed again.
+        if (tow && ENTITY::DOES_ENTITY_EXIST(tow)) {
+            if (g_p2n.delVeh)
+                ENTITY::DELETE_VEHICLE(&tow);
+            else
+                ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&tow);
+        }
+        s.svcStage = 0;
+        s.svcVeh = 0;
+        s.svcPed = 0;
+        return;
+    }
     s.svcVeh = tow;
     s.svcPed = drv;
     s.svcStage = 1;
@@ -1459,6 +1524,31 @@
     s.buildRequested = false;
     if (phase == kCoBuildScene && s.buildAcceptPending) {
         s.buildAcceptPending = false;
+        // G-11 (D1/D6): total-failure gate. Partial
+        // construction stays accepted best-effort, but a plan
+        // that contained entity steps and produced NOT ONE
+        // entity must not be presented as a successful
+        // dispatch. The test reads the plan + buildHandles
+        // (creation outcomes), never registry emptiness: a
+        // created-but-unregistered entity still counts as
+        // created, and every step kind in the enum creates an
+        // entity, so buildCount > 0 IS "the plan required
+        // creation". Intentionally empty plans (A8, A5 v3)
+        // add no steps and can never satisfy that term. The
+        // abort walks the silent release funnel (outcome 8:
+        // no stats, no card, no journal) — the accepted
+        // counter, EV_CALLOUT and the Backup seam live in
+        // CalloutFinishAccept, which never runs.
+        bool anyCreated = false;
+        for (int32_t i = 0; i < s.buildCount; ++i)
+            if (s.buildHandles[i]) anyCreated = true;
+        if (s.buildCount > 0 && !anyCreated) {
+            const CalloutDesc& d = kCalloutDescs[s.descIdx];
+            CalloutLog("buildfail", d, 8);
+            Notify("Dispatch: unable to raise that call.");
+            CalloutEndScene(8, false);
+            return true;
+        }
         CalloutFinishAccept();
     } else if (phase == kCoBuildTow) {
         CalloutFinishTow();
@@ -3759,7 +3849,15 @@
     if (s.variant == 7) {
         // T2 heavily armored gunman: combat-plus — no compliance
         // roll; the vest and the carbine are the skin's point.
-        if (subject && ENTITY::DOES_ENTITY_EXIST(subject)) {
+        // G-11 (D6): the missing-subject stage-1 fallback its
+        // siblings carry (the armed single below, A7) — a v7
+        // whose gunman never spawned used to sit at stage 0
+        // forever, outside the threat sweep's reach.
+        if (!subject) {
+            s.stage = 1;
+            return;
+        }
+        if (ENTITY::DOES_ENTITY_EXIST(subject)) {
             CalloutCombatPed(subject, officer);
             s.stage = 3;
             Notify("Shots fired - armored gunman!");
```

Six hunks, all in `src/callouts.cpp`. The diff was produced
mechanically: the pre-edit file was reconstructed by reversing the
six edits and its SHA-256 matches the before-manifest value for
`src/callouts.cpp` exactly (`41bec5f0…`), so the diff above is
byte-exact against the baseline tree, not a transcription.

## 3. Proof (i) — the total-failure boundary

**The predicate's terms are grounded in creation outcomes, not the
registry.**

- *Every plan step is an entity step.* The step-kind enum
  (`callouts.h`, `CoStepKind`) has exactly six kinds — Ped, Veh,
  Seat, Prop, TowVeh, TowPed — and `CalloutBuildCreateStep`'s switch
  creates an entity in every branch. The Scene planner adds steps
  only through `CalloutPlanPed` / `CalloutPlanVeh` / `CalloutPlanSeat`
  (callouts.cpp, planner block); Prop steps exist only in the Props
  phase's own plan, Tow steps only in the Tow phase's. So in a Scene
  plan, `buildCount > 0` is exactly "the plan contained at least one
  entity-creating step" (gate term (a)).
- *`buildHandles` is written for every resolved step.* The dispatch
  runs only after the executor's loop has resolved every step
  (`buildIdx == buildCount`), and every resolution path writes the
  entry: the create result on the loaded path, an explicit 0 on the
  seat-skip path, the per-step timeout, the overall deadline, and
  the prop-cap skip. No read index can hold a stale value from a
  previous plan. A nonzero entry is therefore exactly "this step's
  creation returned a handle" (gate term (b) is its negation over
  the whole plan).
- *A created-but-unregistered entity passes.* The registry's silent
  cap drops (investigation §1.3) leave `buildHandles` set — the gate
  never looks at `s.peds`/`s.vehs`/`s.props`. The tow steps prove the
  shape in the other phase: unregistered by design, handles real.
  The gate counts them by handle, so unregistered-but-created can
  never read as failure.
- *A skipped seat step creates nothing and counts as nothing.* Its
  handle is 0 — correctly, since no ped exists. If its vehicle step
  created the car, the vehicle's handle carries `anyCreated` on its
  own; the scene is a partial construction and commits (below).

**Boundary cases.**

- *Intentionally empty plans pass:* A8's planner branch adds no
  steps (`default: break; // A8: nothing spawns — that is the
  point`); A5 v3 writes only `s.f[0]` (the overspeed baseline). Both
  reach the dispatch with `buildCount == 0`; term (a) is false; the
  gate cannot fire; `CalloutFinishAccept` and the scenes' dwell /
  overspeed completion run exactly as before (§5(iv)).
- *Vehicle-only plan, vehicle failed → aborts:* A4 v5, A6 v3,
  A5 v4/desc 48 plan exactly one Veh step. Timeout or create-0 →
  `buildCount == 1`, the one handle 0 → gate fires. This is the
  ruling's intent, not a zero-spawn design: an entity was planned
  and none was produced.
- *Any single created entity → commits as today:* `anyCreated` is
  an OR over the plan; one success anywhere (subject lost, second
  present; vehicle present, driver lost; one of A4's two MVA cars)
  takes the unchanged fall-through into `CalloutFinishAccept` —
  partial construction remains accepted best-effort (D6 policy).
- *Tow and props phases are ungated:* the gate sits inside
  `phase == kCoBuildScene && s.buildAcceptPending`. The Tow branch
  of the same dispatch calls `CalloutFinishTow` unconditionally;
  the Props phase has no finisher branch at all. A total-failure
  tow build still lands in its own abort logic (items 3/F6b); a
  total-failure props build still degrades dressing only.
- *The abort books nothing:* `CalloutFinishAccept` is the sole
  site of the `accepted` counter increment, the `EV_CALLOUT`
  accept `PushEvent`, and the `BackupOnCalloutAccepted` call —
  none runs. The funnel call is `CalloutEndScene(8, false)`:
  outcome 8 is the funnel's documented silent outcome — the
  `counted` term is false (no responded/code4 stats, no store
  save, no Code 4 card) and the `outcome != 8` branch is skipped,
  so EndScene posts no event and no log line of its own. What the
  player/system sees is exactly: one stations-log diagnostic
  (`callout buildfail '<name>' outcome 8`, via `CalloutLog` →
  `StopLogCp`), one Notify (`Dispatch: unable to raise that
  call.`), and the funnel's standard teardown — which on this
  path releases nothing (total failure ⇒ nothing created ⇒
  nothing registered; no blip exists, `CalloutMakeBlip` runs only
  in the finisher; `svcVeh` is 0). The uncounted cooldown the
  funnel arms is 60 s — the same value the route-failure refusal
  uses. `CalloutDriveBuild` still returns `true` (build
  finished), preserving its contract for `CalloutAccept` and the
  per-frame driver.

## 4. Proof (ii) — tow cleanup ordering, no double release

- *Order.* In `CalloutEndScene` the D4 block sits textually and
  temporally before `CalloutCancelBuild()` (diff hunk 1), which is
  itself the funnel's first action, and far before the closing
  `s = CalloutScene{}` reset. The handles are read from
  `buildHandles` while they are still the only live record of the
  pair — neither erasure (plan drop, struct reset) has happened.
- *No second release in the same funnel call.* On the in-flight
  path, `CalloutFinishTow` never ran, so `s.svcVeh`/`s.svcPed`
  are still 0 (their only assignment site is the finisher;
  `CalloutTowStart` never writes them). The funnel's svc branch
  keys on `s.svcVeh` and skips. The D4 block itself writes only
  locals, so nothing it does can re-arm a later branch; the
  registry walks cannot see the pair (tow steps never register).
  Exactly one release touches each entity.
- *No release on the completed path.* Once the tow build finishes,
  `buildPhase` is back to `kCoBuildNone` and the D4 condition is
  false; the pair is owned by `svcVeh`/`svcPed` and released by
  the svc branch exactly as before G-11 — exactly once.
- *The driver-abort (item 3) cannot double-release either.* It
  fires inside `CalloutFinishTow`, at dispatch time — after which
  `buildPhase` is `kCoBuildNone` and `svcVeh` is 0, so a later
  scene end runs neither the D4 block nor the svc branch for this
  truck; the truck was released once, at the finish, from the
  handle while it was authoritative.
- *Shapes preserved.* The D4 block's crewed test is the svc
  branch's own (driver exists and occupies seat −1) and its two
  arms repeat the branch's releases verbatim — crewed: vehicle +
  ped no-longer-needed (drive off as ambient); uncrewed: ped
  no-longer-needed, vehicle deleted under `g_p2n.delVeh` else
  no-longer-needed. Item 3's truck release is the same uncrewed
  vehicle shape. No new release policy was introduced anywhere.

## 5. Proof (iii) — repeatable Tow attempts

- *After a driver-failure abort (item 3):* the abort leaves
  `svcStage == 0`, `svcVeh == svcPed == 0`, `buildPhase ==
  kCoBuildNone` — bit-for-bit the pre-dispatch service state,
  which is exactly `CalloutTowStart`'s entry condition
  (`svcStage != 0` is its re-entry guard). The scene itself is
  untouched (still active, target vehicle still registered), so
  the Tow row can be pressed again and starts a fresh plan via
  `CalloutPlanBegin` — the same reset the shipped truck-abort
  path already relies on for re-presses (F6b's abort leaves its
  flag set until the next `PlanBegin`; re-press after a truck
  abort is existing shipped behaviour, and the driver abort now
  lands in the identical state).
- *After an in-flight cleanup (item 4):* the cleanup happens
  inside a scene end — that scene is over (struct reset, state
  idle), so there is no Tow to repeat *in* it. What the proof
  owes is that no stale service state survives into the next
  scene: the pair was released (not parked in the svc fields),
  `CalloutCancelBuild` zeroed `svcStage` from 4, and the funnel's
  struct reset clears the rest. The next scene's first Tow press
  starts from a fresh `CalloutScene{}` — clean by construction.
- *After a D5 refusal (item 5):* the refusal writes nothing at
  all — no plan begun, no field changed — so a Tow press after
  the foreign build lands (bounded by the 20 s overall build
  deadline) is indistinguishable from a first press.

## 6. Proof (iv) — intentional zero-spawn preservation

- The planner is **not in the diff**: A8's empty plan and A5 v3's
  no-step plan are produced exactly as before, and §3 shows the
  gate's term (a) is false for both (`buildCount == 0`), so their
  accepts finish through `CalloutFinishAccept`, their blips,
  counters and completion machinery (8-second dwell / Report
  False Alarm for A8; stop/overspeed completion for A5 v3)
  unchanged.
- Vehicle-only skins (A4 v5, A6 v3, A5 v4/48) are **not**
  zero-spawn designs — they plan one vehicle — and are preserved
  whenever that vehicle is created (the overwhelmingly normal
  path). They abort only when the planned vehicle was not
  produced at all, which is the D1 ruling's stated target ("a
  scene with no successfully created entities despite planning
  entity construction must not be presented as a successful
  dispatch"), with the D6 carve-out naming A8 and A5 v3 — and
  only those — as the intentionally empty plans.
- The documented skip designs are untouched: the seat-into-failed
  -vehicle skip (F3) still resolves its step as 0 and runs its
  effects; it contributes to a gate firing only when the whole
  plan produced nothing. The duty-prop skip (Props phase) is
  ungated (§3).

## 7. Build identity, manifest, census

- Incremental (`./build-inc.sh`): fingerprint audit 5/5,
  signature audit PASS; recompiled exactly `callouts.cpp`;
  post-checks PASS; NRO `d120bd94…`, 929,792 B.
- Clean (`./build.sh`): fingerprint audit 5/5, signature audit
  PASS; post-checks PASS; NRO `d120bd94…`, 929,792 B. **`cmp` of
  the two NROs: byte-identical.** ModuleId
  `e84a616303bfeb956dd4224a3a79cd3ac3401b31` on both.
- 48-file `src/` manifest, before → after: exactly one line
  differs.

  | File | Before (2928172b tree) | After (d120bd94 tree) |
  |---|---|---|
  | `src/callouts.cpp` | `41bec5f061ec59c2ee88845c5c8dc26d2b211e90a47256d57174fde359e646ef` | `6fae0e3bb05b71dd4c2c07b75ae5b8ebc04298f7cafc6c64bca7a4f9a1d2b5dd` |

  The other **47 files are byte-identical**, including
  `callouts.h` and `selftest.cpp`/`selftest.h`.
- Census: recount with `.campaign/split/census.py` — **Check 9 /
  Check1 10 / Check2 150 = 169**, identical composition to the
  baseline; the `passed=8` boot headline basis is unchanged.
- TASK_ARREST_PED recount: 0 in source, 0 in the candidate
  binary's strings. Tests NRO restored (`82d2bda5…`).

**Self-test: none added, and none proposed.** Per his delivery
gate, a justified check would have been reported as a proposal
rather than added. None is advanced: none of the six items
factors a pure seam — the gate predicate is a two-term read of
live build state inside the executor, and the tow/A2 changes are
native-driven branches over live handles; a boot-time check for
any of them would have to fabricate build state (the defect class
the Phase-1 self-test fix removed), and factoring a seam purely
to host one would be a design change outside the authorized
minimal scope. The behaviours are pinned by the code-path proofs
in §§3–6 instead. Census stays 169.

## 8. Honesty statements + hardware acceptance (pending)

- **Switch behaviour is UNVERIFIED.** The F1/F2/F4 reachability
  rates remain **in principle** (investigation §3): no shipped
  descriptor is known to fail deterministically, and whether this
  port's streaming ever misses the 2 s per-model budget at
  accept distance is not derivable from source. D7 ruled no
  hardware probe was required before these fixes; nothing in
  this report is a rate claim.
- **Hardware acceptance for this candidate is PENDING**, as
  weekend-sheet rows for the six items: (1) a total-failure
  refusal shows `Dispatch: unable to raise that call.` with NO
  accepted-stat increment, NO Backup response, and the
  `buildfail` line in stations.txt — most plausibly forced via
  the Callout Manager (§4.2 of the investigation: the harness is
  the amplifier); (2) hazards on a *created* A4 vehicle behave
  exactly as before (both indicator sides light); (3) a
  driver-failure tow abort posts nothing, releases the truck,
  and Tow can be pressed again; (4) a scene ended mid-tow-build
  leaves no orphaned truck/driver at the spawn point; (5) a Tow
  press during a props build starts no tow and the props
  complete; (6) an A2 v7 whose gunman never spawned now reaches
  the stage-1 rows instead of sitting at stage 0. Rows (3)–(6)
  depend on narrow streaming/timing windows and are likely **NOT
  FORCED** on a normal session — recorded as untested if they
  cannot be staged, never as passed.
- Source-level status only: this candidate joins the accepted
  stack only on his source-review verdict. The accepted baseline
  remains **`2928172b`**; FEATURES.md stays pinned to `71984a4b`;
  G-12 remains queued behind G-11; the custody-booking tracked
  defect and the G-14 register items were kept out of scope.
