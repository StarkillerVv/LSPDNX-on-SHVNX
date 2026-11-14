# BACKUP MECHANICS #2 — Arrival slowdown ramp

Candidate: `6ffcdd370924ffc3d25021083cf893c2301ef008f6a19607b414b6ecb55f3702`
Size: 1,105,920 B · ModuleId: `705cda563bd90f8388e6224f6d88fb7845ce7fb9`
Badge: v0.9.4 (unchanged)

⚠ **Size collision:** 1,105,920 B is now **three-way** among
delivered NROs in `~/workspace` — `5956ab2c`, the base
`d606691d`, and this candidate. The SHA-256 is the only
identity.

## Base discipline

The untouched tree was clean-built first and reproduced
`d606691dcf9bbe957dcc2ff25ce15d024c044c957739733cb81be7bd7455da83`
byte-for-byte (fingerprint 5/5, signature PASS, post-checks
PASS) before any edit. Item #1's speeds are exactly as built:
the 30 / 20 / 13 ternaries at the spawn issue
(`src/backup_pursuit.cpp:1110`) and the deadline retry
(`src/backup_pursuit.cpp:1633`) are untouched — the ramp reads
the same cruise mapping, it does not restate or alter it.

## What the code did before (arrival axis, as extracted)

For a generic backup unit there was **no distance-banded speed
control at all**. The drive-in was issued once at spawn at the
full response speed (30 / 20 / 13 after item #1) and that single
issued speed ran unchanged until the supervision arrival test
fired (< 9 m generic / < 3 m stop-queue, vehicle speed < 1 m/s)
or the deadline machinery took over (settle in place inside
30 m at the 90 s deadline; one retry at cruise; stand-down).
The only banded drive in the backup half was EMS-only
(30 / 18 / 12 / 8 + the speed-6 scene zone), and the only
sub-cruise arrival behaviour was the stop-queue stall creep
(8 m/s). A generic unit therefore ran full response speed
right up to the park point and relied on the drive task's own
deceleration — blowing past the scene anchor and settling by
deadline was the failure mode proposal #2 names
(`BACKUP-MECHANICS.md`, axis 2 + proposal #2).

## The change — one supervision block, one state field

All in `src/backup_pursuit.cpp` (the only file in the manifest
diff):

- **New band tracker** on the unit record, beside `emsBand`:
  `int32_t arrBand` (`src/backup_pursuit.cpp:235`) — the
  arrival-ramp band last issued (0 cruise, 1 approach,
  2 final). Zero-initialised with the record (slot reset in
  `BackupFreeUnit` / at request), so spawn starts in band 0 by
  construction.
- **The ramp** (`src/backup_pursuit.cpp:1546-1592`), in
  `BackupSuperviseUnit`'s `kBkEnroute` case, after the EMS
  banding and before the stop-queue creep, for non-EMS units.
  Per 250 ms supervision beat it bands the 2D distance to the
  park point and re-issues the drive **only on a band change**
  (the EMS banding's re-issue shape), with the retry's exact
  call shape (style by code, TargetRadius stop 1.0 / generic
  6.0, stored park point):

  | Band | Distance to park point | Issued speed |
  |---|---|---|
  | 0 cruise | > 30 m | the cruise leg as issued by spawn / revert / retry — never re-issued while it holds |
  | 1 approach | ≤ 30 m | min(cruise, **20 m/s**) |
  | 2 final | ≤ 9 m | min(cruise, **12 m/s**) |

  Effective ramps: Code 3 → 30 / 20 / 12; Code 2 → 20 / 20 /
  12; Code 1 → 13 / 13 / 12. A band change back out to band 0
  (unit knocked past 30 m mid-approach) re-issues at full
  cruise, so a displaced unit never crawls back at a stale
  cap.

- **Tracker resets at the two fresh cruise legs** inside
  supervision: the post-pursuit revert drive (24 m/s,
  `src/backup_pursuit.cpp:1505`) and the deadline retry
  (`src/backup_pursuit.cpp:1628`) both record band 0, so the
  next band crossing re-issues from a truthful tracker.

## Band distances — sourced, not invented

Proposal #2 fixes the two speed floors (≤20 approach, ≤12
final — PC's floors, LSPDFR-DRIVE:1493-1498, :1976) but no
band distances. Per the brief, the radii are the **tree's own
existing arrival radii**: 30 m is the deadline-settle radius
the same supervision case already uses (and PC's "reached"
radius); 9 m is the generic arrival-test radius. No new radii
were introduced.

## Composition and exclusions (as ordered)

- **Composes with #1:** the unit cruises at its code speed
  (30 / 20 / 13) until the approach band; the caps only ever
  lower the issued speed (`min(cruise, cap)`).
- **EMS units excluded:** `u.ems` units keep their own banding
  (30 / 18 / 12 / 8 + zone 6) byte-for-byte; the ramp block is
  guarded `!u.ems`.
- **Pursuit drives excluded:** the pursuit-hunt branch (32 m/s
  hunt, 30 m/s containment follow) breaks out of the enroute
  case before this code and is untouched — a pursuit join is
  not an arrival drive and is not slowed. (The post-pursuit
  *revert* leg, which IS a drive-in to a fresh park point,
  falls through to the generic flow and is ramped like any
  other arrival once it crosses the bands; its own 24 m/s
  cruise issue is unchanged.)
- **Stop-queue creep preserved:** the ramp block sits before
  the creep; on a beat where both would fire, the creep's
  later issue (8 m/s) stands, and the band already recorded
  means no later band issue stomps the creep.
- **Arrival completion, parking geometry and on-foot posting
  are unchanged:** the arrival test (< 9 m / < 3 m at < 1 m/s),
  the deadline settle inside 30 m, the retry/stand-down shape,
  the park points and the deploy sequence are all byte-for-byte
  what they were. The living project note was updated to
  match: `BACKUP.md` (root) pipeline paragraph now records
  the arrival caps. (Documentation only; `BACKUP.md` is not
  part of the source ZIP.)

## Gates

- Fingerprint **5/5** · signature **PASS** · post-checks **PASS**
- Clean build == incremental build **byte-identical**
  (incremental recompiled exactly one unit: backup_pursuit.cpp)
- Host suite **160 passed / 0 failed** (unchanged — it covers
  the pure DLS functions, not the live backup drive path;
  stated plainly)
- Census **115, unchanged** (Check 9 / Check1 10 / Check2 96 —
  no self-test call sites added, removed, or moved; the ramp
  adds no native call sites, only a second use of the existing
  drive issue in the same supervision shape)
- Manifest diff vs the `d606691d` source ZIP: file lists
  identical (76 entries); contents differ in exactly one
  file — `src/backup_pursuit.cpp`. The new source ZIP's 76
  entries were verified byte-identical to the built tree,
  file by file.

## Hardware proof rows

1. **Code 3 ease-off:** request a Code 3 unit — it cruises at
   30 m/s on the run-in, then visibly eases off in the last
   ~30 m and creeps the final metres, instead of arriving hot
   and settling past the park point.
2. **Code 2 final band:** request a Code 2 unit — its final
   metres (inside ~9 m of the park point) run at
   walking-pace-plus, capped at 12 m/s, not the full 20 m/s
   cruise.
3. **Same arrival, same post:** the unit still parks at the
   same slot point as the previous build, the crew exits and
   posts on foot exactly as before (guard points, service
   work, stop queue) — only the speed of the last stretch
   changed.

Source-proven only until these rows run on hardware.
