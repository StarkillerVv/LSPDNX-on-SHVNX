# SFIX-7 — SF-7: testRefused cleared at StopEnd

**Programme:** LSPDNX traffic-stop audit fix chain (SF), fix SF-7
(audit F-2).
**Base:** `87287a979e089af0d42a59f2c5bdf674b70587afa589841953eee2565ce10bb0`
(SFIX-6; reproduced byte-for-byte before the first edit).
**Candidate:** `f1f6441cf580474c6cd7208a9053cca78d212bc8e14219562ebaaa04daca04a9`
· 1,359,872 B · ModuleId `01cc1cc432eaeb3552465e833c753f912613e292`.
**Source ZIP:** `lspdnx-src-f1f6441c.zip`, SHA-256
`d49fa2892236a4fc81bdf0dd65e77c611c3b21189afe39709008ccd34baba707` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **fourteen-way** collision. Only the
> hash tells them apart.

## Delta vs the SFIX-6 tree — exactly 1 file, one line

- `src/pullover.cpp` — StopEnd's zero block gains
  `s.testRefused = false;` beside the `breathDone` /
  `swabDone` clears.

## The defect (convicted, F-2)

`testRefused` was written by the test rows and the X-1
contact→stop transfer, and read by the refusal offence's
detect leg and the checkpoint DUI verdict — but StopEnd's
zero block, which clears both sibling test flags and every
other per-stop test state, omitted it, while the struct
header documents the block as zeroed by StopBegin and
StopEnd. A refused stop's stamp therefore survived into the
**next** stop, where the refusal offence's detect leg could
pre-arm against a driver never asked in that encounter, and
the checkpoint verdict's refusal exclusion could misfire the
same way. Small, certain, and exactly the class the zero
block exists to prevent.

## The fix

One line in the zero block. X-1's transfer semantics are
unchanged: the contact→stop carry still lands through
StopBegin's keep-set (`keepRefused`, written *after* the
zeroing on the begin path), so a refusal recorded at a
walk-up contact still crosses into the stop it becomes —
only the stop→*next-stop* leak closes.

## Gates

- Base `87287a97` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`f1f6441c…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Stop a driver, have him refuse the breath test, end the
   stop; stop another driver: the refusal offence does
   **not** show as detected for the new driver, and a
   checkpoint DUI verdict on a fresh detainee is not
   refusal-excluded.
2. Walk-up contact where the subject refuses, escalated into
   a stop: the refusal still carries into that stop (X-1's
   transfer intact) and the refusal offence detects there.
