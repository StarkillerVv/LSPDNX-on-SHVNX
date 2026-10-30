# Tier 4 F-1 Correction — Report

**Date:** 2026-10-30 · **Scope:** Tier 3/4 ownership audit F-1 (pilot sheet
timeouts violate the beat-sheet format's mandatory per-beat ceiling),
corrected under StarkillerVv's ruling: **trim the data to the contract —
the [1000, 60000] ceiling is NOT raised.** The shorter maximum wait
before degradation is an intentional gameplay consequence.

**Baseline:** candidate `79b7d1d3` (verified on disk before the first
edit: `build/lspdnx.nro` SHA-256
`79b7d1d318e7d87cb4ecf29164ee46267c26447d546d0c516737438895385d8c`,
987,136 B).

**Candidate:** stacked on `79b7d1d3`.

| Item | Value |
| --- | --- |
| NRO SHA-256 | `58fe44da9c8bad31a724496760df1c51bdf7ace906603676168f5ce69d10fdee` |
| NRO size | 987,136 B (**same size as the baseline — SHA-256 is the only distinguisher**) |
| ModuleId | `3556d13bd5474ed74de67549b5e1772c51a58277` |
| Source ZIP | `lspdnx-src-58fe44da.zip`, SHA-256 `519bc0eafc0ce7f899d68fac1357206b5023108de10df2a65e17375735f42a8b`, 794,482 B, 66 entries (composition identical to the baseline ZIP) |
| Files changed | **src/callouts.cpp ONLY** (see §2 for the selftest.cpp note) |
| Census | **180 UNCHANGED** (Check 9 / Check1 10 / Check2 161) |

---

## 1. What changed — the three beats, every row

The beat-sheet format asserts every row's `timeoutMs` ∈ [1000, 60000]
(`src/callouts.h`: `timeoutMs; // MANDATORY, in [1000, 60000] (prep 3.5)`;
enforced row by row in `CalloutChoreoSelfTest`). Three beats exceeded
it. Each beat's timeout is repeated on every row of the beat (the §4.4
invariant), so each beat is three rows:

| Pilot sheet | Beat | Rows changed | Before | After |
| --- | --- | --- | --- | --- |
| Hostage Situation | 1 (approach) | 3 | 80000 | **60000** |
| Hostage Situation | 4 (resolution) | 3 | 105000 | **60000** |
| Drug Transaction | 3 (resolution) | 3 | 90000 | **60000** |
| **Total** | | **9 rows** | | |

No other sheet row's timeout changed, and nothing else in the sheet
tables changed (mechanical proof in §4(c)). Values 80000/90000 elsewhere
in callouts.cpp (the offer cadence at :1087, the service timeout at
:1328) are unrelated code and were **not** touched — the edits were made
by exact line inside the two sheet tables only, never by global replace.

## 2. The machine self-test expectation — a VALUE correction, not a weakening

**Location note (stated plainly):** the hard-coded 80-second expectation
does **not** live in `src/selftest.cpp`. It lives in
`CalloutChoreoMachineSelfTest()` in **src/callouts.cpp** (the function
at :6047–6107; `src/selftest.cpp:2055–2059` only calls it and wires the
result as a Check2). `src/selftest.cpp` is therefore **byte-identical**
to the baseline, and the whole correction is one file. The audit said
the same (`d8` callouts.cpp:6094).

**What the expectation is:** the machine dry run *advances simulated
time* by the beat's timeout to force the timeout path. The line

```cpp
const int32_t t2 = t + 80000 + 500;
```

jumped the synthetic clock 500 ms past Hostage beat 1's old 80,000 ms
timeout so the tick must take beat 1's timeout answer (Degrade). The
correction adjusts the simulated advance to the corrected data:

```cpp
const int32_t t2 = t + 60000 + 500;
```

That is the entire test change. **The test's structure is untouched:**
same steps (start the sheet, drive beat 0 forward under the synthetic
clock until beat 1 is reached, force beat 1's clock past its timeout,
assert the degrade outcome), same assertions
(`s.sheetIdx != -1` fails, `s.stage != 1` fails — the sheet must clear
and land on the A2 engaged stage), same disclosed data-level fallback
when no live officer ped exists. No equality was converted into a
range, no step dropped or skipped, no tolerance relaxed. Because `t`
holds the time of the tick that entered beat 1 (or later), the elapsed
time at `t2` is at least 60,500 ms — strictly past the corrected
60,000 ms timeout — so the same timeout/degrade path is exercised
end-to-end, exactly as before.

