# BACKUP MECHANICS #6 — Progressive spawn distance

Candidate: **1a8e5708** — SHA-256
`1a8e5708bb4a5000995306ddd4215f6d2bca8dc670e2aae775931c5e4b48bc79` ·
1,110,016 B · ModuleId `c3d1231d8b1573fd26cd50a3dff63bae064c28e9`

**Size note:** 1,110,016 B is a **new size** — none of the 92
hash-named NROs delivered before this build shares it (the base
`2fde7fa2` and its five siblings sit at 1,105,920 B). Verify the
SHA-256 before copying to SD regardless; the hash is the only
identity.

**Base discipline:** the untouched tree clean-built first and
reproduced `2fde7fa2051f88488bd8783d55e6afbc24621a268260b57a95d8c6f409e3fddd`
byte-for-byte before any edit (fingerprint 5/5, signature PASS,
post-checks PASS on that base build). Badge stays v0.9.4. Items
#1 (response speeds), #2 (arrival ramp), #3 (partner guard),
#4 (chase stacking) and #5 (bearing rotation + node
exclusivity) are exactly as built — the manifest diff against
the `2fde7fa2` source ZIP is exactly one file,
`src/backup_pursuit.cpp`, and inside it the diff is confined to
two regions: the new ground-count helper beside #5's helpers,
and the single `BackupFindSpawnNode` call site in
`BackupSpawnUnit`. The living note `BACKUP.md`'s unit-pipeline
paragraph was updated to match (documentation only —
`BACKUP.md` is not in the source ZIP, same as items
#1/#2/#4/#5).

## What the code did before

The ground spawn distance was a **fixed table value**: the
generated per-(type × region) matrix
`kBackupDivs[type][region].spawnDist` in
`src/backup_tables.h` — 250 flat for State/K9/NooseAir/
services, a 150/250 mix for LocalPatrol/SWAT/Bike/LocalAir,
200 only in 4 NooseSWAT cells (self-test at
`backup_pursuit.cpp` pins the cell values to 150/200/250).
Its single live site was `BackupSpawnUnit`
(`src/backup_pursuit.cpp`), which passed
`float(div.spawnDist)` as the `dist` argument of
`BackupFindSpawnNode`. That one argument drives both the
bearing/node search offsets **and** the raw-point fallback
inside `BackupFindSpawnNode` (the fallback point is
anchor + sin/cos(ang) · dist, with a ground-Z probe) — so
whatever distance is passed is the distance both paths use.
Nothing about the distance depended on how many units were
already on the field: the fourth unit in a hot scene spawned
at exactly the same 150–250 m as the first, in the middle of
the scene it was joining.

## The proposal and its rules

Proposal #6 (`BACKUP-MECHANICS.md`, ranked list): "**[small–
medium] Progressive spawn distance.** +50 m per active ground
unit over the table value, cap 300, relaxing as units dismiss
— a light approximation of PC's accumulator (+100, cap 300,
decay −20/s; LSPDFR-BM:4043, :1093-1118). Gameplay: the 3rd
unit in a hot scene comes from farther out instead of spawning
in the middle of it."

The rule as implemented, quoted to the proposal's terms:

- **Base distance** = the table value above
  (`div.spawnDist`, 150/200/250 by type × region) — the
  proposal grows "**over the table value**", so the matrix is
  untouched and its self-test pinning stands.
- **Growth** = **+50 m per active ground unit**, **capped at
  300 m**. Worked values: a lone unit on an empty field spawns
  at the exact table value; the 2nd ground unit at table+50;
  the 3rd at table+100; the 4th at table+150 — so from a 250
  cell the sequence runs 250 / 300 / 300 / 300, from a 200
  cell 200 / 250 / 300 / 300, from a 150 cell 150 / 200 / 250
  / 300.
