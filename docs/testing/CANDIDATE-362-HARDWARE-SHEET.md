# Candidate 362e39ee — consolidated hardware sheet

Prepared 2026-10-27. This sheet supersedes SPLIT-SPOTCHECK-SHEET.md
for the next boot session. Do NOT install the build that sheet
names.

## Why one session covers both debts

- The split / table-fix / Phase 2 / dependency-campaign (P1–P9)
  spot-check was pinned to `71984a4b`. That campaign is now
  closed — P1–P9 all accepted, closeout complete.
- Candidate `362e39ee` is that exact post-campaign tree plus ONE
  file changed: `src/selftest.cpp` (SHA-256 manifest over `src/`
  before/after, single mismatch — docs/SELFTEST-FIX-REPORT.md).
- So one session on the candidate retires the old spot-check
  debt AND accepts/rejects the self-test fix. FEATURES.md stays
  pinned to `71984a4b` until this sheet passes.

## Install

- File: `build/lspdnx.nro` — verify by hash after copying to SD,
  not by size alone (both builds are 921,600 B).
- SHA-256: `362e39ee2fb83416551a78ead51578333beecefccf9cfb88bfbb200ba103e71f`
- ModuleId: `f7175533b33bbde89a36adb19aeb26c17cf23dc3`
- Do not use: `71984a4bb6e4…` (921,600 B, ModuleId `3220d858…`) —
  that is the pre-fix baseline this candidate replaces for testing.

## Before Boot 1 — record the starting state

- Agency: must be an agency OTHER than index 2, with a
  non-default preset and loadout selected. If the old bug has
  already reset you to 2, set the agency/preset/loadout on
  Boot 1 first, then the two restarts below are the test.
- Citations: record your player persona's current citation
  count. The check is conclusive only if it is NOT 3.

## Boot 1

A. Self-test (candidate acceptance check 3):
   - Headline `passed=8 failed=0`.
   - Counted checks are now **151**, not 149 — the +2 are the new
     stage-3 regression guards (agency block fresh-compare,
     citations read-back). A 149 count on this build is wrong.
B. After boot, record agency / preset / loadout / citations —
   all must match the starting state above.
C. Gameplay usability (candidate acceptance check 4) + the old
   spot-check list, in the same boot:
   1. Go on duty with the selected agency/preset/loadout —
      confirm all three are usable in gameplay.
   2. DLS stage walk (Stanier): fresh car starts at Stage 3
      (stock). Cycle: feed reads `DLS: 0` → `1` → `2` → `3` → `0`.
      Stage 0 = steady Stanier look (all siren lamps steady,
      tails off). On a `siren="off"` stage: lights stay on,
      audio muted, traffic does NOT yield.
   3. One pullover: start a stop, Traffic Stop page (D-pad Right
      at the window), one question, one ticket, end the stop.
   4. One callout: accept one dispatch card (A/B glyphs on the
      card), scene blip persists en route, resolve or Code-4 it.
   5. One pursuit: stop flee or callout-born; Backup pursuit
      page reacts; ends cleanly (surrender / catch / lost) with
      its journal line written.

## Restart 1 and Restart 2 (candidate acceptance check 1 + 2)

After EACH restart, record:
- Agency, preset, loadout, agency-explicit — unchanged.
- Citations — unchanged from the starting value (not 3-forced).
- Self-test headline still `passed=8`.

## One further normal restart (candidate acceptance check 5)

- No unintended agency or loadout change after this restart.
  This is a separate restart from the two above.

## Not a failure

The single `EV_AGENCY_CHANGED` test event in the journal remains
by design — the journal is append-only, the restore pushes no
second event, and the state it announced no longer stands.
Presence alone is not a FAIL. Acceptance turns on restored
state, no second event from the restore, and no unintended
persistence.

## Report back — one line per item

```
1 Agency survives 2 restarts:        PASS / FAIL
2 Citations unchanged:               PASS / FAIL  (starting value: __)
3 Self-test passed=8, counted 151:   PASS / FAIL
4 Agency/preset/loadout usable:      PASS / FAIL
5 Further restart, no change:        PASS / FAIL
B2 DLS walk + siren-off traffic:     PASS / FAIL
B3 Pullover:                         PASS / FAIL
B4 Callout:                          PASS / FAIL
B5 Pursuit:                          PASS / FAIL
```

On a full PASS: FEATURES.md re-pins to `362e39ee…` and the Drive
source ZIP refreshes with the new hash in the release manifest.
That promotion step does not happen before these results.