The complete function, as corrected (the only changed line is `t2`):

```cpp
// (6) The Director's machine dry run (prep section 7): native
// free — sheet start state, the timeout path forced through a
// synthetic clock into the degrade posture, and the completion
// path's stage landing. The native-carrying halves (issuance,
// interruption on live actors) are the hardware rows.
bool CalloutChoreoMachineSelfTest() {
    CalloutScene saved = g_co.scene;
    CalloutScene& s = g_co.scene;
    s = CalloutScene{};
    s.used = true;
    int32_t di = -1;
    for (int32_t i = 0; i < kCalloutDescCount; ++i)
        if (kCalloutDescs[i].sheet == 0) di = i;
    if (di < 0) {
        g_co.scene = saved;
        return false;
    }
    s.descIdx = di;
    s.sheetIdx = 0;
    s.arch = kChoreoSheets[0].degradeArch;
    bool ok = true;
    g_choreoLogMute = true; // no stations-log lines from a test
    // Sheet start: the first tick enters beat 0.
    CalloutChoreoTick500(1000);
    if (!s.choreoStarted) {
        // No live officer ped in this environment: the tick
        // stood down at its PlayerReady gate. Fall back to the
        // data-level invariants the tick would have used.
        ok = ChoreoSceneRow(s, kChoreoSheets[0]) != nullptr &&
             ChoreoBeatHasTwin(kChoreoSheets[0], 0) &&
             ChoreoBeatHasTwin(kChoreoSheets[0], 3);
        g_choreoLogMute = false;
        g_testReport.coChoreoOk = ok ? 1 : 0;
        g_co.scene = saved;
        return ok;
    }
    if (s.beatIdx != 0) ok = false;
    // Drive beat 0 forward: whether the sync scene lived
    // (timeout Skip) or died and fell back to its twin (Time
    // advance), the machine must reach beat 1 — it must not
    // hang, whatever the actors are doing.
    int32_t t = 1000;
    for (int32_t k = 0; k < 5 && s.beatIdx != 1 && s.sheetIdx >= 0;
         ++k) {
        t += 7000;
        CalloutChoreoTick500(t);
    }
    if (s.beatIdx != 1 || s.sheetIdx < 0) ok = false;
    // Force beat 1's clock past its timeout: its answer is
    // Degrade — the sheet must hand the scene to the archetype
    // (sheet cleared, stage out of the band, on the A2 engaged
    // stage its degrade target reads).
    const int32_t t2 = t + 60000 + 500;
    CalloutChoreoTick500(t2);
    if (s.sheetIdx != -1) ok = false;
    if (s.stage != 1) ok = false;
    g_choreoLogMute = false;
    g_testReport.coChoreoOk = ok ? 1 : 0;
    g_co.scene = saved;
    return ok;
}
```

Preserved exactly: the `[1000, 60000]` format assertion and every other
assertion in `CalloutChoreoSelfTest`, all choreography mechanics,
ReleaseSlot timing/placement (Hostage beat 4's first row is the
ReleaseSlot row — only its repeated timeout value changed), custody
gates, actor ownership, scene termination. No unrelated cleanup.

## 3. Complete source diff

`src/selftest.cpp`: **no diff** — byte-identical to the baseline
(SHA-256 matches the copy inside `lspdnx-src-79b7d1d3.zip`).

`src/callouts.cpp` — the complete diff against the baseline source
(4 hunks: the three beats + the machine-test advance):

