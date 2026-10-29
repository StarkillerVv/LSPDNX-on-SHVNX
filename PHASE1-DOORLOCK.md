# Phase 1 — DoorLock (built-in)

StarkillerVv's direction: *"we'll have to add a doorlock mod so we can
lock and unlock doors and jails."* A built-in DoorLock subsystem in
`src/main.cpp` (new `DoorLockTick()` in the Run loop, after
`StationAccessTick()`), implemented fresh in the plugin's C++ idiom
from his own DoorLock design (goal: doorlock; the original doorlock script).
This is the jail-door mechanism the future Custody phase builds on.

**Design note honored:** *"The marker wasn't very good in OAI."* —
there is **no world marker or sprite over the door in v1**. Targeting
feedback is the context prompt line only.

## How it works

- **Prompt:** while a door is targeted, every tick re-issues the help
  line `Right D-pad: Lock door` or `Right D-pad: Unlock door`
  (reflecting the door's state) via
  `BEGIN/END_TEXT_COMMAND_DISPLAY_HELP` — slot 0, duration 1, the
  per-frame pattern the original build used for its own help text.
- **Toggle:** Right D-pad (`FRONTEND_RIGHT` 190, group 2, just
  pressed, read through the existing `CtrlJust`) while a target is
  active and the menu is closed. The prompt flips to the other action
  on the same frame.
- **Targeting — camera raycast (the NRO upgrade).** The original version
  probed from the ped along its facing; this one aims with the
  gameplay camera: `CAMERA::GET_GAMEPLAY_CAM_COORD` +
  `GET_GAMEPLAY_CAM_ROT(2)` give the ray (direction computed with
  small freestanding sin/cos polynomials — in this link the
  `__builtin_sinf/cosf` forms lower to libm calls that do not exist;
  verified: first build failed to link on exactly that, the
  polynomials replaced them). `SHAPETEST::
  START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE` (flags
  `SCRIPT_INCLUDE_OBJECT` = 16, options 7 = the dev_ng default) casts
  12 m from the camera; `GET_SHAPE_TEST_RESULT` is consumed as it
  lands (status 2 = ready; a probe still pending after 250 ms is
  abandoned so targeting can never jam). The first OBJECT hit whose
  model is in the catalog **and** that stands within **4 m of the
  player** is the target; a 150 ms aim grace keeps single-frame
  misses from flickering the prompt.
- **Targeting — proximity fallback (his original design).** When the
  ray finds nothing — or the probe/camera natives are unregistered —
  a chunked sweep of `OBJECT::GET_CLOSEST_OBJECT_OF_TYPE` over the
  catalog (48 models per tick, full sweep every ~16 ticks) picks the
  nearest door object within **3 m in front of the player** (forward
  dot > 0.3), the original script's on-foot rule.
- **Toggle native path.** The door is addressed by model + entity
  coords through **both** of the port's proven patterns:
  `OBJECT::SET_STATE_OF_CLOSEST_DOOR_OF_TYPE` (0x798E4BBA7A3C56AE —
  the original DoorLock's native) and
  `OBJECT::SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE`
  (0x82EF7F252A48DC41 — the exact native the OAI helper
  `OAI_SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE` wraps, per
  `oai/natives.sc`), so streamed and unstreamed doors both take the
  state. `DOOR_SYSTEM_SET_DOOR_STATE` is deliberately **not** used
  from this side: it keys on a door-system hash, and no coord↔hash
  mapping exists for an arbitrary targeted door — the two patterns
  above need only model + position. (The sheriff-station doors the
  station pass used to unlock by hash were handed to this subsystem
  in the consolidation — here they are ordinary catalog doors, like
  the MRPD lobby pair the station pass unlocks.)
- **State — default-unlocked policy (StarkillerVv, 2026-10-17).**
  Session-only table, cap **64** entries: model hash + coords
  rounded to 0.1 + locked flag. Doors are **unlocked by default**:
  the first time a door that is not in the table is targeted,
  DoorLock applies the unlock itself (both native patterns, exactly
  as a toggle to open) and inserts a `{locked=false}` record. From
  then on the record is the truth — the prompt is **never seeded
  from the game's own door state** (`GET_STATE_OF_CLOSEST_DOOR_OF_
  TYPE` is no longer called at all; the earlier build seeded from
  it, as the original did). Toggling flips the record's flag.
  Table full → the entry farthest from the player is evicted.
- **Enforcement (his `DL_ENFORCE`).** The game re-opens script-set
  door states as interiors stream, so tracked doors within 80 m are
  re-asserted round-robin (8 per tick): closest-door pattern every
  pass, unstreamed pattern once a second per door. This covers
  default-unlocked records too: a door the player locked stays
  locked, and a default-unlocked door stays unlocked, while in
  range.
- **Safety.** Inactive while the menu is open (and any pending probe
  is dropped), inactive in a vehicle (v1 is on-foot only, per his
  spec's 3 m mode). Every DoorLock native is behind a one-time
  `nativeIsAvailable` probe (same pattern as the station section):
  an unregistered native degrades its piece silently — no raycast →
  fallback only; no fallback → prompt/toggle still work off the ray;
  no state natives → targeting still prompts.

## Door model catalog — provenance

Found in the MG tree the DoorLock project generated:
`~/workspace/lspdfr-nx/upstream/source/util/util_door_catalog.sch`
(produced by `tools/Gen-DoorCatalog.ps1` from dev_ng's
`model_enums.sch`: names matching DOOR|GATE|GARAGE|SHUTTER|BARRIER,
LOD/trim/fragment names excluded). The DoorLock goal text says 754
models; the catalog data itself carries **746** CASE entries — 746
is what is embedded, no names were invented or padded.

`tools/gen_door_models.py` extracts the 746 names, hashes each with
GTA joaat (self-checked against `WEAPON_PISTOL` = 0x1B06D571 and
`mp_m_freemode_01` = 0x705E61F2, the same checks as
`gen_loadout_tables.py`), dedupes and sorts them into
`src/door_models.h` (`kDoorModels[746]`), which the tick
binary-searches. Verified after generation: 746 entries, sorted,
unique, and spot hashes present (`V_ILEV_PH_CELLGATE`,
`PROP_DOOR_01`).

## Deliberate v1 limits

- On foot only; no vehicle/gate mode (the original had a 10 m vehicle
  mode — later if wanted).
- One door per toggle. the original treated double doors as a pair
  (sideways pair probe); v1 targets single doors — a pair is two
  toggles. **Superseded 2026-10-17: pair toggling is implemented —
  see PHASE1-DOORPAIR.md.**
- Session-only state, like his spec: a game restart returns every
  door to game default.

## Build

- Current `build/lspdnx.nro` — **73,728 B**, SHA256
  `a48bb2973fd14f24be3771e5ed8ca0e0fbe5c8ae46d26b9e656fedd78eb7d9a3`,
  ModuleId `5f94e875ecb5e7439d6de30876167c845f97a4b3` (auto-stamped,
  verified non-zero on disk), SDK post-checks **PASS**. This is the
  consolidation + station-blips build — see PHASE1-DOORPOLICY.md.
- The DoorLock build itself was also 73,728 B (SHA256 `e8a467c3…`,
  ModuleId `bb6386eb…`; stations build before it was 61,440 B),
  BSS 4,096 B, post-checks PASS. Both prompt strings verified
  present in the binary; `kDoorModels` in .rodata, DoorLock state
  in .bss.
- Not hardware-tested — that's StarkillerVv's side, per the usual
  loop. Everything since Phase 1 (menu capture, MP step, stations)
  is in this same file.

## Hardware retest

1. **MRPD lobby doors.** Boot, walk into Mission Row. Aim the camera
   at one of the two lobby doors (the pair the station pass
   unlocks): the prompt `Right D-pad: Lock door` should appear —
   first aim applies the default-unlocked policy and records the
   door as unlocked (the station pass left it unlocked too).
   Press Right D-pad → prompt flips to `Right D-pad: Unlock door`;
   try to walk through — the door must not open. Press Right D-pad
   again → prompt flips back; the door opens.
2. **A cell door.** In the MRPD cells corridor (heist interior,
   downstairs), aim at a cell gate: prompt appears, Right D-pad
   locks it (gate won't open), again unlocks it. Walk away and come
   back — a locked cell must still be locked (enforcement).
3. **A random city door.** Any shop/building door downtown: aim →
   prompt → lock → it won't open → unlock → it opens. Also test one
   door while standing off to its side (not facing it): the camera
   ray should still pick it up when the camera aims at it, and the
   proximity fallback should catch a door right in front of you even
   if the camera aim is slightly off.
4. **Negatives.** Open the Duty menu near a door: no prompt, Right
   D-pad only navigates the menu. Get in a car: no prompt near
   doors. Aim at a wall / a ped / a car: no prompt.

Watch items (report what you see): prompt flicker while holding aim
on a door (would point at the help duration pattern), raycast misses
at very close range in third person (camera behind the door's near
plane), and whether a door the game locks by default is found
unlocked after the first aim (the default-unlocked application) —
plus its flip side: a door you locked must not drift back open.
