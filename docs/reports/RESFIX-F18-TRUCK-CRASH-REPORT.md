# RESFIX-F18 — #41 Truck Crash: its first world-event ending

**Programme:** LSPDNX resolution-fix programme, F-18 (rank 18).
**Base:** `d77915abbb8ca18bad80dd34bf20d7bf733c63fd02b7ec00500879cb5db2d6d9`
(RESFIX-F17).
**Candidate:** `a765aebe1de4f1dd9faeb2339cb20d586309d33020fa6cedde618ad21b0f931f`
· 1,261,568 B · ModuleId `6d22039e6cfbb011737d44487b8e52933bf04977`.
**Source ZIP:** `lspdnx-src-a765aebe.zip`, SHA-256
`de83363881cc33a6f1327b4b1f6bb5562079bac188dac7b39075d345087b95c8`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **nine-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `d77915ab` ZIP — exactly 1 file

- `src/callouts.cpp` — one term added to the tow-completion gate.

## The fix (audit F-18, as F-16)

As F-16/F-17 for the last A4 accident skin: the gate gains
**A4 v7**. Per the audit, this one matters most of the three —
#41's page previously had **no world-event ending of any kind**:
Call Tow resolved nothing, and only Leave/deadline/abandon could
close the call. A completed tow of the scene's vehicle now closes
it (outcome 0, `reason=tow-complete`).

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `a765aebe…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Truck Crash**, **Call Tow**: the callout ends when the
   truck hooks the wreck (`reason=tow-complete outcome 0`).
