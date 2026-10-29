# G-14 Fix Report — Final hardening package: seven narrow corrections, three documented acceptances (2026-10-29)

**The G-14 package is implemented** under StarkillerVv's GO of
2026-10-29 (inventory accepted; rulings: I-A FIX, I-B1 FIX,
I-B2 ACCEPT, I-B3 ACCEPT, I-C FIX at all three sites plus the
auto-panic residual, I-D1 ACCEPT, I-D2 FIX, I-E CLOSED as
already fixed by G-02/G-03). Seven corrections, each
separately attributable below with its own hunk(s), in
exactly the two authorized files — `src/traffic_manager.cpp`
and `src/backup_pursuit.cpp`. No EMS capacity change, no
vertical filtering, no closure guard, no records-layer work.
Separately attributable candidate stacked on the accepted
baseline `32b18a73`.

Candidate: **9a992f69**
Stack: … + G-12 (ee3366b3) + custody-booking (32b18a73) +
G-14 = **9a992f69**. **The accepted cumulative baseline
REMAINS `32b18a73` until this candidate passes his source
review** (stack discipline). FEATURES.md NOT touched. On
his acceptance of this candidate, the numbered
gameplay-audit campaign closes at source level and the
cumulative Switch hardware test is the only remaining gate.

- NRO: `lspdnx-9a992f69.nro`, 937,984 B, SHA-256
  `9a992f69df794c474da83b3b0cbc8df7b6e704c837e2afc1943ebe759af1effe`,
  ModuleId `051439fe02d60db30fda7b1d6aeee2d4e056904a`
  (size + hash verified on disk at the delivery path after
  copying; the +4,096 B over the baseline is one page and is
  explained segment-by-segment in §4 — not hidden, not a
  build variance).
- Source ZIP: `lspdnx-src-9a992f69.zip` (66 entries,
  integrity-tested, no errors), SHA-256
  `4ca8e118f6b1d3543fe66c03a9e765df07f05f1228f9f744f758a172286e08cc`.
  Extracted in full: its `src/` tree hash-matches the working
  tree on all 48 files.
- Incremental build: fingerprint audit 5/5, signature audit
  PASS; recompiled exactly **2 units** (`traffic_manager.cpp`,
  `backup_pursuit.cpp`); post-checks PASS. Clean
  `./build.sh`: same audits, post-checks PASS. **`cmp` of
  the two NROs: byte-identical**, same ModuleId on both.
- Census: **169, unchanged** (Check 9 / Check1 10 / Check2
  150, recounted with `.campaign/split/census.py`);
  `selftest.cpp` / `selftest.h` are byte-identical in the
  manifest (§3). No new test was added — see the single
  justification in §5. TASK_ARREST_PED (ARR) recount: **0**
  in source, **0** in binary strings. Tests NRO restored
  (`82d2bda5…`).
- Touched files: exactly the two authorized —
  `src/traffic_manager.cpp` (corrections 1–3) and
  `src/backup_pursuit.cpp` (corrections 4–7). The other 46
  of the 48 src files are byte-identical (§3 manifest).

---

## 1. The seven corrections — per-correction diffs

Diffs are produced mechanically against the pre-edit files,
whose SHA-256 values match the §3 before-manifest exactly
(the base files were taken from the accepted candidate's own
source ZIP and hash-verified against the manifest before
diffing), so every hunk below is byte-exact against the
baseline tree, not a transcription. Line numbers in headers
are the pre-change tree's.

### Correction 1 — I-A: barricade model released on the Close Road timeout exit
`src/traffic_manager.cpp`, `TmCloseTick`. The press and the
stage-1 wait re-request the model; the loaded path released
it at spawn; the 5 s timeout exit released it nowhere. The
release now precedes the stage reset; the exit's existing
Notify is untouched.