```diff
@@ -214,12 +214,12 @@
     // Beat 1 — the approach: taker aims at the officer, the
     // hostage held; advance when the officer closes to 12 m.
     {1, false, 0, kBeatTaskGeneric, 0, 0, kGenAimAtPlayer, 0, 0,
-     0.0f, kAdvNone, -1, 80000, kAbortDegrade, kAbortDegrade},
+     0.0f, kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
     {1, false, 1, kBeatAnim, "missprologueig_1",
      "idle_loop_femalehostage", 1, 0, 0, 0.0f, kAdvNone, -1,
-     80000, kAbortDegrade, kAbortDegrade},
+     60000, kAbortDegrade, kAbortDegrade},
     {1, false, -1, kBeatWait, 0, 0, 0, 0, 0, 12.0f, kAdvDistLt,
-     0, 80000, kAbortDegrade, kAbortDegrade},
+     0, 60000, kAbortDegrade, kAbortDegrade},
     // Beat 2 — the demand.
     {2, false, 0, kBeatTaskGeneric, 0, 0, kGenFacePlayer, 0, 0,
      0.0f, kAdvNone, -1, 30000, kAbortSkip, kAbortDegrade},
@@ -246,11 +246,11 @@
     // binding rules, taker hands-up; the Callout page's Arrest
     // verb (offered on the final beat) claims him.
     {4, false, 1, kBeatReleaseSlot, 0, 0, 0, 0, 0, 0.0f,
-     kAdvNone, -1, 105000, kAbortDegrade, kAbortDegrade},
+     kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
     {4, false, 0, kBeatTaskGeneric, 0, 0, kGenHandsUp, 60000, 0,
-     0.0f, kAdvNone, -1, 105000, kAbortDegrade, kAbortDegrade},
+     0.0f, kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
     {4, false, -1, kBeatWait, 0, 0, kEvCustodyClaim, 0, 0, 0.0f,
-     kAdvEvent, 0, 105000, kAbortDegrade, kAbortDegrade},
+     kAdvEvent, 0, 60000, kAbortDegrade, kAbortDegrade},
 };
 
 // DRUG TRANSACTION (grade 1 as shipped). Its D7 census came
@@ -289,11 +289,11 @@
     // Beat 3 — resolution: both hands-up on the officer's
     // word; the Callout page's Arrest verb claims the dealer.
     {3, false, 0, kBeatTaskGeneric, 0, 0, kGenHandsUp, 60000, 0,
-     0.0f, kAdvNone, -1, 90000, kAbortDegrade, kAbortDegrade},
+     0.0f, kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
     {3, false, 1, kBeatTaskGeneric, 0, 0, kGenHandsUp, 60000, 0,
-     0.0f, kAdvNone, -1, 90000, kAbortDegrade, kAbortDegrade},
+     0.0f, kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
     {3, false, -1, kBeatWait, 0, 0, kEvCustodyClaim, 0, 0, 0.0f,
-     kAdvEvent, 0, 90000, kAbortDegrade, kAbortDegrade},
+     kAdvEvent, 0, 60000, kAbortDegrade, kAbortDegrade},
 };
 
 constexpr ChoreoSheet kChoreoSheets[] = {
@@ -6091,7 +6091,7 @@
     // Degrade — the sheet must hand the scene to the archetype
     // (sheet cleared, stage out of the band, on the A2 engaged
     // stage its degrade target reads).
-    const int32_t t2 = t + 80000 + 500;
+    const int32_t t2 = t + 60000 + 500;
     CalloutChoreoTick500(t2);
     if (s.sheetIdx != -1) ok = false;
     if (s.stage != 1) ok = false;
```

## 4. Post-edit sheet verification (mechanical)

The two sheet tables were parsed field-by-field (all 34 rows, all 15
fields) before and after the edit:

**(a) Range:** every `timeoutMs` in BOTH pilot sheets is now in
[1000, 60000] — zero out-of-range values (baseline had exactly 9).

**(b) Sums (recomputed from the data, §4.4 cap 240,000 ms):** the
self-test sums each non-twin beat's timeout once. Hostage:
6000 + 60000 + 30000 + 8000 + 60000 = **164,000 ms** (was 229,000).
Drug: 60000 + 10000 + 45000 + 60000 = **175,000 ms** (was 205,000).
Both within the cap. Per-beat timeouts remain single-valued across
each beat's rows (the §4.4 repeat invariant).

**(c) Nothing else moved:** the before/after diff of the sheet-table
region contains exactly the 9 timeout cells of §1 and nothing else;
the full-tree 48-file `src/` manifest before/after differs in exactly
one file, `src/callouts.cpp`
(`7e96760b…` → `0e87a98e…`).

## 5. Self-test verification — the COMPLETE sheet test, not just the range

**The correction satisfies the complete choreography sheet self-test,
not merely its timeout-range assertion.**

Method: every assertion in `CalloutChoreoSelfTest` (callouts.cpp:5900)
was transcribed and executed against the parsed sheet/descriptor data,
for the baseline source and for the corrected source:

