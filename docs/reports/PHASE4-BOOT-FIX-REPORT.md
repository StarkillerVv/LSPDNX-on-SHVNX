# PHASE 4 BOOT FIX — MP-load-first sequencing + self-test slimming + host suite

Candidate: **8d7fbad5d763751d19b29571e5f67152d6161381a21d63895260eddd75dabddf**
Size: **1,073,152 B** — a new size; no collision with any earlier
candidate (the 1,114,112 B club is not joined). ModuleId
`1e4bd064543199e3f12a74efb9296b7077b055c5`. Baseline: the Phase 4
tip `6be8ac43` (tree restored from `lspdnx-src-6be8ac43.zip`,
verified byte-identical before editing; no bisect switch of any
kind is carried — no DlsTick guard, no scan hold).

This is a real candidate on the Phase 4 lineage, built to the
hardware convictions: bisect C proved the MP transition completes
when the heavy boot load is held until it settles; bisects D and E
convicted the boot self-test as the in-world freezer (scan held —
still froze; DlsTick off — still froze). StarkillerVv's decision
(2026-11-08): the self-test is too big, the deterministic
batteries don't belong in the boot path, and the "PC pipeline" is
the builder running them host-side as part of the build.

## Change 1 — boot sequencing (bisect C's gate, made permanent)

`src/core.cpp` (+49/−2), `src/core.h` (+6):

- Gate block at `src/core.cpp:1804`: `g_bootGateOpen` +
  frame-counted fallback `kBootGateFallbackFrames = 5400000`
  (90 s at nominal 60 fps; the comment carries the calibration —
  a healthy ~10 s transition is ≤ ~0.7M frames even free-running,
  so the fallback can never fire early; the timer freezes at 0 in
  the transition, so the budget is frames, not time).
