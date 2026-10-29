# AUDIT G — CORE FLOWS (duty, locker, selector, stations, DoorLock, garage)

Read-only audit, Area G of the 11-area parallel audit. No source was edited, nothing was built, nothing was fixed. All line numbers are `src/main.cpp` unless another file is named.

## Pin

- Tree: `~/workspace/LSPDNX-on-SHVNX`
- Binary: `build/lspdnx.nro` SHA256 `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2` — **matches the task pin exactly** (verified by `sha256sum` this run).
- Source: `src/main.cpp`, **39,226 lines** (`wc -l`) — matches the task pin.
- Specs read: `PHASE4-DUTYFLOW.md`, `~/workspace/goals/build-lspdfr-nx-for-switch/files/LSPDNX-FOUNDATION-SPEC.md`, `docs/LOCKER-CAMERA-FINDINGS.md`, plus `docs/AUDIT-FLAW-REGISTER.md` (for G-01/G-11 status) and the generated tables `src/data_tables.h`, `src/dutyflow_tables.h`, `src/uniform_tables.h`, `src/loadout_tables.h`, `src/door_models.h`.

---

## 1. Duty snapshot / restore exactness

### Record layout (main.cpp:432–487)

`kSnapWords = 128`, `CivSnapshot` at :435–444, serialize :449–464, parse :465–487. Layout: w0 model, w1 health, w2 armour, w3 maxHealth, w4–39 components (12 × drawable/texture/palette), w40–55 props (8 × drawable/texture), w56 weapon count, w57–120 weapons (32 × hash/ammo interleaved). 121 of 128 words used; serialize zero-fills the tail, parse clamps weaponCount to [0,32]. The layout comment (:446–448) is accurate.

### Field-by-field diff: capture (`CaptureSnapshot`, :1330–1357) vs restore (`FinishRestore`, :1444–1483; locker copy `LockerFinishRestore`, :10696–10725)

| Field | Captured | Serialized | Restored (off-duty) | Restored (boot recovery) | Restored (locker abort) | Verdict |
|---|---|---|---|---|---|---|
| model | `GET_ENTITY_MODEL` :1332 | w0 | `SET_PLAYER_MODEL(g_civ.model)` :1449 | same path (`FinishRestore`, `restoreBoot=true`) | `SET_PLAYER_MODEL` :10701 | ✅ exact |
| components 12×3 | drawable/texture/palette per component 0–11 :1338–1342 | w4–39 | `SET_PED_COMPONENT_VARIATION` all 12 :1464–1466 | same | :10707–10710 | ✅ exact |
| props 8×2 | `GET_PED_PROP_INDEX` / `GET_PED_PROP_TEXTURE_INDEX` anchors 0–7 :1343–1346 | w40–55 | `SET_PED_PROP_INDEX` if drawable ≥ 0 else `CLEAR_PED_PROP` :1467–1473 | same | :10711–10717 | ✅ exact |
| weapons (hash+ammo) | scanned against the fixed `kAllWeapons[89]` list (`HAS_PED_GOT_WEAPON`), capped at 32 in list order :1347–1355 | w56, w57–120 | `REMOVE_ALL_PED_WEAPONS` then `GIVE_WEAPON_TO_PED(hash, ammo)` :1460–1463 | same | :10704–10706 | ⚠️ **lossy — see F-G2** |
| weapon components / tints | **never captured** | — | never restored (weapons are removed-all first) | same | same | ⚠️ part of F-G2 |
| health | `GET_ENTITY_HEALTH` :1333 | w1 | `SET_ENTITY_HEALTH(g_civ.health)` :1474 | same | :10718 | ✅ (but see maxHealth) |
| armour | `GET_PED_ARMOUR` :1335 | w2 | `SET_PED_ARMOUR(g_civ.armour)` :1475 | same | :10719 | ✅ exact |
| **maxHealth** | `GET_ENTITY_MAX_HEALTH` :1334 | w3 | **never restored — no `SET_ENTITY_MAX_HEALTH` call exists anywhere in main.cpp** (grep = 0 hits) | same omission | same omission | ❌ **F-G1** |
| relationship group / wanted caps / police-ignore | not snapshot fields (duty-state writes) | — | restored to vanilla (`kRelGroupPlayer`, MAX 5, ignore off) :1476–1478 | same | group only :10720 (correct — never went on duty) | ✅ by design |

