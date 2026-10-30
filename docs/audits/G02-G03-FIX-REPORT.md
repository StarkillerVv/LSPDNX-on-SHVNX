# G-02 + G-03 Fix Report — Traffic Manager Integrity

**Date:** 2026-10-28. **Order:** StarkillerVv, explicit GO on scope 2 of
his approved gameplay-audit fix order (2026-10-28): the combined
G-02 + G-03 Traffic Manager integrity scope, per the fix shapes in
`docs/GAMEPLAY-AUDIT-TRIAGE.md`. **Scope executed:** exactly G-02
(registration refusal handling) and G-03 (cross-system lifecycle).
Nothing else — in particular the G-14 `TmCloseTick` barricade-model
release leak named in the triage is **not** in this scope and is
untouched (see the untouched statement below).

**New candidate:** NRO SHA-256
`7f6b51c87658291bef6b1d4ba6bd59c25c7fe41406d402cd3058a41644ea9668`,
925,696 B, ModuleId `416370717cc0472da1931c2d0560cdb886f43cab`.
The hash moved off `c41fc00f…` deliberately — these are behaviour
fixes, not refactors. `FEATURES.md` was NOT touched (mtime/content
verified; it still pins `71984a4b…`).

**Stacking note:** this NRO stacks on the `c41fc00f…` tree and
contains all five fixes so far: Phase 1 (non-destructive
self-test), Phase 2 (defensive validation), G-01 (scene-save
guard), G-02, and G-03. Per StarkillerVv's 2026-10-28 plan change,
the weekend run is now the final acceptance gate for the
**accumulated** candidate — this stack is on that path, and
promotion remains blocked until the acceptance checks pass
against it.

---

## G-02 — Registration refusal handling

### Item 1 — `TmRegisterPlaced` reports refusal

**Before:** `void TmRegisterPlaced(...)` silently no-opped at the
250-prop cap (`if (g_tm.placedCount >= kTmMaxPlaced) return;`).
Refusal was undetectable except by comparing `placedCount`
before/after — the pattern the careful callers used and the
careless ones (the scene loader, placement confirm) did not.

**After:** the contract returns `bool` — `false` at the cap with
nothing recorded, `true` after the entry is written. Declaration
(`core.h`), definition, and **every caller** updated. The caller
census (exhaustive over `src/`):

| # | Call site | Before | Refusal handling now |
|---|---|---|---|
| 1 | `traffic_manager.cpp` Close Road line | before/after count compare, delete on refusal | converted to the bool; behaviour identical |
| 2 | `traffic_manager.cpp` `TmLoadTick` | **unchecked** — orphan + false count | **new handling** (item 2 below) |
| 3 | `traffic_manager.cpp` `TmPlaceConfirm` | **unchecked** — orphan + "placed" feed line | **new handling** (item 3 below) |
| 4 | `traffic_manager.cpp` `ChkHomeEnsure` | before/after count compare, delete + skip | converted to the bool; behaviour identical |
| 5 | `traffic_manager.cpp` `ChkDeployTick` | before/after count compare, delete + `skipped++` | converted to the bool; behaviour identical |
| 6 | `backup_pursuit.cpp` `PursuitStripTick500` (manual strip) | before/after count compare, delete + stage reset | converted to the bool; behaviour identical |
| 7 | `backup_pursuit.cpp` `PursuitDeployProp` | before/after count compare, delete + return 0 | converted to the bool; behaviour identical |
| 8 | `callouts.cpp` callout prop build step | **unchecked — and worse:** on refusal it still wrote `.callout = true` onto `placed[placedCount - 1]`, flagging an unrelated prop as callout-owned, while the created prop stood untracked | **new handling:** delete the created object, return the step's failure value (0); no registry entry is flagged, `CalloutRegProp` is not called |

Caller 8 was not in the triage's caller list (the triage named
the pattern at the checked sites); the census required by this
scope's item 1 found it, and item 1's "update EVERY caller"
governs. Its change is the minimum the contract requires and is
flagged here explicitly because it puts `callouts.cpp` in the
touched-file list.

### Item 2 — `TmLoadTick`: delete on refusal, truthful count

**Before:** create → harden → register unchecked →
`++loadSpawned` unconditionally. At the cap (deterministic with
the 62 DUI home fixtures standing: only 188 slots remain for a
250-record scene) the hardened prop was orphaned in the world —
no registry entry, so no Clear/Delete path could ever remove
it — and the completion line claimed it as placed.

**After:** on refusal the loader deletes the object with the
tree's standard placed-prop deletion idiom
(`Object o = obj; if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);`
— the same form Close Road and the checkpoint paths use),
counts it in a new counter `loadFull` (one field added to the
TM state struct, reset beside `loadSpawned`/`loadSkipped` in
`TmSceneLoad`), and **never** counts it as spawned. The
completion line keeps its existing shape and gains a segment:

- `scene loaded - 188 placed, 62 skipped (scene full)`
- with model failures too: `… placed, X skipped (model
  unavailable), Y skipped (scene full)`

**Continue-vs-abort decision: continue-and-count** (the scope's
default), for reasons established from the code, not preference:

- Nothing can shrink the registry during a load: Clear Scene
  and Delete Last cancel the load first (`TmLoadCancel` is
  their first step), placement refuses to start while loading,
  and this scope's G-03 guards make the checkpoint and pursuit
  producers defer/refuse. So once the cap is hit, every
  remaining record refuses identically — aborting on first
  refusal would change nothing about the outcome, only shorten
  the tail of the walk.
- Each remaining record is still bounded by the loader's
  existing model-streaming deadline discipline, and the load
  remains cancellable throughout. The records are independent
  props; skipping one loses nothing about the others.
- The count stays truthful under continue: every record is
  accounted as placed, model-skipped, or capacity-skipped —
  the three numbers sum to the scene's record count.

### Item 3 — `TmPlaceConfirm`: verify, delete, refuse in idiom

