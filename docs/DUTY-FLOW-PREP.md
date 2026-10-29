# Duty flow — locker room + vehicle selection (consolidated, corrected 2026-10-19)

> **STATUS (2026-10-19): BOTH STAGES BUILT.** Stage 2 (Vehicle
> Selector correction) — 737,280 B, SHA256 f1338c83…, ModuleId
> ad2703af…; as-built in PHASE4-DUTYFLOW.md §3. **Stage 1 (Police
> Locker) BUILT the same day on top of it, together with the
> freemode-outfit removal (his 07:12 order)** — 700,416 B, SHA256
> 0d521e1e…, ModuleId fd885b09…; as-built in PHASE4-DUTYFLOW.md
> §2. The Stage 1 text below is the 07:09 spec as amended by the
> removal: the Outfit / Variation / Advanced Customization rows
> are OUT (they return only with the outfits); the shipped rows
> are Agency · Character (the 36 named presets) · Inventory ·
> Confirm. Face Camera = R3 (INPUT_LOOK_BEHIND — LSPDFR's own
> GameControl.LookBehind, decomp-verified).
>
> **UPDATE (2026-10-19 16:59 + 17:01, his orders): a selection
> is RESTORED — the ORIGINAL LSPDNX's** ("implement the outfit
> selection i had in the original lspdnx… No.. not lspdfr,
> lspdnx"). The SanScript-era uniform picker + character
> creator is back as locker rows (Agency · Character · Outfit
> · Top · Head · Arms · Accessories · Gear · Insignia · Props
> · Inventory · Confirm), converted from the .sc sources by
> `tools/gen_uniform_tables.py`; session state only (the
> original persisted nothing), LXP5 stays dormant, the LSPDFR
> catalog stays parked. An earlier build the same evening
> (`493a6a73…`) restored the wrong source and is superseded.
> As-built: PHASE4-DUTYFLOW.md §2.3 + §7 (build `5f9c5021…`,
> which also grounds the duty-point marker at the point's own
> z — MRPD 30.69, his 17:00 correction).

Consolidates the 2026-10-18 decisions (both flows, menu entries
removed) with StarkillerVv's correction of 2026-10-19 07:00 on the
vehicle stage. Sources: LSPDFR 0.4.9 decomp (PoliceStationManager
file yWEoSzmQBIjEgqgFqkeDdatQUmdq.cs — hardcoded station data
verified in code) + stations.xml + his reference screenshots.

## Stage 1 — Police Locker (his screenshot spec, 2026-10-19 07:09)

MRPD locker marker 452.57, -992.75, 30.69, heading 180 (hardcoded
in LSPDFR, verified at line 144 of the manager file); prompt
within 2 m; TOGGLE_DUTY input. Other stations via stations.xml.
Snapshot/loadout machinery unchanged.

- **The scene**: the character stands posed in the locker room,
  scripted camera facing him — **live previsualisation like
  LSPDFR**: every menu change re-dresses the character in front
  of the camera in real time. **Face Camera** (stick press)
  flips the camera to the face view, per the screenshot's
  control hints (Face Camera · Back B · Select A). AS BUILT: the
  posed character is the player ped staged at the point (the
  scene owns the civilian snapshot while up — captured at open,
  consumed by Confirm, restored on every other exit); Face
  Camera = R3 / INPUT_LOOK_BEHIND.
- **The menu** — layout from his screenshot, our design skin
  (same doctrine as the Vehicle Selector): title "Police
  Locker", section "CHARACTER OPTIONS", rows AS AMENDED BY THE
  REMOVAL: **Agency** (selector) · **Character** (the 36 named
  presets from cop_presets.xml) · **Inventory** · **Confirm** —
  plus the per-row description line under the menu ("Select
  your character's agency." — LSPDFR's own texts where it has
  them).
- **Outfit/Variation/Advanced Customization**: REMOVED with the
  outfits (2026-10-19 07:12) — the catalog is parked in
  `src/parked/outfits_parked.h`; the rows return only if the
  outfits do. **A selection returned (2026-10-19 16:59/17:01,
  his restore + correction orders) — but it is the original
  LSPDNX uniform selection, not this catalog** — see the
  status update at the top and PHASE4-DUTYFLOW.md §2.3.
- **Inventory** cycles the agency loadout options (incl.
  Random, as in the screenshot).
- **Confirm** locks the character and walks to Stage 2.

## Stage 2 — Vehicle selection (CORRECTED, then SIMPLIFIED)

**REVERSAL (his word, 2026-10-19 15:59 EDT): REMOVE the
LSPDFR garage camera choreography entirely** (the CamStart →
CamEnd sweep rig) — vehicle selection goes **basic, as it was
at the beginning** (the Phase 2 presentation: simple static
preview, no camera sweep). Hardware context: at the vehicle
stage the underground garage doesn't appear at all for him
(interior not loaded vs wrong spot — unresolved), and the
locker stage was wrongly sharing this rig. Everything else in
the stage spec STANDS: menu rows (Vehicle / Siren / Extra 1 /
Extra 2 / Select & Continue), the bottom-right name block,
engine/transmission/brakes at level 4 on spawn, warp-out to
the parking lot on Select & Continue.

