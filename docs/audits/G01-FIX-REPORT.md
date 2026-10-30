# G-01 Fix Report — Traffic Manager Saved-Scene Protection

**Date:** 2026-10-28. **Order:** StarkillerVv, explicit GO on scope 1 of
his approved gameplay-audit fix order (2026-10-28). **Evidence
baseline:** `docs/GAMEPLAY-AUDIT-TRIAGE.md`, Finding G-01 (CONFIRMED,
plus the second, stronger defect the triage found in the same path).
**Scope executed:** exactly G-01. G-02 / G-03 are scope 2 and are
untouched (proof below).

**New candidate:** NRO SHA-256
`c41fc00fd3d5a645ac647f802f330369a994a051ba94475fd71aba7d586e01d2`,
925,696 B, ModuleId `d8f211b1ff91360b07fb4fe2ab96cf17c6c58efa`.
The hash moved off `f930299b…` deliberately — this is a behaviour
fix, not a refactor. `FEATURES.md` was NOT touched and still pins
`71984a4b…`.

**Stacking note — flagged clearly, as ordered:** this NRO stacks on
the Phase 1 + Phase 2 candidate's tree and **contains all three
fixes** (Phase 1 non-destructive self-test, Phase 2 defensive
validation, and this G-01 guard). **Open question, StarkillerVv's
decision, not made here:** whether the weekend hardware acceptance
now runs against this stacked build `c41fc00f…` or against
`f930299b…` as previously planned. This report takes no position;
promotion remains blocked until the acceptance checks pass against
whichever candidate he designates.

---

## The two defects, and how the single guard closes each

Both defects live in one reachable menu sequence: **Load a scene,
then choose Save Scene (same slot) before the load finishes**
(`TmSceneLoad` does not close the menu; page-10 rows dispatch
unconditionally).

**(a) Partial-save data loss.** `TmSceneSave()` serialized the live
placed registry — during a load, exactly the spawned-so-far subset —
and wrote it with `seq = slotSeq + 1` to the journal file that does
not hold the newest record, making the partial scene the slot's
newest record. The complete saved scene survived only as the stale
journal entry, and later loads read the partial record first.

**(b) Shared scratch-buffer corruption (the stronger defect).**
Save and load share one scratch buffer, `g_tmRecs[250]`. The load
tick reads its remaining records from `g_tmRecs[loadPos]`; a
mid-load save overwrites that array from index 0 as it serializes.
So the save did not merely persist a partial scene — it corrupted
the in-flight load's remaining records in memory too.

**The guard closes both at the only point that can:** the entry of
`TmSceneSave()`. With the guard, a save can never execute while
`g_tm.loading` is true, so it can neither write a journal record
from a half-spawned registry (a) nor touch `g_tmRecs` while the
load tick is reading it (b). No other code path writes scene
records, so no second guard is needed for G-01. (Whether Load and
Clear need the symmetric treatment is G-03's question, deliberately
not decided here.)

## The change — `TmSceneSave()` before / after

**Before:** the function opened with `TmInit()` /
`ProbeTmNatives()`, then tested only `placedCount <= 0`. It never
tested `g_tm.loading`.

**After:** a loading guard is the **first statement** of the
function (full diff in the Appendix):

```cpp
void TmSceneSave() {
    if (g_tm.loading) {
        Notify("Traffic Manager: a scene is still loading");
        return;
    }
    TmInit();
    ProbeTmNatives();
    // ... rest of the function byte-identical to before
}
```

Everything below the guard is unchanged: for every save attempted
while no load is in flight, the records written, the journal
rotation, the bookkeeping updates, and the feed messages are
exactly today's behaviour.

## Refusal surfacing — precedent in the tree

