# Phase 1 — Door policy consolidation + station blips

Two StarkillerVv directions (2026-10-17) applied on top of the
stations + DoorLock build:

1. *"you can remove paleto and sandy sherif door unlock call and
   only stick with DoorLock implementation?"*
2. *"any doors should be unlocked by default. Then remember the
   state if changed?"*

Plus a third item the same session: **map blips for all police
stations.**

## What was removed (sheriff door unlocks)

In `StationAccessTick`'s sheriff state machine (`src/main.cpp`):

- The `DOOR_SYSTEM_SET_DOOR_STATE` calls for **Sandy Shores**
  (door-system hash `1344911780`) and **Paleto Bay** (`1815504139`,
  `-588495243`) — both applications: the one at trigger time and the
  "boost" re-application after the IPL/interior evidence landed.
- The machinery that existed only for them: `ApplySheriffDoors()`,
  the `doorA` / `doorB` / `hasDoorB` config fields and the
  `doorsDone` / `doorsBoosted` runtime fields on `SheriffStation`,
  the station section's `DOOR_SYSTEM_SET_DOOR_STATE` availability
  probe (and its hash constant), and the ` doors=` segment of the
  per-station `stations.txt` lines.
- The completion condition no longer waits on a door step: a
  sheriff station is `open` when its interior sequence has run (or
  the requested IPL form is active with the interior open).

**Untouched:** the cap-IPL removal, the three-form IPL fallback
chain, the pin / activate / un-disable / un-cap interior sequence,
and the **MRPD lobby-door unlocks** (the `OAI_PoliceStationRooms`
pair via `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE`, re-asserted in
range) — he only named Paleto and Sandy. Door state at the two
sheriff offices is now entirely DoorLock's job.

## DoorLock state policy — the new flow

Doors are **unlocked by default**; a state the player sets is
remembered and wins. In `DoorLockTick()`:

1. **First target acquisition** of a door that is **not** in the
   session table: DoorLock applies the **unlock** itself — both
   native patterns the toggle uses (`SET_STATE_OF_CLOSEST_DOOR_OF_
   TYPE` + `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE`, with
   `locked=false`) — and inserts a record `{locked=false}`. The
   prompt for that door reads `Right D-pad: Lock door`.
2. **The record is the truth from then on.** The previous build
   seeded an untracked door's prompt once from
   `GET_STATE_OF_CLOSEST_DOOR_OF_TYPE` (as `doorlock.sc` did); that
   seeding is **gone** — the native, its hash constant, and its
   availability probe were removed. A door's prompt state never
   comes from the game anymore.
3. **Toggling** flips the record's `locked` flag and applies it
   through the same two patterns, exactly as before.
4. **Enforcement** (the existing round-robin re-assert of tracked
   doors within 80 m) now covers default-unlocked records too,
   because they are ordinary table entries: a door the player
   locked stays locked, and a default-unlocked door stays
   unlocked, while in range.

Nothing else about DoorLock changed: camera-raycast + proximity
targeting, the 746-model catalog, prompt-only feedback (no marker),
menu/vehicle safety, session-only 64-entry table.

## Station blips

> **SUPERSEDED (2026-10-17, later build):** the one-shot creation
> described below never appeared on hardware — it fired in the same
> tick as the ON_ENTER_MP transition, which wiped the blips, and the
> one-shot flag prevented recovery. `StationBlipsTick()` is now a
> self-healing keeper (per-station handles, MP-gated creation, ~2 s
> DOES_BLIP_EXIST re-verification). See **PHASE1-BLIPFIX.md**. The
> sprite/colour/display/name choices below are unchanged.

One map blip per police station — all **11** rows of the station
table (`kStations`), at the table Position, named with the table
name (`BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING")` +
`ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME` +
`END_TEXT_COMMAND_SET_BLIP_NAME`, the SDK's pattern; all wrappers
verified in `include/natives.h`).

- **Sprite 60** — the game's police-station blip sprite.
- **Colour 3** — `BLIP_COLOUR_BLUE` (dev_ng `commands_hud.sch`),
  the police blue.
- **Display 4** — `BLIP_DISPLAY DISPLAY_BOTH`: shown on the
  frontend map **and** the minimap.
- **Short range OFF** (`SET_BLIP_AS_SHORT_RANGE(blip, false)`) —
  the blips show from across the map, not just nearby.
- **Creation point:** a one-shot in `StationBlipsTick()`, at the
  first tick where the player ped exists — the same lifecycle point
  as the MRPD MP step and the other one-time world setup. A session
  flag makes it fire exactly once (no duplicates on re-entry), and
  the plugin **never removes** the blips. Stations with a zero
  position would be skipped (none of the 11 are zero).
- Every blip call sits behind a `nativeIsAvailable` probe, like
  the other sections: without `ADD_BLIP_FOR_COORD` the step is
  skipped whole; a missing setter leaves that aspect at default.

## Build

- `build/lspdnx.nro` — **73,728 B**, SHA256
  `a48bb2973fd14f24be3771e5ed8ca0e0fbe5c8ae46d26b9e656fedd78eb7d9a3`,
  ModuleId `5f94e875ecb5e7439d6de30876167c845f97a4b3`
  (auto-stamped by build.sh, verified non-zero on disk),
  post-checks **PASS**.
- (The consolidation alone, before the blips went in, built at
  69,632 B / SHA256 `d443ece7…` / ModuleId `95d88363…` — the
  removals shrank the DoorLock build's 73,728 B before the blip
  code brought it back to the same page-rounded size.)

## Retest (hardware)

1. **Station blips.** Boot, open the map: all 11 stations show the
   police-station blip (blue, sprite 60), each labelled with its
   station name from the table and sitting at the right position —
   check a far one (Paleto Bay Sheriff Station, Bolingbroke
   Penitentiary) from across the map: short range is off, so it
   must be visible without travelling there. Re-enter the world /
   reload: no duplicate blips.
2. **Sandy Shores sheriff.** Drive in (station pass opens the
   interior as before). Aim at the office door: the prompt reads
   `Right D-pad: Lock door` (default-unlocked — the station pass
   no longer unlocks this door itself; DoorLock applied the
   default on your first aim). Lock it with Right D-pad, walk away
   out of range, come back: it must still be locked (your change
   is remembered and enforced). Unlock it again and walk in.
3. **Paleto Bay sheriff.** Same drill at the Paleto office: aim →
   `Lock door` prompt → lock → leave and return → still locked →
   unlock → enter.
4. **MRPD unchanged.** The heist interior loads as before and the
   two lobby doors are still unlocked by the station pass; aiming
   at one prompts `Right D-pad: Lock door` and DoorLock lock/unlock
   works on them as in the DoorLock retest.
5. **Stations log.** `stations.txt` sheriff lines no longer carry a
   `doors=` segment; stages still reach `open`.
