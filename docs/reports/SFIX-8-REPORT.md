# SFIX-8 — SF-8: null persona doesn't latch sober

**Programme:** LSPDNX traffic-stop audit fix chain (SF), fix SF-8
(audit R-2).
**Base:** `f1f6441cf580474c6cd7208a9053cca78d212bc8e14219562ebaaa04daca04a9`
(SFIX-7; reproduced byte-for-byte before the first edit).
**Candidate:** `bc5cb42f8df8f584f9afc8e25170287eb0af29200e75aa03172462c973a370a6`
· 1,359,872 B · ModuleId `0121b052298c8cca17ec005c4aeb22562976b320`.
**Source ZIP:** `lspdnx-src-bc5cb42f.zip`, SHA-256
`8abb2f5f20de51183ec5decfcbaab4f6490b2cb0f93aa97d8cfd352197d02f65` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **fifteen-way** collision. Only the
> hash tells them apart.

## Delta vs the SFIX-7 tree — exactly 1 file

- `src/pullover.cpp` — `StopRollImpairment`: the null-persona
  case returns without latching, exactly like the unready
  case. (The SF-4 stamp line simplifies with it — `p` is
  known non-null at the latch now.)

## The defect (convicted, R-2)

The latch guards the unready case explicitly — "do not latch
a sober lie" — but a **null** persona (pool full,
`personaSlot = -1`) fell through: `SubImpairRolled() = true`
with BAC 0 / no drugs latched for the whole encounter. Under
pool pressure, exactly when personas churn hardest, a drunk
driver tested 0.00 at every question and test in the stop.
The unready twin was convicted as a lie in the code's own
comment; the null twin was the same lie unguarded.

## The fix

`if (!p) return;` ahead of the latch — null is treated
exactly like unready. The press that finds no persona reads
the unlatched cache (0.00 for that press, as an unready press
does today), nothing is stamped or latched, and a later press
re-asks: if a slot frees (a persona is reclaimed), the real
truth latches then. No reader changes — every consumer
already goes through the latch.

## Gates

- Base `f1f6441c` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`bc5cb42f…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Ordinary stops: impairment questions and tests behave
   exactly as before (the latch still lands on the first
   press and holds for the encounter).
2. Under persona-pool pressure (many live personas — e.g.
   after several callouts/stops in one area), a driver whose
   persona could not be linked no longer tests a locked
   0.00 for the whole stop: once a slot frees, a repeat test
   reads his real number.