No restore-of-default was found: every restored field traces to a captured field. The one asymmetry is maxHealth (captured, never applied) and the weapon-set limitations in F-G2.

### Lifecycle rules

- **Save-failure gate — PASS.** `BeginDutyOn` (:1521–1529): capture first, `g_civStore->Save` failure → `g_civ.valid=false`, notify "Civilian snapshot failed to save — duty not started", return before `onDuty` is set. Locker path: `LockerOpen` (:10602–10610) refuses the locker on save failure; `BeginDutyOn`'s `lockerSnapHeld` branch (:1519–1520) skips re-capture only because the locker already saved under the same gate.
- **Boot rule — PASS.** `Run()` (:39021–39045): a persisted `onDuty=1` is forced OFF (`bootDuty=1`, dirty) before the civ record loads; a valid civ record while off duty arms `recoveryPending`; the first player-ready tick stages `FinishRestore` with `restoreBoot=true` (:39185–39196 area). A persisted `snapshotState==1` with no civ record is reset to 0.
- **Invalidation after restore — PASS.** `FinishRestore` (:1468–1470): `g_civ.valid=false`, `CivStore::Invalidate()` (zero record), `snapshotState=2`. `LockerFinishRestore` does the same (:10721–10724).
- Duty-on dress is not a snapshot consumer: `FinishDutyOn` (:1396–1442) applies loadout model/inventory, full health, loadout armour — as specified.

**Section verdict: PASS with two Logic findings (F-G1 maxHealth, F-G2 weapons).**

---

## 2. Duty point gate

- **30 m station gate: GONE — PASS.** No radius-based duty path survives. Every duty change funnels through `DutyPointContext` (on foot via `IS_PED_IN_ANY_VEHICLE`, horizontal distance, floor check): `BeginDutyOn` :1503, `BeginDutyOff` :1545, `MenuActivateDuty` :2016. All three `SET_DUTY` call sites (:2021 menu, :10682 locker Confirm, plus the API handler `H_SetDuty` :1015–1019 which only queues `pendingDuty`) land in `ApplyPendingDuty` → the same gated Begin functions. The SET_DUTY native therefore rides the point gate exactly as specified.
- **RB+Y quick toggle: ABSENT — PASS.** The Run() menu block (:39080–39086) documents its removal; grep finds no RB+Y / pending-duty shortcut outside the gated path.
- **Point test values:** `kDutyPointRange = 2.0f` (:1292), on foot, **|Δz| ≤ `kDutyPointFloor = 2.5f`** (:1293). Note: both the code comment (:1286–1288) and PHASE4-DUTYFLOW.md §1 call 2.5 m "DoorLock's same-floor tolerance", but DoorLock's own constant is 1.6 m (`kDoorSameFloorZ`, :4812). The duty behaviour matches its own spec (2.5 m); the cross-reference in the comments is wrong — Cosmetic (see F-G10 notes).
- **MRPD point — PASS.** `kDutyPoints[4] = {452.57, -992.75, 30.69, heading 180}` (`src/dutyflow_tables.h`), also pinned by the boot self-test (:12185–12187).
- **Other stations — DIVERGENCE (F-G4).** In code, `kDutyPoints[0..10]` (except MRPD) equal `kStations[i]` x/y/z/heading **verbatim** (checked all ten against `src/data_tables.h`). But PHASE4-DUTYFLOW.md §1's own table lists different coordinates for 10 of 11 stations and a different order for indices 8/9 — e.g. Vinewood spec 639.65, 8.02, 83.23 vs code 638.50, 1.75, 82.80; LSIA spec −798.68, −2660.81, 14.02 (index 8) vs code −864.61, −2408.92, 14.03 (index 9, Beaver Bush at index 8). Both the spec table and the generator (`tools/gen_dutyflow_tables.py:139–146`, which reads its own stations.xml parse) claim "stations.xml Position verbatim" — they cannot both be that. Code is internally consistent (points ≡ data_tables stations); which extraction is the true stations.xml Position needs the user's ground truth.
- **Opener — PASS.** D-pad Right at the point opens the flow: `DutyFlowTick` (:10837–10850) via `StopPadJust(kCtrlRight)` (groups 0+2), prompt within 2.0 m, marker drawn for the nearest same-floor point within 60 m.
- **Marker z — PASS.** `kDutyMarkerScaleZ = 3.6f` (:10045); draw at `MakeVec(p.x, p.y, p.z − kDutyMarkerScaleZ * 0.5f)` with scale (1.8, 1.8, 3.6) (:10824–10832) — base lands on the point's z, per the documented cylinder half-height behaviour.

