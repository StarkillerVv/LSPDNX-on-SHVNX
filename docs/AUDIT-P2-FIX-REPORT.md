# Audit Phase 2 — Defensive Fix Report (Findings 1 + 2)

**Date:** 2026-10-27. **Order:** StarkillerVv, explicit GO on Findings
1 + 2 of the Phase 2 audit, per the fix shapes approved in
`docs/AUDIT-PHASE2-TRIAGE.md`. **Scope executed:** exactly those two
findings. Finding 3 (timer wrap) untouched, per the defer order.

**New candidate:** NRO SHA-256
`f930299b75297d7fce3f24086e3e1ed3777d1467c22d709aaf81628cb4407df9`,
925,696 B, ModuleId `b9f9a008073507e58d91086c578ea4d3f5f1d3a1`.
The hash moved off `362e39ee…` deliberately — this is a behaviour
fix, not a refactor. `FEATURES.md` was NOT touched and still pins
`71984a4b…`.

**Candidate relationship — read before the weekend session:** this
NRO stacks on the Phase 1 self-test fix's tree and **contains both
fixes** (Phase 1's non-destructive self-test + this Phase 2
defensive fix; `src/selftest.cpp` carries both, and the Phase 1
guard is intact — see Scope). The weekend's five hardware
acceptance checks therefore exercise **this** build,
`f930299b…` — not `362e39ee…` standalone. There is no longer a
reason to flash `362e39ee…` separately.

---

## The order's boundaries, and how each was honoured

1. **Finding 1 scope** — the four unsigned comparisons applied in
   `DutyStore::Load`'s parse, existing fallback defaults preserved
   (agency 0, station 4, selAgency 0, snapshotState 0); regression
   test covers all-ones and high-bit words under both
   `agencyExplicit` states; the pure-helper extraction was needed
   and is limited to the parse (decision + extent below).
2. **Finding 2 scope** — validation before assignment in
   `H_PersonaSet`; rejection returns failure with no field mutation
   and no `dirty` set; license range 0..5 preserved (Revoked
   included); negative counters and non-binary wanted/identified
   rejected; ranges documented in `api.h`; contraband and pullable
   behaviour unchanged (same two switch lines, verbatim).
3. **Regression coverage** — invalid inputs, unchanged state on
   rejection, and valid boundary values are all covered in the
   boot self-test (design below). The `passed=8` Phase 0 headline
   is preserved by construction: no `Check` call sites were added
   or removed (census below); all new checks are `Check2` in
   stage 3, beside the Phase 1 guard. The Phase 1 fix is intact:
   stages 0–2 are byte-untouched, and the stage-3 Phase 1 guard
   (agency block + citations) is unmodified and still in place
   immediately before the new block.
4. **Scope control** — `records_computelink.cpp` sibling sites NOT
   modified (rider restated at the end); no timer logic, DLS,
   gameplay, or config files touched; no unrelated cleanup. The
   manifest gate below proves the touched set.

**Touched files (4):** `src/core.cpp`, `src/core.h`, `src/api.h`,
`src/selftest.cpp`. The `core.h` addition (a plain struct + one
prototype) is part of the pure-helper extraction, not a fifth
concern: the helper is defined in `core.cpp` beside `DutyStore`,
and the test in `selftest.cpp` cannot call it without the
declaration — the placement follows the tree's own precedent
(`ParseSnapshot` / `SerializeSnapshot` / `CaptureSnapshot` are
declared in `core.h` for the same reason).

---

## Fix 1 — Persisted agency validation (`DutyStore::Load`)

### Before

`Load()` parsed the eight words inline into `g_core`, casting each
word to `int32_t` **before** a one-sided check
(`int32_t(w[1]) < 16 ? … : 0`). A word ≥ `0x80000000` cast negative,
passed the check, and stored negative; with `agencyExplicit` set, a
negative `selAgency` was copied into `agency`, and the loadout
correction indexed `kAgencyLoadouts[agency]` with it (full evidence
in the triage).

### After