The refusal uses `Notify()` with the **verbatim wording of the
existing loading refusal** in the same file: `TmPlaceStart()`
(`src/traffic_manager.cpp`) already refuses with
`Notify("Traffic Manager: a scene is still loading")` when
`g_tm.loading` is set. `Notify()` (the feed ticker post) is Traffic
Manager's universal refusal surface — every TM refusal in the file
("nothing placed to save", "scene is full (250 props)", "object
natives unavailable", "fleet test running…") uses it; TM has no
silent-log-only refusal idiom to match instead. The player is told
the save was refused, why, in the same words the mod already uses
for the same condition.

## Placement proof (acceptance gate 2)

The guard precedes **every** store interaction reachable from
`TmSceneSave`, by construction — it is the function's first
statement:

1. `TmInit()` — itself performs store interaction on first call
   (`g_tmStore->Load()`, `TmSlotDiscover()` file reads) — is
   *below* the guard.
2. The registry walk that fills `g_tmRecs` (the corruption vector
   of defect (b)) is below the guard.
3. `TmSceneSerialize()` and the function's only store write,
   `scriptSaveFile(...)` (the journal append of defect (a)), plus
   the `slotSeq/slotHas/slotCount/slotFile` bookkeeping updates,
   are all below the guard.

A call with `g_tm.loading == true` can therefore execute exactly
three things: the flag test, the refusal `Notify`, and the return.
No store read or write, no registry access, no disturbance of the
in-flight load's state (`loadPos`, `loadTotal`, `g_tmRecs` all
untouched).

## Regression coverage (acceptance gate: regression checks)

**Decision: a boot self-test check IS included** — one `Check2` in
stage 3, beside the Phase 1 guard and the Phase 2 blocks (plus a
file-scope prototype for `TmSceneSave` in `selftest.cpp`: the
function has no header declaration — it is reached only from
traffic_manager.cpp's own menu dispatch — so the test TU declares
it where the test lives; no header was touched).

**Design.** The check captures the observable TM state (current
slot's `slotSeq/slotHas/slotCount/slotFile`, `loadPos`,
`loadTotal`, `placedCount`), raises `g_tm.loading`, calls the real
`TmSceneSave()`, and asserts every captured value reads back
exactly, the flag still raised; the flag is then restored to its
captured prior value and that restore is asserted too. The flag is
plain TM state, not user data.

**Safety proof — why invoking the real save path is safe here.**
Two independent layers, both verified from the code:

- *Guard-first ordering.* As proven above, a raised-flag call
  provably reaches no store interaction at all — the journal write
  is unreachable code on this path, not merely an unlikely one.
  The player's real scene slots cannot be written by this call.
