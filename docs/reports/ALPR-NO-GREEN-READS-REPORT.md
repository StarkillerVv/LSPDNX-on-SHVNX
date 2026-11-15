# ALPR No-Green-Reads Fix — Report

**Candidate:** `bc2022277e6e72f6c2e95a06d5079e709e4e96040ac74371613eaa0b056d7cd0`
**Size:** 1,073,152 B — ⚠ same size as `8d7fbad5`, `e6ec169a`, `0c392834` and `57c954c3`. SHA-256 is the only distinguisher.
**ModuleId:** `4050052de54f689c2ccc859247a897ab610c1bde`
**Baseline:** `57c954c3` (Phase 4 candidate carrying the breathe-hold fix and the DLS-off siren-off fix — both present and untouched in this build).

## His order (2026-11-08)

"Alpr, i dont want green hits to appear."

## The change (plain words)

The ALPR ticker draws a little card on screen for every plate it reads. A clean plate gets a **green** chip ("Clear"), so in traffic the ticker filled up with green cards for cars that had done nothing wrong.

Now, only plates with something on them enter the ticker. One guard at the single ticker push site in the ALPR poll (`src/tools.cpp`, the ALPR read loop):

```diff
         ++g_toolsLog.reads;
-        ToolsTickerPush(plate, flag, q, now);
+        // Display only (his order, 2026-11-08): clear reads
+        // (flag == 0, the green chip) never enter the ticker —
+        // only flagged plates appear on screen. The read still
+        // counts, stamps and blips exactly as before.
+        if (flag != 0) ToolsTickerPush(plate, flag, q, now);
```

That is the whole change — one file, `src/tools.cpp`.

## What did NOT change

- The read still happens: the plate is rolled/looked up, the read counter (`reads`) still increments, the dedupe stamp (`alprReadAt`) still lands, and the read beep still blips for every read, clear or flagged.
- Flagged reads behave exactly as today: they appear in the ticker with the same amber chips (expired flags) and red chips (the rest), and a hit still counts, posts the feed line, pins the alert card and drops the blip — including the 30 s alert-silence rule, which is untouched.
- `ToolsTickerPush` has exactly one caller in the tree (this site) — nothing else feeds the ticker, and nothing else was touched. The ticker draw code is unchanged: it draws whatever is queued; clear reads simply never queue now.

## Gates

- Tree verified byte-identical to `lspdnx-src-57c954c3.zip` before editing (src + build scripts).
- Incremental (1 unit: tools.cpp) and clean `./build.sh` builds **byte-identical** (`cmp` direct), both `bc202227…`.
- Fingerprint **5/5** + signature audit **PASS** + post-checks **PASS** on both runs.
- Manifest vs `57c954c3`: **only `src/tools.cpp`** differs.
- Boot self-test census **112 unchanged** (Check 9 + Check1 10 + Check2 93; selftest.cpp untouched).
- Host suite re-run: **128 passed, 0 failed** (all 11 batteries; the suite does not exercise the ALPR display path — this fix's proof is the hardware retest below).
- Tests NRO `82d2bda5…` preserved. `TASK_ARREST_PED` 0 in source and binary.

## Hardware retest (simple words)

Boot `bc202227` (verify the SHA-256 — same size as the last four builds), load the same way as always.

1. **The ALPR change:** turn ALPR on and drive in traffic. Clean plates must **no longer appear** in the ticker — no green cards. Flagged plates still appear with their amber/red chips, and a hit still alerts (feed line, pinned card, blip) exactly as before.
2. **Carried retest — DLS-off siren-off (from `57c954c3`):** set DLS to Off in the menu, get the stock siren sounding with the game's own control, **hold** D-pad Left — the siren must switch fully off. A tap must not do it.
3. **Carried retest — breathe hold (from `57c954c3`):** DLS back On, police car, tap Left to Stage 1, siren on, step out — the lights must keep their no-breathe hold while you're on foot by the car (the driverless tone is silenced by the game — lights only, known scope).

Hardware NOT TESTED yet — this build exists for those three rows.
