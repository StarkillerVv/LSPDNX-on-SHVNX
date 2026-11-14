# BACKUP MECHANICS #1 — Response-speed parity

Candidate: `d606691dcf9bbe957dcc2ff25ce15d024c044c957739733cb81be7bd7455da83`
Size: 1,105,920 B · ModuleId: `804f83c81df3bb093a1d397d2ebd679735b7c6b3`
Badge: v0.9.4 (unchanged)

⚠ **Size collision:** 1,105,920 B is two-way among delivered NROs in
`~/workspace` — the base `5956ab2c` and this candidate. The SHA-256 is
the only identity.

## Base discipline

The untouched tree was clean-built first and reproduced
`5956ab2c24d88c91a827a56aaa085b4b419cd114263f79c9ed725853bfa66c4e`
byte-for-byte (fingerprint 5/5, signature PASS, post-checks PASS)
before any edit.

## The change — three values, two computed sites, one file

Backup response speeds are **not** table entries and **not** named
constants: they are computed ternary expressions on `u.code` at the
two `TASK_VEHICLE_DRIVE_TO_COORD` issue points in
`src/backup_pursuit.cpp`. Both sites now carry the same mapping —
Code 3 = 30, Code 2 = 20, Code 1 = 13 m/s — matching LSPDFR core
(`TaskDriveCode`, 30 / 20) per BACKUP-MECHANICS proposal #1.

| Site | Location | Before | After |
|---|---|---|---|
| Initial drive-in | `BackupSpawnUnit`, src/backup_pursuit.cpp:1107-1109 | `code==3 ? 28.0f : code==2 ? 15.0f : 13.0f` | `code==3 ? 30.0f : code==2 ? 20.0f : 13.0f` |
| Enroute deadline retry | `BackupSuperviseUnit` (kBkEnroute), src/backup_pursuit.cpp:1582 (now :1582-1584) | `code==3 ? 28.0f : 15.0f` (Code 2 and Code 1 both collapsed to 15) | full ternary `30.0f / 20.0f / 13.0f`, same shape as the initial site |

Per value:

- **Code 3: 28 → 30 m/s** — at both sites.
- **Code 2: 15 → 20 m/s** — at both sites (the retry previously
  collapsed Code 2 to the same stray 15; it now retries at its own
  20).
- **Code 1 retry: 15 → 13 m/s** — the initial site already carried
  Code 1's 13 base and is unchanged for Code 1; only the retry's
  stray 15 was aligned to it. This also closes registered
  doc/code disagreement #2 in `mechanics-lspdnx.md` (the project
  note stated Code 1 = 13 flat; the retry code drove 15 — the code
  now matches PC parity and the docs).

Nothing else changed: no behaviour, timing, geometry, driving-style
flags (786468 / 786603 untouched), radii, or deadlines. Separate
speed mechanics that are NOT backup response speeds were left
exactly as they were, per scope: the stop-queue creep (8 m/s), the
EMS banding (30/18/12/8 + zone 6), the pursuit hunt (32 m/s) and
containment follow (30 m/s), and the post-pursuit revert (24 m/s).

## Stale-copy check (grep evidence)

- `grep "28\.0f" src/backup_pursuit.cpp` → **0 hits**. The old
  Code 3 value survives in no live path.
- `grep "15\.0f" src/backup_pursuit.cpp` → one remaining hit,
  src/backup_pursuit.cpp:1747 — `ddx*ddx + ddy*ddy < 15.0f*15.0f`,
  a 15 **metre** arrival-distance test for the EMS hospital-run
  leg (`depArrived`), not a drive speed. Unrelated geometry,
  untouched.
- The living project note was updated to match: `BACKUP.md`
  (root) pipeline paragraph now reads Code 3 = 30 / Code 2 = 20 /
  Code 1 = 13. The dated audit snapshot
  `docs/AUDIT-D-BACKUP-PURSUIT.md:80` still shows "C3 28 m/s" — it
  is a historical audit record of the tree as audited and was left
  as history, not updated.
- No table carries these speeds: `src/backup_tables.h` holds spawn
  distances and crew data only (grep-verified — no 28/15 speed
  entries); `tools/gen_backup_tables.py` likewise.

## Gates

- Fingerprint **5/5** · signature **PASS** · post-checks **PASS**
- Clean build == incremental build **byte-identical** (incremental
  recompiled exactly one unit: backup_pursuit.cpp)
- Host suite **160 passed / 0 failed** (unchanged — it covers the
  pure DLS functions, not the live backup drive path; stated
  plainly)
- Census **115, unchanged** (Check 9 / Check1 10 / Check2 96 — no
  self-test call sites added, removed, or moved)
- Manifest diff vs the `5956ab2c` source ZIP: exactly one file —
  `src/backup_pursuit.cpp`. The new source ZIP's 76 entries were
  verified byte-identical to the built tree, file by file. (The
  root `BACKUP.md` wording update above is documentation only; it
  is not part of the source ZIP and does not affect the NRO.)

## Hardware proof rows

1. **Code 3:** request a Code 3 unit — it arrives visibly faster
   than the old build's cruise (top-speed run at 30 m/s instead of
   28).
2. **Code 2:** request a Code 2 unit — it cruises at the new pace
   (20 m/s instead of 15; the most noticeable of the three).
3. **Code 1 retry:** a Code-1 retry fires ~13 s after a
   refused/failed first request instead of ~15 s — i.e. a service
   unit whose first drive-in misses its deadline now retries at
   its 13 base pace, not the stray 15.

Source-proven only until these rows run on hardware.
