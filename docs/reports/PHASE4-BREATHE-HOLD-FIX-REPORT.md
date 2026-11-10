# PHASE4 — BREATHE HOLD FIX REPORT

Candidate: `0c3928341fa38c217190b9013a3ac1c54d14f65a524df42324fdc129acb97c0b`
Size: 1,073,152 B — ⚠ SAME SIZE as the gated fix `8d7fbad5` and the Phase 4
candidate `e6ec169a`. SHA-256 is the only distinguisher.
ModuleId: `17a055fe9a46e873f4057a1c6ed1a061057154ed`
Baseline: `e6ec169a` (tree verified byte-identical to
`lspdnx-src-e6ec169a.zip`, all 70 files, before editing).

## Hardware defect (StarkillerVv, 2026-11-08, on `e6ec169a`)

"Breathe off stops working when exiting the car." The Breathe-Off hold
works while he sits in the car; the moment he steps out, it stops — the
lights go back to breathing on foot.

## The defect, in plain words

The breathe forcer has two "do we want the hold?" tests that must always
agree:

- the **in-car** test (in `DlsForceTick`): want the hold when the stage
  is authored Breathe Off and is **not** the config's stock stage;
- the **on-foot capture** test (in `DlsForceNoContext`), which decides,
  at the moment he steps out, whether the running hold is captured and
  kept alive on foot.

The on-foot test had its stock-stage comparison inverted (`!=` instead
of `==`). For a declared config on an authored (non-stock) Breathe-Off
stage — exactly Stage 1 on the Stanier — the in-car test said *want*
and the capture test said *don't want*. So in the car the hold ran, and
stepping out fell through to the full clear instead of capturing. The
hold frame itself was never broken; only the capture gate was.

It was the only inverted site: the other two stock-stage comparisons
(dls_mem.cpp `:2827` and the in-vehicle leg at `:3462`) already use
`==` correctly.

## The fix (one character, `src/dls_mem.cpp`, `DlsForceNoContext`)

```diff
+    // The capture want is exactly DlsForceTick's in-vehicle
+    // want (mode && !breatheOn && !stockStage): a stage the
+    // forcer holds in the car is a stage the hold captures on
+    // foot — the two must never diverge.
     const bool want =
         mode && !mode->breatheOn &&
-        !(in.cfg->hasDecl && in.stage != in.cfg->stockStageNum);
+        !(in.cfg->hasDecl && in.stage == in.cfg->stockStageNum);
```

Nothing else changes. Manifest vs `e6ec169a`: **only `src/dls_mem.cpp`**
differs (the one operator plus the parity comment).

## Gates

- Incremental (1 unit: dls_mem.cpp) + clean `./build.sh` **byte-identical**
  (`cmp` direct), both `0c392834…`.
- Fingerprint **5/5** + signature **PASS** + post-checks **PASS** on both runs.
- Boot census **112 unchanged** (Check 9 + Check1 10 + Check2 93;
  selftest.cpp untouched).
- Host suite re-run: **128 passed, 0 failed** (all 11 batteries).
  Honest scope note: the host forcer battery covers the pure decision
  functions (`DlsForceDecide` and friends) — it does **not** exercise
  `DlsForceNoContext`'s capture condition, which lives in the live
  tick path. This fix's proof is the hardware retest below, not the
  host suite.
- Tests NRO `82d2bda5…` preserved. `TASK_ARREST_PED` **0** in source
  and binary.

## Retest (simple words)

1. Copy `lspdnx-0c392834.nro` and **verify the SHA-256 starts
   `0c392834`** (same size as the last two builds — the hash is the
   only way to tell them apart).
2. Load manually the same way. Get in a police car, tap D-pad Left to
   Stage 1 (the Stanier's Breathe-Off stage), siren on.
3. Step out of the car and stand next to it: **the lights must keep
   their no-breathe hold while you are on foot** — steady pattern, no
   breathing.
4. Scope note: the driverless siren *tone* is silenced by the game
   itself — this is a lights-only hold, as before. Walking away from
   the car or turning the siren off ends the hold; that part is by
   design.

## Deliverables

- `~/workspace/lspdnx-0c392834.nro` (hash above)
- `~/workspace/lspdnx-src-0c392834.zip` (`032b4b62…`, 70 entries,
  integrity PASS, contents verified == tree)
- This report, also in `docs/`.
