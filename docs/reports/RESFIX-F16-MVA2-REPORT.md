# RESFIX-F16 — #35 Motor Vehicle Accident 2: clearing the wreck ends it

**Programme:** LSPDNX resolution-fix programme, F-16 (rank 16).
**Base:** `3d82e7a9052cc1b2d143d66701e7e5c01ee3ebe8d12f45999d1fddcc26736b43`
(RESFIX-F15).
**Candidate:** `fef8871e8020194e0ea59bf60ef5f3de94c2883c1fb1fa4e638f7b52a4043aae`
· 1,261,568 B · ModuleId `18d02d74e8cf8bd0cf7db177f23fbcff38ae4a80`.
**Source ZIP:** `lspdnx-src-fef8871e.zip`, SHA-256
`abb365d2d072397094fa78892dad1f46699086e880ae9e8f1f67d519f412e14f`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **seven-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `3d82e7a9` ZIP — exactly 1 file

- `src/callouts.cpp` — one term added to the tow-completion gate.

## The fix (audit F-16)

#35's page offered **Call Tow**, and the tow came, hooked the
wreck and left — but the scene's only outcome-0 path remained
**Clear - No Action** (Leave): the world event that resolves an
accident scene resolved nothing. The tow-completion gate in
`CalloutTowTick` gains **A4 v1**: a completed tow of the scene's
vehicle now closes the scene (outcome 0, `reason=tow-complete`),
as it already did for A3 v2's casualty scene. Leave remains the
hand-back it is; it is no longer the only way out.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `fef8871e…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Motor Vehicle Accident 2**, work the scene, **Call
   Tow**: when the truck hooks the wreck the callout ends —
   `callout end 'Motor Vehicle Accident 2' reason=tow-complete
   outcome 0`.
