# PHASE 4 HANG — BISECT D REPORT (scan held for the whole session)

**Status: BUILT and delivered — diagnostic only, joins no stack. Awaits StarkillerVv's one boot.**

## Candidate

- **SHA-256: `52fe9d590a723b039af4b7b830660948fe50407f81a7ac27a6bb0625bf24a797`**
- ModuleId: `413888f88b426655f4dc4f0bc530207b8c695000`
- File: `lspdnx-52fe9d59.nro` (hash re-verified on disk after copying)
- ⚠ **Size collision: 1,114,112 B — now a SIX-way collision** (`e9838608`, `6be8ac43`, bisect A `57fd04ce`, bisect B `86e42630`, bisect C `5ce3e2d9`, and this build). SHA-256 is the only distinguisher.

## Why this build exists

Bisect C (`5ce3e2d9` — boot gate holding the self-test + DLS memory scan until the MP load settles) **split the defect** on StarkillerVv's boot of 2026-11-08: the "Entering Online" transition **completed** for the first time on a Phase 4 build — then the game **froze hard right after**, when the gate opened and the heavy load started in the world. His stations.txt from that boot showed no fallback line (the gate opened via the settle condition), `DLS table: scan=running`, `DLS stage: none written`, and DlsTick live in the world at stage −1: at the last save the scan had started but found nothing yet and no stage apply had landed.

So the freezer is inside the released heavy load — the self-test and/or the scan — executing in the live world, or in what the scan enables the moment it finds the table. Bisect D separates those two: the self-test runs, the scan never does.

## Baseline and switch

- Baseline = **bisect C exactly**. The tree was verified byte-identical to `lspdnx-src-5ce3e2d9.zip` (src/, tools/, build scripts) before editing.
- **One added switch, one file: `src/core.cpp`** (+18/−1 across two hunks):
  - A named constant in the boot-gate block: `constexpr bool kBisectDScanHeld = true;`, with a comment recording the bisect C verdict and this build's reading.
  - The scan's only call site (verified by grep — `DlsMemTick` has exactly one caller) is now:
    `if (g_bootGateOpen && !kBisectDScanHeld) DlsMemTick();`
    With the constant true, `DlsMemTick` is never called in this build: the scan never starts, for the whole session.
- Everything else is bit-for-bit bisect C: MrpdIplTick (ON_ENTER_MP fires frame 1), the gate and its settle condition, the frame-counted fallback, the self-test released at the gate and running **in full**, DlsTick live.
- **Fallback disclosure:** the C fallback ("gate released by fallback" after 5,400,000 frames) still opens the gate for the self-test exactly as in C — but in this build it can never release the scan, because the scan's hold is a separate constant, not the gate. The gate/fallback machinery is otherwise untouched.
- **Intended consequence:** with no scan, the DLS settings table is never located, so **no DLS stage apply can ever land and DLS lights stay stock** in this build. That is expected, not a bug in the test.
- **Self-test caveat:** the self-test executes in full, but any of its checks that depend on the located table may report FAIL in selftest.txt because the table is never found. The check call sites are all present and unchanged (census 211); this build's verdict is boots-and-plays vs freezes, not the self-test score.

## Gates

- Incremental (`build-inc.sh`, recompiled exactly 1 unit: core.cpp) and clean (`build.sh`) **byte-identical** (`cmp` direct) — both `52fe9d59…`.
- Fingerprint audit **5/5** + signature audit **PASS** + post-build checks **PASS** on both runs.
- Manifest vs the `5ce3e2d9` snapshot: **only `src/core.cpp` differs**.
- Self-test census **211 unchanged** (Check 9 + Check1 10 + Check2 192 — call sites; the self-test source is untouched).
- Tests NRO `.campaign/lspdnx-drawsoff-cr03.nro` preserved at `82d2bda5f719…`.
- `TASK_ARREST_PED`: 0 in source, 0 in the built binary.
- The fallback string `gate released by fallback` is present in the built NRO (gate machinery intact).

## How to read the boot

| Outcome | Verdict | Next step |
|---|---|---|
| MP load completes **and the game plays** (no freeze) | **The scan — or the stage apply it enables the moment it finds the table — is the freezer.** The self-test is cleared. | Next bisect: release the scan but block applies, to split scan-vs-apply. |
| MP load completes, then the game **still freezes** | **The self-test is the freezer.** The scan is cleared. | Next bisect inside self-test case 3. |
| "Entering Online" itself hangs again | Contradicts bisect C's boot — report it exactly as seen (with the log). | Re-examine the gate. |

## Run instructions (simple words)

1. Copy `lspdnx-52fe9d59.nro` and **verify the SHA-256 starts `52fe9d59`** — six builds share this file size, the hash is the only way to know you have the right one.
2. Load it manually from the MG menu, the same way as the other boots.
3. "Entering Online" should complete, like it did on bisect C. Then **wait — give it a full 30 seconds in the world.**
4. **Frozen screen = still freezes** — note roughly when it froze (right after load, or some seconds in) and kill the game.
5. **It plays = the scan side is convicted.** DLS lights will be stock (plain game lights) in this build — that's expected, the scan that feeds them is off on purpose.
6. Either way, send **stations.txt zipped** if handy.

## Deliverables

- `~/workspace/lspdnx-52fe9d59.nro` — the candidate (SHA-256 above).
- `~/workspace/lspdnx-src-52fe9d59.zip` — source ZIP (`dca7e903…`), 67 entries (entry set identical to the baseline ZIP), integrity PASS, contents verified == tree; delta vs the `5ce3e2d9` snapshot = `src/core.cpp` only.
- This report in `docs/` and at the workspace root.

Hardware NOT TESTED — this build exists to be booted once, for the plays/freezes verdict.