```diff
@@ -581,6 +589,11 @@
         if (!STREAMING::HAS_MODEL_LOADED(kTmBarricadeModel)) {
             STREAMING::REQUEST_MODEL(kTmBarricadeModel);
             if (now > g_tm.closeDeadline) {
+                // G-14 I-A: match the press's model request on
+                // this exit too — the loaded path releases at
+                // spawn; the timeout path released nowhere.
+                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
+                    kTmBarricadeModel);
                 g_tm.closeStage = 0;
                 Notify("Traffic Manager: barricades unavailable - "
                        "road stays open");
```

### Correction 2 — I-A: barricade model released when Clear cancels a stage-1 closure
`src/traffic_manager.cpp`, `TmClearSet`. The guarded release
fires only when `closeStage == 1` at entry — a stage-2 clear
does not release a second time (the loaded path already
released at spawn). The declaration hunk is part of this
correction: `kTmBarricadeModel` was declared at old :515,
*after* `TmClearSet`, so the constant moves above it (the
same single line, relocated; a pointer comment marks its
old home). No other `TmClearSet` behaviour changes —
barricade object deletion and all other clear semantics are
byte-preserved.

```diff
@@ -441,10 +441,17 @@
     --g_tm.placedCount;
     TmLogSync();
 }
+constexpr uint32_t kTmBarricadeModel = 0xf7752d66u; // prop_barrier_work05
 void TmLoadCancel(); // below; Clear and Delete Last call it
 void TmPlaceCancel(bool silent); // placement section, below
 void TmClearSet(bool announce) {
     TmLoadCancel();
+    // G-14 I-A: a Clear that cancels a stage-1 closure (model
+    // requested, not yet loaded) releases the barricade model
+    // before the stage is forgotten — the loaded path already
+    // released at spawn, so stage 2 must NOT release again.
+    if (g_tm.closeStage == 1)
+        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kTmBarricadeModel);
     g_tm.closeStage = 0; // the closure's props die with the set
     g_tm.closeCount = 0;
     if (g_tm.placing) TmPlaceCancel(true);
@@ -512,7 +519,8 @@
 // NOT owner-flagged: they are the player's own scene props —
 // they save into scenes, and Delete Last / Clear Scene treat
 // them like any placement (Clear also drops this tracking).
-constexpr uint32_t kTmBarricadeModel = 0xf7752d66u; // prop_barrier_work05
+// (kTmBarricadeModel is declared above TmClearSet, which
+// releases it on a stage-1 cancel — G-14 I-A.)
 int32_t TmCloseCatIndex() {
     for (int32_t i = 0; i < kTmCatalogCount; ++i)
         if (kTmCatalog[i].model == kTmBarricadeModel) return i;
```

### Correction 3 — I-D2: zero-registration close exit notifies its failure
`src/traffic_manager.cpp`, `TmCloseTick`. When the registry
fills during the model wait, every registration is refused
and deleted and the tick used to exit at stage 0 with no
Notify at all after "closing the road ahead". The exit now
posts exactly one line, his wording verbatim:
`"Traffic Manager: road closure failed (scene full)"` (the
two C++ literals concatenate to exactly that string).
Successful and partial closures are byte-preserved — a
partial line still posts "road closed" — as are the
press-time headroom test and the model-loaded release.

```diff
@@ -623,6 +636,13 @@
             Notify("Traffic Manager: road closed");
         } else {
             g_tm.closeStage = 0;
+            // G-14 I-D2: every registration was refused (the
+            // set filled during the model wait) — this exit
+            // used to be silent after "closing the road
+            // ahead"; it now names the failure like the
+            // timeout exit does.
+            Notify("Traffic Manager: road closure failed "
+                   "(scene full)");
         }
         return;
     }
```

