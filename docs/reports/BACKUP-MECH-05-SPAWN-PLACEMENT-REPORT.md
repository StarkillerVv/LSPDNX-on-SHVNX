# BACKUP MECHANICS #5 — Spawn bearing rotation + node exclusivity

Candidate: **2fde7fa2** — SHA-256
`2fde7fa2051f88488bd8783d55e6afbc24621a268260b57a95d8c6f409e3fddd` ·
1,105,920 B · ModuleId `d2a77746a2da38d9d7512d20deb5504f14d62768`

⚠ **Size collision:** 1,105,920 B is now **six-way** among delivered
NROs (`5956ab2c`, `d606691d`, `6ffcdd37`, `7cfbccdd`, `ed5539af` —
the base — and this candidate). The hash is the only identity.
Verify the SHA-256 before copying to SD.

**Base discipline:** the untouched tree clean-built first and
reproduced `ed5539affb6051e8e07dd130626c7c1ee737091f340d084064deb3cf1c607b9d`
byte-for-byte before any edit (fingerprint 5/5, signature PASS,
post-checks PASS on that base build). Badge stays v0.9.4. Items #1
(response speeds), #2 (arrival ramp), #3 (partner guard) and #4
(chase stacking) are exactly as built — the manifest diff against
the `ed5539af` source ZIP is exactly one file,
`src/backup_pursuit.cpp`, and inside it the diff is confined to four
regions: the `BackupUnit` spawn-record fields, the spawn-geometry
block (helpers + `BackupFindSpawnNode`), and the two
`BackupFindSpawnNode` call sites. The living note `BACKUP.md`'s
unit-pipeline paragraph was updated to match (documentation only —
`BACKUP.md` is not in the source ZIP, same as items #1/#2/#4).

## What the code did before

Ground spawn placement lives in `BackupFindSpawnNode`
(`src/backup_pursuit.cpp`), called from `BackupSpawnUnit` with the
table distance (`kBackupDivs[type][region].spawnDist`, 150/200/
250 m) and from the partner's stage-1 spawn at 55 m:

- A static bearing table `{180, 140, 220, 100, 260, 60, 300}`°
  relative to the anchor heading was tried **in the same fixed
  order for every spawn** — behind the anchor first, widening,
  never a 0° (in-front) bearing.
- For each bearing, the target point (anchor + sin/cos(ang)·dist)
  was resolved with `GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(…,
  1, 3.0f, 0.0f)`; a returned node closer than dist × 0.45 to the
  anchor was rejected as too close, and the **first surviving
  node won**.
- **Nothing recorded which node a unit had spawned at, and
  nothing compared candidates against other units** — two units
  requested together took the same first bearing and, wherever
  the node snap pulled both targets to the same road node,
  materialised on the same spot and arrived from the same sector.
- Fallback (all 7 bearings fail, or the node native is not
  probed): the raw offset point directly behind the anchor
  (heading+180°) at full dist, Z from a `GET_GROUND_Z_FOR_3D_COORD`
  probe at az+40, heading = anchor heading. Always succeeds.

## The proposal and its rules

Proposal #5 (`BACKUP-MECHANICS.md`, ranked list): "**[small]
Spawn bearing rotation + node exclusivity.** Rotate the
behind-first bearing order by the number of active units, and
reject a spawn node already used by a live unit (PC: quadrant
spreading LSPDFR-BM:4087 + used-node rule :4543, approximated
inside LSPDNX's bearing system). Gameplay: simultaneous units
stop arriving from the same sector on top of each other."

The two rules as implemented, quoted to the proposal's terms:

- **(a) Rotation.** The bearing order rotates **by the number of
  active units**: the starting index into the 7-bearing table is
  `(number of active units) mod 7`, and the bearings are then
  tried in rotated order, wrapping. Step size = one table step.
  "Active units" = registry slots **other than the spawning
  unit's own slot** with `used == true` at the moment of the pick
  (staged-loading, enroute, on-scene, airborne and leaving units
  all count — every committed live slot; freed slots do not).
  The spawning unit itself is not counted: on an empty registry
  the rotation is 0, the order is exactly the pre-#5 order, and a
  lone request behaves byte-for-byte as before. The second
  concurrent unit starts at 140°, the third at 220°, and so on.
- **(b) Exclusivity.** Scope: **all live units**, not just the
  same request — a candidate node is rejected when it lies
  within **5 m (2D)** of any other live unit's recorded spawn
  point (5 m ≈ a car length: the same spot). The record is taken
  at spawn from the accepted point and lives exactly as long as
  the unit does: `BackupFreeUnit` resets the whole struct
  (`u = BackupUnit()`), so a freed slot's point stops claiming
  the moment the unit leaves the registry. **Fallback when
  candidates run out:** if every bearing's node is rejected
  (native miss, too-close, or claimed), the pre-existing
  guaranteed raw-point fallback stands (see below) — the pick
  never silently accepts a claimed node instead.

## The change (one file, `src/backup_pursuit.cpp`)

- **`BackupUnit` gains a spawn record** (`spawnX`, `spawnY`,
  `spawnSet`), written by the pick and cleared with the slot.
- **Two helpers** beside the spawn-geometry block:
  `BackupActiveUnitCount(selfSlot)` (the rotation count above)
  and `BackupSpawnPointClaimed(selfSlot, x, y)` (the 5 m 2D test
  against every other live unit's record).
- **`BackupFindSpawnNode` gains a `selfSlot` parameter.** For a
  registry unit it computes `rot`, tries bearings
  `kBearings[(rot + t) % 7]`, and after the existing too-close
  test rejects a node claimed by a live unit. The accepted node
  is recorded on the unit before returning.
- **The fallback follows the same rotated order** (flagged
  reading): the raw point is taken along the first rotated
  bearing whose point is not itself a live unit's recorded
  spawn point — so two units whose node picks both fail do not
  stack on the old fixed 180° point either. If every bearing's
  raw point were claimed, the first rotated bearing is used
  regardless: the guaranteed spawn is the comparison's Axis 1
  ruling ("the guaranteed-spawn fallback is also deliberate and
  arguably better than PC's infinite queue — keep it; it is not
  listed as a fix"). That last-resort case is unreachable in
  practice — at most four ground records can exist (4-ground
  cap) against seven bearings spread ≥40° apart at ≥150 m.
  Ground-Z probe, fallback heading (= anchor heading) and the
  always-succeeds return are unchanged.
- **Call sites.** `BackupSpawnUnit` passes its `slot`. The
  partner's stage-1 spawn passes `-1`: the partner is a single
  persistent officer in his own `BackupState` fields, outside
  the unit registry and its cap — he is never concurrent with
  himself, and proposal #5 governs backup *units* — so his
  55 m on-foot spawn keeps the pre-#5 behaviour exactly
  (unrotated order, no exclusivity, no record). His distance
  band is also disjoint from the units' (55 m vs the ≥67.5 m
  minimum a table-distance node can sit from the anchor).

**Air spawns: out of scope, unchanged, per the proposal's
terms.** Both rules live "inside LSPDNX's bearing system" — the
ground node pick. The air spawn uses no node and no bearing
table (fixed 300 m behind the anchor at anchor Z + 120 m, in
`BackupSpawnUnit`'s air branch) and the air slot is singular
(1-air cap), so no two air units can ever share a spot. The
air unit *does* count as an active unit for a ground unit's
rotation (it is a live registry unit), which is the literal
"number of active units" reading.

**Scope held:** placement selection only. Spawn **distances are
untouched** — the table value is passed through exactly as
before; item #6's progressive distance will compose at this
same call (it changes the `dist` argument; rotation and
exclusivity are independent of the distance value — the claim
test is an absolute 5 m, not dist-relative). Spawn timing (the
staged load and its 6 s stand-down), unit composition, the
drive-in, park points and dismissal are byte-for-byte unchanged.
Pursuit joiners, roadblock units, stop-queue units and anchored
EMS units all spawn through `BackupSpawnUnit`, so they take the
rotation/exclusivity like any registry unit — their anchors,
park points and missions are untouched.

## Gates

- Fingerprint **5/5** · signature **PASS** · post-checks **PASS**
- Clean == incremental **byte-identical** (incremental recompiled
  exactly one unit: `backup_pursuit.cpp`)
- Host suite **160 passed / 0 failed** (unchanged — the suite
  covers the pure DLS decision functions, not the live backup
  spawn path; stated plainly, the proof for this item is the
  hardware rows below)
- Census **115, unchanged** (Check 9 / Check1 10 / Check2 96 —
  no self-test call sites added, removed, or moved; the rotation
  and claim tests are straight-line code inside an existing call
  site and one new helper pair in the same translation unit)
- Manifest diff vs the `ed5539af` ZIP: identical 76-entry file
  list; contents differ in exactly **one file —
  `src/backup_pursuit.cpp`**; all 76 entries of the new ZIP
  verified byte-identical to the built tree

## Hardware proof rows (verdicts owed)

1. Request **three units in quick succession** (e.g. three
   patrol/SWAT requests back to back): they arrive from
   **visibly different bearings** — the first from behind you,
   the next from behind-left, the third from behind-right —
   instead of all three funnelling in from the same sector.
2. Watch the spawn moment on stacked requests (minimap / look
   toward the spawn side as each unit's blip appears): **no two
   units ever materialise on the same spot** — where two units
   would previously have snapped to the same road node, the
   later one now pops in at a different node along its rotated
   bearing.
3. Request a **single unit with no other units active**: it
   spawns and arrives exactly as before this build (behind-first
   bearing, same table distance, same drive-in) — the only
   difference appears once other units are already on the
   field, when the new request's arrival bearing is rotated by
   the count of units already active.

## Deliverables (verified on disk)

- `~/workspace/lspdnx-2fde7fa2.nro` — SHA-256 above
- `~/workspace/lspdnx-src-2fde7fa2.zip` — SHA-256
  `bc8d4a4d059dbb49898badb0826351f245fdcdc370d30606b90704db1346fccf`,
  889,214 B, 76 files
- This report at `docs/BACKUP-MECH-05-SPAWN-PLACEMENT-REPORT.md`
  and at the tree root
