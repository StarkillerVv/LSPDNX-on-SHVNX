# Phase 1 — DoorLock same-floor gate

StarkillerVv's hardware verdict: *"You should not be able to
lock/unlock a door on a different floor. Only doors on the same floor
as you."* Target acquisition in the DoorLock subsystem now refuses
any door that isn't on the player's own storey.

## Where the gate was added (`src/main.cpp`, DoorLock section only)

One named constant drives both acquisition paths:

```cpp
constexpr float kDoorSameFloorZ = 1.6f; // target must share player's floor
```

A candidate is eligible only if `|door.z − player.z| ≤ 1.6 m`. Floor
heights in these buildings run 3 m+, so 1.6 m cleanly separates
storeys while tolerating door thresholds, ramps and small level
changes on the same floor. The value is a single tunable constant.

- **Camera raycast** (`DoorRayTick`): the gate runs during hit
  validation — after the object / known-model / use-range checks,
  before the hit is stored in `lastRay`. A hit on another floor is
  discarded outright, so it can never become the target, never shows
  the prompt, and never triggers the default-unlock-on-first-
  acquisition bookkeeping.
- **Proximity fallback** (`DoorFallbackTick`): the gate is part of
  the sweep's candidate-acceptance test. A candidate on another
  floor is skipped, so the completed sweep commits the nearest
  *eligible* door instead of the nearest door full stop.

## What deliberately did NOT change

- **Enforcement is not gated.** The round-robin pass that re-asserts
  tracked doors' states within 80 m maintains state, it does not
  target — a cell locked downstairs stays locked while the officer
  is upstairs.
- Toggle native path (closest-door + unstreamed patterns), the
  default-unlocked policy, the 746-model catalog, prompt mechanics,
  menu/vehicle safety — all untouched. The delta is the constant,
  two gate checks, and comments.

## Build

- `build/lspdnx.nro` — **73,728 B**, SHA256
  `5a173638e9367a4d7d20f75160c625e10a00affd5edea4b2fbd47fdb6ab027c5`,
  ModuleId `0b0923f2d3b8fc3acd6c991b28b27a881bb72b2b`
  (auto-stamped by build.sh, non-zero), SDK post-checks **PASS**.
- Not hardware-tested — that's StarkillerVv's side, per the usual
  loop. Everything since Phase 1 (menu capture, MP step, stations,
  DoorLock, door policy, station blips, MRPD wanted zone) is in this
  same file.

## Hardware retest

1. **Cross-floor negative (raycast).** At MRPD, stand in the lobby
   above the cells floor and aim the camera at a cell door below:
   no "Right D-pad" prompt may appear, and pressing Right D-pad
   must do nothing.
2. **Cross-floor negative (proximity).** Stand on the floor directly
   above/below a catalog door without aiming at anything: no prompt
   from the proximity fallback either.
3. **Same-floor positive.** Go downstairs to the cells floor: aim at
   the same cell door → prompt appears, Right D-pad locks/unlocks
   as before.
4. **Control case.** Back in the lobby, a door on the lobby floor
   still prompts and toggles from the spot used in step 1.
5. **Enforcement intact.** Lock a cell door downstairs, go upstairs:
   the cell must stay locked (walk back down and try it) even though
   it can no longer be targeted from upstairs.
