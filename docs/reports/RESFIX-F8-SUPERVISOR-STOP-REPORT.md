# RESFIX-F8 — #59 Supervisor Traffic Stop: the F-4 assessment shape

**Programme:** LSPDNX resolution-fix programme, F-8 (rank 8).
**Base:** `a9433865d21b041ac68e5fdf76f4cea48e2514f460bc338d4b50fb550f976f61`
(RESFIX-F7).
**Candidate:** `aa0baf7607f955bda438ba091f48eba37c29d7cccd615a3d6b9b1dc6198d35e3`
· 1,257,472 B · ModuleId `2d7ca03c918896c9dc961d14a11eb0c763c1937d`.
**Source ZIP:** `lspdnx-src-aa0baf76.zip`, SHA-256
`1fc7ee4649b881409d099eb887f1d2fb0ba11c997f3a8740c18ce568141e5334`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,257,472 B
> is now an **eight-way** collision (every candidate since FEED-Q).
> The hash is the only identity.

## Delta vs the `a9433865` ZIP — exactly 1 file

- `src/callouts.cpp` — the page branch, the Question branch, the
  build's dwell goal, the objective line.

## The fix (audit F-8; machinery as F-4)

The audit offered two shapes for #59 — F-4's assessment or the F-3
roll, "alternatives, not both" — and headlined F-4's. Built as
headlined: **Speak With Officer becomes the assessment** for A6 v8,
exactly as #20:

- On the speak, the officer concludes his stop ("Stopped him for
  speed, Supervisor - he's clean. I'll send him on his way."), the
  driver is released into `TASK_VEHICLE_DRIVE_WANDER` with `f[2]`
  armed, the stage latches to 1 and the row retires; the
  **drive-off completion** ends the scene (outcome 0,
  `driveoff-complete`).
- **Observe Stop is deleted** for v8 (row gone). The shared build
  branch's `f[3]` dwell-goal assignment is now removed outright —
  after F-3…F-7 converted the family, v8 was its last writer in
  that branch; the branch now builds no dwell for anyone.
- The page branch that v8 shared with the backup family is v8-only
  now (the family rides its own branch since F-3; the shadowed
  v18–21 rows in the old branch are deleted with it).
- Objective line: "Assessment done - driver leaving" at stage 1.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `aa0baf76…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Supervisor Traffic Stop**, arrive: **Speak With
   Officer** + Leave only. Speak → the officer's closing line, the
   stopped car pulls away, callout ends
   (`reason=driveoff-complete outcome 0`).
2. Regression: standing at the stop ends nothing.