- Settle condition, computed once per frame immediately after
  `MrpdIplTick()` (`src/core.cpp:2013–2024`):
  `g_mrpdIplRequested && g_mrpdIplForm != 0 && PlayerReady(ped)` —
  IPL requested, a name form ACTIVE (MrpdIplTick's "MRPD interior
  active" state), player back in the world. The two externs are
  declared at `src/core.h:1107` (definitions already live in
  duty.cpp).
- While the gate is closed, exactly two calls are held:
  `DlsMemTick()` (`src/core.cpp:2049`) and `test.Step()`
  (`src/core.cpp:2093`). ON_ENTER_MP still fires on frame 1;
  every other tick runs as in 6be8ac43. A fallback release logs
  `gate released by fallback` to the station ring with a flush.

## Change 2 — self-test slimming (the fix)

`src/selftest.cpp` (+39/−1901; 3883 → 2021 lines). The block that
stood at 6be8ac43 lines 397–2388 is replaced by a slim boot
presence at lines 397–430:

- **Kept:** stages 0–2 untouched (API/agency/persona plumbing);
  all non-DLS case-3 checks untouched; the minimal DLS presence =
  the embedded police default builds (`valid && lightCount ==
  20`), ONE parser smoke (ParseDlsText over the embedded police
  text via DlsEmbeddedTextFor), and the sheriff DlsResolve source
  check.
- **Restored after review:** three pre-Phase-4 blocks that stood
  inside the old span at 443095a7 and were NOT in the removal
  list — the station-log save-throttle checks (StationLogSaveDue
  ×2), the rt-signature checks (DlsSirenRtSignature ×2), and the
  pin locate cache checks (DlsPinCacheHit + DlsPinHeaderPlausible
  ×2; the cache block's config pointer now reads `&embPolice`
  where the original read the finals block's `&finPolice` — same
  pointer-identity semantics).
- **Removed from the boot path (deleted, not #if'd out):** the
  14-config corpus loop; the parser fixture batteries (fixtures
  1–9 incl. the two Livelights finals) and the declaration edge
  forms; the legacy compose blocks; the declared-format compose
  V2 block; the Stanier bit-exact block; the siren-step / demand
  / stage-step / pullover check batteries; the forcer decision
  batteries (DlsForceDecide / DlsForceLocStep / DlsForceCacheHit
  / DlsForceHeaderPlausible); the DlsAttach probes (the bare
  fresh-instance default-stage Check2 went with them). All of it
  lives on in the host suite (change 3).
- **Report-file consequence, stated plainly:** the PHASE2
  section of selftest.txt loses two rows — `dls cycle slot1
  items=…` and `dls final phases=…` — whose source blocks were
  removed batteries; the capture assignments for their fields
  went with them (the TestReport fields themselves are
  untouched). The PHASE2 rows that remain: `dls police`, `dls
  parser` (now the embedded-text smoke: items=24, dormant= the
  embedded config's own count), `dls sheriff src`, `garage
  stations`.
- **New boot census: 112** (Check 9 + Check1 10 + Check2 93,
  census.py over the tree), down from 211 (Check2 192 → 93).
  The `passed=`/`failed=` headline is structurally unchanged:
  it counts the stage 0–2 `Check` group (9 call sites), which
  was not touched — a healthy boot still headlines **passed=8**
  exactly as before.

## Change 3 — host suite (the PC pipeline)

New durable tool: `tools/host-suite/` (README.md, run.sh,
main.cpp, extract.py, batteries.cpp.inc, shim/core.h,
shim/script.h). Not part of the NRO.

- `run.sh` assembles a scratch build dir from the tree's CURRENT
  `src/dls.cpp` / `dls.h` / `dls_defaults.h` / `dls_mem.h` /
  `core_types.h` every run — the suite can never drift from the
  shipped sources.
- `extract.py` pulls the pure decision/compose functions from
  the tree's current `src/dls_mem.cpp` (compose family legacy +
  V2, DlsSirenStep, DlsSirenApplyLatch, DlsSirenStateLine, the
  forcer pures, DlsAttach, DlsStageStep, DlsModeAuthorsColor +
  their call closure — 25 functions + 16 file-scope constants
  this run) in dependency order.
- `batteries.cpp.inc` is the boot test's own assertion code,
  ported from 6be8ac43's selftest.cpp (lines 397–2388 minus the
  three lag-fix blocks that stayed at boot), `Check2(` →
  `HS_CHECK(`, battery markers at the section boundaries.
- Stubs: no SD card (every scriptReadFile misses → DlsResolve
  lands on the embedded defaults), no natives.

### Results for this build — 128 passed, 0 failed

| Battery | Passed |
| --- | --- |
| embedded + parser fixtures | 29 |
| final configs (Livelights v22 finals) | 5 |
| legacy compose | 17 |
| siren step + demand | 24 |
| attach + initial stage | 6 |
| corpus: 14 embedded defaults | 29 |
| pullover truth table | 1 |
| declaration edge forms | 5 |
| declared compose V2 | 4 |
| Stanier shared corpus (V2 bit-exact) | 3 |
| forcer decisions | 5 |
| **Total** | **128 / 128** |

### Found defect (in the removed test's data, not the parser)

The corpus battery first ran **117 passed / 11 failed**: one
conjunction per config on 11 of 14 configs. Convicted by the
authored XML ground truth (`docs/new-dls-defaults-2026-11-07/`):
the shipped parser's readings and a direct XML count agree on
all 14 × 4 cells (Stage 1/2 steady= masks, Stage 1 phase=/color=
counts); the expectation table baked into 6be8ac43's boot test
was wrong in 13 cells — the colors column read 16 for eleven
configs whose authored counts are 4–14, sheriff2's Stage 2
steady set read 0x2421 for the authored 0x2721 ("1,6,9,10,11,14"),
and policeold2's phases read 6 for the authored 4. The table in
`batteries.cpp.inc` now carries the XML-counted values with a
provenance comment. Consequence worth knowing: **the corpus
check as shipped in 6be8ac43 could never have passed** — on any
completed boot it would have reported the self-test FAILED. No
Phase 4 boot ever produced a readable selftest.txt tail, which
is how it survived. The parser and the embedded defaults are
exonerated by the same evidence.

## Gates

- Incremental + clean (`./build.sh`) **byte-identical** (cmp):
  both `8d7fbad5…`. Fingerprint **5/5** + signature **PASS** +
  post-checks **PASS** on both runs.
- Manifest vs the 6be8ac43 snapshot: only `src/core.cpp`,
  `src/core.h`, `src/selftest.cpp` differ (+ the new
  `tools/host-suite/` files, which are not part of the NRO).
- Tests NRO preserved: `.campaign/lspdnx-drawsoff-cr03.nro` =
  `82d2bda5f719…`. TASK_ARREST_PED: **0** in source and binary.
- Host suite: 128/128 (above).

## What the boot no longer does

At startup the plugin no longer parses 14 configs, walks parser
fixtures and declaration edge forms, composes lighting tables,
or runs the siren/forcer decision batteries — on any frame, in
any world state. It fires the MP load first, waits for the
transition to settle, then runs a 112-check light test and
starts the DLS scan. The 128 deterministic DLS checks run here,
at build time, and their results are in this report.

## Hardware rows (StarkillerVv)

Boot it the usual way (verify SHA-256 `8d7fbad5…`, load manually
from the MG menu):

1. **Boot:** "Entering Online" should complete (first time on a
   full Phase 4 build), you land in the world, the welcome
   screen follows a few seconds later (the test + scan now start
   only after the MP load settles). If it freezes anywhere,
   note exactly where — before/during/after the MP load.
2. **Self-test line:** the boot notification should read PASS;
   selftest.txt headlines passed=8, failed=0, and its PHASE2
   rows are police / parser / sheriff (the cycle and final rows
   are gone by design — see Change 2).
3. **The Phase 4 DLS acceptance pass** (from
   PHASE4-MIGRATION-REPORT.md + PHASE4-YIELD-CORRECTION-REPORT.md):
   tap D-pad Left = siren on at Stage 1, taps cycle 1→2→3 and
   wrap to 1; hold Left = off; hold D-pad Down = mute toggle;
   per-stage pullover= (Stage 3 stock + pullover on the police
   master); yield= governs LSPDNX's internal state only;
   breathe-off stages hold their lights on foot; brightness and
   the steady Stage 2 as authored in the 14 defaults.
4. If the boot hangs at the fallback horizon (~90 s), stations.txt
   will carry `gate released by fallback` — send it zipped.

## Deliverables

- NRO: `lspdnx-8d7fbad5.nro` —
  `8d7fbad5d763751d19b29571e5f67152d6161381a21d63895260eddd75dabddf`,
  1,073,152 B, ModuleId `1e4bd064543199e3f12a74efb9296b7077b055c5`
- Source ZIP: `lspdnx-src-8d7fbad5.zip` —
  `65a91a4b518159d93aa8aa4b92cbef1a468cd8753c032760cf1de28a868a8cc4`,
  70 files (63 baseline + 7 host-suite), integrity PASS,
  contents == tree
- This report: `docs/PHASE4-BOOT-FIX-REPORT.md` (+ root copy)

Hardware NOT TESTED — this candidate exists for the boot verdict
plus the Phase 4 DLS acceptance pass.
