# Phase 1 — DoorLock double doors (pair toggling)

StarkillerVv: *"Double doors should be lock/unlocked at the same
time."* DoorLock now treats a double door as ONE door: toggling
either leaf applies the new state to both leaves in the same tick
and records both. This closes the v1 limit PHASE1-DOORLOCK.md
shipped with ("a pair is two toggles").

## The pairing rule — sourced from the original

The rule is `DL_PROBE_PAIR` in `~/workspace/the original, lines 105-144`,
with the pair toggle at `the original, lines 223-234`:

- Right vector from the forward being aimed with:
  `r = (fwd.y, -fwd.x)`.
- For each side `s ∈ {+0.9, -0.9}`: an LOS probe
  (`START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE`,
  `SCRIPT_INCLUDE_OBJECT`) starts at `player pos + r·s`,
  `z = player.z + 1.0`, and runs forward by the aim range.
- A hit counts as the partner when the hit entity is an object
  whose model is the SAME as the targeted door's model, is a door
  (`DL_IS_DOOR`), and its position is **> 0.6 m** from the targeted
  door's own position (so the offset ray clipping the primary leaf
  itself doesn't self-pair).
- The probe is throttled while aiming (original: re-probe every 10
  ticks), and the result is authoritative per probe — a pair not
  seen is not paired.
- On toggle, original applies `DL_SET_DOOR` + `DL_RECORD` to the
  partner with the SAME new lock state as the targeted leaf.

## As implemented (`src/main.cpp`, DoorLock section)

`DoorPairTick()` runs while a door is targeted, mirroring that
rule with the plugin's own plumbing:

- **Geometry (the original's):** probes start at the player position
  offset ±`kDoorPairOffset` = 0.9 m along the right vector, at
  `player.z + 1.0`, and cast forward `kDoorUseRange`. Two probes,
  one per side, run as a cycle through the same async shape-test
  machinery as the aim ray (one side in flight at a time, 250 ms
  dropped-probe abort), throttled to a refresh every
  `kDoorPairRefreshMs` = 150 ms (~ his 10-tick cooldown). The
  completed cycle is cached against the targeted door's identity
  (model + rounded coords) and is authoritative per cycle, like
  `DL_PAIR_FOUND`.
- **Direction (the plugin's idiom):** the original aimed along the
  ped's facing because that was its only aim; the plugin targets
  with the gameplay camera, so the forward is the camera's
  horizontal look direction (yaw from `GET_GAMEPLAY_CAM_ROT`), and
  the right vector is built from it with the original's formula.
- **Acceptance (the original's, plus the plugin's gates):** same model
  as the targeted leaf (catalog membership is the plugin's
  door test — the targeted model is in the catalog by
  construction), > `kDoorPairMinDist` = 0.6 m from the targeted
  leaf's position, **and** the two gates this subsystem already
  lives by: |partner.z − player.z| ≤ `kDoorSameFloorZ` AND
  |partner.z − primary.z| ≤ `kDoorSameFloorZ`, plus a
  sideways-adjacency bound of `kDoorPairMaxHoriz` = 2.2 m
  horizontally from the primary — a same-model door down a
  corridor never pairs.
- **Toggle:** Right D-pad computes the new state from the
  TARGETED leaf's record (`next = !curLocked`), applies both
  native patterns to the targeted leaf, and — when the pair cache
  for this door holds a partner — applies and records the SAME
  state for the partner in the same tick. If the leaves' records
  ever disagree, the targeted leaf wins and this toggle re-syncs
  both.
- **Default-unlock / discovery sync:** the first time a targeted
  door is acquired untracked, the existing default-unlock fires as
  before; when a pair cycle first discovers a partner the session
  table has never tracked, the partner adopts the targeted leaf's
  recorded state (applied + recorded together) — the
  default-unlock for a fresh pair, and the guarantee that a pair
  can't be half-locked from the moment it is known.
- **Prompt:** unchanged — it reads the targeted leaf's record,
  which the records keep equal to the partner's.
- **Enforcement:** unchanged; it now simply maintains both leaves'
  records, as it does any tracked door.
- Single doors (cycle finds no partner) behave exactly as before.
  If the probe/camera natives are unregistered, no pair is ever
  found and DoorLock degrades to the previous single-door v1.

## Build

- `build/lspdnx.nro` — **73,728 B** (unchanged size; the pair code
  fit the existing page-rounded layout), SHA256
  `fb40b56384ccd84710ae51a9b26bc631ba0872c6dba1596d62544437c83f5a46`,
  ModuleId `b7162de6c934109b799c318782c978178b3d7254`
  (auto-stamped by build.sh; verified non-zero on disk, and the
  stamp matches the file's SHA1), SDK post-checks **PASS**.
- Not hardware-tested — that's StarkillerVv's side, per the usual
  loop. Everything since Phase 1 (menu capture, MP step, stations,
  DoorLock, door policy, station blips, MRPD wanted zone, same-
  floor gate) is in this same file.

## Hardware retest

1. **MRPD lobby double doors.** Walk into Mission Row and aim at
   ONE leaf of the lobby double doors. First aim applies the
   default-unlock to the pair; the prompt reads
   `Right D-pad: Lock door`. Press Right D-pad once → walk at
   BOTH leaves: neither may open. Press Right D-pad again (aiming
   at either leaf) → both leaves open again.
2. **Cross-check from the other leaf.** Lock the pair from the
   left leaf, then aim at the RIGHT leaf: the prompt must read
   `Right D-pad: Unlock door` (the records agree), and one press
   unlocks both.
3. **Single door control.** A single (non-paired) door — a cell
   gate in the cells corridor, or any single shop door — still
   toggles alone, exactly as before; locking it must not affect
   any same-model door nearby.
4. **Different-floor negative.** From the lobby, aim at a door one
   storey up/down near a same-model door: no pair behavior, no
   prompt (the same-floor gates still rule acquisition, pairing
   included).
5. **Leave and return.** Lock the lobby pair, walk away for a
   minute, come back: both leaves still locked (enforcement
   maintains both records).
