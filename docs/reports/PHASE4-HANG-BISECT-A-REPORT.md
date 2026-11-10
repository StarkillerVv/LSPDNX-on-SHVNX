# PHASE 4 HANG — BISECT A REPORT (DLS runtime switched off)

**Status: BUILT — diagnostic only, joins no stack. Awaiting one hardware boot.**

## Candidate

- **SHA-256: `57fd04ce3337b8d69d39de46f839fa68a791ef68e13f07b22c77c7f3fb25a9a0`**
- ModuleId `7711d0d08e8299b9f551e865640353cb1cd06996`
- File: `lspdnx-57fd04ce.nro` (hash re-verified on disk after copying)
- ⚠ **SIZE COLLISION: 1,114,112 B — the same size as `e9838608` AND `6be8ac43`.**
  Three builds now share this size. SHA-256 is the only distinguisher —
  verify it after copying to the card, or the test is void.

## Why this build exists

Diagnostic #2 (`5913222d`) proved the plugin side completes everything —
self-test done, DLS scan found (731/731), MRPD IPL requested — and then
the main loop spins millions of frames with the game timer at 0 and
PlayerReady false: the game never finishes the MP transition. The desk
audits cleared the parser, the sync/forcer/siren guards, and every loop.
This bisect stops guessing: it removes exactly one family — the Phase 4
DLS **runtime** — from the hanging build and changes nothing else.

## Baseline

The tree stood at diagnostic #2 (`5913222d` = 6be8ac43 + instrumentation
in `core.cpp` / `selftest.cpp`). Both files were restored from
`lspdnx-src-6be8ac43.zip`, and the tree was verified **byte-identical to
the 6be8ac43 snapshot** (all 63 snapshot files) before the switch was
applied. Bisect A therefore differs from `6be8ac43` by exactly one switch.

## The switch (one file: `src/dls_mem.cpp`)

- `src/dls_mem.cpp:3626–3637` — comment block + the diagnostic constant
  `constexpr bool kDlsBisectARuntimeOff = true;`
- `src/dls_mem.cpp:3640` — the first statement of `DlsTick()`:
  `if (kDlsBisectARuntimeOff) return;`

`DlsTick()` (dls_mem.cpp:3639) is the per-frame DLS runtime entry that
`Run()` calls at `src/core.cpp:2003`. With the guard, none of its body
executes: no instance attach/detach handling, no `DlsMemSync`, no D-pad
Left/Right duration classifiers (stage cycle / mute / pullover legs), no
`DlsSirenTick`, no `DlsPinTick`, no `DlsForceTick` (breathe forcer), no
`DlsRunInstance`, no indicator handling.

Caller check: `DlsTick` has exactly **one** caller — `Run()`
(core.cpp:2003). No detach/release path calls it, so this single guard
is the whole switch and nothing else loses its teardown.

## What is NOT switched (stays bit-for-bit 6be8ac43)

- **The memory scan** — `DlsMemTick()` (core.cpp:2002, called just before
  `DlsTick`) still runs every frame.
- **The boot self-test, in full** — including its DLS sections, its own
  `DlsAttach` probes (selftest.cpp:1768, :1795 — the self-test calls
  `DlsAttach` directly, not through `DlsTick`), the `DlsResolve` file
  reads, and the 14-file corpus. `selftest.cpp` is byte-identical to the
  6be8ac43 baseline; census unchanged (below).
- **The duty-flow syncs** — `DlsMemSync` also has event-driven call
  sites in `duty.cpp` (:3497, :3710, :3712; duty start / scene paths).
  Those are not the per-frame runtime and are untouched.
- `ProbePhase2Natives()` — `DlsTick`'s own call is skipped with the
  rest of the body, but the probe is idempotent and self-invoked by
  every consumer (custody, duty, ped_menus, pullover, the scan), so
  native availability state is unaffected.

## Gates

- Incremental + clean builds **byte-identical** (`cmp` clean); both
  produced `57fd04ce…`.
- Fingerprint **5/5** + signature audit **PASS** + post-checks **PASS**
  on both runs.
- Manifest vs the 6be8ac43 snapshot (63 files): **only
  `src/dls_mem.cpp` differs** — the switch above, +14 lines, nothing else.
- Self-test census **211 unchanged** (Check 9 + Check1 10 + Check2 192);
  zero self-test changes.
- Tests NRO `.campaign/lspdnx-drawsoff-cr03.nro` = `82d2bda5…` preserved.
- `TASK_ARREST_PED` census **0** in source and binary.

## How to run it (simple words)

1. Copy `lspdnx-57fd04ce.nro` to the card and **check the SHA-256 starts
   `57fd04ce`** — the file size is identical to the two hanging builds,
   so size alone cannot tell them apart.
2. Load it manually from the MG menu, exactly like the other boots.
3. Watch the "Entering Online" screen:
   - If the game loads in (about 10 seconds, like `443095a7`) — it
     **booted**. If handy, send `selftest.txt` + `stations.txt`; not
     required.
   - If it is still on "Entering Online" after **60 seconds**, kill the
     game. No log needed.

## Reading the result

| Outcome | Verdict | Next step |
|---|---|---|
| **BOOTS** (transition completes) | The per-frame DLS **runtime** family is convicted — something `DlsTick` drives every frame is what stops the game finishing the transition. | Bisect inside `DlsTick`: attach/sync vs classifier vs siren-step/forcer, one switch at a time. |
| **STILL HANGS** | The runtime is **cleared** — with `DlsTick` a no-op the game still never finishes, so the blocker is on the test/boot side (the self-test's own DLS probes, the memory scan's write paths, or the boot flow itself). | Bisect the other side: self-test DLS sections / `DlsAttach` probes next. |

## Deliverables

- `lspdnx-57fd04ce.nro` — SHA-256
  `57fd04ce3337b8d69d39de46f839fa68a791ef68e13f07b22c77c7f3fb25a9a0`,
  1,114,112 B, ModuleId `7711d0d08e8299b9f551e865640353cb1cd06996`
- `lspdnx-src-57fd04ce.zip` — SHA-256
  `106b532b9c250a062d61c919b506f3548fb07f708aae251925467abfd2a15304`;
  67 entries (same recipe as the baseline ZIP), integrity-checked,
  contents verified == tree.
- This report in `docs/` and at the workspace root.

Hardware NOT TESTED — this build exists to be booted once, for the
boots / hangs verdict.
