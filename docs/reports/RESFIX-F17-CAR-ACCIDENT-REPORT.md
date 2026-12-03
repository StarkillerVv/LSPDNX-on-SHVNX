# RESFIX-F17 — #40 Car Accident: clearing the wreck ends it

**Programme:** LSPDNX resolution-fix programme, F-17 (rank 17).
**Base:** `fef8871e8020194e0ea59bf60ef5f3de94c2883c1fb1fa4e638f7b52a4043aae`
(RESFIX-F16).
**Candidate:** `d77915abbb8ca18bad80dd34bf20d7bf733c63fd02b7ec00500879cb5db2d6d9`
· 1,261,568 B · ModuleId `e8311130361684b7f6ddf98a6fa74932063a7a98`.
**Source ZIP:** `lspdnx-src-d77915ab.zip`, SHA-256
`7516114911a83ac050ed02314c3d3f79ab0699b853d6f0c094d594a46146f01c`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now an **eight-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `fef8871e` ZIP — exactly 1 file

- `src/callouts.cpp` — one term added to the tow-completion gate.

## The fix (audit F-17, as F-16)

As F-16 for the sibling skin: #40 (A4 v6) offered **Call Tow** and
the tow resolved nothing. The gate gains **A4 v6** — a completed
tow of the scene's vehicle closes the scene (outcome 0,
`reason=tow-complete`). Leave remains the hand-back.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `d77915ab…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Car Accident**, **Call Tow**: the callout ends when the
   truck hooks the wreck (`reason=tow-complete outcome 0`).
