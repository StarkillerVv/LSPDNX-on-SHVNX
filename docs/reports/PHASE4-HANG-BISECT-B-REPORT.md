# PHASE 4 HANG — BISECT B REPORT (boot self-test attach/apply contact switched off)

**Status: BUILT — diagnostic only, joins no stack. Awaiting one hardware boot.**

## Candidate

- **SHA-256: `86e4263015d603b5ba4b2adab3097383c11b0016d16b7f789f6162c64c6297ab`**
- ModuleId `48b7dd217377a2a7dcc1aa6be7e31ef7d9b1d9fc`
- File: `lspdnx-86e42630.nro` (hash re-verified on disk after copying)
- ⚠ **SIZE COLLISION: 1,114,112 B — the same size as `e9838608`,
  `6be8ac43` AND bisect A `57fd04ce`.** Four builds now share this
  size. SHA-256 is the only distinguisher — verify it after copying
  to the card, or the test is void.

## Why this build exists

Bisect A (`57fd04ce` = 6be8ac43 with the per-frame `DlsTick` runtime
switched off) **still hung** on StarkillerVv's boot of 2026-11-07
16:14. The DLS runtime family is therefore cleared: with `DlsTick` a
no-op the game still never finishes the MP transition. The convicted
zone moves to the load-time side — the work that runs once at load
and persists into the game — and this bisect removes exactly one
family from it: the boot self-test's contact with the DLS
attach/apply machinery. Bisect A's switch is **not** in this build:
the full runtime is on.

This build carries no diagnostic instrumentation (no heartbeats, no
markers): it is the 6be8ac43 source plus the single self-test switch
below.

## Baseline

The tree stood at bisect A (6be8ac43 + the `dls_mem.cpp` guard). All
63 snapshot files were restored from `lspdnx-src-6be8ac43.zip` and
the tree verified **byte-identical to the 6be8ac43 snapshot** before
the switch was applied. Bisect B therefore differs from `6be8ac43`
by exactly the self-test switch — `src/dls_mem.cpp` is byte-identical
to baseline and the bisect A guard string is absent from tree and
binary (grep-verified).

## Pre-switch audit — what the boot test actually reaches

Measured on the restored baseline before editing (call-site census
of `selftest.cpp` against every function defined in `dls_mem.cpp`,
plus a caller census of the write set across the tree):

- The self-test calls **none** of `DlsMemSync`, `DlsMemApplyMode`,
  `DlsMemRestoreApplied` or `DlsMemReleaseAll` directly.
- The write set's only callers in the tree are: `DlsMemSync` ←
  `DlsTick` (dls_mem.cpp:3842, runtime — cleared by bisect A) and the
  garage-scene paths in duty.cpp (:3497, :3710, :3712 — menu-driven,
  not test paths); `DlsMemApplyMode` ← `DlsMemSync` only;
  `DlsMemRestoreApplied` ← `DlsMemSync` + `DlsMemReleaseAll` ←
  `DlsShutdownInstance`. None of these is invoked by the boot test.
- The test's **only** entry point into the attach/apply machinery
  was `DlsAttach` — the two probes below. For the record:
  `DlsAttach` itself performs no table write; it fills the fields of
  the instance handed to it (here a stack-local probe instance with
  veh = 0) and never calls the sync/apply functions. The switch
  removes that sole contact, which is the delta this bisect exists
  to judge: if the hang survives with even the attach calls gone,
  the whole test side is cleared.
- Everything else the test calls from `dls_mem.cpp` is a pure helper
  (compose onto local/synthetic images, siren-step plan, forcer
  locate/decision pures, pin cache/header tests) or a read
  (`DlsMemActiveRate`, report writer only). All of it stays on.

## The switch (one file: `src/selftest.cpp`, +12 / −2 lines)

Two call sites, in the PHASE2 DLS block of `SelfTest::Step()`:

1. **Probe 1** (baseline selftest.cpp:1768):
   `DlsAttach(dlsProbe, 0, &parsedDls4, 1, 0, 1);` — attached the
   probe instance to the legacy parsed config (vehicle 0); the
   `Check2` after it asserts the instance sits at
   `kDlsStageDefault`, the legacy initial stage.
2. **Probe 2** (baseline selftest.cpp:1795):
   `DlsAttach(dlsProbe, 0, &embPolice, 2, 0, 1);` — re-attached the
   same probe to the declared embedded police config; the `Check2`
   after it asserts `kDlsStageOff`, the declared-format initial
   stage (a declared car starts OFF).

