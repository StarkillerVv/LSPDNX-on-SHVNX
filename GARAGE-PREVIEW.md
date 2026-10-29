# Garage: original LSPDNX roster + vehicle preview (2026-10-18)

Build: `build/lspdnx.nro` — **131,072 B**, SHA256
`d3fba631a3ea0549270a3108669c1a38c0616ea00c5b9025ed29e1ce7b5426ae`,
ModuleId `e8695f80c7b03205f97d20edb2979691a2639fb8`. Fingerprint audit
5/5 PASS, signature audit PASS, post-checks PASS, byte-identical
rebuilds. Phase 1 duty and the Phase 2 DLS memory engine are untouched;
only the garage list source, the menu row capacity, and the new
preview machinery changed.

## 1. The vehicle list — from the original LSPDNX

Source (verbatim): the original LSPDNX's patrol vehicle
picker, `LSPDNX_VEHICLE_MODEL(INT index)` in
`~/workspace/lspdfr-nx/upstream/source/lspdnx/the original`, **lines
294–313** (index → MODEL_NAMES), with the picker's own display names
from the duty-menu renderer, **the original lines 828–841**. The index was
cycled with wraparound 0..13 in the original (`the original, lines 769–771`,
stored in `the original, lines 58`) — a single flat picker, **not** organized
per agency — so the Garage page lists it flat too, all 14 rows at
every station/agency (the footer still shows the current agency, as
before). Hashes below are JOAAT of the model name — the values the
original's MODEL_NAMES constants resolve to — cross-checked against
hashes already proven in this codebase (police `0x79FBB0C5`, sheriff
`0x9BAA707C`, police2/police3 in the loadout tables).

| # | Model | Hash | Row label (original's name) |
|---|-------|------|------------------------------|
| 0 | POLICE | 0x79FBB0C5 | Police Cruiser |
| 1 | POLICE2 | 0x9F05F101 | Buffalo |
| 2 | POLICE3 | 0x71FA16EA | Interceptor |
| 3 | POLICE4 | 0x8A63C7B9 | Unmarked |
| 4 | POLICEB | 0xFDEFAEC3 | Police Bike |
| 5 | POLICEOLD1 | 0xA46462F7 | Old Buffalo |
| 6 | POLICEOLD2 | 0x95F4C618 | Old Interceptor |
| 7 | SHERIFF | 0x9BAA707C | Sheriff Cruiser |
| 8 | SHERIFF2 | 0x72935408 | Sheriff Buffalo |
| 9 | FBI | 0x432EA949 | FIB Buffalo |
| 10 | FBI2 | 0x9DC66994 | FIB Granger |
| 11 | RIOT | 0xB822A1AA | Riot Van |
| 12 | RIOT2 | 0x9B16A3B4 | RCV |
| 13 | PRANGER | 0x2C33B46E | Park Ranger |

What changed in the plugin: `GarageVehicleRowCount()` now returns 14
(the roster), `GarageMenuRow()` labels rows with the original's
display names and keys the "out" marker off the roster hash, and
`GarageMenuActivateRow()` spawns from the roster. `GarageLoadoutIdx()`
is deleted. The LSPDFR 0.4.9 decomp loadout tables
(`src/loadout_tables.h`) are **unchanged** and still drive agency
loadouts, peds, and inventories everywhere else — only the garage list
stopped reading them (several decomp-only models — police5,
polimpaler5/6, poldorado, polterminus, … — evidently don't spawn on
the port; they no longer appear in the garage).

**Flagged choice — which original list:** the original has other
vehicle lists (the original's AI backup-unit rosters, callout/traffic
suspect vehicles). The the original picker is the player's own duty/garage
roster — the one the player cycled and spawned from
(`LSPDNX_SPAWN_CRUISER`, the original, lines 315) — so it is the one used.

**Flagged choice — row labels:** rows show the original's own picker
names ("Police Cruiser", "FIB Granger", "RCV", …) rather than raw
model names, because those are the names the original presents to the
player for this exact list.