**Section verdict: PASS, except F-G4 (spec/code duty-point divergence, Logic).**

---

## 3. Locker (family 4, page 0)

- **Row frame — PASS.** `LockerMenuRowCount` (:10292–10295): off duty = **10**; on duty = **2**. Off-duty rows (:10296–10350): 0 Outfit · 1 Last Duty Outfit · 2 Head · 3 Arms · 4 Accessories · 5 Gear · 6 Insignia · 7 Props · 8 Inventory · 9 Confirm. On-duty rows: 0 Status ("On duty — <agency>"), 1 label "Duty" / value "Go Off Duty"; A on row 1 → `MenuActivateDuty` (:2408) → gated SET_DUTY toggle. No Agency / Character / Top rows exist (`MenuPageInMenu` retires page 9, :2285–2287; Top has no row — slot 0 is applied by the dress rule only).
- **Camera — PASS, one suspected defect (F-G5).** Set once at open in `LockerCamSetup` (:10508–10541): FOV 40; position `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, MakeVec(−0.5, 3.0, 0.2))`; `SET_CAM_ROT(MakeVec(−5, 0, wrap(poseHeading+200)), 2)`; `SHAKE_CAM(..., "HAND_SHAKE", 0.1f)`; no per-frame re-assertion. Pose heading = `wrap(kDutyPoints[station].heading + 180)` (:10577–10578). All values match `docs/LOCKER-CAMERA-FINDINGS.md` §2/§6 exactly. Face Camera: `LockerSceneTick` (:10770) → `LockerFaceCamera` (:10543–10552) turns the **ped** (`SET_ENTITY_HEADING` toward the stored camera position), never the camera — as specified. But the press is read as `CtrlJust(kCtrlLookBehind)` (id 26), and `CtrlJust` (:1960–1979) reads group 2 only for every action except 189/190 — see F-G5.
- **Preview = live ped — PASS.** The scene poses/freezes the player ped at the point (`LockerOpen` :10612–10622); rows re-dress him via `LockerPreviewSync` / staged `SET_PLAYER_MODEL` (:10780–10805).
- **Snapshot at open — PASS.** Captured + saved before posing (:10602–10611); failed save → notify + `return false`, no menu opens (caller :10845). `lockerSnapHeld` prevents duty-on from re-capturing the preview as the civilian (:1519–1520).
- **Confirm — PASS.** `LockerConfirm` (:10655–10682): writes `loadoutAgency`/`loadoutIdx` (Random resolved to its roll), `presetModel` from the Outfit pick, closes the scene with the snapshot HELD, invokes the shipped `SET_DUTY, 1` path.
- **Abort — PASS.** Any non-Confirm exit lands in `LockerSceneTick`'s `!g_menu.open` branch → `LockerAbort` (:10688–10695) → staged `LockerFinishRestore` (full field restore + invalidate + `lockerSnapHeld=false`). Ped-lost path deliberately leaves the snapshot for boot recovery (:10755–10765).
- **Outfit selection = restored original set — PASS.** `src/uniform_tables.h` `kUniforms[9]`: Cop Male (S_M_Y_COP_01), Cop Female, Highway, Sheriff, Sheriff Female, FIB Agent, SWAT, Ranger, Ranger Female. 7 slots `kCharSlots`: Top (comp 11), Head (0), Arms (3), Accessories (8, allowNone), Gear (9, allowNone), Insignia (10, allowNone), Props (prop anchor 0 = head, allowNone); textures/palette forced 0 in `CharApplySlot` (:851–883). Dress rule (:899–905): Top always; the other six only once `touched`. Creator map `kCharMap[6][2]` present (12 cells) as data. Outfit pick outranks Character via `presetModel`: `LockerWantModel` (:10240–10254) returns the uniform model first; `BeginDutyOn` (:1540–1542) applies `presetModel` over the loadout ped; Default (uniform −1) → Inventory pick's `peds[0]` (:10247–10254, mirrored in `BeginDutyOn` :1538).
- **Inventory row — PASS.** All **30** loadouts flattened (counts in `src/loadout_tables.h` `kAgencyLoadouts[16]`: 5+4+5+1+1+1+1+1+1+1+2+3+1+1+1+1 = 30), rendered `"<AgencyShort> - <Name>"` (:10341–10347), plus Random as position `total` with a single roll (`LockerRollRandom`). `g_core.loadoutAgency` / `DutyLoadoutAgency()` (:1363–1367) feed loadout resolution only (inventory + duty model); the shift's agency identity stays `g_core.agency` — as specified. One residual: `loadoutAgency` is not cleared at duty-off — F-G7.
- **Last Duty Outfit — PASS.** Row 1; `LastDutyCapture` is called in `FinishDutyOn` (:1436) and writes the LXP13 journaled store (tag 0x4C585044, `lastduty-a/b.bin`, validated 16-word layout :919–975). Press copies uniform + all 7 slider values + touched into the live selection and marks the preview dirty (:10412–10428). No store → value stays empty, press is a no-op (:10315–10322, :10424).
- **No other persistence of the uniform selection — PASS.** `g_charLook` is session-only state (:829–833); the LXP5 outfit store is dormant (loaded/validated, never applied, :683–820); the only persisted look is LXP13.

