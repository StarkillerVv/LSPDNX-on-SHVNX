# RESFIX-F3 — #86 Traffic Stop Backup Required: the situation roll replaces the gated dwell

**Programme:** LSPDNX resolution-fix programme, F-3 (rank 3) — the
Traffic Stop Backup family fix, landed first on #86; F-5/F-6/F-7 carry
it to #84/#83/#85.
**Base:** `bdc5a100c5587dd083d9ed789ac402ea96060605a60cb376381aede56bb5a12f`
(RESFIX-F2).
**Candidate:** `0b76362b62fa9be8c5861a0ccc758d079f31f1092a45bdd1691ea34fa4021260`
· 1,257,472 B · ModuleId `7c2360f5b98d1bb9aa19f20fe855c61adfefb9c8`.
**Source ZIP:** `lspdnx-src-0b76362b.zip`, SHA-256
`24c052e205b2878e1202b24d6497cf7d1c8dd3b73a5cd81a40604ccfceedb425`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,257,472 B
> is now a **three-way** collision (FEED-Q `bb8ede0a`, F-2 `bdc5a100`,
> this one). The hash is the only identity.

## Delta vs the `bdc5a100` ZIP — exactly 3 files

- `src/callouts.cpp` — the situation table + latch roll, build fx,
  page rows, Speak stage guard, Arrest target, guarantee term, sweep
  term + call, dwell-gate removal, objective lines.
- `src/callouts.h` — `CoTsbSituation` + `CalloutTsbSituationFor`.
- `src/selftest.cpp` — the roll table's boundary pin (folded into the
  existing callout Check2 battery; census held).

## The fix (audit F-3 + correction C-3; PC spec TrafficStopBackup.cs, E-2/E-5)

The conviction, refined for this descriptor: the stage-9 dwell was
**gated on the dispatched backup package's arrival** — a real unit
drove out so a 20 s timer could run, and standing nearby paid
outcome 0. Deleted for A6 v21: the **Observe Stop** row, the dwell
goal (`f[3]` is no longer set for v21), and the `t3GateClosed`
backup-arrival gate in the dwell block (dead code for #86 the moment
the row went; removed rather than left as a decoy). The backup
package still dispatches at accept — it just gates nothing now.

At the **arrival latch** the scene rolls its situation once
(`CalloutTsbPickSituation`, stored in `f[1]`) and plays it:

- **Warrant (40)** — per C-3, the persona-ensure + warrant guarantee
  are extended to v21 as part of this work: the seat step now carries
  `kCoFxPersonaF0` (the driver's slot in `f[0]`, as v19), and the
  guarantee's variant list gains `(v21 && situation == warrant)` —
  so the wanted write lands only on the warrant draw, owner-validated
  as shipped, and sets stage 1. The page then offers **Arrest
  Driver**: the `kCoActArrest` handler gains a target fallback (the
  tableau's driver holds the Driver role; there is no Subject) and
  claims him through the shipped funnel → outcome 1 at the verb. The
  **threat sweep** gains the matching term (A6 v21, warrant, Driver
  role) + call site: a claim made through the walk-up menus, a death
  (→ 0), or a flight (→ 2) resolves the scene the same way.
- **Flee (20)** — `CalloutChaseFlee()` at the latch: pursuit latch
  (stage 20) or unlatched flight (stage 22); the chase endings own
  the scene from there.
- **Comply (40)** — PC's ticket situation (E-5): the stopping
  officer concludes his stop at the latch, the driver is released
  into `TASK_VEHICLE_DRIVE_WANDER` with `f[2]` armed, and the
  drive-off completion block ends the scene (outcome 0,
  `driveoff-complete`) when the car leaves.

Supporting changes: **Speak With Officer** no longer advances the
stage for v21 (the stage belongs to the situation + guarantee;
speaking early used to be able to close the guarantee's stage-0 gate
before the wanted write — the family's latent trap, closed here for
v21). Objective lines follow the situation ("Arrest the wanted
driver" / "Pursue the fleeing driver" / "Cover the stop - driver
released").

Disclosed decisions:

- **Weights 40/20/40** (warrant/flee/comply). PC rolls a 15-face die
  over five situations; the audit names the three scene-ending
  situations without weights. Warrant leads (it is the family's data
  fact), flee is the spice, comply closes as often as warrant opens.
  The table is pure and pinned at its boundaries in the boot
  self-test.
- The two benign PC situations (ticket-with-animation, warning) are
  folded into **comply** — one release shape, the tree's own
  drive-off idiom, rather than a second scripted tableau.
- v19's guarantee is **not** re-gated in this candidate: #84 keeps
  its shipped always-wanted write until F-5 converts it (one
  descriptor per candidate, per the programme's stacking rule).

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `0b76362b…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Traffic Stop Backup Required**, arrive. Across several
   accepts, the three situations should all appear (~40/20/40):
   - **Warrant:** the objective reads "Arrest the wanted driver";
     the page offers **Arrest Driver** (no Observe row anywhere).
     Arrest him → outcome 1; stations.txt
     `reason=arrest-verb` (page claim) or `reason=sweep-custody`
     (walk-up claim).
   - **Flee:** "The driver flees!" at arrival; the pursuit latch
     takes the scene.
   - **Comply:** "Officer wraps up the stop - the driver is
     released."; the stopped car drives off and the callout ends
     (`reason=driveoff-complete outcome 0`).
2. Regression: no accept of #86 can be ended by standing near the
   stop for 20 s, with or without the backup unit on scene.