- *Boot-state layer.* Even in the hypothetical where the guard
  were bypassed, at boot the placed registry can only contain
  save-skipped owned dressing (callout / pursuit / checkpoint
  entries, which the save's copy loop skips), so an unguarded call
  would serialize zero records and return at the existing
  "nothing placed to save" check — still no journal write.

**Honest limits.**

- The check is code-verified (compiles under `-Werror`, follows the
  established stage-3 idiom) but **executes only on the Switch**;
  no runtime passage is claimed. A failure would surface in
  `selftest.txt` and flip the boot notification to FAILED.
- Disclosed side effect: the probe's refusal posts the refusal
  feed line once during the boot test ("Traffic Manager: a scene
  is still loading"), ahead of the usual self-test PASS line. It
  is the identical line a real refused save produces; it is kept
  because it is also the proof the refusal path — not some other
  early return — is what fired.
- The check's terms are `&&`-joined pure reads evaluated *after*
  the single side-effecting call, so the short-circuit caveat from
  the Phase 2 review does not hide any probe here: the call always
  executes; a failure would name this check, and every term is a
  state comparison, none of them an action that could be skipped.
- Menu-sequence reachability (a human pressing Save mid-load) is a
  flow property; it remains hardware-side and is covered by the
  steps below.

**Counted-check census** (recounted with
`.campaign/split/census.py`):

| | Check | Check1 | Check2 | Total |
|---|---|---|---|---|
| After Phase 2 fix | 9 | 10 | 144 | **163** |
| After this fix | 9 | 10 | 145 | **164** |

Delta **+1**: the single G-01 `Check2` in stage 3. No `Check`
(Phase 0) call sites were added or removed — **passed=8 stands**.

## Acceptance gates

1. **Exact diff + touched files.** The full unified diff (2 files,
   92 lines) is appended verbatim in the Appendix. It was generated
   against reconstructed pre-fix files whose SHA-256s match the
   pre-fix manifest byte-for-byte (`traffic_manager.cpp
   81567405…`, `selftest.cpp 65a89a83…`), so the diff is exact.
   SHA-256 manifest over all 48 files under `src/`, before vs
   after: **exactly 2 files differ** — `src/traffic_manager.cpp`,
   `src/selftest.cpp`; the other 46 are byte-identical.
2. **Guard placement proof.** See "Placement proof" above: guard
   is the first statement; every store interaction in the function
   is below it.
3. **Builds — byte-identical pair.** `./build-inc.sh build`
   (recompiled exactly the 2 touched units: `traffic_manager.cpp`,
   `selftest.cpp`) and clean `./build.sh` both produced SHA-256
   `c41fc00fd3d5a645ac647f802f330369a994a051ba94475fd71aba7d586e01d2`,
   925,696 B, ModuleId `d8f211b1ff91360b07fb4fe2ab96cf17c6c58efa`;
   `cmp` confirms byte-identity directly. Fingerprint audit **5/5
   PASS**, signature audit PASS, NRO post-checks PASS (both runs).
   `TASK_ARREST_PED` census in `src/`: **0**. Tests NRO restored
   after the clean build: `build/tests/lspdnx-drawsoff-cr03.nro`,
   SHA-256 `82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`.
4. **G-02 / G-03 surfaces untouched — explicit statement.**
   `src/backup_pursuit.cpp` (home of `PursuitDeployOutcomes`) is
   byte-identical per the manifest. Inside the one changed TM
   file, the diff is a **single hunk at the head of
   `TmSceneSave()`**; `TmRegisterPlaced`, `TmLoadTick`,
   `TmPlaceConfirm`, `TmClearSet`, `TmSceneLoad`, and
   `TmLoadCancel` are all outside that hunk and unchanged.
   Registration capacity, the `void` register contract, placement
   confirmation, load/deployment isolation, strip-handle
   protection, and checkpoint reconcile all remain exactly as
   triaged — scope 2, awaiting their own authorization.

## Hardware test steps (StarkillerVv — SAFE version)

Per the auditor's handling note, do **not** test this against a
valued saved scene. Use a disposable slot:

1. Flash candidate `c41fc00f…` (it contains the Phase 1, Phase 2,
   and G-01 fixes). Boot: confirm the self-test still reports
   **passed=8**; expect one "Traffic Manager: a scene is still
   loading" feed line during the boot test — that is the G-01
   probe firing its refusal, disclosed in this report.
2. Pick a **disposable** scene slot. Place a large-ish set of
   props (100+ makes the load window easy to catch) and Save;
   note the count in the "scene N saved (N props)" line.
3. Choose Load on that slot, and **while the load is running**,
   immediately choose Save Scene on the same slot. Expected feed
   line: "Traffic Manager: a scene is still loading" — and no
   save. Let the load finish; it should complete with its normal
   "scene loaded - N placed" line (this also proves defect (b)
   did not corrupt the load).
4. Clear the scene, then Load the same slot fresh: the loaded
   prop count must match the count from step 2 — proving no
   partial overwrite reached the slot's journal.
5. With no load in flight, Save once more: the usual "scene N
   saved (N props)" line must appear — ordinary saves are
   unchanged.

## Status

Candidate only. `FEATURES.md` stays pinned to `71984a4b…`;
promotion remains blocked until the weekend hardware acceptance
passes — against whichever candidate StarkillerVv designates (see
the stacking note at the top).

---

## Appendix — exact source diff (2 files)

```diff
--- a/src/traffic_manager.cpp
+++ b/src/traffic_manager.cpp
@@ -630,6 +630,20 @@
 
 // ---------- scene save / load ------------------------------------------------
 void TmSceneSave() {
+    // G-01 (2026-10-28 gameplay audit): never save while a scene
+    // load is in flight. The save serializes the live registry —
+    // during a load that is only the spawned-so-far subset — and
+    // writes it as the slot's newest journal record, destroying
+    // the complete saved scene; it also walks the shared
+    // g_tmRecs scratch buffer the load tick is still reading,
+    // corrupting the in-flight load itself. This guard is the
+    // first statement, before TmInit / any store interaction, so
+    // a refused save provably writes nothing and leaves the load
+    // untouched. Wording mirrors TmPlaceStart's loading refusal.
+    if (g_tm.loading) {
+        Notify("Traffic Manager: a scene is still loading");
+        return;
+    }
     TmInit();
     ProbeTmNatives();
     const int32_t slot = g_tm.sceneSlot;
--- a/src/selftest.cpp
+++ b/src/selftest.cpp
@@ -71,6 +71,11 @@
 static bool g_bootCitationsCaptured = false;
 static bool g_bootCitationsRestoreOk = false;
 
+// TmSceneSave has no header prototype — it is reached only from
+// traffic_manager.cpp's own menu dispatch. The G-01 regression
+// in stage 3 calls it directly, so its declaration lives here.
+void TmSceneSave();
+
 static void CaptureAgencySelection() {
     g_bootAgency = g_core.agency;
     g_bootSelAgency = g_core.selAgency;
@@ -2321,6 +2326,54 @@
                     if (pvRestored) g_core.dirty = pvDirty;
                     Check2(pvRestored && g_core.dirty == pvDirty);
                 }
+                // Regression (2026-10-28 gameplay audit, G-01):
+                // TmSceneSave refuses while a scene load is in
+                // flight — a mid-load save used to persist the
+                // spawned-so-far registry as the slot's newest
+                // journal record (destroying the complete saved
+                // scene) and to overwrite the g_tmRecs scratch
+                // buffer the load tick was still reading. The
+                // guard is the FIRST statement of TmSceneSave,
+                // before TmInit and every store interaction, so
+                // with the flag raised the only statements the
+                // call can execute are the flag test, the refusal
+                // Notify, and the return — provably no store
+                // write and no registry access, which is what
+                // makes this direct call safe against the
+                // player's real scene slots. (Second layer: at
+                // boot the registry can only hold save-skipped
+                // owned dressing, so even a hypothetical
+                // unguarded call would serialize zero records.)
+                // The flag is plain TM state, not user data; it
+                // is captured and restored exactly. The check
+                // asserts the refusal disturbed nothing
+                // observable: the slot's journal bookkeeping,
+                // the in-flight load counters, and the placed
+                // count all read exactly as before the call.
+                {
+                    const bool tmWasLoading = g_tm.loading;
+                    const int32_t tmSlot = g_tm.sceneSlot;
+                    const uint32_t tmSeq = g_tm.slotSeq[tmSlot];
+                    const bool tmHas = g_tm.slotHas[tmSlot];
+                    const int32_t tmCount = g_tm.slotCount[tmSlot];
+                    const int32_t tmFile = g_tm.slotFile[tmSlot];
+                    const int32_t tmLoadPos = g_tm.loadPos;
+                    const int32_t tmLoadTotal = g_tm.loadTotal;
+                    const int32_t tmPlaced = g_tm.placedCount;
+                    g_tm.loading = true;
+                    TmSceneSave();
+                    const bool tmRefused =
+                        g_tm.loading &&
+                        g_tm.slotSeq[tmSlot] == tmSeq &&
+                        g_tm.slotHas[tmSlot] == tmHas &&
+                        g_tm.slotCount[tmSlot] == tmCount &&
+                        g_tm.slotFile[tmSlot] == tmFile &&
+                        g_tm.loadPos == tmLoadPos &&
+                        g_tm.loadTotal == tmLoadTotal &&
+                        g_tm.placedCount == tmPlaced;
+                    g_tm.loading = tmWasLoading;
+                    Check2(tmRefused && g_tm.loading == tmWasLoading);
+                }
                 // Report: capture the boot results for the file
                 // writer (the writer adds the DLS memory backend's
                 // live rows; Run() writes the file again when they
```