**Section verdict: PASS, with F-G5 (suspected Logic) and F-G7 (low Logic).**

---

## 4. Vehicle selector

- **Roster — PASS.** `kSceneRoster = {kDutyVeh_all, 17}` (`src/dutyflow_tables.h`), deduplicated union in agency order, `0x79FBB0C5` (police) first; boot self-test re-asserts count/order/no-duplicates (:12210–12224). `SceneList()` returns it for every agency (:10937–10941); the scene is reachable by vehicle-less agencies too (roster is agency-independent). `SceneOpen` starts at idx 0 — opens on police (:10985–10995).
- **Rows — PASS.** Vehicle / Siren / one row per existing Extra / Color / Select & Continue (last): `SceneRowCount = 4 + drawnExtras` (:11080), panel composed in `SceneDrawPanel` (:11290+). Title "Patrol Vehicle" drawn through DrawMenu's chrome/geometry at hero scale 0.72 via `MenuFitScale` (:11380–11384).
- **BASIC presentation — PASS.** No scripted camera survives for the selector: the only `CREATE_CAM` / `SET_CAM_*` / `RENDER_SCRIPT_CAMS` sites in the tree are the locker's (:10458–10640). The deleted sweep rig is documented at :10953–10965. Preview stands at the station's `GarageSpawnPosition` bay (`GaragePreviewTick` creation via `GarageSpawnPos`), viewed with the game camera.
- **Deferred swap + height latch — PASS.** The standing preview is deleted only in the tick the replacement model has loaded, and recreated in that same tick (:9080–9160); `SceneLatchArm/Complete/Tick/Release` (:11060–11102) hold the panel's drawn extra count from load-arm through the completion draw, releasing next tick; latch filler rows are inert (extra id 0, untoggleable).
- **Siren audition + handover — PASS.** Stages Off/1/2/3 (`(stage+dir+4)%4`, :11660–11663); engagement sets the native siren + `SET_VEHICLE_HAS_MUTED_SIRENS` (:11295–11305) and hands the DLS backend a desire via `DlsMemSync` under `g_sceneSirenOwnsSync`; `DlsTick`'s instance sync stands down while that flag is set (:8404). `SceneSirenReset` (on close/select) turns the preview siren off and releases the sync (`DlsMemSync(false, …)`), after which instance sync resumes — including on the delivered duty car when path (a) claimed the preview entity.
- **Color — PASS with one low finding (F-G6).** 13 stops: 0 = Default + 12 palette entries (`kSceneColors[12]`, stops = 13, :11130–11165). `SceneApplyColor` writes **nothing** on stop 0 (:11213–11224) and is called on all three delivery paths — (a) claim :11338, (b) relocate :11359, (e) staged-spawn completion :11625. `SceneCaptureFactory` runs at preview creation (after the wash) in `GaragePreviewTick` (:9150–9151), reads `GET_VEHICLE_COLOURS`, and is handle-guarded (`factoryPreview` checked in `SceneRestoreFactory` :11189–11201); returning to Default restores the captured pair via `SceneColorTick` (:11231–11248).
- **Spawn spec LEVEL 4 — PASS.** `SceneApplySpawnSpec` (:11121–11145): mod kit 0 first, then engine (11) / brakes (12) / gearbox (13) at index 3 clamped to `GET_NUM_VEHICLE_MODS − 1`, called on paths (a), (b) and (e) (same sites as Color above).
- **Delivery in bay — PASS.** `SceneDeliverInBay` (:11269–11276): engine on + `SET_PED_INTO_VEHICLE`. Path (a) claims the preview entity (`GarageClaimPreview` :8995–9021: unfreeze, unlock, plate "LSPDNX", retire previous tracked vehicle). Path (b) relocates his existing tracked vehicle to the bay coords/heading (:11350–11361).
- **Wash — PASS.** `SceneWashVehicle` (`SET_VEHICLE_FIXED` + dirt 0, :11203–11211) at preview creation (:9150) and on paths (a) :11339, (b) :11360, (e) :11626.
- **kStationWarps — PASS (retired).** Zero code uses; the identifier survives only in comments (`src/dutyflow_tables.h:36`, main.cpp :10874, :11267, :12193).