**Consequential change — menu capacity:** the menu panel was capped
at 12 display rows (Page row + 11), sized for the old loadout lists
(max 7 vehicles). The 14-row roster + Page row + Store Vehicle row
needs 16, so the cap is now `kMenuMaxDisplayRows = 17`, applied to the
DrawMenu label/value arrays, its fill loops and count clamp, and
MenuCurRows' garage branch. Duty (5 rows) and DLS (4 rows) rendering
is unaffected. (One stale string went with it: the unreachable
empty-garage placeholder no longer says "in this loadout".)

**One-line data addition:** `riot2` (0x9B16A3B4) was missing from
`kVehicleNames` — added, so the Store Vehicle row (and DLS name
resolution) can name an RCV instead of falling back to "LSPDNX
vehicle".

## 2. The preview — lifecycle as implemented

State lives in `GarageState` (preview entity/model/station, staged
load fields, a blocked flag, and a duty-edge latch). `GarageTick()`
calls `GaragePreviewTick()` every tick; it reconciles a **desired
state** rather than hooking individual menu events, so no exit path
can orphan a car:

- **Desired** ⇔ menu open ∧ page = Garage ∧ cursor on a vehicle row
  (content row = `g_menu.row − 1`; the Page row and the Store Vehicle
  row want no preview) ∧ player inside that station's garage zone.
- **Not desired** → preview entity deleted, any in-flight model
  request released, all preview fields cleared. This one rule covers
  page flips (LB/RB and the Page row), menu close (B or LB+Up),
  walking out of the zone (which also drops the page), moving to the
  Store row, and menu teardown generally. A **duty edge**
  (`g_core.onDuty` change) additionally forces a delete before the
  desired state is re-evaluated.
- **Highlight changes** → the old preview is deleted and the new model
  loads with Take's discipline: `REQUEST_MODEL`, poll
  `HAS_MODEL_LOADED`, 5 s deadline. A load that times out (or a spawn
  that returns nothing) marks the row *blocked*: no preview, no
  retry until the highlight changes; the row stays selectable and
  Take surfaces the existing "Vehicle failed to load" behavior.
- **Spawn** (at the station's GarageSpawnPosition — the same
  `GarageSpawnPos()` helper Take now shares): `CREATE_VEHICLE` →
  `SET_VEHICLE_ON_GROUND_PROPERLY` → mission entity →
  `SET_VEHICLE_ENGINE_ON(false)` → `SET_VEHICLE_DOORS_LOCKED(2 =
  VEHICLELOCK_LOCKED`, dev_ng `commands_vehicle.sch` LOCK_STATE) →
  `FREEZE_ENTITY_POSITION(true)`. A showroom car.
- **Take = claim the preview** (the cleaner option — no delete +
  respawn of the same car at the same spot): when the highlighted
  row's model and station match the live preview, `GarageClaimPreview`
  unfreezes it, unlocks the doors (1 = VEHICLELOCK_UNLOCKED), sets
  plate "LSPDNX", deletes the previous tracked LSPDNX vehicle (with
  the DLS-instance shutdown, exactly as Take/Store do), and makes it
  the one tracked vehicle with the usual "ready in the garage"
  notification. If no matching preview exists (still loading, blocked,
  natives missing), Take falls back to today's path: preview deleted,
  `GarageRequestSpawn` runs the staged spawn.
  **In-flight swap release (2026-10-20, register J-06):** a
  deferred swap can be in flight (`previewStage == 1`, replacement
  model requested) while the standing preview is claimed;
  `GarageClaimPreview` now releases `previewWantModel` under the
  same condition `GarageDeletePreview` uses, before zeroing the
  preview fields — previously each claim-during-swap pinned one
  model for the session.
- **While a Take load is in flight** (`spawnStage == 1`) the preview
  does not arm — the incoming car owns the pad.