### Correction 4 — I-B1: the eligible player registers before the NPC loop
`src/backup_pursuit.cpp`, `EmsScanPatients`. A pure
relocation: the player block — eligibility expression,
health threshold (`health * 10 < max * 9`), the
`kEmsClsTreat` registration, the silent `idx >= 0` guard,
the `isPlayer` stamp — is byte-identical, moved from after
the NPC loop to before it, carrying a new G-14 comment. The
NPC loop, the candidate gathering, the dedupe, the
persona/owner stamping, the deceased increment, the 8-cap,
and all medic logic are untouched. Safety of the move,
verified from source: the player can never be registered by
the NPC loop instead — `EmsCandidateAtScene` rejects him
via `EmsIsCrewOrOwned` (`p == playerPed`) — and
`EmsPatientRegister` refuses duplicates regardless, so the
block remains his only door, now first instead of last.

```diff
@@ -3465,6 +3492,26 @@
     const int32_t nc = EmsGatherCandidates(anchor, cand, 24);
     Ped seen[24];
     int32_t ns = 0;
+    // G-14 I-B1: the eligible player registers BEFORE the
+    // NPC loop below. He used to register last of all, so a
+    // registry filled by eight NPCs silently cost him the
+    // advertised treatment slot — and he can never arrive
+    // through the NPC loop instead (EmsCandidateAtScene
+    // excludes the player via EmsIsCrewOrOwned), so this
+    // block is his only door either way.
+    // The player as a patient (INI [Player]:
+    // TreatPlayerInjuries = true, threshold 0.9).
+    if (!ENTITY::IS_ENTITY_DEAD(playerPed, false) &&
+        g_emsn.maxHealth) {
+        const int32_t mh = ENTITY::GET_ENTITY_MAX_HEALTH(playerPed);
+        if (mh > 0 &&
+            ENTITY::GET_ENTITY_HEALTH(playerPed) * 10 < mh * 9) {
+            const int32_t idx =
+                EmsPatientRegister(e.patients, playerPed,
+                                   kEmsClsTreat);
+            if (idx >= 0) e.patients[idx].isPlayer = true;
+        }
+    }
     for (int32_t i = 0; i < nc; ++i) {
         Ped p = cand[i];
         bool dup = false;
@@ -3491,19 +3538,6 @@
         if (pat.personaSlot >= 0) pat.personaOwner = p;
         if (cls == kEmsClsDead) ++e.deceased;
     }
-    // The player as a patient (INI [Player]:
-    // TreatPlayerInjuries = true, threshold 0.9).
-    if (!ENTITY::IS_ENTITY_DEAD(playerPed, false) &&
-        g_emsn.maxHealth) {
-        const int32_t mh = ENTITY::GET_ENTITY_MAX_HEALTH(playerPed);
-        if (mh > 0 &&
-            ENTITY::GET_ENTITY_HEALTH(playerPed) * 10 < mh * 9) {
-            const int32_t idx =
-                EmsPatientRegister(e.patients, playerPed,
-                                   kEmsClsTreat);
-            if (idx >= 0) e.patients[idx].isPlayer = true;
-        }
-    }
 }
```

### Correction 5 — I-C: group package logs the actual dispatched count
`src/backup_pursuit.cpp`, `BackupRequestPackage(false)`.
Both `BackupRequestUnit` results (Ambulance Code 1,
LocalPatrol Code 3 — order and parameters unchanged) are
now counted in the D-F04 shape the panic branch of the same
function already uses, and the log takes the measured count
in place of the constant `2`. The log call's other fields
and shape are preserved; the branch still posts no feed
line, and the per-request named denials are untouched.

```diff
@@ -2512,9 +2512,15 @@
         // PR GroupBackupUnits: Ambulance + LocalPatrol, Code 3
         // response. The ambulance rides the service pattern
         // (quiet, B8) — the patrol car brings the code.
-        BackupRequestUnit(kBkAmbulance, 1, false);
-        BackupRequestUnit(kBkLocalPatrol, 3, false);
-        BackupLog("group", 2, 0);
+        // Count actual dispatches (G-14 I-C, the D-F04 rule
+        // the panic branch above follows): the log reports
+        // what really rolled, not the requested constant 2.
+        int32_t sent = 0;
+        if (BackupRequestUnit(kBkAmbulance, 1, false) >= 0)
+            ++sent;
+        if (BackupRequestUnit(kBkLocalPatrol, 3, false) >= 0)
+            ++sent;
+        BackupLog("group", sent, 0);
     }
 }
```