**Section verdict: PASS, with F-G6 (low Logic: path (b) drops dialled extras).**

---

## 5. Stations

- **11 stations — PASS.** `kStations[11]` (`src/data_tables.h`), `kDutyPoints[11]`, blip keeper iterates all 11.
- **MRPD interior — PASS.** `MrpdIplTick` (:3368–3425): on the first player-ready tick, `nativeIsAvailable(0xfa1496e29f396739)` → `DLC::ON_ENTER_MP()` exactly once (`g_mrpdMpEntered` one-shot); `REQUEST_IPL` for the heist-police interior starts on a later tick, with the trailing-underscore fallback after ~5 s and proximity re-requests. Matches the dev_ng hash in the task brief.
- **Sheriff stations (Sandy + Paleto) — PASS.** `SheriffTick` (:3561+): 300 m proximity trigger → `REMOVE_IPL` cap → `REQUEST_IPL` form A, fallback chain B (underscore) then C (OAI alias) at 5 s steps → once the interior is valid at the office coords, `PIN_INTERIOR_IN_MEMORY` + `SET_INTERIOR_ACTIVE` (+ un-disable / un-cap) — applied when the instance reads disabled or capped; an already-open interior is recorded as such instead of re-pinned. Every step's outcome (forms tried, active form, interior how, skipped calls) is written to stations.txt via the station log (:4173–4190, `SaveStationLog`).
- **MRPD wanted-free zone — PASS.** `MrpdWantedTick` (:4632–4700): 2D 65 m around `kStations[4]`; duty-independent (no `onDuty` term in the membership test); ENTER sets max wanted 0, clears current wanted, police-ignore on; INSIDE re-asserts every 500 ms; EXIT restores the duty-appropriate baseline (on duty: max 0 + ignore on; off duty: max 5 + ignore off).
- **Station blips — PASS with a Cosmetic note.** Creation (`CreateStationBlip` :4502–4520): sprite 60, colour 3, display 4, `SET_BLIP_AS_SHORT_RANGE(true)`, station name. Keeper (`StationBlipsTick` :4522–4570) runs every ~2 s, waits out the ON_ENTER_MP window, recreates dead handles with the full property set, and re-asserts sprite/colour/short-range on surviving blips — but **not display or name** on survivors (F-G9, Cosmetic).

**Section verdict: PASS (F-G9 Cosmetic only).**

---

## 6. DoorLock