The word→selection parse now lives in a pure helper,
`ParseDutyWords(const uint32_t (&w)[8]) -> DutyParsed`, defined in
`core.cpp` immediately before `DutyStore`; `Load()` reads the
record and applies the parsed selection to `g_core` field by
field. The four validated words compare **unsigned, before any
signed conversion**, with the identical fallback defaults:

- `agency = w[1] < 16u ? int32_t(w[1]) : 0`
- `station = w[2] < 11u ? int32_t(w[2]) : 4`
- `selAgency = w[5] < 16u ? int32_t(w[5]) : 0`
- `snapshotState = w[7] <= 2u ? int32_t(w[7]) : 0`

Everything else in the parse is the old logic moved, not reworked:
`onDuty`/`evTotal`/`agencyExplicit` passthrough, the explicit copy
of `selAgency` into `agency`, and the loadout correction — which
now reads the already-validated `d.agency`, so `agency` is in
[0, 15] before any table index under both the direct and the
explicit path. For every record LSPDNX itself can write, the
resulting `g_core` state is identical to the old code's, field for
field (the valid-record regression terms below pin this).

### Pure-helper decision

**Needed — and this is the whole extent.** `DutyStore` is local to
`core.cpp` and `Load()` reads through the SDK's `SavedSettings`
journal on the SD card; there is no seam at which a test can feed
crafted words to the old code, and writing crafted records over
the player's real settings files to reach it would violate the
Phase 1 discipline the order restated. The extraction is exactly:
the parse body moved into `ParseDutyWords` (with the four
comparisons fixed as it moved), an eight-field plain result struct
`DutyParsed` + the prototype declared in `core.h`, and `Load()`
reduced to read → parse → apply. No other logic moved; `Save()`
is untouched.

## Fix 2 — Persona API validation (`H_PersonaSet` + `api.h`)

### Parameter structure (checked first, as ordered)

The handler takes exactly `(ped, field, value)` — **one field per
call**. All-or-nothing is therefore per-call by construction: the
single field's validation runs before its assignment, and a
rejection returns before the `dirty` set, so a call can never
half-apply.

### Before

The switch assigned the caller's value directly for all five
fields; `g_core.dirty = true` and result 1 followed any known
field, whatever the value.

### After

Each validated case checks first and falls through to the existing
failure path on rejection (result preset 0 at handler entry, no
mutation, no dirty) — the refusal shape `H_SetAgency` already
uses in the same handler table:

- `PF_LICENSE`: reject unless `0 <= v <= 5` (5 = Revoked stays
  legitimate, per the documented contract — the triage's
  correction of the audit's 0..4 is preserved).
- `PF_WANTED`, `PF_IDENTIFIED`: reject unless `v` is 0 or 1.
- `PF_CITATIONS`, `PF_TIMES_STOPPED`: reject `v < 0`. **No upper
  bound** — none is documented or implied by any consumer, and
  none was invented.
- `PF_CONTRABAND` (bitmask) and `PF_PULLABLE` (bool coercion):
  **unchanged lines** — every value is valid by construction.

In-range writes are byte-identical in behaviour to before: assign,
`dirty = true`, result 1. The sole in-tree caller (the Phase 1
citations round-trip, value 3 plus restore of a real value) is
in-range and unaffected.

### api.h documentation

The `PersonaField` comments now state the enforced ranges beside
the fields they govern: license 0..5 with the rejection contract
spelled out (bool false, field untouched, dirty not set); wanted /
identified as 0/1 flags that reject any other value; citations /
times-stopped as counters, `>= 0`, no upper bound, negatives
rejected. The header text matches the handler exactly.

---

## Regression test design (all in `src/selftest.cpp`, stage 3)

Placed immediately after the Phase 1 regression guard, before the
report capture — late stage, `Check2` counted, tree idiom. Two
file-scope probe helpers (`PersonaSetRejected`, `PersonaSetApplies`)
keep each counted check to one assertion line, matching how the
existing stage-3 checks are written.

**Finding 1 — crafted duty words (5 checks).** Pure calls to
`ParseDutyWords`; no live state, no settings files, no player
record involved.

| # | Words | Asserts |
|---|---|---|
| 1 | `0xFFFFFFFF` in w[1], w[2], w[5], w[6], w[7]; explicit **off** | agency 0, station 4, selAgency 0, loadoutIdx 0, snapshotState 0; onDuty + evTotal (7) pass through |
| 2 | same, explicit **on** | agency 0 via the selAgency path (the poisoning route), selAgency 0, station 4, snapshotState 0 |
| 3 | `0x80000000` in w[1], w[2], w[5], w[7]; explicit **off** | all four defaults |
| 4 | same, explicit **on** | agency 0, selAgency 0 |
| 5 | valid boundary records | agency word 15 / station 10 / snapshot 2 parse exactly, selAgency 9 stored unapplied (explicit off), evTotal passthrough; explicit-on record lands agency = selAgency (0) with loadoutIdx 4 surviving against agency 0's count of 5 (proves the correction reads the post-explicit agency); loadoutIdx == count (5, agency 0) corrects to 0 |

**Finding 2 — persona validation matrix (7 checks).** Player
persona (ready since stage 2), under the Phase 1
capture → exercise → restore → verify discipline: the five fields
and `g_core.dirty` are captured up front; the captured dirty flag
is put back only after the restore reads back proven. (A
non-player record was the alternative the order allowed; at boot
only the player persona is ensured and generated, and a synthetic
ped handle would produce a not-ready record the handler rightly
refuses — capture→restore on the real record is the tree's
established pattern and the stronger test.)

- Rejections, one check per field — each asserts **all three** of:
  handler returns 0, `PERSONA_GET` reads back the captured value,
  `g_core.dirty` is bit-identical before and after the call:
  license −1 and 6; wanted 2 and −1; identified 2 and −1;
  citations −1; timesStopped −1.
- Boundary applies (one compound check): license 0 and **5**,
  wanted 0 and 1, identified 0 and 1, citations 0, timesStopped 0
  — each returns 1 and reads back as written.
- Restore (one check): all five fields written back to their
  captured values and read back equal; `g_core.dirty == ` captured
  value afterwards.

**Honesty note on execution:** these checks are code-verified —
they compile into the candidate under the tree's `-Werror` flags
and follow the same invoke pattern as the checks that already run
on hardware — but the self-test **executes only on the Switch**.
No runtime exists in this workspace, so no passage is claimed
here; the checks run at the weekend boot like everything else,
and a failure would surface in `selftest.txt` (stage-3 failures
flip the boot notification to FAILED).

## Counted-check census

Recounted with `.campaign/split/census.py` (call sites across
`src/*.cpp` + `src/*.h`, member definitions subtracted):

| | Check | Check1 | Check2 | Total |
|---|---|---|---|---|
| After Phase 1 | 9 | 10 | 132 | **151** |
| After this fix | 9 | 10 | 144 | **163** |

Delta **+12**, itemised: +5 `Check2` duty-word parse checks,
+7 `Check2` persona validation checks (5 rejection + 1 boundary +
1 restore), all in stage 3. `Check` (Phase 0) is unchanged at 9
call sites — the off-duty boot still executes exactly 8 of them,
so **passed=8 stands**.

---

## Acceptance gates

1. **Exact diff + touched files:** the full unified diff of all
   four touched files is appended below. It was generated against
   reconstructed pre-fix files whose SHA-256s match the pre-fix
   manifest byte-for-byte, so the diff is exact, not approximate.
2. **Regression checks:** designed and itemised above; compiled
   under `-Werror`; execution is hardware-side (stated plainly —
   no runtime passage claimed).
3. **Builds — byte-identical pair:**
   - `./build-inc.sh build` (incremental): compiled 15 units
     (every C++ TU includes `core.h`, so the new declaration
     correctly rebuilt the graph), relinked.
   - `./build.sh` (clean reference): full rebuild.
   - Both artifacts: SHA-256
     `f930299b75297d7fce3f24086e3e1ed3777d1467c22d709aaf81628cb4407df9`,
     925,696 B, ModuleId `b9f9a008073507e58d91086c578ea4d3f5f1d3a1`;
     `cmp` confirms byte-identity directly, not only by hash.
   - Fingerprint audit **5/5 PASS**, signature audit PASS, NRO
     post-checks PASS (both runs).
   - `TASK_ARREST_PED` census in `src/`: **0** (unchanged).
   - Tests NRO restored after the clean build:
     `build/tests/lspdnx-drawsoff-cr03.nro`, SHA-256
     `82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`
     (the pre-existing keep-copy hash).
4. **No unrelated changes:** SHA-256 manifest over all 48 files
   under `src/` taken before and after the fix — exactly the four
   touched files differ; the other 44 are byte-identical. In
   particular: `records_computelink.cpp` is untouched (its lines
   72 / 114 still read `int32_t(s[2]) <= 5 ? …` /
   `int32_t(s[3]) <= 5 ? …`), no timer file or timer line appears
   in the diff, and no comment outside the touched blocks was
   overwritten (the one comment extended, in `api.h`, is the field
   documentation the fix itself changes).

## Rider — deliberately left open

The two sibling one-sided-cast sites the triage found in
`src/records_computelink.cpp` — line 72 (durable license,
`int32_t(s[2]) <= 5 ? int32_t(s[2]) : 3`) and line 114 (court-case
state, `int32_t(s[3]) <= 5 ? int32_t(s[3]) : 0`) — are **NOT**
modified by this change, per the order's scope control. They
remain open as a separate optional rider for StarkillerVv's
review (semantic-only impact per the triage: no consumer indexes
with either value).

## Status

Candidate only. `FEATURES.md` stays pinned to `71984a4b…`;
promotion remains blocked until the weekend hardware acceptance
checks pass — now against `f930299b…`, which carries both the
Phase 1 and Phase 2 fixes.

---

## Appendix — exact source diff (all touched files)

```diff
--- a/src/core.cpp
+++ b/src/core.cpp
@@ -199,6 +199,38 @@
            kStoreTagFace == 0x4C585046u;
 }
 
+// The duty-store word parse, factored out of DutyStore::Load so
+// the boot self-test can exercise it against crafted words (the
+// store itself reads through SavedSettings from the SD journal;
+// the test must never write crafted records over the player's
+// real settings). Pure: words in, selection out, no state read
+// but the const loadout table.
+//
+// The range checks compare the UNSIGNED words, before any
+// signed conversion (audit P2, 2026-10-27): the previous form
+// cast first — int32_t(w) < N — so a high-bit word cast negative,
+// passed the one-sided check, and stored negative; with
+// agencyExplicit set, a negative selAgency was then copied into
+// agency, and the loadout correction below (and later consumers)
+// indexed kAgencyLoadouts / kStations with it. Out-of-range
+// words fall back to the same defaults as before.
+DutyParsed ParseDutyWords(const uint32_t (&w)[8]) {
+    DutyParsed d;
+    d.onDuty = w[0] != 0;
+    d.agency = w[1] < 16u ? int32_t(w[1]) : 0;
+    d.station = w[2] < 11u ? int32_t(w[2]) : 4;
+    d.evTotal = w[3];
+    d.agencyExplicit = w[4] != 0;
+    d.selAgency = w[5] < 16u ? int32_t(w[5]) : 0;
+    if (d.agencyExplicit) d.agency = d.selAgency;
+    d.loadoutIdx = int32_t(w[6]);
+    if (d.loadoutIdx < 0 ||
+        d.loadoutIdx >= kAgencyLoadouts[d.agency].count)
+        d.loadoutIdx = 0;
+    d.snapshotState = w[7] <= 2u ? int32_t(w[7]) : 0;
+    return d;
+}
+
 struct DutyStore {
     ScriptHook::Util::SavedSettings<8> store;
     // Schema 2 (phase 1): phase-0 records (4 words, schema 1) fail the
@@ -207,18 +239,15 @@
     void Load() {
         uint32_t w[8]{};
         if (!store.Load(w)) return;
-        g_core.onDuty = w[0] != 0;
-        g_core.agency = int32_t(w[1]) < 16 ? int32_t(w[1]) : 0;
-        g_core.station = int32_t(w[2]) < 11 ? int32_t(w[2]) : 4;
-        g_core.evTotal = w[3];
-        g_core.agencyExplicit = w[4] != 0;
-        g_core.selAgency = int32_t(w[5]) < 16 ? int32_t(w[5]) : 0;
-        if (g_core.agencyExplicit) g_core.agency = g_core.selAgency;
-        g_core.loadoutIdx = int32_t(w[6]);
-        if (g_core.loadoutIdx < 0 ||
-            g_core.loadoutIdx >= kAgencyLoadouts[g_core.agency].count)
-            g_core.loadoutIdx = 0;
-        g_core.snapshotState = int32_t(w[7]) <= 2 ? int32_t(w[7]) : 0;
+        const DutyParsed d = ParseDutyWords(w);
+        g_core.onDuty = d.onDuty;
+        g_core.agency = d.agency;
+        g_core.station = d.station;
+        g_core.evTotal = d.evTotal;
+        g_core.agencyExplicit = d.agencyExplicit;
+        g_core.selAgency = d.selAgency;
+        g_core.loadoutIdx = d.loadoutIdx;
+        g_core.snapshotState = d.snapshotState;
     }
     void Save() {
         const uint32_t w[8] = {g_core.onDuty ? 1u : 0u, uint32_t(g_core.agency),
@@ -577,12 +606,37 @@
     PersonaRec* p = FindPersona(int32_t(c.args[0]));
     if (!p || !p->ready) return;
     const int32_t f = int32_t(c.args[1]), v = int32_t(c.args[2]);
+    // One field per call, validated BEFORE assignment (audit P2,
+    // 2026-10-27; ranges documented in api.h): an out-of-range
+    // value rejects the call — the result stays 0, the field is
+    // untouched, and dirty is not set — the same refusal shape
+    // H_SetAgency uses. License is the ELicenseState enum 0..5
+    // (5 Revoked included); wanted and identified are 0/1 flags;
+    // citations and timesStopped are counters, non-negative with
+    // no documented upper bound, so none is enforced. Contraband
+    // (bitmask) and pullable (bool coercion) accept every value
+    // by construction and stay unvalidated.
     switch (f) {
-        case LxApi::PF_LICENSE: p->license = v; break;
-        case LxApi::PF_WANTED: p->wanted = v; break;
-        case LxApi::PF_CITATIONS: p->citations = v; break;
-        case LxApi::PF_TIMES_STOPPED: p->timesStopped = v; break;
-        case LxApi::PF_IDENTIFIED: p->identified = v; break;
+        case LxApi::PF_LICENSE:
+            if (v < 0 || v > 5) return;
+            p->license = v;
+            break;
+        case LxApi::PF_WANTED:
+            if (v != 0 && v != 1) return;
+            p->wanted = v;
+            break;
+        case LxApi::PF_CITATIONS:
+            if (v < 0) return;
+            p->citations = v;
+            break;
+        case LxApi::PF_TIMES_STOPPED:
+            if (v < 0) return;
+            p->timesStopped = v;
+            break;
+        case LxApi::PF_IDENTIFIED:
+            if (v != 0 && v != 1) return;
+            p->identified = v;
+            break;
         case LxApi::PF_CONTRABAND: p->contraband = uint32_t(v); break;
         case LxApi::PF_PULLABLE: p->pullable = v != 0; break;
         default: return;
--- a/src/core.h
+++ b/src/core.h
@@ -1036,6 +1036,22 @@
 };
 
 
+// Parsed duty-store record (core.cpp): ParseDutyWords validates
+// the persisted words into this selection; DutyStore::Load
+// applies it to g_core, and the boot self-test exercises the
+// parse directly against crafted words (audit P2, 2026-10-27).
+struct DutyParsed {
+    bool onDuty = false;
+    int32_t agency = 0;
+    int32_t station = 4;
+    uint32_t evTotal = 0;
+    bool agencyExplicit = false;
+    int32_t selAgency = 0;
+    int32_t loadoutIdx = 0;
+    int32_t snapshotState = 0;
+};
+DutyParsed ParseDutyWords(const uint32_t (&w)[8]);
+
 // ---------- cross-unit globals + prototypes (split: selftest) ----------
 extern bool g_mrpdMpRan;
 
--- a/src/api.h
+++ b/src/api.h
@@ -42,11 +42,13 @@
     PF_READY = 0,       // record generated and readable
     PF_LICENSE = 1,     // ELicenseState: 0 None, 1 Unlicensed, 2 Expired, 3 Valid, 4 Suspended,
                         // 5 Revoked (written by the Records & Court layer only; generation
-                        // never yields it and the section 19 detection states stay 0-4)
-    PF_WANTED = 2,
-    PF_CITATIONS = 3,
-    PF_TIMES_STOPPED = 4,
-    PF_IDENTIFIED = 5,
+                        // never yields it and the section 19 detection states stay 0-4).
+                        // PERSONA_SET enforces the range: a value outside 0..5 is
+                        // rejected (bool false, field untouched, dirty not set)
+    PF_WANTED = 2,      // 0/1 flag; PERSONA_SET rejects any other value
+    PF_CITATIONS = 3,   // counter, >= 0, no upper bound; PERSONA_SET rejects negatives
+    PF_TIMES_STOPPED = 4, // counter, >= 0, no upper bound; PERSONA_SET rejects negatives
+    PF_IDENTIFIED = 5,  // 0/1 flag; PERSONA_SET rejects any other value
     PF_GENDER = 6,      // 0 male, 1 female
     PF_FIRST_IDX = 7,   // index into the first-name table (by gender)
     PF_LAST_IDX = 8,    // index into the last-name table
--- a/src/selftest.cpp
+++ b/src/selftest.cpp
@@ -106,6 +106,27 @@
     g_core.dirty = g_bootAgencyDirty;
 }
 
+// PERSONA_SET validation probes (audit P2 regression, stage 3):
+// a rejected write returns 0, leaves the field reading back
+// exactly as before, and does not touch g_core.dirty; an accepted
+// write returns 1 and reads back as written.
+static bool PersonaSetRejected(Ped ped, int32_t field, int32_t value,
+                               int32_t expectReadBack) {
+    const bool dirtyBefore = g_core.dirty;
+    const int32_t res = ScriptHook::invoke<int32_t>(
+        LxApi::PERSONA_SET, ped, field, value);
+    const int32_t got = ScriptHook::invoke<int32_t>(
+        LxApi::PERSONA_GET, ped, field);
+    return res == 0 && got == expectReadBack && g_core.dirty == dirtyBefore;
+}
+
+static bool PersonaSetApplies(Ped ped, int32_t field, int32_t value) {
+    return ScriptHook::invoke<int32_t>(LxApi::PERSONA_SET, ped, field,
+                                       value) == 1 &&
+           ScriptHook::invoke<int32_t>(LxApi::PERSONA_GET, ped, field) ==
+               value;
+}
+
 void SelfTest::Step() {
         switch (stage) {
             case 0: {
@@ -2145,6 +2166,161 @@
                 Check2(g_bootCitationsCaptured &&
                        g_bootCitationsRestoreOk &&
                        guardCites == g_bootCitations);
+                // Regression (2026-10-27 audit P2, Finding 1):
+                // the duty-store word parse validates the
+                // UNSIGNED words before any signed conversion, so
+                // a high-bit or all-ones word in an index field
+                // lands on the fallback default instead of casting
+                // negative past a one-sided check — under BOTH
+                // agencyExplicit states (the explicit path is
+                // where a poisoned selAgency used to be copied
+                // into agency). The parse is pure: crafted words
+                // only — the player's real record and settings
+                // files are never touched. The valid-record terms
+                // ride along: boundary values parse exactly, and
+                // the loadout correction still clamps against the
+                // parsed (post-explicit) agency.
+                {
+                    uint32_t dwBad[8]{};
+                    dwBad[0] = 1; dwBad[1] = 0xFFFFFFFFu;
+                    dwBad[2] = 0xFFFFFFFFu; dwBad[3] = 7; dwBad[4] = 0;
+                    dwBad[5] = 0xFFFFFFFFu; dwBad[6] = 0xFFFFFFFFu;
+                    dwBad[7] = 0xFFFFFFFFu;
+                    const DutyParsed pBadOff = ParseDutyWords(dwBad);
+                    Check2(pBadOff.agency == 0 && pBadOff.station == 4 &&
+                           pBadOff.selAgency == 0 &&
+                           pBadOff.loadoutIdx == 0 &&
+                           pBadOff.snapshotState == 0 &&
+                           !pBadOff.agencyExplicit && pBadOff.onDuty &&
+                           pBadOff.evTotal == 7);
+                    dwBad[4] = 1;
+                    const DutyParsed pBadOn = ParseDutyWords(dwBad);
+                    Check2(pBadOn.agencyExplicit && pBadOn.agency == 0 &&
+                           pBadOn.selAgency == 0 && pBadOn.station == 4 &&
+                           pBadOn.snapshotState == 0);
+                    uint32_t dwHi[8]{};
+                    dwHi[1] = 0x80000000u; dwHi[2] = 0x80000000u;
+                    dwHi[5] = 0x80000000u; dwHi[7] = 0x80000000u;
+                    const DutyParsed pHiOff = ParseDutyWords(dwHi);
+                    Check2(pHiOff.agency == 0 && pHiOff.station == 4 &&
+                           pHiOff.selAgency == 0 &&
+                           pHiOff.snapshotState == 0 &&
+                           !pHiOff.agencyExplicit);
+                    dwHi[4] = 1;
+                    const DutyParsed pHiOn = ParseDutyWords(dwHi);
+                    Check2(pHiOn.agencyExplicit && pHiOn.agency == 0 &&
+                           pHiOn.selAgency == 0);
+                    uint32_t dwGood[8]{};
+                    dwGood[0] = 1; dwGood[1] = 15; dwGood[2] = 10;
+                    dwGood[3] = 42; dwGood[4] = 0; dwGood[5] = 9;
+                    dwGood[6] = 0; dwGood[7] = 2;
+                    const DutyParsed pGood = ParseDutyWords(dwGood);
+                    uint32_t dwGoodX[8]{};
+                    dwGoodX[1] = 3; dwGoodX[4] = 1; dwGoodX[5] = 0;
+                    dwGoodX[6] = 4;
+                    const DutyParsed pGoodX = ParseDutyWords(dwGoodX);
+                    uint32_t dwCorr[8]{};
+                    dwCorr[1] = 0; dwCorr[6] = 5;
+                    const DutyParsed pCorr = ParseDutyWords(dwCorr);
+                    Check2(pGood.agency == 15 && pGood.station == 10 &&
+                           pGood.selAgency == 9 && pGood.loadoutIdx == 0 &&
+                           pGood.snapshotState == 2 && pGood.onDuty &&
+                           pGood.evTotal == 42 &&
+                           pGoodX.agencyExplicit && pGoodX.agency == 0 &&
+                           pGoodX.selAgency == 0 && pGoodX.loadoutIdx == 4 &&
+                           pCorr.agency == 0 && pCorr.loadoutIdx == 0);
+                }
+                // Regression (2026-10-27 audit P2, Finding 2):
+                // PERSONA_SET validates before assignment. Every
+                // invalid write below must return 0 and leave the
+                // field AND g_core.dirty untouched; the valid
+                // boundary writes must apply (license 0 and 5 —
+                // Revoked included — the flags at both values,
+                // the counters at 0). The player's real record is
+                // captured first and restored exactly afterwards
+                // (the Phase 1 discipline), the captured dirty
+                // flag put back once the restore is proven.
+                {
+                    const int32_t pvLicense = ScriptHook::invoke<int32_t>(
+                        LxApi::PERSONA_GET, ped,
+                        int32_t(LxApi::PF_LICENSE));
+                    const int32_t pvWanted = ScriptHook::invoke<int32_t>(
+                        LxApi::PERSONA_GET, ped,
+                        int32_t(LxApi::PF_WANTED));
+                    const int32_t pvCites = ScriptHook::invoke<int32_t>(
+                        LxApi::PERSONA_GET, ped,
+                        int32_t(LxApi::PF_CITATIONS));
+                    const int32_t pvStops = ScriptHook::invoke<int32_t>(
+                        LxApi::PERSONA_GET, ped,
+                        int32_t(LxApi::PF_TIMES_STOPPED));
+                    const int32_t pvIdent = ScriptHook::invoke<int32_t>(
+                        LxApi::PERSONA_GET, ped,
+                        int32_t(LxApi::PF_IDENTIFIED));
+                    const bool pvDirty = g_core.dirty;
+                    Check2(PersonaSetRejected(ped,
+                                              int32_t(LxApi::PF_LICENSE),
+                                              -1, pvLicense) &&
+                           PersonaSetRejected(ped,
+                                              int32_t(LxApi::PF_LICENSE),
+                                              6, pvLicense));
+                    Check2(PersonaSetRejected(ped,
+                                              int32_t(LxApi::PF_WANTED),
+                                              2, pvWanted) &&
+                           PersonaSetRejected(ped,
+                                              int32_t(LxApi::PF_WANTED),
+                                              -1, pvWanted));
+                    Check2(PersonaSetRejected(ped,
+                                              int32_t(LxApi::PF_IDENTIFIED),
+                                              2, pvIdent) &&
+                           PersonaSetRejected(ped,
+                                              int32_t(LxApi::PF_IDENTIFIED),
+                                              -1, pvIdent));
+                    Check2(PersonaSetRejected(ped,
+                                              int32_t(LxApi::PF_CITATIONS),
+                                              -1, pvCites));
+                    Check2(PersonaSetRejected(
+                        ped, int32_t(LxApi::PF_TIMES_STOPPED), -1, pvStops));
+                    Check2(PersonaSetApplies(ped,
+                                             int32_t(LxApi::PF_LICENSE),
+                                             0) &&
+                           PersonaSetApplies(ped,
+                                             int32_t(LxApi::PF_LICENSE),
+                                             5) &&
+                           PersonaSetApplies(ped,
+                                             int32_t(LxApi::PF_WANTED),
+                                             0) &&
+                           PersonaSetApplies(ped,
+                                             int32_t(LxApi::PF_WANTED),
+                                             1) &&
+                           PersonaSetApplies(ped,
+                                             int32_t(LxApi::PF_IDENTIFIED),
+                                             0) &&
+                           PersonaSetApplies(ped,
+                                             int32_t(LxApi::PF_IDENTIFIED),
+                                             1) &&
+                           PersonaSetApplies(ped,
+                                             int32_t(LxApi::PF_CITATIONS),
+                                             0) &&
+                           PersonaSetApplies(ped,
+                                             int32_t(LxApi::PF_TIMES_STOPPED),
+                                             0));
+                    const bool pvRestored =
+                        PersonaSetApplies(ped, int32_t(LxApi::PF_LICENSE),
+                                          pvLicense) &&
+                        PersonaSetApplies(ped, int32_t(LxApi::PF_WANTED),
+                                          pvWanted) &&
+                        PersonaSetApplies(ped,
+                                          int32_t(LxApi::PF_CITATIONS),
+                                          pvCites) &&
+                        PersonaSetApplies(ped,
+                                          int32_t(LxApi::PF_TIMES_STOPPED),
+                                          pvStops) &&
+                        PersonaSetApplies(ped,
+                                          int32_t(LxApi::PF_IDENTIFIED),
+                                          pvIdent);
+                    if (pvRestored) g_core.dirty = pvDirty;
+                    Check2(pvRestored && g_core.dirty == pvDirty);
+                }
                 // Report: capture the boot results for the file
                 // writer (the writer adds the DLS memory backend's
                 // live rows; Run() writes the file again when they
```