### Correction 6 — I-C: `BackupDispatchUnits` returns the actual count; both consumers use it
`src/backup_pursuit.cpp`. The helper (file-local — defined
and used only in this file, no header declaration exists to
update) changes from `void` to `int32_t`, counting
successful `BackupRequestUnit` calls; request order and
parameters inside it are unchanged. Consumer (a), callout
auto-dispatch: the log takes the actual count, and the feed
line "Dispatch: backup rolling (auto-dispatch)" — which
used to post *before* the requests ran — now posts after
them and only when `sent > 0`; a fully refused dispatch
leaves only the per-request named denials, exactly as the
panic package leaves it. Consumer (b), suggestion accept:
the log takes the actual count; the suggestion text
("Patrol Code 3 xN") is byte-untouched — it is a
pre-acceptance request description and truthful as such.

```diff
@@ -2790,17 +2801,30 @@
     if (arch == kCoArchA2) return 2;
     return 0;
 }
-void BackupDispatchUnits(int32_t count) {
+// Returns the number of units actually dispatched (G-14
+// I-C): the helper used to discard every request result, so
+// its consumers logged — and announced — the requested
+// count whether or not anything rolled.
+int32_t BackupDispatchUnits(int32_t count) {
+    int32_t sent = 0;
     for (int32_t i = 0; i < count; ++i)
-        BackupRequestUnit(kBkLocalPatrol, 3, false);
+        if (BackupRequestUnit(kBkLocalPatrol, 3, false) >= 0)
+            ++sent;
+    return sent;
 }
 void BackupOnCalloutAccepted(int32_t arch, int32_t code) {
     const int32_t count = BackupAutoCountForArch(arch, code);
     if (count <= 0) return;
     if (g_backupStore && g_backupStore->data.autoDispatch != 0) {
-        Notify("Dispatch: backup rolling (auto-dispatch)");
-        BackupDispatchUnits(count);
-        BackupLog("autodispatch", arch, count);
+        // The feed line follows the requests now and posts
+        // only when at least one unit really rolled (G-14
+        // I-C); a full registry hears only the per-request
+        // named denials, exactly as the panic package leaves
+        // it. The log takes the actual count.
+        const int32_t sent = BackupDispatchUnits(count);
+        if (sent > 0)
+            Notify("Dispatch: backup rolling (auto-dispatch)");
+        BackupLog("autodispatch", arch, sent);
     } else {
         g_bk.suggLive = true;
         g_bk.suggArch = arch;
@@ -2820,8 +2844,11 @@
     if (!BackupSuggestionLive()) return;
     const int32_t count = g_bk.suggCount;
     g_bk.suggLive = false;
-    BackupDispatchUnits(count);
-    BackupLog("suggestion", g_bk.suggArch, count);
+    // The log takes the actual dispatched count (G-14 I-C);
+    // the suggestion text itself stays the pre-acceptance
+    // request description it always was.
+    const int32_t sent = BackupDispatchUnits(count);
+    BackupLog("suggestion", g_bk.suggArch, sent);
 }
```

### Correction 7 — I-C residual: auto-panic base feed line gated on `sent > 0`
`src/backup_pursuit.cpp`, `BackupAutoPanicDispatch` base
branch. The D-F04 fix counted `sent` for this branch's log
but left its feed line unconditional, so "backup rolling"
posted even when every request was denied at a full
registry. The line now gates on the branch's own `sent`,
matching its escalation branch directly above. The log
line and all escalation behaviour are byte-preserved.

```diff
@@ -2642,7 +2648,12 @@
     if (s.pkgNoose &&
         BackupRequestUnit(kBkNooseSWAT, 3, false) >= 0)
         ++sent;
-    Notify("Dispatch: AUTO-PANIC - officer under fire, backup rolling");
+    // G-14 I-C (residual of a D-F04-fixed site): the base
+    // feed line gates on sent > 0 like the escalation branch
+    // above — it used to post even when every request was
+    // denied and nothing rolled.
+    if (sent > 0)
+        Notify("Dispatch: AUTO-PANIC - officer under fire, backup rolling");
     BackupLog("autopanic", 0, sent);
 }
```