- **Policy — PASS in DoorLock itself.** Doors UNLOCKED BY DEFAULT: first acquisition of an untracked door applies the unlock through both patterns and records `{locked=false}`, silently (:5548–5562). Player toggles win after: the session record is the truth and is never re-seeded from game state; the enforcement pass re-asserts recorded states within 80 m (:5620–5650). Catalog: `src/door_models.h` — `kDoorModelCount = 746`, 746 sorted hashes (counted), binary-searched in `DoorModelKnown`. Session table cap 64 (`kDoorMaxTracked`, with farthest-entry eviction in `RecordDoor`). On-foot only (vehicle check :5501–5506; menu-open check :5493–5497). Range 1.5 m (`kDoorInteractRange`, both raycast and fallback paths). Same-floor |Δz| ≤ 1.6 m (`kDoorSameFloorZ`) on acquisition **and** pairing. Pairing v3: geometry only — nearest other catalog door within 2.4 m horizontally, same floor as the leaf, min separation 0.6 m; headings are log-only; a press with no completed scan runs `DoorPairSyncSweep` synchronously. No marker and no standing prompt anywhere in the section; the only display is one feed line per actual toggle via `NotifyDoor` (:1154–1180), which removes the previous door item before posting ("Door(s) locked/unlocked").
- **Sole-authority — FAIL (F-G3).** DoorLock is **not** the only door-state writer in the tree: the station-access section's `ApplyMrpdDoors` writes the same native with the opposite policy for the two MRPD lobby doors. See F-G3.
- **Yield lattice — PASS.** The toggle stands down for LB held, walk-up, Stop The Ped, stop arm window, duty point, garage prompt, custody, callout and checkpoint contexts (:5563–5569).

### G-01 status (with evidence)

Register status: **OPEN.** `docs/AUDIT-FLAW-REGISTER.md:283` — "G-01 — DoorLock toggle read is group-2-only — VERIFIED-DEFECT (source), never fired on hardware"; its proposed fix (route the press through a groups-0+2 helper identical to `StopPadJust`) has **not** been taken as a DoorLock change, the entry has not been closed, and :434 records it "stays gated on StarkillerVv's explicit call". No fix commit for G-01 exists in the tree.

