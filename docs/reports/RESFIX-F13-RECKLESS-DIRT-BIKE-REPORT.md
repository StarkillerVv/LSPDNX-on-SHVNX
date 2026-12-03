# RESFIX-F13 — #42 Reckless Dirt Bike: Warn Rider performs

**Programme:** LSPDNX resolution-fix programme, F-13 (rank 13).
**Base:** `6e32a1cea65e9492c0824e9fd52e8544cb3a197c1cb0038f8bf153d3f51527a9`
(RESFIX-F12).
**Candidate:** `af8038f1e82313f8ff0e0f2654470c20bc54ec5aab6c14f07693dee1a1cdad84`
· 1,261,568 B · ModuleId `3d870323439d3d2551af1e878988a03815ab611a`.
**Source ZIP:** `lspdnx-src-af8038f1.zip`, SHA-256
`dc961e504d69d42219bc3c24cb587e2a92bac2601d55a58a82a013e4a2bb11cc`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **four-way** collision (`57f60cee`, `6058bc3c`, `6e32a1ce`,
> this one). The hash is the only identity.

## Delta vs the `6e32a1ce` ZIP — exactly 1 file

- `src/callouts.cpp` — the `kCoActWarn` A4 v8 branch.

## The fix (audit F-13)

**Warn Rider** claimed its action in text — "Rider warned - he
pushes the bike off the road." — and ended the scene on the press
(`warn-rider`). No task was ever issued; the rider never moved. The
verb now performs, a verbatim copy of its sibling's shape (#38's
Warn - Fix Lights, A4 v4, same handler):

- `TASK_VEHICLE_DRIVE_WANDER(driver, vehs[0], 10.0f, 786603)` is
  issued (the `g_sn.driveWander` probe gate, as the sibling) and
  `f[2]` is armed.
- The scene stays open; the **drive-off completion** block ends it
  when the bike leaves (outcome 0, `driveoff-complete`).
- The notify text is unchanged — it is true now. The `warn-rider`
  end reason retires with the press-ending it named (it stays in
  the §7 enum and name table, unissued).

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `af8038f1…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Reckless Dirt Bike**, use **Warn Rider**: the rider
   actually pushes off and rides away; the callout ends as the
   bike leaves (`reason=driveoff-complete outcome 0`) — not on the
   press.