**Preserved across all of backup_pursuit.cpp, deliberately:**
every per-request denial feed (`BackupDenyFeed` and its
call sites), request order and dispatch parameters at all
sites, the D-F04-fixed sites' existing counting (panic
package line + log, escalation line + log, base log)
byte-for-byte apart from correction 7's gate, EMS dispatch
logging, and all G-04 / G-10 / G-13 machinery. Preserved
across traffic_manager.cpp: the G-01 load guard, the
G-02/G-03 checked registration and loader counting, the
model-loaded release at spawn, the press-time headroom
test, the success/partial Notify lines, and — per the I-D1
acceptance below — **no `g_tm.loading` guard was added to
Close Road**.

---

## 2. Documented acceptances — adopted as limitations (verbatim)

Recorded from the inventory (§§2e, 5e) as ruled. No code
change accompanies any of them.

**I-B2 — EMS eight-patient registry cap (ACCEPTED):**
*"The EMS patient registry holds 8 patients per incident by
design (kEmsMaxPatients). Casualties beyond the eighth at
the scan moment are not treated or counted in that
incident. Accepted as a capacity limit, in the same class
as the Traffic Manager's 250-prop registry."*

**I-B3 — EMS 2D patient radius (ACCEPTED):**
*"Patient candidacy uses the INI's 50 m PatientRadius as a
2D distance from the incident anchor; vertical separation
is not considered. A vertically separated casualty can be
registered and can stall the incident until its 180 s work
timeout aborts it cleanly. Accepted: the radius is the
inherited Better EMS semantics, the failure is bounded and
reported, and a z-term would change EmsCountCasualties'
fire composition as well."*

**I-D1 — Close Road during a scene load (ACCEPTED):**
*"Close Road may be pressed during a scene load. Both
producers register through the checked path with
delete-on-refusal and truthful counts, so the interaction
is tolerated by construction; a scene load started during
a closure clears the closure's props as ordinary scene
props, by design."*

**I-E — loader / placement capacity accounting: CLOSED.**
Already corrected by G-02/G-03 (candidate `a05b3b8f`,
signed off 2026-10-28) before G-14 was scoped; recorded in
the inventory (§3) so the snapshot bullet is exhausted. No
action in this package.

---

## 3. Build identity + manifest

- Incremental (`./build-inc.sh`): fingerprint audit 5/5,
  signature audit PASS; recompiled exactly
  `traffic_manager.cpp` + `backup_pursuit.cpp`;
  post-checks PASS; NRO `9a992f69…`, 937,984 B.
- Clean (`./build.sh`): fingerprint audit 5/5, signature
  audit PASS; post-checks PASS; NRO `9a992f69…`, 937,984 B.
  **`cmp` of the two NROs: byte-identical.** ModuleId
  `051439fe02d60db30fda7b1d6aeee2d4e056904a` on both.
- 48-file `src/` manifest, before → after (re-verified
  stable after building and zipping). Exactly two lines
  differ:

  | File | Before (32b18a73 tree) | After (9a992f69 tree) |
  |---|---|---|
  | `src/traffic_manager.cpp` | `b25ad03f1f9046a2ec8780a29dc5790857de3c82f8d49a447358375de33933df` | `9a9bbae3a33af04012781c0a3df58e64392c134763ed8d92163f328170bd8404` |
  | `src/backup_pursuit.cpp` | `da2d3604f38fe0d8ac4d6b837aac543fc44a813f127adab0009ab734d030ce97` | `5cf19b991aa64abf48b55c23fc31d77f8cf091b666aec04a89f14dffa3df93cf` |

  The other **46 files are byte-identical**, including
  `selftest.cpp`/`selftest.h` (census basis unchanged) and
  every records, custody, callout, and DLS file (no
  records-layer or collateral work, per the authorization).