Source nuance the register does not reflect: the toggle press is `CtrlJust(kCtrlRight)` at :5565, and `kCtrlRight` is 190 — one of the two actions the **G-11** fix amended inside `CtrlJust`/`CtrlDown` (:1960–1988): for actions 189/190 the helper now also returns the group-0 edge (normal + disabled), on top of the group-2 read. The boolean the toggle sees today is therefore the same four-variant set `StopPadJust` returns for Right (modulo `StopPadJust`'s own LB stand-down, which DoorLock replicates with its explicit `!CtrlDown(kCtrlLb)` term). In other words: **the register entry is formally still open and gated, exactly as the task expected — but its literal premise ("the toggle read is group-2-only") is stale for this specific press, incidentally remediated by the G-11 amendment to the shared helper rather than by a G-01 fix.** Whether G-01 can be closed on that basis, and the soak retest (a logged `doorlock` toggle line in stations.txt from an on-foot press — register :295), remain the user's call. No hardware toggle log exists in the tree to settle it.

**Section verdict: PARTIAL — policy/targeting/pairing/feed all PASS; sole-authority FAILS (F-G3); G-01 formally open (see above).**

---

## 7. Garage

- **9/11 garage-capable — PASS.** `StationGaragePos` (:8904–8918) accepts a station with a GaragePosition **or** (fallback) a GarageSpawnPosition. Beaver Bush (index 8) and Bolingbroke (index 10) carry neither in `kStations` → no zone; Sandy and Paleto qualify via the spawn fallback. The boot self-test asserts the same 9-of-11 shape (:12070–12075 area).
- **Zone — PASS.** `GarageZoneStation` (:8919–8933): 3D distance to the garage anchor ≤ `kGarageRange = 12.0f`. Scene prompt additionally requires on duty + on foot (`GaragePromptHolds` :10953–10962; `GarageSceneTick` prompt half).
- **One tracked vehicle, plate "LSPDNX" — PASS.** `g_garage.vehicle` is the single tracked handle; both delivery routes retire the previous one (`GarageClaimPreview` :9008–9013, `GarageTick` spawn :9238–9244, with DLS instance shutdown on the retired handle). Plate set at claim (:9007) and at staged spawn (:9233).
- **Take — PASS.** Staged `GarageRequestSpawn` → `GarageTick` spawn at `GarageSpawnPos`, plate, retire-old, "ready" feed — and in the current flow Take is exercised through the selector's path (e).
- **Store — ABSENT (documented retirement).** The Phase 2 garage page's Store row has **no counterpart** in the pinned build: the section header states it outright (:8873–8876 — "The page's Store row has no scene counterpart: the tracked vehicle rules are unchanged … and going off duty never depended on storing"). There is no delete-on-store path anywhere in the tree (grep: no Store action outside unrelated stores/callouts). Against the task brief's "Take/Store semantics" this is a divergence — but it is a deliberate, in-source-documented design retirement, not a silent omission. The tracked vehicle simply persists until replaced or deleted by the game.

**Section verdict: PARTIAL — zone/capacity/tracked-vehicle/Take PASS; Store does not exist in this build (documented retirement).**

---

## Findings (graded)

### Crash
- None found in Area G. (No null-deref, unbounded-write or use-after-delete path was identified in the audited sections; the selector panel's row arrays are sized 18 ≥ 4 + 12 extras max.)

### Leak
- None found in Area G. The locker camera is destroyed on every exit path (`LockerCamDown` via Confirm/Abort/ped-lost); the selector preview is deleted by `GaragePreviewTick` whenever the scene is inactive, and on duty edges.

### Logic

- **F-G1 — Snapshot maxHealth is captured but never restored.** Capture :1334, serialize w3 :454, parse :471, self-test roundtrip :12060 — but `FinishRestore` (:1444–1483) and `LockerFinishRestore` (:10696–10725) restore health/armour only, and `SET_ENTITY_MAX_HEALTH` appears nowhere in main.cpp. *Scenario:* a civilian whose max health differs from the restored model's default (e.g. captured health 175 / max 200) comes back from duty — or from a boot recovery — with health set against the wrong max (clamped by the game), permanently losing the difference for that character state.
- **F-G2 — Weapon restore is lossy by construction.** Capture scans only the fixed `kAllWeapons[89]` list (`src/loadout_tables.h:335,360`) via `HAS_PED_GOT_WEAPON`, caps at 32 weapons in list order, and records hash+ammo only — no components, no tints (`CaptureSnapshot` :1347–1355). Restore removes **all** weapons and re-gives only the recorded pairs (:1460–1463). *Scenario:* a civilian carrying a weapon outside the 89-entry list, more than 32 weapons, or any weapon with attachments loses the unlisted weapons / all attachments on every off-duty and every boot-recovery restore.
- **F-G3 — DoorLock is not the sole door-state authority; the MRPD lobby writer fights it.** `ApplyMrpdDoors` (:3681–3689, station-access section) calls `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE(..., locked=false, ...)` for the two MRPD lobby door models, and `MrpdDoorsTick` re-applies it **every 1 s while the player is within 300 m** (stage 1). DoorLock's enforcement re-asserts a player-locked state on the same native at ~1 s cadence. *Scenario:* the player locks either MRPD lobby door with DoorLock while standing in the station — the two writers alternate unlock/lock assertions until the player leaves the 300 m radius (stage → settled), so the player's toggle never reliably wins at MRPD, contradicting both the sole-authority rule and "player toggles win after".
- **F-G4 — Duty-point table divergence between PHASE4-DUTYFLOW.md §1 and the shipped tables.** Spec §1 lists 10 non-MRPD points that match neither `kDutyPoints` nor `kStations` (values in §2 above; LSIA differs by ~260 m and the Beaver/LSIA indices are swapped). Code is self-consistent (points ≡ `src/data_tables.h` stations, generator-driven), so exactly one of the two "stations.xml Position verbatim" claims is wrong. *Scenario:* if the spec table is the true stations.xml Position set, duty points at 10 stations sit at the (older) station entrance positions rather than the spec'd locker positions — the flow still works, but not where the spec says.
- **F-G5 — (Suspected, same class as G-01/G-11) Locker Face Camera press is read group-2-only.** `LockerSceneTick` :10770 reads `CtrlJust(kCtrlLookBehind)` (id 26); `CtrlJust` (:1960–1979) returns group-2 edges for every action except 189/190, which were amended for G-11. INPUT_LOOK_BEHIND's gameplay edge is a group-0 (PLAYER_CONTROL) press, and the locker is an on-foot gameplay context with a frozen ped. *Scenario:* pressing R3 in the locker may never turn the ped — the same failure shape hardware proved for the walk-up press (§21.8) and the Left/Right sliders (G-11). Source-evidenced suspicion only; no hardware record in the tree either way.
- **F-G6 — Selector delivery path (b) silently drops dialled extras.** Path (e)'s completion replays `SceneApplyPendingExtras` (:11623) and path (a) carries extras on the claimed entity, but path (b) (:11350–11365 — his tracked vehicle already is the chosen model, preview not claimable) applies spec/colour/wash only. *Scenario:* preview blocked/unavailable, tracked car is the chosen model — extras the player toggled in the scene are silently not applied to the delivered car.
- **F-G7 — `loadoutAgency` survives duty-off; loadout identity can go stale across shifts.** `FinishRestore` clears `presetModel`/`presetIdx` (:1485–1486) but not `g_core.loadoutAgency`; `DutyLoadoutAgency()` (:1363–1367) prefers it whenever ≥ 0. It is also not persisted, while `loadoutIdx` is — and `DutyStore::Load` bounds-checks the persisted index against the **standing** agency's list, not its owning agency's. *Scenario:* after a locker shift with another agency's inventory, a later duty-on that does not pass through the locker (SET_DUTY at a point) silently resolves the stale agency's loadout list; after a reboot, a persisted cross-agency index can clamp or mis-resolve.
- **F-G8 — Model-load timeouts drop the pending restore with no in-session retry.** Boot recovery: `Run()` clears `recoveryPending` before staging stage 2; if the model times out, `DutyStageTick` keeps the snapshot on disk but nothing re-arms the restore this session. The locker equivalent (`LockerSceneTick` timeout, :10736–10746) likewise drops the hold and unfreezes. A stage-1 (duty-on) timeout also leaves `snapshotState = 1` with a valid civ record, so the next boot treats a shift that never started as an interrupted one (harmless — it restores the still-civilian character — but the state semantics drift). *Scenario:* one slow/streaming-denied model load at boot = civilian restore silently deferred to the next launch, with only a notify on the locker path and none distinguishing it on the boot path.

### Cosmetic

- **F-G9 — Station-blip keeper does not re-assert display/name on surviving blips.** `CreateStationBlip` sets display 4 and the name (:4510–4518); the keeper's alive branch re-asserts only sprite, colour and short-range (:4552–4562). A blip that survives with its display mode wiped stays wrong until the game deletes it outright.
- **F-G10 — "DoorLock's same-floor tolerance" comments cite the wrong value.** Duty-point comments (main.cpp :1286–1288; PHASE4-DUTYFLOW.md §1) describe the 2.5 m duty floor tolerance as DoorLock's rule; DoorLock's is 1.6 m (:4812). Behaviour matches each subsystem's own spec; only the cross-reference is wrong.
- **F-G11 — Snapshot self-test weapon check compares only weapon [0].** The boot roundtrip check (:12052–12056) verifies count + the first hash/ammo pair only; a serialize/parse defect in weapons 1–31 would pass the self-test. (Coverage note, G-03 class; all other snapshot fields are fully compared.)

---

## Verdict summary

| # | Section | Verdict |
|---|---|---|
| 1 | Duty snapshot/restore | PASS with Logic findings F-G1 (maxHealth never restored), F-G2 (lossy weapons) |
| 2 | Duty point gate | PASS (gate exclusive, API rides it, RB+Y absent, MRPD exact, marker z correct); F-G4 spec divergence |
| 3 | Locker | PASS (10/2 rows, camera per findings, snapshot-at-open, Confirm/Abort, LXP13); F-G5 suspected, F-G7 low |
| 4 | Vehicle selector | PASS (17-car roster, BASIC, latch, siren handover, 13-stop colour, LEVEL 4, wash, warps retired); F-G6 low |
| 5 | Stations | PASS (MRPD MP+IPL, sheriff recipe + stations.txt, wanted zone, blips); F-G9 Cosmetic |
| 6 | DoorLock | PARTIAL — policy/targeting/pairing/feed PASS; sole-authority FAIL (F-G3); G-01 formally OPEN in the register, premise incidentally stale via the G-11 helper amendment (evidence in §6) |
| 7 | Garage | PARTIAL — 9/11, 12 m zone, one tracked "LSPDNX" vehicle, Take PASS; Store retired by documented design, absent from the build |

No Crash or Leak findings in Area G. 8 Logic findings (1 suspected), 3 Cosmetic findings.
