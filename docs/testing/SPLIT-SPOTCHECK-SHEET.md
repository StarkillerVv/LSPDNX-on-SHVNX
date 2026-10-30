# Main.cpp split — consolidated hardware spot-check sheet

Updated 2026-10-26: re-pinned to the current build. The split was
pure code motion: every step gated green in the build pipeline
(audits 5/5 + signature PASS, byte-identical double build, zero
warnings, self-test census unchanged, Run() tick order unchanged).
The duplicated-table fix then landed on top of the split's final
build, and every Phase 2 header-extraction step and every
dependency-graph gate P1–P8 since has reproduced the current NRO
byte-identically — so booting the current build and running the
list once covers the split, the table fix, Phase 2 and P1–P8 in a
single session. (P9 has made no source changes — it is inventory
only, still unauthorized — so nothing about P9 rides on this boot.)
These spot-checks are the batched hardware glance — four
checkpoints were defined during the split (after the records,
backup, pullover and final steps); the checks are identical each
time, so one run of the final list covers all four.

Build to install:
- CURRENT: `71984a4bb6e4`, 921,600 B, ModuleId
  `3220d858e638f4b60eac43175640479922ced22b` — `build/lspdnx.nro`,
  FEATURES-pinned. Verify by hash after copying to SD; the
  superseded split-final build below has a different size and
  must not be used for this sheet.

Superseded checkpoint builds (history only — do not install):
- After step 4 (records): `c9a21379ef1f`, 1,007,616 B
- After step 8 (backup/pursuit): `7687cb99da88`, 1,011,712 B
- After step 12 (pullover): `c502f3cc3569`, 1,019,904 B
- Split FINAL (step 16, pre-table-fix): `b79e30d9ac31`,
  1,019,904 B — superseded by `71984a4b` above.

## Per boot, glance at

1. **Self-test headline**: boot log / selftest.txt shows
   `passed=8 failed=0`, and the counted PHASE lines match the
   shipped 5fafac50 run (149 counted Check/Check1/Check2 call
   sites in source, per FEATURES.md; no PHASE line missing or
   newly failing).
2. **DLS stage walk** (Stanier): a fresh car starts at Stage 3
   (stock). Cycle DLS: feed reads `DLS: 0` → `DLS: 1` → `DLS: 2` →
   `DLS: 3` → `DLS: 0`. Default config Stage 0 = the steady
   Stanier look (all siren lamps steady, tails off). On a
   `siren="off"` stage the lights stay on, audio stays muted and
   traffic does NOT yield (has_siren_on off) — unchanged from the
   lag-fix build.
3. **One pullover**: start a stop, open the Traffic Stop page
   (D-pad Right at the window), ask one question, issue one
   ticket, end the stop. Watch for the usual feed lines + the
   stations.txt stop block.
4. **One callout**: go available, accept one dispatch card
   (A/B glyphs on the card), drive to the scene blip (it should
   persist, not vanish), resolve or Code-4 it.
5. **One pursuit** (completes the reviewers' checklist): let a
   stop flee or take a callout-born pursuit, confirm Backup's
   pursuit page reacts and the pursuit ends cleanly (surrender,
   catch, or lost) with its journal line written.

Going on duty is exercised by items 3–5. Anything odd in those
five = report the step range it maps to; everything else is
code-identical in behaviour to the shipped lag-fix build by
construction (verbatim motion, verified per step).
