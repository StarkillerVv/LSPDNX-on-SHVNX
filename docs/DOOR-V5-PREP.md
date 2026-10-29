# DoorLock v5 — prep (2026-10-21)

Status: ORDERED by StarkillerVv (main chat, 2026-10-21 13:58–13:59: "continue work" + "Prepare to work and send it to the other agent from LSPDNX"). Supersedes the V4 pairing design. The white-sphere range amendment (13:58) is folded in.

## Why v5 exists

- V4 (build 5c103d32) is NOT hardware-confirmed: StarkillerVv reports double doors still lock separately (2026-10-21).
- Root structural problem, verified by reading the tree: V4 derives the pair at runtime from a `GET_CLOSEST_OBJECT_OF_TYPE` sweep over all 746 catalog models around the targeted leaf (amortized `DoorPairTick` + synchronous `DoorPairSyncSweep` at the press), cached per leaf, with reciprocal session links (`LinkDoorPair`) and a discovery-adoption rule in `PairScanFinish`. That sensor was never proven for door objects on this port, and its negative verdict is SILENT — the feed prints the singular "Door locked", indistinguishable from a true single door. Four versions (v1–v4) iterated on geometry around the same sensor.
- No placed-door dataset exists to bake pairs from (checked: OAI `doors.sc` is a model catalog like `door_models.h`; bob74's set carries no door placements). Pairing stays a runtime act — but on the proven sensor.

## His rulings (constraints, all 2026-10-21)

1. **Keep the native apply path.** Per leaf: `SET_STATE_OF_CLOSEST_DOOR_OF_TYPE` + `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE` (the existing `ApplyDoorBoth`). "It already works great with the native door lock system."
2. **No registration model** (DoorGateLock-style manual Add Door): rejected explicitly.
3. **No freeze/pin mechanism** (DoorGateLock's `FREEZE_ENTITY_POSITION` + per-tick coords/rotation pin): rejected explicitly.
4. **Sphere spec:** small, semi-transparent, WHITE sphere at the door, shown ONLY while the door is locked; unlocked doors draw nothing. **Range: the sphere generates at the same distance at which the door can be unlocked — not further, not closer.** No separate sphere radius.

## The v5 design

### Pairing — raycast fan at the press

- Sensor: the shape-test LOS probe — the same primitive targeting already uses successfully on this port (`START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE` / `GET_SHAPE_TEST_RESULT` in `DoorRayTick`).
- On a toggle press, compute the targeted leaf's bounding-box centre:
  - `GET_MODEL_DIMENSIONS(model, &min, &max)` → centre offset = ((min+max)/2 on each axis).
  - Transform to world with `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(leafEnt, centreOffset)` — all Vector3 composed via the tree's `MakeVec` helper (brace-init landmine).
  - Heading/plane from the leaf entity (`GET_ENTITY_HEADING` is already probed for the door section).
- Cast TWO probes from that centre, along the leaf's own plane: ± its right vector, length ~2.8 m, at centre height, object-inclusive flags matching the targeting probe.
- A probe hit on an object whose model is in the door catalog (`DoorModelKnown`) = the partner: live entity, fresh coords from `GET_ENTITY_COORDS`, keyed (model + coords rounded to 0.1) exactly as session records are.
- Apply the new state to BOTH leaves in the same tick via `ApplyDoorBoth`, `RecordDoor` both, feed text plural ("Doors locked" / "Doors unlocked"). No hit on either side = single-door toggle, exactly today's behaviour.
- The pair is re-derived at every press. There is NO stored pair state.

### Removals

- `DoorPairTick` amortized sweep, `DoorPairSyncSweep`, the pair cache (`PairCacheFor` verdicts as a pairing input), `LinkDoorPair` reciprocal links and every `hasPair` consumer in the toggle path, `PairScanFinish`'s adoption rule, `PairScanRing`.
- First-acquisition adoption disappears with them: a fresh pair's leaves simply share state from the first toggle that fans — the default-unlock policy still applies per leaf at first acquisition, unchanged.

### Log

- The toggle line keeps its existing fields and gains the fan verdict per side: hit (model + coords) or miss, e.g. `fan L hit 0b11ba3d @(…) R miss`. Any future pairing failure must be readable from this one line.

### Locked-door sphere

- For each tracked session record with `locked == true`, while the player is within the door's interaction range — the SAME range check that makes the door toggleable today (`kDoorInteractRange` against the record's coords; no new constant, no wider band) — draw:
  - `DRAW_MARKER` sphere type (**verify the type value against dev_ng / the SDK headers before it enters the build** — do not ship from memory),
  - at the record door's bounding-box centre (same centre math as the fan origin; for a record without a live entity, resolve the object at the record coords or skip the draw that tick — never draw at the raw origin),
  - small scale (~0.15), colour white (255,255,255) with alpha ~128 (semi-transparent),
  - no bobbing/rotation theatrics: a still sphere.
- Unlocked records draw nothing. Out-of-range locked records draw nothing. Draw discipline (CR-03): at most one sphere per locked in-range record; in practice that is the one door the player is standing at.

## Kept untouched

- Targeting (aim raycast + fallback sweep acquisition), first-acquisition default-unlock, the enforcement loop (round-robin `ApplyDoorClosest` + 1 s unstreamed re-assert), DoorLock's sole-authority claim (`DoorLockClaimed`), the feed texts, station/MRPD door applications.

## Acceptance test (hardware, StarkillerVv)

1. MRPD lobby pair — `v_ilev_ph_gendoor004` (0x5ccfddb8) / `v_ilev_ph_gendoor005` (0x0b11ba3d), ~(450.1, −985.7, 30.8): toggle from leaf A → BOTH leaves lock, feed plural; toggle from leaf B → both unlock. Sphere present on the locked pair while within unlock distance, absent one step beyond it, absent when unlocked.
2. Control: lone `v_ilev_ph_gendoor005` ~(446.0, −989.4, 30.8) toggles alone, feed singular, no fan partner in the log.
3. stations.txt pulled in the SAME boot (the toggle ring is in-memory; a reboot clears it): toggle lines carry the fan verdicts.

## Build gates

- Every native used is verified in the SDK headers / dev_ng first (standing rule): `GET_MODEL_DIMENSIONS`, `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`, the shape-test pair (already in tree), `DRAW_MARKER` + its sphere type value.
- Report build identity as usual: size, SHA256, ModuleId, self-test headline + counted-check deltas.