What the earlier pushed spec got wrong (his correction, with
screenshots): the preview is NOT an outdoor pad scene and the
flow does NOT end seated in the garage.

- **The scene is indoors/underground**: the station's garage
  interior — for MRPD, the parking garage inside the station
  (the pillared bay level in his screenshots, ambient fleet
  parked around). The car sits in a bay; the scripted camera
  frames it front-three-quarter, low.
- **Chrome** (his screenshots, options verbatim — his word
  07:02/07:03): "Vehicle Selector" menu — Vehicle (cycle,
  duty_selection.xml display names) · Siren · Extra 1 · Extra 2 ·
  **Select & Continue**. **Layout follows the screenshot** (top-
  left panel: title band, label-left/value-right selector rows,
  action row last) **but skinned in OUR design** — the LSPDNX
  menu design system (same family as the main menu / CompuLite),
  not a RAGENativeUI clone. **The name shows like the image**:
  bottom-right overlay — the vehicle display name LARGE ("Vapid
  Police Cruiser") with the agency department line in script
  underneath ("Los Santos Police Department"), following the
  on-duty agency.
- **Spawn spec (his word, 07:02)**: the chosen vehicle spawns
  with **engine, transmission and brakes at level 4** (max
  tier) — those three, applied at spawn; nothing else is
  performance-modified.
- **Data anchors (verified)**: Downtown GarageSpawnPosition
  435.76, -1017.744, 28.48 h90 sits inside that garage; camera
  offsets are LSPDFR's own XML values (CamStart 3,-35,-1 ·
  CamEnd -20,-37,3.75 · CamPoint 11,-3,1.5 — the same constants
  appear hardcoded as defaults in the manager code, cases 26/27).
- **On Select & Continue → WARP OUT**: player + chosen car are
  warped to the **PD parking lot** (the station's outdoor lot);
  the shift goes live there — engine on, in the car, "You are
  now on-duty." NOT seated in the garage.
- **Build-time pins (do NOT invent)**: the exact preview bay
  transform and the parking-lot warp target per station are to
  be extracted from the decomp duty controller (the manager
  file above is the trailhead; the locker constant at its line
  144 is the pattern — sibling constants live in the same
  construction) and verified against his screenshots' framing.
  Stations without a garage interior use their exterior lot for
  both preview and warp, same chrome.

### AS BUILT — the reversal executed (combined fix build `5e00b200…`, 2026-10-19)

- **The rig is deleted whole**: the SceneOpen composition from
  `kStationCams`, the GarageSceneTick dolly block, the scene's
  cam state, and the `kStationCams` table itself (generator no
  longer emits it; the self-test's PHASE4 line drops its
  `cams=` term). The selector keeps **no scripted camera**: the
  preview car stands at the station's GarageSpawnPosition bay
  (staged by the shipped GaragePreviewTick) and the player
  views it with the game's own camera — the basic Phase 2
  presentation the stage had when it worked.
- **The garage-visibility question is resolved, and it was
  never the interior**: both camera scenes passed `Vector3`
  brace aggregates into the SDK's **padded** Vector3, which
  delivers (x, z, **0**) — the selector camera sat at sea
  level in a tree canopy west of the station (his 15:59
  photo), the locker camera under the street grid. Full
  conviction: docs/LOCKER-CAMERA-FINDINGS.md + register G-10.
  Under the basic presentation the question is moot by
  construction: the camera never leaves the player's position
  inside the garage, and the preview spawn (MakeVec since
  Phase 2) was never broken.
- **Stage 1's camera was NOT a shared rig** (the research
  superseded that framing): the locker now runs LSPDFR's own
  extracted transform (findings §6) on its own duty-point rig —
  pose heading (duty + 180), camera set **once** at open: FOV
  40, ped offset (−0.5, 3.0, 0.2), fixed rotation (−5, 0,
  pose + 200), HAND_SHAKE 0.1. **Face Camera (R3) turns the
  PED to face the camera** — LSPDFR's actual mechanism; the
  1.15 m camera variant is deleted. The Stage 1 bullet above
  ("flips the camera to the face view") is superseded by this
  paragraph.
- **Chrome restyle (his correction — "garage menu is not the
  same as the rest")**: the selector panel now renders through
  DrawMenu's geometry/palette exactly (0.068 chrome-blue title
  band, hairline, 0.33 rows, description + hints footer), and
  the family's selection treatment was aligned to his
  reference screenshot ("that's normaly") — **light band,
  dark text** — in DrawMenu itself, so the locker and every
  menu carry the same treatment. Script font remains only on
  the name block's agency line, as specced.
- **Slider fix**: the Vehicle row's Left/Right read group-2-
  only edges that never fire in these contexts (register
  G-11); `CtrlJust`/`CtrlDown` now add the group-0 read for
  189/190 only. The roster cycles left and right, the preview
  and name block follow, and an unavailable model degrades
  visibly ("(unavailable)" on the row) instead of silently.

## Menu consequences (already decided 2026-10-18)

The main menu's duty toggle entry and the Garage page are
REMOVED — duty lives at the locker marker, vehicles in this
scene. (The Phase 2 garage preview doc, GARAGE-PREVIEW.md,
describes the outgoing system.)
