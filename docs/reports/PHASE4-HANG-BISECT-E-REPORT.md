# PHASE 4 HANG — BISECT E REPORT (DLS runtime tick off, on the bisect D baseline)

**Status: BUILT and delivered — diagnostic only, joins no stack. Awaits StarkillerVv's one boot.**

## Candidate

- **SHA-256: `b67dc0bad8f085737884f9eed80c415631711a146a5fdd106670ec1c2e368663`**
- ModuleId: `d6635e7cc174732019cef2f9e5744e64da3c1e96`
- File: `lspdnx-b67dc0ba.nro` (hash re-verified on disk after copying)
- ⚠ **Size collision: 1,114,112 B — now a SEVEN-way collision** (`e9838608`, `6be8ac43`, bisect A `57fd04ce`, bisect B `86e42630`, bisect C `5ce3e2d9`, bisect D `52fe9d59`, and this build). SHA-256 is the only distinguisher.

## Why this build exists — the evidence chain in brief

- **Bisect C** (`5ce3e2d9` — boot gate holding the self-test + DLS memory scan until the MP load settles): the "Entering Online" transition **completed** for the first time on a Phase 4 build — then the game **froze hard right after**, when the gate released the heavy load in the world.
- **Bisect D** (`52fe9d59` = C + the scan held for the whole session, self-test released at the gate in full): **still froze, same place** (his boot, 2026-11-08). The scan is therefore *not necessary* for the freeze.
- Desk fact: every Phase 4-added call inside the self-test is a **pure function** (parse / compose / decision — verified by diffing the added call sites `443095a7` → `6be8ac43`). The other suspect never yet exercised in a live world is the **Phase 4 DlsTick runtime**: bisect A cleared it only for the *transition* phase (that build hung at the transition with DlsTick off); in C and D, DlsTick ran live in the world from the settle moment, same as the test.
- Bisect E removes that ambiguity: **scan held + self-test running + DlsTick off.** Whatever the verdict, one suspect is convicted and the other is exonerated — nothing else remains in the frame.

## Baseline and switch

- Baseline = **bisect D exactly**. The tree was verified byte-identical to `lspdnx-src-52fe9d59.zip` (all 63 files) before editing.
- **One added switch, one file: `src/dls_mem.cpp`** (+16 lines, nothing removed):
  - `src/dls_mem.cpp:3626–3640` — comment block + the diagnostic constant `constexpr bool kDlsBisectARuntimeOff = true;` (line 3639). This is bisect A's switch, re-applied; the comment text is updated to this build's baseline (A's comment described the 6be8ac43 context — here the gate and the scan hold from C/D stay in force).
  - `src/dls_mem.cpp:3642` — the first statement of `DlsTick()`:
    `if (kDlsBisectARuntimeOff) return;  // BISECT-E: see note above`
- With the guard, none of `DlsTick`'s body executes: no instance attach/detach handling, no `DlsMemSync` from the tick, no D-pad classifiers, no `DlsSirenTick`, no `DlsPinTick`, no `DlsForceTick` (breathe forcer), no `DlsRunInstance`.
- Caller check: `DlsTick` has exactly **one** caller — `Run()` at `src/core.cpp:2066`. No detach/release path calls it, so this single guard is the whole switch.
- Everything else is bit-for-bit bisect D: MrpdIplTick (ON_ENTER_MP fires frame 1), the boot gate + settle condition + frame-counted fallback, the scan hold (`kBisectDScanHeld`, so `DlsMemTick` is never called), the self-test released at the gate and running **in full** (including its own `DlsAttach` / `DlsResolve` probes — those do not go through `DlsTick`), and the event-driven `DlsMemSync` call sites in `duty.cpp` (untouched, as in A).
- **Intended consequence:** with the scan held *and* the runtime tick off, DLS is fully inert in this build — lights stay stock, stage keys do nothing. Expected, not a bug.
- **Self-test caveat (carried from D):** the self-test executes in full, but any of its checks that depend on the located DLS table may report FAIL in selftest.txt, because the table is never found. The check call sites are all present and unchanged (census 211); this build's verdict is plays vs freezes, not the self-test score.

## Gates

- Incremental (`build-inc.sh`, recompiled exactly 1 unit: dls_mem.cpp) and clean (`build.sh`) **byte-identical** (`cmp` direct) — both `b67dc0ba…`.
- Fingerprint audit **5/5** + signature audit **PASS** + post-build checks **PASS** on both runs.
- Manifest vs the `52fe9d59` snapshot: **only `src/dls_mem.cpp` differs** (+16 lines).
- Self-test census **211 unchanged** (Check 9 + Check1 10 + Check2 192 — call sites; the self-test source is untouched).
- Tests NRO `.campaign/lspdnx-drawsoff-cr03.nro` preserved at `82d2bda5f719…`.
- `TASK_ARREST_PED`: 0 in source, 0 in the built binary.
- The fallback string `gate released by fallback` is present in the built NRO (gate machinery intact).

## How to read the boot

| Outcome | Verdict | Next step |
|---|---|---|
| MP load completes **and the game plays** (no freeze) | **The Phase 4 DlsTick runtime, running in the live world, is the freezer.** The self-test is exonerated. | Next bisect *inside* DlsTick (attach/sync vs classifiers vs siren step / pin / forcer). |
| MP load completes, then the game **still freezes** | **The self-test is the freezer.** Nothing else remains in the frame: scan held, runtime off, test running. | The restructure becomes the fix build: the full suite leaves the automatic boot path (minimal init checks at startup; full regression suite behind a manual trigger). |
| "Entering Online" itself hangs again | Contradicts bisects C and D — report it exactly as seen (with the log). | Re-examine the gate. |

## Run instructions (simple words)

1. Copy `lspdnx-b67dc0ba.nro` and **verify the SHA-256 starts `b67dc0ba`** — seven builds share this file size, the hash is the only way to know you have the right one.
2. Load it manually from the MG menu, the same way as the other boots.
3. "Entering Online" should complete, like it did on bisects C and D. Then **wait — give it a full 30 seconds in the world.**
4. **Frozen screen = still freezes** — note roughly when it froze and kill the game.
5. **It plays = the DLS runtime tick is convicted.** DLS lights will be stock (plain game lights) and the siren stage keys will do nothing in this build — that's expected, DLS is off on purpose.
6. Either way, send **stations.txt zipped** if handy.

## Deliverables

- `~/workspace/lspdnx-b67dc0ba.nro` — the candidate (SHA-256 above).
- `~/workspace/lspdnx-src-b67dc0ba.zip` — source ZIP (`791feb34…`), 67 entries (entry set identical to the baseline ZIP), integrity PASS, contents verified == tree; delta vs the `52fe9d59` snapshot = `src/dls_mem.cpp` only.
- This report in `docs/` and at the workspace root.

Hardware NOT TESTED — this build exists to be booted once, for the plays/freezes verdict.
