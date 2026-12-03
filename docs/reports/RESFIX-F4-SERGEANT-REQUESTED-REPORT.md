# RESFIX-F4 — #20 Sergeant Requested: Speak With Officer becomes the assessment

**Programme:** LSPDNX resolution-fix programme, F-4 (rank 4).
**Base:** `0b76362b62fa9be8c5861a0ccc758d079f31f1092a45bdd1691ea34fa4021260`
(RESFIX-F3).
**Candidate:** `96e30849ac1dbe1572241acd61531da65f58473bd7bbc00570b9ad312855eec4`
· 1,257,472 B · ModuleId `0fb688cad869206ca3d55012a00af28db2fa04aa`.
**Source ZIP:** `lspdnx-src-96e30849.zip`, SHA-256
`ff15979b2ce38a267e2f5dc2d1f4eb6d2a9fed2b3b5dac9dd67592720c39c024`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,257,472 B
> is now a **four-way** collision (`bb8ede0a`, `bdc5a100`, `0b76362b`,
> this one). The hash is the only identity.

## Delta vs the `0b76362b` ZIP — exactly 1 file

- `src/callouts.cpp` — the build's dwell goal, the page rows, the
  Question branch, the objective lines.

## The fix (audit F-4; machinery: the `kCoActWarnOff` drive-off pair)

The conviction: **Speak With Officer** was a flavour line that did
not even set the stage, and **Observe Stop** → stage 9 → the 20 s
dwell was the scene's only real ending. For A1 v6:

- **Observe Stop is deleted** (row gone; the build no longer sets
  the `f[3]` dwell goal, so stage 9 is unreachable for this
  descriptor).
- **Speak With Officer becomes the assessment.** On the speak, the
  officer concludes his stop — his line now closes the loop
  ("Routine stop, Sergeant - papers are in order. I'll send him on
  his way.") — the stopped driver is released into
  `TASK_VEHICLE_DRIVE_WANDER` with `f[2]` armed (the exact
  `kCoActWarnOff` shape that ends #38 and #47), the stage latches
  to 1, and the row retires. The **drive-off completion** block ends
  the scene when the car leaves: outcome 0,
  `reason=driveoff-complete`.
- Objective lines follow: "Speak with the officer" →
  "Assessment done - driver leaving".

Leave stays on the page throughout, as shipped. If the drive task
is unprobed (`g_sn.driveWander` false), the stage still latches and
the line still posts — the scene then stands on Leave / deadline
rather than re-offering a spent assessment (the F-2/F-3 degraded
posture, disclosed there and here).

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `96e30849…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held** (no pins
  added — handler logic, no new pure seam).
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Sergeant Requested**, arrive: the page offers **Speak
   With Officer** and **Leave** — no Observe row.
2. Speak: the officer's closing line posts, the stopped car pulls
   away, and the callout ends as it leaves —
   `callout end 'Sergeant Requested' reason=driveoff-complete
   outcome 0`.
3. Regression: standing at the stop for any length of time ends
   nothing.
