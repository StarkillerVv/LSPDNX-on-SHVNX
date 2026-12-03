# RESFIX-F19 — #37 Vehicle Stopped On Shoulder: the Move On disposition

**Programme:** LSPDNX resolution-fix programme, F-19 (rank 19).
**Base:** `a765aebe1de4f1dd9faeb2339cb20d586309d33020fa6cedde618ad21b0f931f`
(RESFIX-F18).
**Candidate:** `eb3ccbac18d4dcf0454f83052262dffcd425ceb840adabbd6632508a53b2b181`
· 1,261,568 B · ModuleId `111873ade2da0b3477d1f259119562a2de28ebb8`.
**Source ZIP:** `lspdnx-src-eb3ccbac.zip`, SHA-256
`8d95e29a23b0871ac1279b38ca08c5fc42f948f6c03b016dc2238272f7b7cec8`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **ten-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `a765aebe` ZIP — exactly 1 file

- `src/callouts.cpp` — one row added to the A4 page.

## The fix (audit F-19)

#37 (A4 v3) is a drivable, occupied car stopped on the shoulder;
its page offered Speak / Breathalyzer / DUI arrest / Clear - No
Action — nothing that moves the car on, which is the call's whole
point. The audit named Move On over the tow gate (the car is
drivable and occupied — #47's exact shape), one of the two, not
both. Built as named:

- The stage ≥ 1 page (after Speak With Driver) gains **Order
  Driver to Move On** — `kCoActWarnOff` **verbatim** (the shipped
  handler: drive-wander issued to the Driver on `vehs[0]`, `f[2]`
  armed, "Driver moves the vehicle on."), with #47's own row label.
- The **drive-off completion** block ends the scene as the car
  leaves (outcome 0, `driveoff-complete`).

No handler change, no tow-gate change for this descriptor.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `eb3ccbac…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Vehicle Stopped On Shoulder**, Speak With Driver, then
   **Order Driver to Move On**: the car pulls away and the callout
   ends as it leaves (`reason=driveoff-complete outcome 0`).
