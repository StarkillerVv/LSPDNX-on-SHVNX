# PHASE 4 GATE CANCELLED — the boot fix without the MP-first gate

**Candidate:** `e6ec169ae4509421eabe560aa23bbd59e4a1b3670e5c3708cbf9260b2e01ca4c`
**Size:** 1,073,152 B — ⚠ **SAME SIZE as the boot-fix build `8d7fbad5`.**
Two builds, one size: **the SHA-256 is the only distinguisher — verify
it after copying (`e6ec169a…`), or you will boot the gated fix build
again and this test will tell us nothing.**
**ModuleId:** `25ae8180514889f2cbf42d997c31a57612117cce`
**Class:** real candidate on the Phase 4 tip lineage (not a
diagnostic). StarkillerVv's order, 2026-11-08: "Prepare the next
build with gate canceled."

## What this build is

The boot-fix candidate `8d7fbad5` with exactly ONE change: **the
MP-first boot gate is cancelled.** Everything else is bit-for-bit the
fix build:

- the **slimmed boot self-test** (census **112** — the Phase 4 DLS
  batteries stay out of the boot path),
- the **host suite**, unchanged, re-run for this build (below),
- all Phase 4 code (declared stages, OFF state, new keys, yield
  correction) untouched.

## The removal (2 files vs `8d7fbad5`)

| File | Change |
|---|---|
| `src/core.cpp` | The whole gate deleted: the "boot gate" comment block + `g_bootGateOpen`/`g_bootGateFrames`/`kBootGateFallbackFrames` (−31 lines), the per-frame settle computation after `MrpdIplTick()` (settle check + the 5,400,000-frame fallback + the `gate released by fallback` ring line, −16 lines), and the two holds restored to plain calls: `DlsMemTick();` and `if (test.stage < 4) test.Step();`. |
| `src/core.h` | The two externs the gate added (`g_mrpdIplRequested`, `g_mrpdIplForm`) + their comment removed. Nothing else referenced them — duty.cpp defines and uses the globals itself; the only reader through core.h was the gate. |

**Cross-check against `6be8ac43`:** after the removal, `core.cpp`
and `core.h` are **byte-identical to `6be8ac43`**. In boot
behaviour this build is exactly "6be8ac43's original boot order —
scan and self-test from frame 1, ON_ENTER_MP firing in the same
window — with the slim test." The fallback string is verified
absent from the built NRO.

## Verification

- **Host suite re-run: 128 passed, 0 failed** (identical to the fix
  build: fixtures 29, finals 5, legacy compose 17, siren step +
  demand 24, attach 6, corpus 29, pullover 1, decl edges 5, compose
  V2 4, Stanier bit-exact 3 incl. light 2 = `0x3CF7EA04`, forcer 5).
  The parser/self-test sources did not change; the suite assembles
  them fresh from the tree, so this run covers the shipped source.
- Incremental and clean builds **byte-identical** (`cmp` direct);
  fingerprint **5/5** + signature **PASS** + post-checks **PASS** on
  both runs.
- Boot census **112** unchanged (Check 9 + Check1 10 + Check2 93).
- Tests NRO preserved (`82d2bda5…`). `TASK_ARREST_PED` **0** in
  source and binary.

## How to read the boot

- **BOOTS (MP load completes, game plays)** → the gate is cancelled
  for good: the self-test's weight was the whole boot problem, both
  halves (the transition stall and the in-world freeze), and
  `8d7fbad5`'s sequencing is unnecessary complexity that comes out.
  This build becomes the Phase 4 candidate.
- **HANGS AT THE TRANSITION** (Entering Online never completes) →
  the gate earns its place: the sequencing in `8d7fbad5` is a real
  part of the fix, not a belt-and-braces extra, and the gated build
  stays the candidate.

## Run it (simple words)

1. Copy `lspdnx-e6ec169a.nro` and **check the SHA-256 starts
   `e6ec169a`** — it is the same size as the gated fix build, so the
   size cannot tell them apart.
2. Load it manually from the MG menu, the same way as the other
   boots.
3. Watch "Entering Online": if it completes and you're in the
   world, it booted — then the Phase 4 DLS feature rows are the
   acceptance pass, same as for the fix build. If Entering Online
   never finishes, give it 60 seconds and kill it — no log needed;
   the gated build `8d7fbad5` stays the candidate.

Hardware NOT TESTED — this build exists for one boots/hangs verdict.