- **Pad guard:** a preview never spawns within 6 m of the tracked
  LSPDNX vehicle. This is what keeps post-claim browsing clean: after
  claiming, the same row is still highlighted and your new car sits
  on the pad — the preview stays blocked (same no-retry path as a
  failed load) instead of stacking a duplicate on top of it. Drive
  the car off the pad and the preview can arm again.
- **New natives, probed like the other Phase 2 natives**
  (`nativeIsAvailable` flags in `g_p2n`, each feature degrades
  cleanly if absent): `FREEZE_ENTITY_POSITION` 0x5c65dddc219b3aa5,
  `SET_VEHICLE_ENGINE_ON` 0x371d594409a68a18, `SET_VEHICLE_DOORS_LOCKED`
  0x3b2646b62e7bbe11 (hashes cross-checked against dev_ng).
- **Preview is not duty-gated** (browsing off duty still shows the
  car; the row still says "on duty only" and Take still refuses) —
  the spec gates the *take*, and the preview is the browsing aid.

Known limits, by construction: the preview shares the one spawn pad,
so a random traffic car parked exactly on the pad can overlap a
preview spawn (the original mod cleared the area before spawning its
cruiser; deleting strangers' cars for a preview was judged worse).
The preview is one car at a time — the highlighted row only.

## 3. Self-test

Kept green and honest; two additions next to the existing
`garage stations=9` check, both in the Phase 2 section:

- **Roster integrity** — count == 14, all hashes nonzero and
  pairwise distinct, all labels present, ends spot-checked against
  the source order (0 = 0x79FBB0C5 POLICE, 7 = 0x9BAA707C SHERIFF,
  13 = 0x2C33B46E PRANGER). Reported as a new line:
  `PHASE2 garage roster=14 original OK`.
- **Preview starts cold** — at boot: no preview entity, no load in
  flight, no wanted target, not blocked. (Runtime preview behavior
  itself is hardware-verified below, not self-tested — spawning a car
  during the boot test would be wrong.)

## 4. Hardware test script

Setup: stock ScriptHookV-NX v1.1, install the new `lspdnx.nro`
(replaces the current build), no routeb probes.

1. **Boot** — self-test passes; `lspdnx-selftest.txt` contains
   `PHASE2 garage roster=14 original OK` and ends PHASE2 PASS /
   PHASE1 PASS.
2. **The list** — go on duty at MRPD (Downtown), stand in the garage
   zone, open the menu (LB + D-pad Up), flip to the Garage page.
   Expect the original 14 rows: Police Cruiser, Buffalo, Interceptor,
   Unmarked, Police Bike, Old Buffalo, Old Interceptor, Sheriff
   Cruiser, Sheriff Buffalo, FIB Buffalo, FIB Granger, Riot Van, RCV,
   Park Ranger. The decomp-only names (police5, polimpaler5,
   poldorado, polterminus…) are gone.
3. **Preview** — scroll down the rows: the highlighted car stands at
   the spawn point, engine off, frozen; scrolling swaps it for the
   newly highlighted model. Rest on the Page row or the Store Vehicle
   row → no preview car. Flip pages with RB/LB or close the menu (B)
   mid-preview → no car left behind. Reopen and scroll — the preview
   returns.
4. **Take claims** — highlight a car, press A: the same car unfreezes
   and unlocks (no flicker/respawn), plate reads LSPDNX, "ready in
   the garage" posts. Drive it out. Take a second car from the page:
   the first is deleted (one tracked vehicle, as before).
5. **Store** — bring the car back within 30 m of the garage, use the
   Store Vehicle row: stored, as before.
6. **Off duty** — end the shift, reopen the Garage page: rows read
   "on duty only", Take refuses with the usual message, but the
   preview still shows while browsing.

Send back: `lspdnx-selftest.txt` (from
`switch/gtav-scripthook/settings/`) plus what you saw — especially
whether every one of the 14 now previews/spawns, and whether any exit
path left a car behind.
