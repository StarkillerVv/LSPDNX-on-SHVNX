# Phase 4 — Siren Engage/Disengage Fix Report (2026-11-08)

**Candidate:** `aea1ac1a5f50c49a4f562d791f088c12e3b4a914a70d2aa8c00fe464df660b23`
**Size:** 1,073,152 B — ⚠ **same size as `8d7fbad5`, `e6ec169a`, `0c392834`, `57c954c3` and `bc202227`. SHA-256 is the only distinguisher — verify the hash before copying to the SD card.**
**ModuleId:** `e3d0d4c998b4a0181939c9bc25d4461ed7b80e11`
**Baseline:** `bc202227` (tree verified byte-identical to `lspdnx-src-bc202227.zip` before editing; the breathe `==` fix, `DlsOffModeSirenOff`, and the ALPR ticker guard all confirmed present and untouched).
**Changed files vs baseline:** `src/dls_mem.cpp` only.

## The defect, in plain words

The tap on D-pad Left never turned the siren on. It only changed the stage number and showed the "DLS: N" text — the code that was supposed to switch the siren itself on was never written. The old (pre-Phase 4) rule was "the stages never touch the siren switch; the player starts the siren himself," and the Phase 4 migration kept that rule by accident while changing the controls to the PC DLS scheme, where the tap IS the on switch.

That's why it looked random: if the siren was already running (you'd started it with the game's own control, or it was still on from before), the tap appeared to work. From a cold start — siren fully off — the tap showed the text and did nothing audible. The same hole existed on the other side: holding Left to OFF changed the stage and restored the stock pattern but never switched the siren off, so it kept sounding.

## The change (`src/dls_mem.cpp` only)

- **Tap (DlsDleftCycleTap):** after the stage step, when the new stage is not the OFF state, the set-siren native is available and the siren reads off, the tap now writes `SET_VEHICLE_SIREN(veh, true)` once and logs `siren engage (tap)`. An already-running siren is left alone. Per-stage `mute=`/`yield=` legs keep governing on top — a muted stage engages with its sound muted and its lights burning, exactly as authored.
- **Hold (DlsDleftHoldOff):** on entering the OFF state, when the siren reads on, the hold now writes `SET_VEHICLE_SIREN(veh, false)` once and logs `siren disengage (hold-off)`. Already OFF stays a no-op, as before.
- **Comments:** the §2 siren-runtime header and the CycleTap comment now state the Phase 4 contract honestly — engagement belongs to the tap and the hold (the keys); the stages' legs still never write the siren switch.
- Untouched, as ordered: `DlsOffModeSirenOff` (master-Off hold), the Down/mute classifier, the siren tick's pin writes, table sync.

## Gates

- Incremental (1 unit: dls_mem.cpp) + clean `./build.sh` **byte-identical** (`cmp` direct), both `aea1ac1a…`. Fingerprint **5/5** + signature **PASS** + post-checks **PASS** on both runs.
- Manifest vs `bc202227`: **only `src/dls_mem.cpp`** differs. Census **112 unchanged** (9 + 10 + 93). Host suite re-run: **128 passed, 0 failed** — honest scope note: the host suite covers the pure DLS functions, NOT the live classifier/engagement path, so this fix's proof is the hardware retest below. Tests NRO `82d2bda5…` preserved (not rebuilt — no test sources changed). `TASK_ARREST_PED` **0** in source and binary.

## Retest, in simple words

Verify the file's hash starts `aea1ac1a` first (same size as five earlier builds). Manual load, get in a police car, engine on, siren completely off:

1. **ONE tap of D-pad Left** — the siren turns ON at Stage 1: lights on. Sound follows the stage's own mute — on the Stanier, Stage 1 is authored muted, so Stage 1 is lights without sound; **tap again to Stage 2 and the sound starts.**
2. Keep tapping — the stages cycle and wrap, siren stays on.
3. **HOLD D-pad Left** — the siren turns fully OFF: sound stops and lights go out, not just the stage text.

Carried retests still owed on this same build:

4. **ALPR:** drive in traffic with ALPR on — clear plates no longer appear in the ticker; flagged plates (amber/red) still do, and hits still alert.
5. **DLS Off + hold Left:** with DLS switched Off in the menu and the stock siren sounding, hold Left switches the siren fully off.
6. **Breathe hold:** Stage 1 (Breathe Off), siren on, step out — the lights keep their no-breathe hold while you're on foot by the car (lights only — the driverless siren tone is silenced by the game itself, known scope).

## Deliverables

- NRO: `~/workspace/lspdnx-aea1ac1a.nro` (SHA-256 above, re-verified on disk after copying).
- Source ZIP: `~/workspace/lspdnx-src-aea1ac1a.zip` (`7603fb9f…`) — 70 entries, entry set identical to the baseline ZIP, integrity PASS, contents verified == tree.
- This report: `docs/PHASE4-SIREN-ENGAGE-REPORT.md` (+ root copy).

Hardware NOT TESTED — this build exists for the retests above.
