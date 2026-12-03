# RESFIX-F2 — #89 Ambulance Escort: the press rolls the escort; the arrival ends it

**Programme:** LSPDNX resolution-fix programme, F-2 (rank 2).
**Base:** `bb8ede0a345f790d2d0dbd75844cbb31f8c9fd8ce53523af06f0bd93d58dd429`
(FEED-Q).
**Candidate:** `bdc5a100c5587dd083d9ed789ac402ea96060605a60cb376381aede56bb5a12f`
· 1,257,472 B · ModuleId `dadbbb5f86e8dd506a68329fd720b93a27a1836a`.
**Source ZIP:** `lspdnx-src-bdc5a100.zip`, SHA-256
`3e6e4d322314670828ebde5253ebb5288c1aaf2e5fbd11a5b36e5bd900151893`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** This build
> is 1,257,472 B, **the same size as its parent FEED-Q (`bb8ede0a`)**.
> The hash is the only identity.

## Delta vs the `bb8ede0a` ZIP — exactly 3 files

- `src/callouts.cpp` — the page row, the verb, the arrival poll, the
  build comment.
- `src/backup_pursuit.cpp` — `EmsNearestHospitalPoint` beside the EMS
  hospital table.
- `src/core.h` — the accessor's declaration.

## The fix (audit F-2 + correction C-2; PC spec UnitedCallouts AmbulanceEscort.cs)

The conviction: "Complete Escort" (`kCoActEndDuty`) paid **outcome 0
on the press** with the ambulance never tasked — worse in kind than
the dwell family. Now:

1. **Begin Escort** (the row, relabelled — the press begins the
   escort, it no longer completes it). The second paramedic boards
   (the A4 v2 assist's `SET_PED_INTO_VEHICLE` warp-in idiom, front
   passenger seat), and the driver takes
   `TASK_VEHICLE_DRIVE_TO_COORD` to the **nearest hospital** — the
   EMS subsystem's own hospital points (Mount Zonah / Pillbox /
   Sandy Shores / Paleto Bay), read through the new
   `EmsNearestHospitalPoint` accessor so there is exactly one
   hospital table in the tree. Per C-2 the seam is the **scene
   ambulance** (driver seated in `vehs[0]`), not `EmsStartAt`'s own
   responding unit. Speed 17 m/s, style 786603 (the tree's
   drive-to-coord idiom, gated on the `g_sn.driveToCoord` probe as
   everywhere in callouts.cpp).
2. **The scene ends on the arrival** (stage-1 poll in the scene
   tick): the ambulance within 45 m of the hospital point →
   outcome 0, reason `driveoff-complete` (the drive-off family's
   completion entry — the ending is a drive completion, not the
   EndDuty press). A lost ambulance ends it on the family's
   `driveoff-veh-gone`.
3. **Deadline/abandon stand down while rolling** (stage 1) — the
   F-1 doctrine: the officer follows the ambulance across the map,
   so the 650 m anchor rule and the 12-minute deadline do not run;
   the arrival is the scene's clock. At stage 0 both rules run as
   shipped.

Disclosed decisions:

- **Degraded path:** if the drive-to-coord native is unprobed
  (`g_sn.driveToCoord` false), the press falls through to the
  shipped EndDuty ending — pay-on-press returns only in a build
  whose service layer is already degraded, rather than latching a
  stage whose task was never issued and stalling the scene.
- **A stalled ambulance** (blocked traffic, driver down with the
  vehicle intact) has no dedicated backstop in this fix: the poll
  waits for arrival or loss, and the page offers no rows at stage 1.
  The officer's exits are the universal ones that still run
  (officer death, off-duty). Named here; if hardware shows stalls,
  the follow-up is a progress watchdog, not a timer re-add.
- The destination is recomputed from the scene anchor each poll —
  deterministic (nearest hospital to the anchor never changes), so
  no destination state is stored.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `bdc5a100…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held** (no pins
  added — handler/tick logic, no new pure seam; the hospital
  accessor wraps the already-pinned EMS table).
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Ambulance Escort**, arrive: the page offers **Begin
   Escort** (no "Complete Escort").
2. Press it: the standing paramedic boards, "Escort rolling -
   follow the ambulance to the hospital." posts, the ambulance
   drives off toward the nearest hospital. The callout does **not**
   end.
3. Follow it: when the ambulance reaches the hospital, the callout
   ends — stations.txt: `callout end 'Ambulance Escort'
   reason=driveoff-complete outcome 0`.
4. Regression: pressing nothing and standing at the scene pays
   nothing (the old press-to-pay is gone).
