# SFIX-4 — SF-4: checkpoint force fence (never sober a known drunk)

**Programme:** LSPDNX traffic-stop audit fix chain (SF), fix SF-4
(audit R-1 — the XD-IMPAIR residue).
**Base:** `1215436c15df03272e15c6993bc413bb1eefa51e02244e07588f79f94b5305da`
(SFIX-3; reproduced byte-for-byte before the first edit).
**Candidate:** `739c9107641d9b054a8d572010c95f23e98e26eaeb2ebbd19eb44965cf4cacea`
· 1,359,872 B · ModuleId `08b23931e886759acf4a30e144749bae2bdb3cbb`.
**Source ZIP:** `lspdnx-src-739c9107.zip`, SHA-256
`c6f946ad5395af51a350171c7619ca27e4134dc2a46ab3bc3db96e81ec480cfa` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now an **eleven-way** collision. Only the
> hash tells them apart.

## Delta vs the SFIX-3 tree — 3 files

- `src/core_types.h` — the `impairObserved` persona stamp.
- `src/pullover.cpp` — `StopRollImpairment` sets the stamp
  when it latches from an existing persona.
- `src/traffic_manager.cpp` — `ChkSeedImpairment` skips the
  force when the detained driver's stamp stands.
  `PersonaForceImpairment` itself is untouched.

## The defect (convicted, R-1)

X-1 (2026-11-14) moved impairment onto the persona precisely
so one driver has one truth; one writer was left standing
outside the doctrine. `ChkSeedImpairment` forced checkpoint
values onto the detained driver's persona with no observed
guard, and `PersonaForceImpairment` overwrites
`impairBac`/`impairDrugs` unconditionally. Its bands are not
one-directional: alcohol is 8+[0,8) = 8–15 **or** 3+[0,5) =
3–7 — so a driver already tested drunk at an earlier stop
(0.12 on his persona, blown, charged) could be re-authored
sober-ish at a checkpoint, and a tested-sober driver authored
drunk. The contact→stop boundary re-roll XD-IMPAIR convicted,
surviving in a single writer.

## The fix

A one-bit persona stamp, `impairObserved`:

- **Set** by `StopRollImpairment` whenever it latches from an
  existing persona — the latch is the one seam every
  encounter read (question, breathalyzer, swab) passes
  through, so "his truth has been read by an encounter" is
  now a fact on the record. Live-record only, like the
  impairment fields themselves: no durable field, no
  saved-format change; slots reset with `PersonaRec{}` on
  reclaim, so a fresh persona always starts unstamped.
- **Read** by `ChkSeedImpairment` immediately before the
  force: a stamped driver keeps his truth; the checkpoint
  authors only unobserved drivers. The incidence roll, the
  hour gate and the kind bands are unchanged, and a gate miss
  still writes nothing (X-1's standing consequence).

Preserved cases (TS-P4 V-11): the DUI callout's own bias
force is a *different caller* of the unchanged
`PersonaForceImpairment` — it authors its own driver and is
not part of the defect. Within a checkpoint encounter the
order is seed (at detain) → latch (first test/question), so
the stamp can never block the checkpoint's own seeding: a
checkpoint-first driver is seeded, then his latch reads the
forced values and stamps them — his next stop tests the same.

## Gates

- Base `1215436c` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`739c9107…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Stop a driver, breath-test him (note the reading), release
   him; later detain the **same** driver at a checkpoint: his
   test results at the checkpoint match the earlier reading —
   the checkpoint never re-authors him.
2. A driver first met **at** a checkpoint still gets the
   checkpoint's incidence seeding exactly as before (some
   detainees test drunk who would have generated sober), and
   his later stops read the seeded truth.
3. The DUI callout's driver still tests impaired as authored.