**Before:** register unchecked, then post "placed Name (N/250)"
regardless — at a set filled during the preview (another
producer registered first), the confirmed prop was orphaned
while the feed claimed it.

**After:** on refusal the confirm deletes the prop (same
idiom), releases its model, posts `Traffic Manager: scene is
full (250 props)` — `TmPlaceStart`'s existing full-scene
wording, verbatim — and ends the session back on the Scene
page via `TmPlaceToMenu()`, the same exit a confirm that fills
the set takes today. The success path is byte-identical.

---

## G-03 — Cross-system lifecycle

### Item 4 — Pursuit strip handle protection, both sides

**(a) Read-site guard — implemented.** `PursuitDeployOutcomes`
guarded its strip test with only
`u.depStripObj && !u.depSpiked && !u.stripHit` before
`GET_ENTITY_COORDS(u.depStripObj)` — no existence check, so a
strip deleted by a TM clear was dereferenced every deploy tick.
Now, immediately before the test:

```cpp
if (u.depStripObj && !ENTITY::DOES_ENTITY_EXIST(u.depStripObj))
    u.depStripObj = 0;
```

`DOES_ENTITY_EXIST` is the existence idiom used throughout the
pursuit code. A dead strip becomes a missing strip: the watch
simply never fires — exactly the outcome for a strip that never
streamed in (the deployment already tolerates
`depStripObj == 0`; it logs and carries on).

**(b) TM-side notification — IMPLEMENTED** (the registry does
carry owner tagging: every placed entry has a `pursuit` flag,
set by `PursuitDeployProp` and the manual strip path, so
pursuit props are reliably identifiable from the TM side; no
registry change was needed). Two parts:

- *TM side:* `TmClearSet` now notes whether any entry it
  deletes is pursuit-flagged, and after the sweep calls
  `PursuitTmPropsCleared()` once. `TmDeleteLast` does the same
  for its single entry. `TmSceneLoad` is covered through its
  internal `TmClearSet`. No other TM path deletes placed props
  (`TmDeletePlacedAt`'s remaining caller is the pursuit's own
  cleanup, which needs no notification).
- *Pursuit side:* `PursuitTmPropsCleared()` (new, beside
  `PursuitDeployCleanup`; declared in `core.h` with the other
  cross-unit TM declarations) reconciles by existence — TM
  deletion destroys the entity, so existence is the trust
  test. It compacts `depProps[]` to handles that still live,
  zeroes `depStripObj` if dead, and zeroes the manual strip's
  `stripObj` if dead (resetting `stripStage` 2 → 0: the strip
  is gone). It deliberately does **not** end the deployment:
  the cars and the stage stand, exactly as they do for a strip
  that never streamed in — only the stale handles go. (a) and
  (b) are defense in depth: (b) keeps the state clean at the
  moment of the clear, (a) makes the read site safe even if
  some future path deletes a strip without notifying.

### Item 5 — Load/deployment overlap isolation

Per producer, with the state-machine reasoning:

| Producer | Choice | Reasoning |
|---|---|---|
| Pursuit roadblock composition (`PursuitDeployPlaceProps`, from `PursuitDeployTick500` stage 1) | **Defer** | Placement is tick-driven and one-shot per deployment: the tick returns while `g_tm.loading` with stage 1 and the car count intact, and the composition lands whole on the first beat after the load finishes. Refusing at `PursuitDeployStart` instead would punish a dispatch decision for a seconds-long TM state (and the auto-trigger would need re-arming logic); registering through the load is the G-02 contention being closed. The denial watches evaluate a beat later during the deferral — a load is seconds, the deployment timeout is 90 s. `PursuitDeployStart` itself needs no guard: it registers nothing (props exist only from PlaceProps). |
| Manual spike strip (`PursuitStripTick500` stage 1) | **Defer** | Same shape: return at stage 1 while loading, before `CREATE_OBJECT`. The model is already loaded at that point in the function, so the wait costs nothing and no deadline is consumed (the strip deadline only runs while its model streams). |
| DUI checkpoint deployment (`ChkDeployTick` stage 1) | **Refuse-start at both entries** (symmetric) | The deploy is atomic — the whole template lands in one tick once models stream — so there is no mid-deploy state to pause: either it places into a settled set or it must not start. `ChkStart` refuses while `g_tm.loading` (`DUI Checkpoint - a scene is loading`, the checkpoint refusal idiom), and `TmSceneLoad` refuses while `g_chk.stage == 1` (see below). With both entries walled, stage 1 and a load can never be in flight together. |
| Checkpoint home keeper (`ChkHomeEnsure`) | **Deliberately not gated** | It is not a deployment: it heals the standing home fixtures, which survive every clear by design (`home >= 0`). Its registrations were already cap-checked and are now contract-checked; during a load it can only compete for capacity, which item 2 now handles truthfully. Gating a standing-fixture healer on a transient load would risk fixture loss for no integrity gain. The triage's clause (a) concerned the deployment, not the keeper. |

**Load-start verdict: the symmetric guard is implemented —
the hazard is real.** Stage 1 holds requested models with
nothing placed yet; `TmSceneLoad`'s `TmClearSet` cannot see
the coming deployment, and the stage-2 reconcile
(`ChkSupervise` closes on vanished props) has no stage-1
equivalent — left unguarded, the deploy tick would place the
template into the half-loaded scene seconds after the clear.
So `TmSceneLoad` opens with, as its **first statement**
(mirroring the G-01 guard's placement, before `TmInit` and
every store interaction):

```cpp
if (g_chk.stage == 1) {
    Notify("Traffic Manager: a checkpoint is still deploying");
    return;
}
```

A stage-2 (open) checkpoint under a load start is unchanged
behaviour by design: the clear removes its temporary props
and the stage-2 reconcile closes it, as the triage recorded.

### Item 6 — Nothing else in TM

