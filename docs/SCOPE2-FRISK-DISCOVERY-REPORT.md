# Scope 2 — Frisk-Based Illegal-Carry Discovery — Build Report

**Date:** 2026-10-30 · **Scope:** Scope 2 of the authorized correction set (combined-audit dispositions, StarkillerVv 2026-10-30)
**Design authority:** `IDCARD-AUDIT.md` Item 2 (DESIGNED; frisk core READY, D1/D2 stopped for ruling)
**Rulings applied:** D1 = **knowledge only** (no automatic charge, no pre-file, no durable flag, no record-format change; the manual File Charge flow stays exactly as shipped) · D2 = **frisk is the only surface** (vehicle search not included) · deterministic self-test for the decision logic approved and required · **named acceptance condition: the `firearm=unlicensed` log marker appears ONLY for a trait-driven firearm discovery, never for an unrelated random handgun result.**

## Candidate

| Field | Value |
| --- | --- |
| Baseline (binary) | `58fe44da` (post-Scope-1 tree; verified on disk before the first edit) |
| Manifest baseline | `lspdnx-src-58fe44da-s1.zip` (tree verified byte-identical to it before editing) |
| Candidate SHA-256 | `5cff0126e9c270c0691cbeee70821f767a50eaf8cf3f6626cc48a6437e6dca49` |
| Size | 987,136 B (same size as baseline — SHA-256 is the distinguisher) |
| ModuleId | `353b8a329cbefcc5a8f376867842af626956c296` |
| File | `~/workspace/lspdnx-5cff0126.nro` |
| Source ZIP | `~/workspace/lspdnx-src-5cff0126.zip`, SHA-256 `a93ea2c4529405a3c4ceb4fa83c11e2525dedab18f8cb940b7fa1ab487cce311`, 66 entries, integrity-tested, changed files verified inside |
| Census | **181** (Check 9 / Check1 10 / Check2 162) — was 180; exactly +1, the new `FriskFirearmFind` table check |
| Gates | incremental + clean `./build.sh` **byte-identical** (cmp direct); fingerprint 5/5 + signature PASS + post-checks PASS on both runs |

## What changed — 4 files

The design's touch set was `pullover.cpp`, `duty.cpp`, `selftest.cpp`. A **fourth file, `src/pullover.h`, changed for declarations only** (disclosed per the delivery rule): it carries the `StopLogFrisk` signature (the marker channel is a parameter, the tree's explicit-channel idiom — the only caller is `StopFrisk`) and the `FriskFirearmFind` seam declaration beside `ScenarioClassify`'s. No other declaration, no constant, no table moved. The 48-file manifest against the s1 snapshot proves these four are the only changed files; the other 44 are byte-identical.