## 4. Binary size — the +4,096 B, explained

The candidate is **937,984 B** against the baseline's
933,888 B: a delta of exactly **+4,096 B = one page**. Per
his requirement, the explanation is measured, not asserted:
the NRO segment headers of the two delivered binaries were
parsed and compared.

| Segment | Baseline (32b18a73) extent | Candidate (9a992f69) extent | Δ |
|---|---|---|---|
| text | 0xa5000 | 0xa5000 | 0 |
| rodata | 0x29000 | 0x2a000 | **+0x1000** |
| data | 0x16000 (at offset 0xce000) | 0x16000 (at offset 0xcf000) | 0 (shifted +0x1000) |
| bss | 0x75000 | 0x75000 | 0 |

The whole delta sits in **rodata's page-rounded extent**:
the package's only new string content is correction 3's
Notify literal ("Traffic Manager: road closure failed
(scene full)"); the code-side changes (corrections 1, 2,
4–7) added no strings, and text's rounded extent did not
move at all. The literal's few dozen bytes pushed rodata's
content past the 0x29000 page boundary, so its recorded
extent rounds up one page to 0x2a000 and data shifts by
the same page. Same mechanism class as the custody
candidate's +4,096 B: the size is a page-alignment property
of the content, identical in both builds (incremental and
clean agree byte-for-byte), not a build variance and not
hidden bulk.

## 5. Self-test — why the census stays 169, with no addition

No new self-test was added for any of the seven
corrections, and none is proposed. The single justification,
covering all seven: every correction reports, orders, or
releases **native-side state** — dispatch outcomes from live
`BackupRequestUnit` calls, registration order inside the
native-bound `EmsScanPatients`, streaming residency of a
model — and none of the touched logic is factored behind a
pure seam today, so a boot check could only fabricate the
state it claimed to test (the Phase-1 defect class). The
counting sites follow the tree's own precedent directly:
the D-F04 sites count actual dispatches in this same
function family with no self-test, and corrections 5–7
complete that pattern rather than inventing a new one.
Census recounted after the change: **169** (Check 9 /
Check1 10 / Check2 150); `selftest.cpp` and `selftest.h`
are byte-identical in the §3 manifest.

## 6. Hardware acceptance (pending) — no new rows

No G-14 hardware row is owed. The weekend campaign reuses
its existing EMS, Traffic Manager, backup, and callout
rows, under which these corrections ride:

- **Corrections 5–7 (I-C)** are desk-checkable after any
  session: the returned stations.txt `group` /
  `autodispatch` / `suggestion` / `autopanic` lines can be
  read against the `request` / denial lines around them,
  and correction 6's feed gate is visible in play if a
  full-registry auto-dispatch occurs naturally.
- **Correction 4 (I-B1)** binds only in the ≥ 9-casualty
  overflow conjunction, and **correction 3 (I-D2)** only in
  the registry-fills-during-the-model-wait race: both are
  recorded in advance as **opportunistic / NOT FORCED**
  observations on the existing EMS and TM rows — never to
  be scored as passed without staging them.
- **Corrections 1–2 (I-A)** expose no HUD, feed, or log
  surface (streaming residency is not observable without a
  probe that does not exist); no row is claimed for them.

## 7. State

Source-level status only: this candidate joins the
accepted stack only on his source-review verdict. The
accepted baseline remains **`32b18a73`**; FEATURES.md stays
pinned to `71984a4b`. The documented acceptances in §2
stand as adopted limitations under any verdict on the code,
and the separately tracked rows outside G-14 (the records
rider, the recycled-handle defect, G-07 E/F, the
timer-wrap deferral, parked E-05) are untouched by this
package and not silently resolved by it. On his acceptance,
the numbered gameplay-audit campaign (P1, P2, G-01…G-14,
custody-booking) closes at source level, and the cumulative
Nintendo Switch hardware acceptance is the only remaining
gate.