`TmSceneSave` keeps its G-01 guard exactly (no hunk touches
`TmSceneSave` — see the diff). `TmSceneLoad`'s record handling
is otherwise unchanged; the 250 cap is unchanged; no message
was reworded beyond items 2–3. One observation, left alone as
out of scope: Close Road's stage machine can register its
barricades during a load — it was not named in this scope, its
registration was already refusal-safe, and `TmClearSet` resets
its stage on any clear; it is noted here for a future scope to
judge, not silently fixed.

---

## Regression coverage

**Shipped: one check** (+1 `Check2`, stage 3, beside the G-01
probe). The G-03 `TmSceneLoad` checkpoint guard is a state
predicate with the G-01 proof shape: the guard is the
function's first statement, so with `g_chk.stage` raised to 1
the direct call executes only the stage test, the refusal
Notify, and the return — no file read, no `TmClearSet`, no
load started. The check captures the load counters and placed
count, raises the stage, calls the real `TmSceneLoad()`, and
asserts nothing observable moved; the stage is then restored
and the restore asserted. (Second layer, stated honestly as
weaker than G-01's: a load writes no journal and no saved
data, so even a hypothetical unguarded call could not damage
the player's saved scenes — it could only start loading one.)
Disclosed side effect, same as G-01's probe: the refusal feed
line ("Traffic Manager: a checkpoint is still deploying")
posts once during the boot test. That makes **two** TM refusal
lines to expect in the boot feed on the candidate's first
hardware run (the G-01 save probe's and this one's) — both are
the probes firing, not faults. The check's assertion terms are
pure reads after the single call, so the Phase 2
`&&`-short-circuit caveat does not hide probes here either.

**Omitted, with reasons (the established standard — a check
ships only if provably side-effect-free):**

- *Register contract / load refusal counting:* exercising
  `TmRegisterPlaced` requires a real entity (it reads the
  transform back live and attaches a speed zone) and mutates
  the real registry; a synthetic entry would be walked by the
  cleanup/supervise ticks. Not provably safe in the dry-run
  idiom. The counting contract is code-verified and covered by
  the hardware steps below.
- *`depStripObj` existence guard:* a code-path property of a
  live pursuit tick; no dry-run seam exists. Code-verified.
- *`ChkStart` loading refusal:* unreachable in the boot idiom —
  at boot the officer is off duty, and `ChkStart`'s on-duty
  refusal returns before the loading guard can be exercised;
  reaching it would require faking duty state. The Load-side
  check above covers the testable half of the symmetric pair.
- *Producer deferrals (roadblock/strip):* live state machines
  mid-pursuit; no boot seam. Covered by the hardware steps.

**Census** (recounted with `.campaign/split/census.py`):

| | Check | Check1 | Check2 | Total |
|---|---|---|---|---|
| After G-01 | 9 | 10 | 145 | **164** |
| After this fix | 9 | 10 | 146 | **165** |

Delta **+1**, the single G-03 `Check2`. No `Check` (Phase 0)
call sites were added or removed — **passed=8 stands**.

**Execution honesty:** as with every fix in this series, the
new check is code-verified (compiles under `-Werror`, follows
the stage-3 idiom) but executes only on the Switch; no runtime
passage is claimed. A failure would surface in `selftest.txt`
and flip the boot notification to FAILED.

---

## Acceptance gates

1. **Exact diff + touched files.** The full unified diff
   (6 files, 410 lines) is appended in the Appendix, generated
   against pre-fix copies whose SHA-256s match the pre-fix
   manifest byte-for-byte (`traffic_manager.cpp 5a72c54a…`,
   `traffic_manager.h 9510a28e…`, `backup_pursuit.cpp
   5946007b…`, `callouts.cpp cb346ffc…`, `core.h af9a819d…`,
   `selftest.cpp cde6cfc2…`). SHA-256 manifest over all 48
   files under `src/`, before vs after (re-verified after the
   builds): **exactly 6 files differ** — `src/traffic_manager.cpp`,
   `src/traffic_manager.h` (one field: `loadFull`),
   `src/backup_pursuit.cpp`, `src/callouts.cpp` (caller 8 only),
   `src/core.h` (the two declarations), `src/selftest.cpp`;
   the other 42 are byte-identical.
2. **Caller census:** item 1's table — 8 call sites, each
   one's refusal handling stated. Five already handled refusal
   via the count-compare and were converted form-for-form with
   identical behaviour (Close Road, ChkHomeEnsure,
   ChkDeployTick, manual strip, PursuitDeployProp); three had
   no handling and gained it (TmLoadTick, TmPlaceConfirm,
   callout prop step).
3. **Builds — byte-identical pair.** `./build-inc.sh build`
   (15 units recompiled — the `core.h` declaration rebuilds
   the graph) and clean `./build.sh` both produced SHA-256
   `7f6b51c87658291bef6b1d4ba6bd59c25c7fe41406d402cd3058a41644ea9668`,
   925,696 B, ModuleId `416370717cc0472da1931c2d0560cdb886f43cab`;
   `cmp` confirms byte-identity directly. Fingerprint audit
   **5/5 PASS**, signature audit PASS, NRO post-checks PASS
   (both runs). `TASK_ARREST_PED` census in `src/`: **0**.
   Tests NRO restored after the clean build:
   `build/tests/lspdnx-drawsoff-cr03.nro`, SHA-256
   `82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`.
4. **Untouched statement.** The G-01 guard in `TmSceneSave`
   is unchanged (no diff hunk touches the function). The
   G-14 `TmCloseTick` barricade-model release leak is
   **left, named, and untouched** — no hunk touches
   `TmCloseTick`. No non-TM file changed except
   `backup_pursuit.cpp` (G-03 items), `callouts.cpp` (caller 8,
   item 1), `core.h` (declarations), `traffic_manager.h`
   (the `loadFull` field), and `selftest.cpp` (the one check).
   Timers, DLS, gameplay systems beyond the above, and
   production configs: untouched. `FEATURES.md`: untouched.

---

## Hardware test steps (StarkillerVv)

These paths are safe to exercise now — the pre-fix warning
against reproducing them applied to the unguarded build.

1. **Boot.** Flash candidate `7f6b51c8…`. Confirm the
   self-test still reports **passed=8**; expect **two** TM
   refusal feed lines during the boot test (the G-01 save
   probe's "a scene is still loading" and the new G-03 probe's
   "a checkpoint is still deploying") — both are probes
   firing, disclosed above.
2. **Capacity truth (G-02).** Deploy a DUI checkpoint home so
   the 62 fixtures stand. Load a scene saved elsewhere with
   250 props. Expected completion line: `scene loaded - 188
   placed, 62 skipped (scene full)`. Then Clear Scene and
   look: no orphan props remain anywhere (pre-fix, 62 hardened
   props would have stood untracked forever).
3. **Load overlap (G-03, checkpoint).** Start loading a large
   scene, then try to open a DUI checkpoint during the load:
   expect `DUI Checkpoint - a scene is loading` and no
   deployment. Conversely: start a checkpoint deployment
   (stage 1, models streaming) and immediately try to load a
   scene: expect `Traffic Manager: a checkpoint is still
   deploying` and no load; the checkpoint then opens normally.
4. **Load overlap (G-03, pursuit).** With a scene load in
   flight, get a roadblock deployment to its placement moment
   (or deploy a manual spike strip): the props wait and land
   whole once the load finishes — no partial composition, no
   props inside the loading scene.
5. **Clear under a standing roadblock (G-03, item 4).** Let a
   roadblock with a spike strip stand, then Clear Scene. The
   props go; the pursuit continues without the strip (no
   spike outcome from a strip that no longer exists), and
   nothing misbehaves in the deploy outcome watch afterward.

## Status

Candidate only. `FEATURES.md` stays pinned to `71984a4b…`;
promotion remains blocked until the weekend hardware
acceptance passes against the accumulated candidate
(`7f6b51c8…` at this point in the stack).

---

## Appendix — exact source diff (6 files)


```diff
--- a/src/traffic_manager.cpp
+++ b/src/traffic_manager.cpp
@@ -397,9 +397,15 @@
 }
 // Register a freshly spawned object as placed. The caller has
 // already hardened it; this records the bookkeeping, reads the
-// transform back live, and attaches the speed zone.
-void TmRegisterPlaced(Object obj, uint32_t model, int32_t cat) {
-    if (g_tm.placedCount >= kTmMaxPlaced) return;
+// transform back live, and attaches the speed zone. Returns
+// false when the set is full and nothing was recorded — the
+// caller then owns deleting the object it created, so a
+// refused registration never strands an untracked prop in the
+// world (G-02, 2026-10-28 gameplay audit: the old void
+// contract made refusal undetectable, and the scene loader
+// and placement confirm created orphans at the cap).
+bool TmRegisterPlaced(Object obj, uint32_t model, int32_t cat) {
+    if (g_tm.placedCount >= kTmMaxPlaced) return false;
     TmPlaced& p = g_tm.placed[g_tm.placedCount];
     p.obj = obj;
     p.model = model;
@@ -418,6 +424,7 @@
     ++g_tm.placedCount;
     TmZoneCreate(p);
     TmLogSync();
+    return true;
 }
 void TmDeletePlacedAt(int32_t i) {
     if (i < 0 || i >= g_tm.placedCount) return;
@@ -445,9 +452,18 @@
     // props: Clear Scene leaves them standing (their keeper
     // owns them). Everything else goes, owner-flagged or not —
     // the callout/pursuit/checkpoint sections reconcile their
-    // vanished handles exactly as they always have.
+    // vanished handles exactly as they always have. G-03
+    // (2026-10-28 gameplay audit): the pursuit reconcile is
+    // now told, not left to chance — if this clear took any
+    // pursuit-owned prop, the deployment drops the handles it
+    // can no longer trust before its outcome watch reads them.
+    bool pursuitProps = false;
     for (int32_t i = g_tm.placedCount - 1; i >= 0; --i)
-        if (g_tm.placed[i].home < 0) TmDeletePlacedAt(i);
+        if (g_tm.placed[i].home < 0) {
+            if (g_tm.placed[i].pursuit) pursuitProps = true;
+            TmDeletePlacedAt(i);
+        }
+    if (pursuitProps) PursuitTmPropsCleared();
     if (announce) Notify("Traffic Manager: scene cleared");
     TmLogSync();
 }
@@ -459,7 +475,10 @@
         return;
     }
     const int32_t cat = g_tm.placed[g_tm.placedCount - 1].cat;
+    const bool pursuitProp =
+        g_tm.placed[g_tm.placedCount - 1].pursuit;
     TmDeletePlacedAt(g_tm.placedCount - 1);
+    if (pursuitProp) PursuitTmPropsCleared(); // G-03, as Clear
     StrBuf m;
     m.Add("Traffic Manager: removed ");
     m.Add(cat >= 0 && cat < kTmCatalogCount ? kTmCatalog[cat].name
@@ -587,9 +606,7 @@
             if (g_tmn.placeGround)
                 OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
             TmHardenPlaced(obj);
-            const int32_t before = g_tm.placedCount;
-            TmRegisterPlaced(obj, kTmBarricadeModel, cat);
-            if (g_tm.placedCount == before) {
+            if (!TmRegisterPlaced(obj, kTmBarricadeModel, cat)) {
                 // The set filled under us: do not strand an
                 // untracked object in the world.
                 Object o = obj;
@@ -716,6 +733,22 @@
     Notify(m.buf);
 }
 void TmSceneLoad() {
+    // G-03 (2026-10-28 gameplay audit): never start a load
+    // while a DUI checkpoint deployment is mid-flight (stage
+    // 1: its models are requested, nothing placed yet). The
+    // load's TmClearSet cannot see the coming deployment, and
+    // once the models land the deploy tick would place the
+    // template into the half-loaded scene; stage 1 has no
+    // reconcile for that (stage 2's ChkSupervise, which closes
+    // on vanished props, is the one that has). ChkStart mirrors
+    // this guard from the other side, so a deployment and a
+    // load can never be in flight at once. First statement,
+    // before TmInit / any store interaction, mirroring the
+    // G-01 guard in TmSceneSave.
+    if (g_chk.stage == 1) {
+        Notify("Traffic Manager: a checkpoint is still deploying");
+        return;
+    }
     TmInit();
     ProbeTmNatives();
     const int32_t slot = g_tm.sceneSlot;
@@ -750,6 +783,7 @@
     g_tm.loadPos = 0;
     g_tm.loadSpawned = 0;
     g_tm.loadSkipped = 0;
+    g_tm.loadFull = 0;
     g_tm.ldStage = 0;
     StrBuf m;
     m.Add("Traffic Manager: loading scene ");
@@ -783,6 +817,11 @@
             m.Num(g_tm.loadSkipped);
             m.Add(" skipped (model unavailable)");
         }
+        if (g_tm.loadFull) {
+            m.Add(", ");
+            m.Num(g_tm.loadFull);
+            m.Add(" skipped (scene full)");
+        }
         Notify(m.buf);
         TmLogSync();
         return;
@@ -832,8 +871,22 @@
                 cat = i;
                 break;
             }
-        TmRegisterPlaced(obj, r.model, cat);
-        ++g_tm.loadSpawned;
+        if (TmRegisterPlaced(obj, r.model, cat)) {
+            ++g_tm.loadSpawned;
+        } else {
+            // G-02: the set is full — the standing DUI home
+            // fixtures hold their slots through every load, so
+            // a scene saved elsewhere can exceed what is left.
+            // Delete the prop rather than strand it untracked
+            // in the world, count it as capacity-skipped (never
+            // as placed), and keep loading: nothing shrinks the
+            // set during a load, so the remaining records refuse
+            // identically and are counted identically — the
+            // completion line stays truthful either way.
+            Object o = obj;
+            if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
+            ++g_tm.loadFull;
+        }
     } else {
         ++g_tm.loadSkipped;
     }
@@ -1123,8 +1176,22 @@
     if (g_tm.groundSnap && g_tmn.placeGround)
         OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
     TmHardenPlaced(obj);
-    TmRegisterPlaced(obj, kTmCatalog[g_tm.placeCat].model,
-                     g_tm.placeCat);
+    if (!TmRegisterPlaced(obj, kTmCatalog[g_tm.placeCat].model,
+                          g_tm.placeCat)) {
+        // G-02: the set filled while the preview was live
+        // (another producer registered first). Strand nothing:
+        // delete the confirmed prop, refuse in TmPlaceStart's
+        // own full-scene wording, and end the session back on
+        // the Scene page, as a confirm that fills the set does.
+        Object o = obj;
+        if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
+        if (g_tmn.reqModel)
+            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
+                kTmCatalog[g_tm.placeCat].model);
+        Notify("Traffic Manager: scene is full (250 props)");
+        TmPlaceToMenu();
+        return;
+    }
     if (g_tmn.reqModel)
         STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
             kTmCatalog[g_tm.placeCat].model);
@@ -1972,9 +2039,7 @@
         if (g_tmn.placeGround)
             OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
         TmHardenPlaced(obj);
-        const int32_t before = g_tm.placedCount;
-        TmRegisterPlaced(obj, model, p.cat);
-        if (g_tm.placedCount == before) {
+        if (!TmRegisterPlaced(obj, model, p.cat)) {
             Object o = obj;
             if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
             continue;
@@ -2073,6 +2138,14 @@
         Notify("DUI Checkpoint - fleet test running");
         return;
     }
+    if (g_tm.loading) {
+        // G-03: TmSceneLoad refuses to start during stage 1;
+        // this is the same wall from the other side, so a
+        // deployment and a scene load are never in flight at
+        // once.
+        Notify("DUI Checkpoint - a scene is loading");
+        return;
+    }
     const int32_t layout =
         (g_tm.chkLayout >= 0 && g_tm.chkLayout < kDuiTemplateCount)
             ? g_tm.chkLayout
@@ -2254,9 +2327,7 @@
         if (g_tmn.placeGround)
             OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
         TmHardenPlaced(obj);
-        const int32_t before = g_tm.placedCount;
-        TmRegisterPlaced(obj, model, p.cat);
-        if (g_tm.placedCount == before) {
+        if (!TmRegisterPlaced(obj, model, p.cat)) {
             // The set filled under us: never strand an untracked
             // object in the world (the Close Road rule).
             Object o = obj;
--- a/src/traffic_manager.h
+++ b/src/traffic_manager.h
@@ -87,7 +87,7 @@
     int32_t slotFile[kTmSceneSlots]; // newest valid file: 0 a, 1 b
     // Scene load in flight (incremental, a few natives a tick).
     bool loading;
-    int32_t loadTotal, loadPos, loadSpawned, loadSkipped;
+    int32_t loadTotal, loadPos, loadSpawned, loadSkipped, loadFull;
     int32_t ldStage; // 0 start record, 1 waiting on its model
     uint32_t loadWantModel;
     int32_t ldDeadline;
--- a/src/backup_pursuit.cpp
+++ b/src/backup_pursuit.cpp
@@ -5367,6 +5367,34 @@
 // so no third kind of entity exists to orphan. This runs from
 // the endings funnel (every ending), from the bypass despawn,
 // from the deployment's own failure paths, and from the bail
+// G-03 (2026-10-28 gameplay audit): the Traffic Manager's
+// clear paths (Clear Scene, Delete Last, and the clear inside
+// every scene load) delete pursuit-owned props like any
+// others; this is their notification, called by TmClearSet /
+// TmDeleteLast whenever a clear took at least one
+// pursuit-flagged entry. TM deletion destroys the entity, so
+// existence is the trust test: drop every stored handle that
+// no longer names a live object — the deployment's prop list,
+// its strip, and the manual strip — before any outcome watch
+// can read one. The deployment itself is NOT ended here: the
+// cars and the stage stand, exactly as a strip that never
+// streamed in leaves them; only the stale handles go.
+void PursuitTmPropsCleared() {
+    PursuitState& u = g_pu;
+    int32_t w = 0;
+    for (int32_t i = 0; i < u.depPropCount; ++i) {
+        const Object obj = u.depProps[i];
+        if (obj && ENTITY::DOES_ENTITY_EXIST(obj))
+            u.depProps[w++] = obj;
+    }
+    u.depPropCount = w;
+    if (u.depStripObj && !ENTITY::DOES_ENTITY_EXIST(u.depStripObj))
+        u.depStripObj = 0;
+    if (u.stripObj && !ENTITY::DOES_ENTITY_EXIST(u.stripObj)) {
+        u.stripObj = 0;
+        if (u.stripStage == 2) u.stripStage = 0;
+    }
+}
 // path (audit B-05: PursuitBail reaches it too, so a bail
 // mid-deployment cleans up at the bail, not at pursuit end).
 void PursuitDeployCleanup() {
@@ -5527,6 +5555,11 @@
         u.stripStage = 0;
         return;
     }
+    // G-03: while a TM scene load owns the placed set, the
+    // strip waits at stage 1 for the next beat rather than
+    // registering into a half-loaded scene; the model is
+    // already in by here, so the wait costs nothing.
+    if (g_tm.loading) return;
     Vector3 sp = ENTITY::GET_ENTITY_COORDS(u.veh, true);
     const float h = ENTITY::GET_ENTITY_HEADING(u.veh);
     Vector3 at = CalloutOffset(sp, h, 30.0f, 0.0f);
@@ -5554,9 +5587,7 @@
     // stranded the strip in the world AND pursuit-flagged the
     // last pre-existing prop, which pursuit cleanup would
     // then have deleted while the strip stood forever.
-    const int32_t before = g_tm.placedCount;
-    TmRegisterPlaced(obj, kTmStripModel, cat);
-    if (g_tm.placedCount == before) {
+    if (!TmRegisterPlaced(obj, kTmStripModel, cat)) {
         Object o = obj; // the placed set is full: strand nothing
         if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
         u.stripStage = 0;
@@ -5853,9 +5884,7 @@
     if (g_tmn.placeGround)
         OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
     TmHardenPlaced(obj);
-    const int32_t before = g_tm.placedCount;
-    TmRegisterPlaced(obj, model, PursuitTmCat(model));
-    if (g_tm.placedCount == before) {
+    if (!TmRegisterPlaced(obj, model, PursuitTmCat(model))) {
         Object o = obj; // the placed set is full: strand nothing
         if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
         return 0;
@@ -5972,7 +6001,16 @@
     // Spiked: he crossed the composition's strip (TmStripTick
     // does the bursting; this watch posts the outcome and
     // starts the same degradation-to-bail clock as the manual
-    // strip — burst tyres are burst tyres).
+    // strip — burst tyres are burst tyres). G-03: the stored
+    // handle is only trusted while the entity lives — a TM
+    // clear can take the prop out from under the deployment
+    // (PursuitTmPropsCleared normally zeroes it first; this is
+    // the same check at the read site, so no path can
+    // dereference a dead strip). A dead strip is a missing
+    // strip: the watch simply never fires, as when the strip
+    // never streamed in.
+    if (u.depStripObj && !ENTITY::DOES_ENTITY_EXIST(u.depStripObj))
+        u.depStripObj = 0;
     if (u.depStripObj && !u.depSpiked && !u.stripHit) {
         Vector3 tp = ENTITY::GET_ENTITY_COORDS(u.depStripObj,
                                                 true);
@@ -6059,6 +6097,14 @@
         }
         u.depCarsSet = set;
         if (set > 0) {
+            // G-03: a TM scene load owns the placed set while
+            // it runs — the composition waits for a later beat
+            // rather than registering into a half-loaded scene.
+            // The stage stays 1 and the cars stay counted, so
+            // placement lands whole on the first beat after the
+            // load finishes; the denial watches below simply
+            // evaluate a beat later until then.
+            if (g_tm.loading) return;
             // The first car is set: the composition goes down
             // and the block stands. Later cars join the line at
             // their park slots on their own arrival.
--- a/src/callouts.cpp
+++ b/src/callouts.cpp
@@ -1221,7 +1221,17 @@
             if (g_tmn.placeGround)
                 OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
             TmHardenPlaced(obj);
-            TmRegisterPlaced(obj, st.model, st.cat);
+            if (!TmRegisterPlaced(obj, st.model, st.cat)) {
+                // G-02: the placed set is full. Strand nothing
+                // and flag nothing — the old unchecked call
+                // went on to set .callout on whatever entry
+                // happened to be last, a prop this scene does
+                // not own, while the created prop stood
+                // untracked.
+                Object o = obj;
+                if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
+                return 0;
+            }
             g_tm.placed[g_tm.placedCount - 1].callout = true;
             CalloutRegProp(s, int32_t(obj));
             return int32_t(obj);
--- a/src/core.h
+++ b/src/core.h
@@ -1111,10 +1111,11 @@
 void ProbePhase2Natives();
 void ProbeStationBlipNatives();
 void ProbeStopNatives();
+void PursuitTmPropsCleared();
 void TmDeletePlacedAt(int32_t idx);
 void TmHardenPlaced(Object obj);
 void TmInit();
-void TmRegisterPlaced(Object obj, uint32_t model, int32_t cat);
+bool TmRegisterPlaced(Object obj, uint32_t model, int32_t cat);
 void TrafficTick();
 
 
--- a/src/selftest.cpp
+++ b/src/selftest.cpp
@@ -75,6 +75,9 @@
 // traffic_manager.cpp's own menu dispatch. The G-01 regression
 // in stage 3 calls it directly, so its declaration lives here.
 void TmSceneSave();
+// Same arrangement for TmSceneLoad, called by the G-03
+// regression in stage 3.
+void TmSceneLoad();
 
 static void CaptureAgencySelection() {
     g_bootAgency = g_core.agency;
@@ -2374,6 +2377,44 @@
                     g_tm.loading = tmWasLoading;
                     Check2(tmRefused && g_tm.loading == tmWasLoading);
                 }
+                // Regression (2026-10-28 gameplay audit, G-03):
+                // TmSceneLoad refuses while a DUI checkpoint
+                // deployment is mid-flight (stage 1) — the
+                // load's clear cannot see the coming deployment,
+                // and the deploy tick would have placed the
+                // template into the half-loaded scene. The guard
+                // is the FIRST statement of TmSceneLoad, before
+                // TmInit and every store interaction, so with
+                // the stage raised the only statements the call
+                // can execute are the stage test, the refusal
+                // Notify, and the return: no file read, no
+                // TmClearSet, no load started — provably inert,
+                // the same proof shape as the G-01 probe above.
+                // (Second layer: a load writes no journal and
+                // no saved data at all, so even a hypothetical
+                // unguarded call could not damage the player's
+                // scenes.) The stage is plain TM state, captured
+                // and restored exactly; the check asserts the
+                // refusal started nothing: no load in flight,
+                // counters and placed count untouched.
+                {
+                    const int32_t chkWasStage = g_chk.stage;
+                    const bool tmWasLoading2 = g_tm.loading;
+                    const int32_t tmLoadPos2 = g_tm.loadPos;
+                    const int32_t tmLoadTotal2 = g_tm.loadTotal;
+                    const int32_t tmPlaced2 = g_tm.placedCount;
+                    g_chk.stage = 1;
+                    TmSceneLoad();
+                    const bool tmLoadRefused =
+                        !g_tm.loading &&
+                        g_tm.loadPos == tmLoadPos2 &&
+                        g_tm.loadTotal == tmLoadTotal2 &&
+                        g_tm.placedCount == tmPlaced2;
+                    g_chk.stage = chkWasStage;
+                    Check2(tmLoadRefused &&
+                           g_chk.stage == chkWasStage &&
+                           g_tm.loading == tmWasLoading2);
+                }
                 // Report: capture the boot results for the file
                 // writer (the writer adds the DLS memory backend's
                 // live rows; Run() writes the file again when they
```

---

## CORRECTION — G-03 roadblock deferral revalidation (2026-10-28)

**Origin:** StarkillerVv's review of the delivered G-02+G-03
scope. The original sections above are unchanged; this section
supersedes the Item 5 roadblock row's one incorrect sentence
("The denial watches evaluate a beat later during the
deferral") and records the bounded correction he required
before sign-off. This is a correction within the G-03 scope,
not a new scope.

**New candidate:** NRO SHA-256
`a05b3b8f523b2ecebdd684a33158a98f098da2bcec7d15a3d33fde20ad30ce67`,
925,696 B, ModuleId `a10fc0f6f4aa8d8df1bf5bb1bab95c74db8ef657`.
The stack is now Phase 1 + Phase 2 + G-01 + G-02 + G-03 +
this correction. `FEATURES.md` is untouched (SHA-256
`f7574eb4…`; it still pins `71984a4b…`). The superseded
candidate was `7f6b51c8…`.

### The defect, as stated in the review

In `PursuitDeployTick500()`, the G-03 load guard returns from
the `set > 0` branch before the existing late-denial and
timeout checks. When loading finishes, that branch proceeds
directly to `PursuitDeployPlaceProps()`. Consequently, the
suspect can pass the intended roadblock position while the
scene is loading, yet the deployment can still place the
roadblock after the load finishes. The report's claim that
the denial watches evaluate a beat later was wrong for this
branch as written: the late-denial check
(`PursuitBlockAlong(sp.x, sp.y) > 10.0f`) and the timeout
check (`now - u.depAt > 90000`) live only in the `set == 0`
fall-through, which the `set > 0` branch never reaches — so
on the resume tick, viability was never revalidated and any
denial/timeout condition that matured during the deferral
was skipped entirely.

### The correction — shape B, and why

Of the two acceptable shapes, **shape B** was implemented:
the early return during a load is kept, and on the first
tick after loading clears — strictly before placement, in
the same tick — the branch revalidates. The branch now reads:

1. `if (g_tm.loading) return;` — unchanged. The load gates
   **only the placement step**; while a load is in flight,
   nothing else in the branch runs, exactly as delivered.
2. Late-denial revalidation: `PursuitBlockAlong(sp.x, sp.y)
   > 10.0f` → `PursuitDeployFail("roadblock couldn't get set
   in time")` — the fall-through's own check, condition,
   message, and outcome, in the same relative order.
3. Timeout revalidation: `now - u.depAt > 90000` →
   `PursuitDeployFail("roadblock deployment timed out")` —
   likewise verbatim.
4. Only then `PursuitDeployPlaceProps()`.

The fall-through's third check (`!rolling && set == 0`,
"unit couldn't make it") is not duplicated: it cannot be
true inside the `set > 0` branch by construction. No denial
or timeout condition, threshold, message, or cleanup
function was changed; `PursuitDeployPlaceProps` is
untouched.

**Why not shape A** (checks every tick; failures firing
mid-load): it would require `PursuitDeployFail` →
`PursuitDeployCleanup` to be proven safe while a TM scene
load is in flight. Cleanup releases the deployment's placed
props through the TM placed set — mutating the very registry
`TmLoadTick` is registering into is precisely the
cross-system interference G-03 exists to prevent. In the
stage-1 deferral no props are placed yet, so that particular
call would in practice delete nothing, but proving the whole
cleanup chain load-safe is a broader claim than this
correction needs. Shape B runs **no new code while a load is
in flight** — mid-load behaviour is byte-for-byte the
delivered early return — and failures fire only on a
non-loading tick, in the same environment they have always
fired in. Its diff is also the smaller one: a single hunk in
one function.

**Disclosed behavioural delta, bounded:** the two
revalidations run on every non-loading `set > 0` tick, not
only after an actual deferral. While `set == 0` the same
checks already ran every tick, so a matured denial can only
reach the new code if the first car sets on the very same
500 ms beat the suspect crosses +10 m (or the budget
expires) — and in that single-beat race the fail outcome is
the checks' own documented intent ("Too late: the suspect
reached the spot before any unit could set up") where the
old code placed the composition behind the suspect instead.
No other path changes: with no load involved and no matured
condition, placement proceeds exactly as before.

The in-code comment over the guard was corrected in the same
hunk: it no longer claims the denial watches "evaluate a
beat later"; it states that the load gates only the
placement step, and the new block carries its own correction
comment.

### Exact correction diff

One hunk, `src/backup_pursuit.cpp` only, generated against a
reconstruction of the pre-correction file whose SHA-256
matches the pre-correction manifest byte-for-byte
(`71d3a8d2…`), so the diff is exact:

```diff
--- a/src/backup_pursuit.cpp
+++ b/src/backup_pursuit.cpp
@@ -6100,11 +6100,27 @@
             // G-03: a TM scene load owns the placed set while
             // it runs — the composition waits for a later beat
             // rather than registering into a half-loaded scene.
-            // The stage stays 1 and the cars stay counted, so
-            // placement lands whole on the first beat after the
-            // load finishes; the denial watches below simply
-            // evaluate a beat later until then.
+            // The load gates ONLY the placement step below:
+            // nothing else in this branch runs while it lasts.
             if (g_tm.loading) return;
+            // G-03 correction (2026-10-28 review): a deferral
+            // can outlast the deployment's viability — the
+            // suspect may cross the block plane, or the 90 s
+            // budget may run out, while the load owns the set.
+            // Revalidate on the resume beat, before placing,
+            // with the same two checks (same order, same
+            // outcomes) the set == 0 fall-through below uses;
+            // the third check there (!rolling && set == 0)
+            // cannot be true in this branch by construction.
+            if (PursuitBlockAlong(sp.x, sp.y) > 10.0f) {
+                PursuitDeployFail(
+                    "roadblock couldn't get set in time");
+                return;
+            }
+            if (now - u.depAt > 90000) {
+                PursuitDeployFail("roadblock deployment timed out");
+                return;
+            }
             // The first car is set: the composition goes down
             // and the block stands. Later cars join the line at
             // their park slots on their own arrival.
```

### Manual spike-strip assessment (no edit made)

The same skip-the-checks shape was assessed in
`PursuitStripTick500()` and **does not exist there**. Its
stage-1 flow contains exactly one deadline —
`u.stripDeadline`, evaluated inside the
`!HAS_MODEL_LOADED` branch *before* the G-03 load guard is
reached — and once the model is in, that branch is
unreachable, so no check sits after the guard to be skipped:
the guarded region contains only the placement itself.
There is also no stale-position hazard of the roadblock
kind: the strip's placement point is computed from the
suspect's live coordinates (`CalloutOffset(sp, h, 30.0f, 0)`)
*after* the guard, on the placement tick itself, so a
deferred strip lands relative to where the suspect is then,
not where he was when the deferral began. Assessment only,
per the correction's bounds; no strip change is proposed.

### Regression decision

**No self-test check was added.** The established standard
applies: a check ships only if provably side-effect-free,
and this state machine has no dry-run seam — exercising the
resume path requires a live pursuit, a roadblock deployment
in stage 1 with a unit on scene, and a TM load in flight;
none of that is reachable in the boot idiom without faking
pursuit, backup, and TM state simultaneously. Census is
therefore unchanged (`.campaign/split/census.py` recount:
Check 9, Check1 10, Check2 146, total **165** — identical to
the G-02+G-03 delivery), and **passed=8 stands** (Phase 0
`Check` sites untouched; `src/selftest.cpp` is byte-identical
to the previous candidate, per the manifest below).

**Hardware step instead:** during a pursuit, request a
roadblock and wait until a unit reports set (deployment
pending, `set > 0`). Start loading a large TM scene. While
it loads, let the suspect drive past the intended roadblock
position. When the load finishes, the roadblock must **not**
be placed — expect the dispatch denial ("roadblock couldn't
get set in time") and no composition appearing behind the
suspect. Control case: the same sequence without driving
past (suspect still approaching when the load ends) must
place the composition normally.

### Correction acceptance gates

1. **Builds — byte-identical pair.** `./build-inc.sh build`
   (recompiled exactly 1 unit: `backup_pursuit.cpp`;
   fingerprint audit **5/5 PASS**, signature audit PASS) and
   clean `./build.sh` (audits likewise PASS) both produced
   SHA-256
   `a05b3b8f523b2ecebdd684a33158a98f098da2bcec7d15a3d33fde20ad30ce67`,
   925,696 B, ModuleId
   `a10fc0f6f4aa8d8df1bf5bb1bab95c74db8ef657`; `cmp` confirms
   the incremental and clean artifacts are byte-identical.
   NRO post-checks PASS on both runs.
2. **`TASK_ARREST_PED` census in `src/`: 0** (unchanged).
3. **Tests NRO restored** after the clean build:
   `build/tests/lspdnx-drawsoff-cr03.nro`, SHA-256
   `82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`.
4. **Confined delta.** SHA-256 manifest over all 48 files
   under `src/`, before vs after the correction: **exactly
   one file differs** — `src/backup_pursuit.cpp`
   (`71d3a8d2…` → `746f7367…`). `src/selftest.cpp`,
   `src/core.h`, and all G-02/G-03 surfaces (traffic_manager,
   callouts, core declarations) are byte-identical to the
   `7f6b51c8…` tree. Everything else in the G-02+G-03 scope
   is unchanged.

### Status

Candidate only, stacked (P1 + P2 + G-01 + G-02 + G-03 +
correction). Execution of the corrected resume path is
hardware-side; no runtime passage is claimed. `FEATURES.md`
stays pinned to `71984a4b…`; the weekend run remains the
final acceptance gate for the accumulated candidate, now
`a05b3b8f…`.
