# SFIX-6 — SF-6: re-seat custody guard

**Programme:** LSPDNX traffic-stop audit fix chain (SF), fix SF-6
(audit F-12).
**Base:** `de66c6bf0754ba2a5c23ef8363a38f607812e89fcc54e1a1243e7e448e2c5b7d`
(SFIX-5; reproduced byte-for-byte before the first edit).
**Candidate:** `87287a979e089af0d42a59f2c5bdf674b70587afa589841953eee2565ce10bb0`
· 1,359,872 B · ModuleId `cda72485de29f5b818bdc7267386df40ca8baf30`.
**Source ZIP:** `lspdnx-src-87287a97.zip`, SHA-256
`b735553e4e524c52139eb0dbf527fced97010116ca6c8ef08643d08bf27924ab` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **thirteen-way** collision. Only the
> hash tells them apart.

## Delta vs the SFIX-5 tree — exactly 1 file, one term

- `src/ped_menus.cpp` — the re-seat guard in `PulloverTick`
  gains `!CustodyHasEntry(s.driver)`.

## The defect (convicted, F-12)

The re-seat guard warps an out-of-car driver back into seat −1
every supervision tick unless he is ordered out. It was the
only custody-blind release leg in the pass: the scenario hook,
the order-out passenger loop and the custody page all test
`CustodyHasEntry`; the guard did not. TS-1 did not convict a
live strand — the custody funnel's own legs almost always win
the tick — so the conviction is the asymmetry itself: one
tick of seat-fight against a custody claim (the officer
walking the claimed driver to his car while the stop's guard
warps him back into the stop car) is the exposure.

## The fix

One term: `!CustodyHasEntry(s.driver)` joins `!s.orderedOut`
at the head of the guard. Everything else — the seat probe,
the warp, the ordered-out suspension — is byte-for-byte the
shipped shape.

## Gates

- Base `de66c6bf` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`87287a97…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Claim a stopped driver into custody and walk him away from
   the stop car: he is **not** warped back into the driver's
   seat mid-escort.
2. An unclaimed driver ejected by a collision is still
   re-seated exactly as before; an ordered-out driver is
   still never re-seated.