Both are replaced by the single assignment `DlsAttach` itself
performs for the one field any later check reads
(dls_mem.cpp:1895, `in.stage = DlsInitialStage(cfg);`):

- `dlsProbe.stage = DlsInitialStage(&parsedDls4);`
- `dlsProbe.stage = DlsInitialStage(&embPolice);`

plus a 12-line comment block at the first site recording the bisect.
Of the other fields the attach writes (veh / cfg / source / sel /
model / settingId / indState), none is read anywhere after the
probes — `dlsProbe` is read only at `.stage` in the probe block, so
nothing else needed stubbing.

**Checks affected: none skipped, none forced.** The three `Check2`s
that touch the probe block (fresh instance at Stage 3 default;
post-probe-1 still at default; post-probe-2 at OFF, alongside the
two direct `DlsInitialStage` assertions that already stood there)
keep identical truth conditions, because the stubbed stage values
are bit-identical to the values the attach produced.

## What is NOT switched (stays bit-for-bit 6be8ac43)

- **The full DLS runtime** — `DlsTick` runs every frame, unguarded
  (bisect A's switch is absent, verified above).
- **The test's `DlsResolve` call** (sheriff, selftest.cpp) — the
  SHVNX file reads stay exercised, per the bisect design.
- All parse / fixture / 14-file corpus / compose-on-synthetic
  checks, the memory scan, and the boot flow.

## Gates

- Incremental + clean builds **byte-identical** (`cmp` clean); both
  produced `86e42630…`. One disclosure: the first incremental pass
  reused a stale cache object (the ZIP restore reset source mtimes,
  so the cache trusted an object from the diagnostic tree) and its
  output differed at the stamp; the mismatch was caught by this cmp
  gate, the incremental cache was wiped, and the rebuilt incremental
  is the byte-identical one reported here.
- Fingerprint **5/5** + signature audit **PASS** + post-checks
  **PASS** on the clean build; audits PASS on the incremental.
- Manifest vs the 6be8ac43 snapshot (63 files): **only
  `src/selftest.cpp` differs** — the switch above.
- Self-test census (`.campaign/split/census.py`): **211 before →
  211 after** (Check 9 + Check1 10 + Check2 192). A drop was
  anticipated in the brief; it does not occur, because no check had
  to be skipped — the probe-feeding checks depended on the attach's
  stage assignment, not on a real apply, and the stub reproduces
  that assignment exactly. The boot report file will therefore
  still headline **passed=8** (expected; hardware will confirm).
- Tests NRO `.campaign/lspdnx-drawsoff-cr03.nro` = `82d2bda5…`
  preserved.
- `TASK_ARREST_PED` census **0** in source and binary.

## How to run it (simple words)

1. Copy `lspdnx-86e42630.nro` to the card and **check the SHA-256
   starts `86e42630`** — the file size is identical to three other
   builds, so size alone cannot tell them apart.
2. Load it manually from the MG menu, exactly like the other boots.
3. Watch the "Entering Online" screen:
   - If the game loads in (about 10 seconds, like `443095a7`) — it
     **booted**. No log needed.
   - If it is still on "Entering Online" after **60 seconds**, kill
     the game. No log needed.

## Reading the result

| Outcome | Verdict | Next step |
|---|---|---|
| **BOOTS** (transition completes) | The boot test's attach/apply contact is convicted — the only delta from the hanging `6be8ac43` is the two `DlsAttach` probes, and removing them lets the transition finish. | Audit the declared compose against the real table layout: what the attach path brings into the load, and where a composed Phase 4 block can land wrong in the real siren settings table. |
| **STILL HANGS** | The test's writes/attach contact are **cleared** too — the self-test now exercises no attach or apply machinery at all, and the hang persists. | Next zone: the file reads the test still performs (`DlsResolve` / `scriptReadFile`) and the remaining boot-side load work. |

## Deliverables

- `lspdnx-86e42630.nro` — SHA-256
  `86e4263015d603b5ba4b2adab3097383c11b0016d16b7f789f6162c64c6297ab`,
  1,114,112 B, ModuleId `48b7dd217377a2a7dcc1aa6be7e31ef7d9b1d9fc`
- `lspdnx-src-86e42630.zip` — SHA-256
  `5a8c0063d14dfac822832fc46cf9fb703b45a61d7e656d98e08906371364628d`;
  67 entries (same recipe as the baseline ZIP), integrity-checked,
  contents verified == tree.
- This report in `docs/` and at the workspace root.

Hardware NOT TESTED — this build exists to be booted once, for the
boots / hangs verdict.
