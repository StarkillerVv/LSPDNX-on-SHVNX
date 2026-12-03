# Policeb at the garage — report

Candidate **`c9e03a4f`** — 1,216,512 B, SHA-256
`c9e03a4f230c4f250f0a102f9b6e06f3b8b7e6bc3c130bb8b014d6babb00f89c`,
ModuleId `6d043b36…`. ⚠ **Same size as the base `21a5425d` — verify by hash
before booting.** Base `21a5425d` reproduced byte-for-byte before editing.
v0.9.5 welcome badge untouched.

## The honest finding first: policeb was missing from NO list

The roster code was read before anything was written, and the bike is
already in it:

- **Selector roster** (`src/dutyflow_tables.h:141`): `kDutyVeh_all` carries
  `{0xFDEFAEC3u, "Police Biker"}` at **index 6**; `kSceneRoster` is that
  list, count **18**. The hash was verified against joaat("policeb").
  The scene (`SceneList()`, duty.cpp:3477) returns this roster, the
  Vehicle row cycles it by index, and the panel shows "Police Biker".
- **There is no second garage list.** The old flat 14-car Garage PAGE
  (the SanScript roster) was replaced whole by the vehicle selection
  scene; menu page 2 is retired (`menu.cpp:394`). The scene is the only
  garage.
- **DLS is there too**: setting 6 ("policebike", dls.cpp:359,577),
  embedded default config (`kDlsDefault_policeb`, dls_defaults.h:1376),
  and the DLS fleet test hardware-proved policeb **spawn + stages 16/16**
  (walk index 4, dls_mem.cpp:5553).

So there was no row to add. What the build does instead is pin the bike
into the boot self-test, so it can never silently drop from the roster
or lose its DLS config: if either ever regresses, the self-test fails
loudly at boot instead of the bike quietly vanishing from the garage.

## The bike audit: nothing in the spawn/preview path assumes a car

Every step of the selector path was read for a bike break. There is no
car-only gate anywhere in it (no `IS_THIS_MODEL_A_CAR`, no vehicle-class
check, no model blocklist):

| Step | Code | Bike read |
|---|---|---|
| Preview spawn | `GaragePreviewTick` (duty.cpp:2324) | `CREATE_VEHICLE` + `SET_VEHICLE_ON_GROUND_PROPERLY` + mission entity + engine off + doors locked + frozen. Generic; a frozen bike stands upright. |
| Siren audition | `SceneSirenTick` (duty.cpp:3671) | `SET_VEHICLE_SIREN(preview, true)` + muted + `DlsMemSync` at setting 6. policeb has a siren; the fleet test proved its stages. |
| Colour | `SceneColorTick` / `SceneApplyColor` | `GET/SET_VEHICLE_COLOURS`. Note: policeb has **no livery slot** (2026-11-15 livery census — look is base paint + lightbar), so the Color row paints the bike's body colours, same as any car. Default stop writes nothing. |
| Wash | `SceneWashVehicle` | `SET_VEHICLE_FIXED` + dirt 0. Generic. |
| Spawn spec | `SceneApplySpawnSpec` | Mod kit 0 + engine/brakes/transmission at level 4, each clamped by `GET_NUM_VEHICLE_MODS`. Bikes carry those slots; a slot with 0 mods is skipped. |
| Take (claim) | `GarageClaimPreview` | Unfreeze, unlock, plate "LSPDNX", retire the old vehicle. Generic. |
| Delivery | `SceneDeliverInBay` + `SceneWarpInto` | Engine on + `SET_PED_INTO_VEHICLE(ped, v, -1)` — driver seat, which is -1 on a bike too. |
| Duty-car lock | `DutyCarLockTick` (menu.cpp:836) | Generic handle lock. The plain lock would block mounting the bike exactly as it blocks a car door — and the 3.5 m approach window is what lets him mount it. No bike change needed. |
| Duty-car blip | `DutyCarBlipTick` (menu.cpp:941) | `ADD_BLIP_FOR_ENTITY` + sprite 56. Generic. |
| DLS attach | `DlsTick` (dls_mem.cpp:4735) | Attaches on `DlsResolve(model)` — policeb resolves to its embedded default. Generic. |

**riot2 note (brief correction):** riot2 has NO row in the selector
roster — it rides only as the fleet test's spawn-only census line (walk
index 16, LOADFAIL expected, DLC not loaded). Nothing was touched
there, per the order.

## What changed (exactly one file)

`src/duty.cpp`, `src/dls.cpp`, `src/dutyflow_tables.h` and everything
else are untouched — verified by diff against the base source ZIP
(`lspdnx-src-21a5425d.zip`): only `src/selftest.cpp` differs.

1. **Roster pin, folded into the existing check** (`selftest.cpp:644`):
   `rosterOk` now also requires `kSceneRoster.items[6].model ==
   0xFDEFAEC3u` — policeb at index 6, "Police Biker". Same Check2, no
   census change from this half.
2. **New DLS pin** (`selftest.cpp:452`, beside the sheriff resolve pin):
   `DlsResolve(0xFDEFAEC3)` returns a config (source 1 = SD
   `dls-policeb.xml`, 2 = embedded default) **and**
   `DlsSettingIdForModel("policeb") == 6`. One new `Check2`.

No new native. No roster reorder (policeb stays at index 6, after
sheriff, where the union generator put it). No change to the preview,
claim, lock, blip, DLS, or tone paths.

## Gates

- Tree reproduced base `21a5425d` byte-for-byte before editing.
- Clean build: fingerprint audit **5/5**, signature audit **PASS**,
  post-checks **PASS**.
- Incremental build byte-identical to the clean build (`c9e03a4f…`).
- Self-test census **128 → 129** (the one new Check2 pin; stated, not
  hidden). Boot headline `passed=8` unchanged.
- Host suite **163/0** (unchanged — no DLS decision function touched).

## Hardware rows (the proof this build still owes)

The fleet test proved policeb spawns with stages through its own path;
the garage scene's own preview/claim path has never run on a bike, so
these rows are the proof, not a formality:

- (a) On duty, on foot in a station garage: prompt offers Vehicle
  selection; the scene opens.
- (b) Cycle the Vehicle row to **Police Biker** — the preview bike
  stands in the bay; Siren row auditions a stage on it.
- (c) **Select & Continue** — feed line `LSPDNX: Police Biker ready`,
  seated on the bike in the bay.
- (d) Ride it: D-pad Left cycles the DLS stages, lights play, siren
  sounds; hold L3 for horn, release resets to Wail (the `21a5425d`
  behaviour, carried over unchanged).
- (e) Walk away on foot: duty-car blip 56 marks the bike on the map;
  walk back within ~3.5 m and mount it freely.
- (f) `selftest.txt`: `passed=8`, `census=129`.

## Files

- `~/workspace/lspdnx-c9e03a4f.nro` — SHA-256 `c9e03a4f230c4f250f0a102f9b6e06f3b8b7e6bc3c130bb8b014d6babb00f89c`
- `~/workspace/lspdnx-src-c9e03a4f.zip` — SHA-256 `9948e67ced7fe7e85d9e05c0d07f2140f4430407e884f34636097385ab6a466c`
  (76 files, same layout as the base ZIP; only `src/selftest.cpp` differs)
- This report: `~/workspace/lspdnx-rewrite/docs/POLICEB-GARAGE-REPORT.md`