1. **`src/pullover.cpp` — `StopFrisk` + the seam.** The find decision is extracted as the pure, native-free `FriskFirearmFind(carries, licensed, rollSucceeded)` = `carries != 0 && licensed == 0 && rollSucceeded`, defined beside `ScenarioClassify`. `StopFrisk` keeps the shipped structure exactly: the latch (`!SubFriskFound()`), the probe gate (`g_sn.randomInt`), and **one** 25% roll (`GET_RANDOM_INT_IN_RANGE(0, 100) < 25`) — no second roll, no added draw. When the roll succeeds and the seam fires (subject persona via `SubjectPersona()`, `ready`, `carries != 0 && firearmLicensed == 0`), the find is the firearm: `SubFriskFound() = true`, `SubFriskItem() = 0` (the pat table's canonical "a handgun" — no new table row, no new item text), and the press-local `firearmFind` flag is set. When the roll succeeds and the seam does not fire, the shipped random draw runs unchanged. When the roll fails, nothing is found, whatever the traits. Wanted status is not read anywhere in the frisk — no input added. The once-per-encounter latch is untouched: a latched find (truth or random) blocks every later roll identically.
2. **`src/duty.cpp` — `StopLogFrisk`.** One added parameter, `bool firearmUnlicensed`. In the found branch, after the existing `found item=<item>` fields (byte-unchanged), the marker ` firearm=unlicensed` is appended iff the parameter is set. The parameter's only true-valued call path is the truth branch above; the string literal exists at exactly one emission site in the tree (duty.cpp, this function).
3. **`src/selftest.cpp` — one new Check2.** The four-cell table on synthetic inputs: `(1,0,true)` fires; `(1,0,false)`, `(0,0,true)`, `(0,1,true)`, `(1,1,true)` do not. Placed directly after the firearm seed-trait check it depends on.
4. **`src/pullover.h` — declarations only** (above).

**Feed: unchanged.** No `Notify`/`msg.Add` line is added, removed, or altered anywhere in the diff — a truth find posts the shipped `Frisk: found a handgun` composition, indistinguishable in the feed from a random one, exactly as the design specifies (the distinction lives in the log). No §26 text changes; no menu, records, or table changes; no vehicle-search change.

## Acceptance checks — evidence

| # | Check (design + ruling) | Verdict | Proof method |
| --- | --- | --- | --- |
| (i) | Unlicensed carrier + successful roll ⇒ find is item 0 with the log marker | **PASS (source)** | Code trace: `StopFrisk` truth branch sets `SubFriskItem() = 0` and `firearmFind = true`, passed as `StopLogFrisk`'s marker parameter; `StopLogFrisk` appends ` firearm=unlicensed` in the found branch. Seam cell `(1,0,true)` asserted by the new Check2. |
| (ii) | Licensed carrier and non-carrier frisk behaviour byte-identical to shipped across roll outcomes | **PASS (source)** | Diff trace: for seam-false inputs the code executes the shipped statements verbatim (`SubFriskFound() = true; SubFriskItem() = GET_RANDOM_INT_IN_RANGE(0, kClPatDrawCount)` on roll success; nothing on failure). Seam cells `(1,1,true)` and `(0,·,true)` asserted false by the Check2. The only structural difference is the roll's value is bound to a local before branching — same draw, same count, same order. |
| (iii) | Failed roll ⇒ no find regardless of traits | **PASS (source)** | Code trace: both find branches sit under `rollSucceeded`; seam cell `(1,0,false)` asserted false. |
| (iv) | §26 illegal-items answer after the find reads the shipped found-state | **PASS (source)** | Code trace: the truth branch writes the same `SubFriskFound()`/`SubFriskItem()` state the answers read (ped_menus.cpp:3598 reads `SubFriskFound()`); no §26 code touched (diff). |
| (v) | No `RecFileCharge` / booking call added | **PASS (grep)** | Grep-proof below. |
| (vi) | Once-per-stop latch respected — a second frisk does not re-roll the firearm | **PASS (source)** | Code trace: the whole roll block remains under `!SubFriskFound()`; the truth branch sets the latch through the same `SubFriskFound() = true` write as the random branch. |
| (vii) | **Marker exclusivity (his named condition): `firearm=unlicensed` appears ONLY for a trait-driven discovery, never for a random handgun result** | **PASS (source + seam test)** | Three-layer proof: (1) the literal is emitted at exactly one site in the tree (`StopLogFrisk`, duty.cpp), gated on its parameter; (2) the parameter is true only when `StopFrisk`'s press-local `firearmFind` is set, and that flag is assigned `true` at exactly one statement — inside the `FriskFirearmFind(...)` branch; the random-draw branch never touches it; (3) the seam's truth table (Check2) proves the branch is reachable only from the `(carries=1, licensed=0, roll=true)` cell, so a random item-0 draw on any other persona state cannot set it. A repeat press after a latched truth find logs the latched find *without* the marker — the marker denotes the discovery event (this press's trait-driven find), which is the condition's terms. |

### Grep-proof — no filing / booking / write additions (check v, extended)

Every added line of the source diff was scanned for `RecFileCharge`, `RecFileCitation`, `CustodyBook*`, `RecPersonsSave`, `RecEnsure`, `PersonaEnsure*`, persona-field writes (`->carries =`, `->firearmLicensed =`), and vehicle-search symbols (`StopSearchArea`, `VehSearchMark`): **zero matches**. The discovery writes nothing: no charge, no docket entry, no persona mutation, no durable flag, no saved-format change — D1 knowledge-only holds structurally, not by policy comment. The manual File Charge flow (`RecFileCharge`) is untouched and remains the only route to "(F)Possession of Deadly Weapon".

## Build evidence

- **Incremental** (`./build-inc.sh`): recompiled 13 units (the `pullover.h` fan-out: core, selftest, doorlock, tools, records_computelink, traffic_manager, custody, callouts, backup_pursuit, duty, pullover, ped_menus, menu) + relink; fingerprint 5/5, signature PASS, post-checks PASS; NRO `5cff0126…`.
- **Clean** (`./build.sh`): full rebuild; fingerprint 5/5, signature PASS, post-checks PASS; NRO `5cff0126…` — **cmp byte-identical** to the incremental artifact.
- **Census** (`.campaign/split/census.py`): TOTAL 181 (Check 9 / Check1 10 / Check2 162) — baseline 180 + exactly the one new check.
- **Tests NRO**: the tree's preserved copy (`.campaign/lspdnx-drawsoff-cr03.nro`; this tree state has no `build/tests/` path) verified at `82d2bda5…` after the clean build — intact.

## Complete source diff (vs the post-Scope-1 s1 snapshot)

```diff
--- a/src/duty.cpp (s1 baseline)
+++ b/src/duty.cpp
@@ -1094,7 +1094,7 @@
     g_stationLogDirty = true;
 }
 void StopLogFrisk(const char* name, uint32_t model, bool found,
-                  const char* item) {
+                  const char* item, bool firearmUnlicensed) {
     char* line = g_stopLog[g_stopLogHead];
     g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
     if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
@@ -1107,6 +1107,12 @@
     if (found) {
         LogCat(line, len, cap, "found item=");
         LogCat(line, len, cap, item);
+        // The illegal-carry discovery marker (2026-10-30):
+        // the caller sets it ONLY on the truth-driven find
+        // (StopFrisk's FriskFirearmFind branch) — a random
+        // draw of the same item never carries it.
+        if (firearmUnlicensed)
+            LogCat(line, len, cap, " firearm=unlicensed");
     } else {
         LogCat(line, len, cap, "clean");
     }
--- a/src/pullover.cpp (s1 baseline)
+++ b/src/pullover.cpp
@@ -1408,6 +1408,15 @@
         return kShootBranchFoot;
     return kShootBranchStandoff;
 }
+bool FriskFirearmFind(int32_t carries, int32_t licensed,
+                      bool rollSucceeded) {
+    // The discovery decision, in the design's exact terms:
+    // an unlicensed carrier whose pat-down succeeds is found
+    // with his firearm. Wanted state is NOT an input — the
+    // frisk treats wanted and clean unlicensed carriers
+    // identically, as shipped.
+    return carries != 0 && licensed == 0 && rollSucceeded;
+}
 // The flee-exit gate (F5 remedy): precedence is the safety
 // order — a dead / gone ped or a custody claim stops the
 // sequence outright (custody first of all: the remedy never
@@ -3010,10 +3019,32 @@
         Notify("Frisk - stand by the driver");
         return;
     }
-    if (!SubFriskFound() && g_sn.randomInt &&
-        MISC::GET_RANDOM_INT_IN_RANGE(0, 100) < 25) {
-        SubFriskFound() = true;
-        SubFriskItem() = MISC::GET_RANDOM_INT_IN_RANGE(0, kClPatDrawCount);
+    // Illegal-carry discovery (2026-10-30, IDCARD-AUDIT
+    // Item 2): inside the shipped roll/latch structure — the
+    // one 25% roll, no second draw — a successful roll on an
+    // unlicensed carrier finds his firearm (item 0) instead
+    // of drawing. The marker flag is local to this press and
+    // set on the truth branch ONLY, so the log's
+    // firearm=unlicensed marker can never ride a random
+    // item-0 draw. Knowledge only: nothing is filed, flagged
+    // or written by the discovery.
+    bool firearmFind = false;
+    if (!SubFriskFound() && g_sn.randomInt) {
+        const bool rollSucceeded =
+            MISC::GET_RANDOM_INT_IN_RANGE(0, 100) < 25;
+        PersonaRec* p = SubjectPersona();
+        const bool pReady = p && p->ready;
+        if (FriskFirearmFind(pReady ? p->carries : 0,
+                              pReady ? p->firearmLicensed : 0,
+                              rollSucceeded)) {
+            SubFriskFound() = true;
+            SubFriskItem() = 0;
+            firearmFind = true;
+        } else if (rollSucceeded) {
+            SubFriskFound() = true;
+            SubFriskItem() =
+                MISC::GET_RANDOM_INT_IN_RANGE(0, kClPatDrawCount);
+        }
     }
     StrBuf msg;
     msg.Add("Frisk: ");
@@ -3025,7 +3056,8 @@
     const uint32_t m = SubjectLogModel();
     StopLogFrisk(m ? VehicleModelKey(m) : nullptr, m, SubFriskFound(),
                  SubFriskFound() ? kClPatItems[SubFriskItem()].name
-                                 : nullptr);
+                                 : nullptr,
+                 firearmFind);
 }
 // The vehicle-search item pool. Section 18 put the search on
 // this page as one whole-car roll behind its own near-car gate;
--- a/src/pullover.h (s1 baseline)
+++ b/src/pullover.h
@@ -293,7 +293,7 @@
 void StopLogBac(char* line, int& len, int cap, int32_t bac);
 void StopLogBreathalyzer(const char* name, uint32_t model, int32_t bac, int32_t code);
 void StopLogDrugSwab(const char* name, uint32_t model, bool positive);
-void StopLogFrisk(const char* name, uint32_t model, bool found, const char* item);
+void StopLogFrisk(const char* name, uint32_t model, bool found, const char* item, bool firearmUnlicensed);
 void StopLogVehSearch(const char* name, uint32_t model, const char* area, bool found, const char* item);
 bool StopNearStopCar(Ped ped, bool ready);
 void StopRollVehRecord();
@@ -365,6 +365,17 @@
                          bool licensed);
 int32_t ScenarioResidualOutcome(int32_t draw);
 int32_t ScenarioShootBranch(int32_t draw);
+// The illegal-carry discovery decision (2026-10-30,
+// IDCARD-AUDIT Item 2): the pure half of StopFrisk's
+// truth-find branch — the find IS the subject's firearm
+// (pat-table item 0) exactly when the persona carries, holds
+// no valid firearm licence, and the frisk's shipped find
+// roll succeeded. Knowledge only: the discovery files
+// nothing, flags nothing, and writes nothing — the manual
+// File Charge flow is untouched. The self-test drives the
+// four-cell table on synthetic inputs.
+bool FriskFirearmFind(int32_t carries, int32_t licensed,
+                      bool rollSucceeded);
 // The flee-exit gate (F5 remedy, 2026-10-30): the pure half
 // of BOTH exit supervisors — the stop's flee-foot sequence
 // (pullover.cpp) and the pursuit's bail-exit sequence
--- a/src/selftest.cpp (s1 baseline)
+++ b/src/selftest.cpp
@@ -2635,6 +2635,26 @@
                        PersonaSeedCarries(77) &&
                        !PersonaSeedFirearmLicensed(77) &&
                        !PersonaSeedFirearmLicensed(6));
+                // Illegal-carry discovery (2026-10-30):
+                // FriskFirearmFind is the pure half of
+                // StopFrisk's truth-find branch — trait
+                // values and the roll's outcome in, decision
+                // out, no natives: the truth-find fires only
+                // for an unlicensed carrier on a successful
+                // roll; a failed roll finds nothing whatever
+                // the traits; a non-carrier never
+                // truth-finds; a licensed carrier's
+                // successful roll stays the shipped random
+                // draw (no truth-find). This table is also
+                // the log marker's exclusivity proof at the
+                // decision level: firearm=unlicensed is
+                // reachable only through the (1, 0, true)
+                // cell.
+                Check2(FriskFirearmFind(1, 0, true) &&
+                       !FriskFirearmFind(1, 0, false) &&
+                       !FriskFirearmFind(0, 0, true) &&
+                       !FriskFirearmFind(0, 1, true) &&
+                       !FriskFirearmFind(1, 1, true));
                 // F5 remedy (2026-10-30): the flee-exit
                 // gate both exit supervisors share — the
                 // decision over synthetic beat inputs, no
```

## Hardware row (simple words)

On duty, stop an unlicensed carrier — roughly 1 in 8 personas carries, and the unlicensed ones are the wanted-class seeds — and frisk him: when the pat-down succeeds, the find is the handgun and `stations.txt` shows `firearm=unlicensed` on that frisk line. Licensed carriers and everyone else frisk exactly as before, and a lucky random handgun find on anyone else logs **without** the marker. Nothing is charged automatically — File Charge stays manual, exactly as shipped. The boot self-test line count rises by one (181) with passed=8 unchanged.

## Status

Delivered for StarkillerVv's Scope 2 correction review. All seven acceptance checks are source-level PASS (desk evidence: code traces, the seam truth-table check, and the grep-proof); hardware execution is NOT TESTED. The candidate does not join the accepted stack on delivery.