| Assertion group | Baseline | Corrected |
| --- | --- | --- |
| Descriptor binding (2 sheet-bearing descriptors of 94; distinct sheets; name match; descriptor arch == sheet degrade target) | PASS | PASS |
| Sheet shape (count == 2; names; beatCount 5/4; pedCount 3/2; vehCount 1/1; grade 2/1) | PASS | PASS |
| Per-row timeout ∈ [1000, 60000] | **FAIL — exactly the 9 rows of §1** | **PASS** |
| Per-beat run timeout consistency (every row repeats the beat's timeout) | PASS | PASS |
| Exactly one scene-level row per beat run; primary run present for every beat | PASS | PASS |
| Slot ranges + cast bounds (ped slots < pedCount, veh slots < vehCount) — the role/cast rules | PASS | PASS |
| Action / advance / event / abort-answer ranges on every row | PASS | PASS |
| Sync rows: never in a twin run, dict+clip present, playback flags == 5 (mod loop bit) | PASS | PASS |
| Twin discipline: every sync beat carries a twin run (Hostage beats 0 and 3) | PASS | PASS |
| Timeout sum ≤ 240,000 per sheet | PASS (229,000 / 205,000) | PASS (164,000 / 175,000) |
| Grade consistency (sync rows present ⇔ grade 2) + exactly one sync sheet (D7) | PASS | PASS |

At baseline the emulation fails on **exactly** the nine timeout-range
rows and nothing else — matching the audit's F-1 — and on the corrected
data **every** assertion passes.

## 6. Predictions (LABELED — hardware NOT run)

The boot self-test outcome remains a **prediction until executed** on
the Switch. Grounded in §5's complete-data verification and §2's
unchanged test structure:

- **PHASE9 choreo sheet line** (`CalloutChoreoSelfTest`):
  **predicted PASS** — flips the audit's predicted FAIL, because the
  corrected data now satisfies every assertion of the test, not only
  the timeout range (§5).
- **PHASE9 choreo machine line** (`CalloutChoreoMachineSelfTest`):
  **predicted PASS** — the dry run's steps and assertions are
  unchanged; its forced-timeout step now advances 60,500 ms past
  beat-1 entry, strictly beyond the corrected 60,000 ms timeout, so
  the same degrade landing (`sheetIdx == -1`, `stage == 1`) is
  reached. (Where no live officer ped exists at test time, the test
  takes its disclosed data-level fallback — twins for beats 0 and 3 —
  which this correction does not touch.)
- Report counters: `choreo sheets=2`, `sync=1`, boot headline
  **passed=8 unaffected** (a different stage from PHASE9).

## 7. Build evidence

| Gate | Incremental (`./build-inc.sh`) | Clean (`./build.sh`) |
| --- | --- | --- |
| Fingerprint audit | 5/5 | 5/5 |
| Signature audit | PASS | PASS |
| Post-checks | PASS | PASS |
| Units recompiled | **1 (callouts.cpp)**, relink | full 18-unit build |
| Resulting NRO | `58fe44da…` | `58fe44da…` |

**Clean vs incremental: byte-identical** (`cmp` direct, no differences).
Census (`.campaign/split/census.py`): Check 9 / Check1 10 / Check2 161
= **180, unchanged** — an expectation value changed inside an existing
check; no check was added or removed. Tests NRO restored after the
clean build: `build/tests/lspdnx-drawsoff-cr03.nro` = `82d2bda5…` ✓.
Source ZIP integrity-tested; `src/callouts.cpp` inside the ZIP is the
corrected file (`0e87a98e…`) and `src/selftest.cpp` inside is
byte-identical to the baseline's.

## 8. Hardware row (simple words)

Boot the build and read the PHASE9 lines in the self-test report: the
two choreo lines should now read **OK** where the audit predicted the
sheet line would read FAIL. Then force-start **Hostage Situation** or
**Drug Transaction** from the Callout Manager and leave a beat
unresolved: the approach beat (Hostage) and the two resolution beats
previously waited 80–105 seconds before falling back — they now fall
back at **60 seconds**. Everything else about the two scenes —
custody, the release beat, the endings — should play exactly as
before.

## 9. Status

Delivered for StarkillerVv's F-1 correction review. This candidate does
**not** join the accepted stack on delivery; `79b7d1d3` remains the
latest scoped-GO candidate until his verdict. Hardware NOT TESTED.