- **Counting rule.** "Active ground unit" = a registry slot
  in the ground range (0..`kBkGroundCap`-1) with
  `used == true` at the moment of the pick — staged-loading,
  enroute, on-scene and leaving units all count; freed slots
  do not. Two points the proposal does not spell out, resolved
  as follows and flagged here:
  - **The spawning unit itself is not counted.** Its slot is
    already `used` (staged) when `BackupSpawnUnit` runs, so
    counting it would add +50 to *every* spawn, including the
    first unit on an empty field — contradicting "over the
    table value" and the gameplay line (it is the units
    *already in the scene* that push the next one out). This
    is also item #5's established convention: its rotation
    count excludes the spawning unit's own slot the same way.
  - **The air unit does not count.** Proposal #6's own word
    is "ground unit"; the air slot is not one. This
    deliberately differs from #5's rotation count, whose
    proposal text said "the number of active units" and so
    counts the heli. A live helicopter therefore rotates a
    ground unit's bearing (#5) but does not push its spawn
    distance out (#6) — each proposal's literal term governs
    its own count.
  - Ground *service* units (ambulance, coroner, firetruck)
    are ground registry units: they count toward other
    units' distance and their own spawns grow, exactly as
    they take #5's rotation/exclusivity. The partner is not
    a registry unit, never counts, and his own 55 m on-foot
    spawn is untouched (below).
- **"Relaxing as units dismiss"** is structural, not a decay
  timer: there is no accumulator state. The count is read
  live from the `used` flags at each spawn pick, and
  `BackupFreeUnit` clears a slot the moment a unit leaves
  the registry — so the first spawn requested after a
  dismissal automatically uses the smaller count. (PC's
  −20/s timed decay is the mechanic the proposal calls this
  a "light approximation" of; the proposal's own relaxation
  term is dismissal, and that is what is built.)

## The change (one file, `src/backup_pursuit.cpp`)

- **One helper** beside #5's spawn-geometry helpers:
  `BackupActiveGroundUnitCount(selfSlot)` — the ground-only
  count above (slots 0..`kBkGroundCap`-1, `used`, self
  excluded), with the deliberate difference from
  `BackupActiveUnitCount` (all-slots, #5) stated in its
  comment.
- **The one call site** in `BackupSpawnUnit`'s ground
  branch now computes
  `spawnDist = min(div.spawnDist + 50 × count, 300)` and
  passes `spawnDist` where it previously passed
  `float(div.spawnDist)`. Nothing else at the site moves:
  anchor, heading, slot and the return handling are
  unchanged.

**Composition with #5, as required:** the growth is applied
to the `dist` argument of the same pick #5 amended, so the
rotated bearing order and the node exclusivity ride on the
grown distance with no change to their code. The claim test
stays an **absolute 5 m** (2D) against live units' recorded
spawn points — not dist-relative — exactly as #5 built it.
**Fallback:** the raw-point path inside
`BackupFindSpawnNode` uses the same `dist` argument it
always did, so the fallback point sits at the grown distance
too — pre-#6 behaviour (fallback = same distance as the node
search) preserved, not re-decided.

**Air spawns: out of scope, unchanged.** The air branch of
`BackupSpawnUnit` does not consult the table or the pick at
all — fixed 300 m behind the anchor at anchor Z + 120 m —
and proposal #6 does not mention air. Noted collision of
figures: the ground cap (300 m) equals the air spawn's fixed
300 m. That is a coincidence of two independent numbers —
the cap binds only the ground computation; the air spawn
neither reads it nor is affected when a ground spawn caps
out beside it. **Partner spawn untouched:** his stage-1
`BackupFindSpawnNode` call (55 m, `selfSlot = -1`) passes
its own literal distance and is outside the registry path
entirely.

**Scope held:** spawn distance only, at the one pick.
Pursuit joiners, roadblock units, stop-queue units and
anchored EMS units all spawn through `BackupSpawnUnit`, so
they take the progressive distance like any registry unit —
their anchors, park points and missions are untouched.
Spawn timing (the staged load and its 6 s stand-down), unit
composition, the drive-in (items #1/#2 speeds and ramp), and
dismissal are byte-for-byte unchanged.

## Gates

- Fingerprint **5/5** · signature **PASS** · post-checks **PASS**
- Clean == incremental **byte-identical** (incremental
  recompiled exactly one unit: `backup_pursuit.cpp`)
- Host suite **160 passed / 0 failed** (unchanged — the suite
  covers the pure DLS decision functions, not the live backup
  spawn path; stated plainly, the proof for this item is the
  hardware rows below)
- Census **115, unchanged** (Check 9 / Check1 10 / Check2 96 —
  delta 0; `backup_pursuit.cpp` carries no self-test call
  sites, and the table-value self-test still pins the
  unmodified matrix: the growth is computed at the call
  site, never stored in the table)
- Manifest diff vs the `2fde7fa2` ZIP: identical 76-entry
  file list; contents differ in exactly **one file —
  `src/backup_pursuit.cpp`**; all 76 entries of the new ZIP
  verified byte-identical to the built tree

## Hardware proof rows (verdicts owed)

1. Request a **first unit on an empty field** (no other
   backup active): it spawns at the **base table distance**,
   exactly as before this build — same arrival time, same
   drive-in. (In the city that's the 250 m cell: the blip
   appears at the familiar range.)
2. With **two ground units already active** on a scene,
   request another: it spawns **visibly farther out
   (~+100 m over its table value)** — from a 150 cell it
   appears at ~250 m, from a 250 cell it is already at the
   300 m cap — and takes noticeably longer to drive in.
   It does not materialise in the middle of the scene.
3. Fill the field (all 4 ground slots live, e.g. a 250-cell
   type): further spawns **stop growing at 300 m** — the
   distance does not keep stretching past the cap. Then
   dismiss the units and request again: the next spawn is
   back at the **base table distance** (the growth relaxed
   with the dismissals).

## Deliverables (verified on disk)

- `~/workspace/lspdnx-1a8e5708.nro` — SHA-256 above
- `~/workspace/lspdnx-src-1a8e5708.zip` — SHA-256
  `01d5a5e3fa97d5e626f2c8acb023c3663b93326c743fa5d232f51ddbabab28ec`,
  889,598 B, 76 files
- This report at `docs/BACKUP-MECH-06-SPAWN-DISTANCE-REPORT.md`
  and at the tree root
