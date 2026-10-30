# Phase 4 — the LSPDFR duty flow

Built 2026-10-18 on top of the on-foot fix build `cfdf8938`
(249,856 B). This build: **307,200 B, SHA256
`c331e162c9ba3e3cd1557e45f41004455dc5ff68e6da903d75ab5f2eb63ea33c`,
ModuleId `039ec4a03bad93a92032837ff25776df43bd7275`** — fingerprint
audit 5/5, DLS signature audit PASS, post-checks PASS, byte-identical
rebuild confirmed.

Phase 4 replaces the two remaining main-menu pages with the original
LSPDFR duty flow, in place, at their places:

- **Duty** lives at the station locker room (duty points), behind a
  marker + prompt, as its own independent menu (the duty flow).
- **Vehicles** live at the station garage, as a scripted-camera
  selection scene.
- The **main menu (LB + D-pad Up) now holds DLS only.** The three stop
  menus were already independent; nothing else changed hands.

All tables are generated from the LSPDFR 0.4.9 decompilation XML by
`tools/gen_dutyflow_tables.py` → `src/dutyflow_tables.h`, in the
`gen_loadout_tables.py` pattern. Re-running the generator reproduces
the header byte-for-byte.

**POLICE LOCKER + OUTFIT REMOVAL (2026-10-19, on top of the Vehicle
Selector correction build `f1338c83`): 700,416 B, SHA256
`0d521e1e584bfb368ed96a33bea0cce9fd4b367f41f5d268a3f61b923d900296`,
ModuleId `fd885b093891a333204fbac8d82d3c8b09c1450e`** — fingerprint
audit 5/5, DLS signature audit PASS, post-checks PASS, byte-identical
rebuild confirmed, TASK_ARREST_PED census 0. Two changes in one touch
of the same files (his order): the freemode outfit catalog is
**removed** (§2.1) and the duty flow's front end is rebuilt as
LSPDFR's **Police Locker** — a posed, live-preview scene (§2.2),
per docs/DUTY-FLOW-PREP.md stage 1 as amended by the removal. The
§1 text below is updated in place; §3 (the Vehicle Selector) is
untouched except where the stage chaining is stated.

---

## 1. Locker-room duty

### The gate is gone; the point is the gate

The Phase 1 rule — duty changes within 30 m of a station — is
**removed entirely**. Duty changes (on or off, menu or API
`SET_DUTY`) now pass one test, `DutyPointContext`: the player is
ready, **on foot** (`IS_PED_IN_ANY_VEHICLE`, the port-correct
primitive of §21.8 — `GET_VEHICLE_PED_IS_IN` stays sticky after
exit), within **2.0 m horizontally** of a duty point and on its
floor (|Δz| ≤ 2.5 m, the duty flow's own floor tolerance — DoorLock's same-floor tolerance is 1.6 m — MRPD's point
is inside the interior, so a 2D test would leak through the
building's other floors).

Duty points (one per station, `kStations` order, generated):

| # | Station | Duty point | Source |
|---|---------|-----------|--------|
| 0 | Vinewood | 639.65, 8.02, 83.23 | stations.xml Position |
| 1 | La Mesa | 845.43, -1291.14, 28.26 | stations.xml Position |
| 2 | Rockford Hills | -562.97, -130.38, 38.29 | stations.xml Position |
| 3 | Vespucci | -1107.83, -844.62, 19.32 | stations.xml Position |
| 4 | **Downtown (MRPD)** | **452.57, -992.75, 30.69** | **LSPDFR hardcoded locker room** |
| 5 | Davis | 360.66, -1583.24, 29.29 | stations.xml Position |
| 6 | Sandy Shores | 1853.32, 3688.86, 34.27 | stations.xml Position |
| 7 | Paleto Bay | -449.12, 6012.51, 31.72 | stations.xml Position |
| 8 | LSIA | -798.68, -2660.81, 14.02 | stations.xml Position |
| 9 | Beaver Bush | 381.051, 800.989, 187.68 | stations.xml Position |
| 10 | Bolingbroke | 1855.56, 2585.94, 45.67 | stations.xml Position |

Downtown is the exception the brief names: LSPDFR hardcodes the MRPD
locker room in PoliceStationManager (452.57, -992.75, 30.69, heading
180) instead of using MRPD's stations.xml entrance (449.13, -990.44,
29.69, ground floor outside the locker room). The other ten use
their stations.xml Position verbatim.

Refusals read **"LSPDNX: Change duty at a station locker room"**
(the old "must be at a police station" line is gone with the gate).

### Marker, prompt, press

- **Marker**: the nearest duty point on the player's floor within
  60 m draws every tick — a vertical cylinder (MARKER type 1, the
  pullover pillar's shape), scale (1.8, 1.8, 3.6) centred on
  the point, **drawn at the point's own z** — his correction
  2026-10-19 17:00 ("the marker position should be at
  z30.69", MRPD's locker-room floor; it previously floated
  +0.5 m above the point) — station blue (0, 120, 255) at
  alpha 100, translucent, house style. No bob/face/rotate
  choreography. The z comes from the point data at every
  station (each `kDutyPoints` entry's own z), so the rule is
  uniform; MRPD's 30.69 is the convicted case. Audit of the
  other DRAW_MARKER sites: the pullover stop marker, the
  Mark Position pillar/ring and the Custody route pillar/ring
  all draw at their target's own z already — untouched.
  **Grounding corrected in §9**: the cylinder renders a
  half-height above its drawn z, so at the point's own z the
  base still hovered; the draw now subtracts the half-height
  and the base rests on the point's z.
- **Prompt**: within 2 m, the proven help-text pattern
  (`BEGIN_TEXT_COMMAND_DISPLAY_HELP` / `ADD_TEXT_COMPONENT_...` /
  `END_TEXT_COMMAND_DISPLAY_HELP`, the `g_sn` shape) shows
  **`~INPUT_FRONTEND_RIGHT~ Duty`**.
- **Press**: **D-pad Right** — per StarkillerVv's 2026-10-18 22:05
  correction ("Right dpad for duty action"), the brief's Context/E
  press was swapped before any code shipped. Right is the mod's
  interact button everywhere (window, ped, vehicle, doors), and the
  read is the established on-foot one: `StopPadJust` (control groups
  0 + 2, normal + disabled reads — the §21.5 shape), control id 190
  (`INPUT_FRONTEND_RIGHT`, dev_ng `commands_pad.sch` via the SDK's
  natives table). The garage scene's prompt uses the same press and
  the same prompt shape (§3).

The press opens the **duty flow menu** — menu family 4, page 0
only: the **Police Locker** (the Character page 9 is retired, §2).
It is a context menu in the stop menus'
discipline: opened only by this prompt, closes to the game (B, or A
on the Duty row), and **closes outright if its context dies** —
MenuTick lapses it the moment the player is no longer within 4.0 m
of a duty point on foot (the 2 m point with hysteresis, so standing
on the edge doesn't flicker it). Off duty, opening it also stages
the locker scene (§2.2): the player is posed at the point under a
scripted camera while the menu is up. Its presses also yield at DoorLock:
standing at a point, Right opens the flow and never toggles a door
(`DutyPointHolds()` joined the toggle's precedence chain).

### The flow's rows (page 0 — the Police Locker)

**Row set superseded by §9** (locker fix round, 2026-10-19):
Agency / Character / Top are removed, **Last Duty Outfit** is
added, the Inventory spans every agency's loadouts, and the
on-duty frame is two rows (Status / Go Off Duty). The table
below is the pre-§9 shape, kept as the round's record.

Title **POLICE LOCKER**; the tab-strip slot carries the section
header **CHARACTER OPTIONS** (a menu of one page draws no page
tabs); the house skin throughout. The line under the menu is the
selected row's description; the hint line reads **R3: Face Camera
A: Select B: Back** off duty.

Off duty (the locker proper):

| Row | Content | Behaviour |
|-----|---------|-----------|
| 0 | **Agency** | Slider over the 16 (`SET_AGENCY`); changing it resets the Character/Inventory picks and re-dresses the preview. Description: *Select your character's agency.* |
| 1 | **Character** | `Default` + the agency's named presets (§2.2), cycled; the preview's model swaps live. Description: *Select your character.* |
| 2 | **Inventory** | The agency's loadout names + **Random**; the preview re-dresses to the loadout's ped. Description: *Select an inventory to equip.* |
| 3 | **Confirm** | Button row (no value column). Description: *Save your selection.* A saves the selection and starts the shift (§2.2) |

On duty the same frame is the status page — the shipped off-duty
path, preserved verbatim in shape:

| Row | Content | Behaviour |
|-----|---------|-----------|
| 0 | **Status** | Readout: `On duty - <Agency>` |
| 1 | **Agency** | Readout (locked) |
| 2 | **Character** | Readout: the shift's preset name, or `Default` |
| 3 | **Duty** | `Go Off Duty`; A runs the machinery and closes the flow |

Underneath, the commit machinery is the shipped one: the civilian
snapshot is captured + saved FIRST (duty does not start if the
snapshot save fails — with the locker scene up, the capture happens
at scene open and duty-on consumes it, §2.2), model/loadout/
inventory apply through the staged duty machine, and going off duty
is the existing exact restore. Boot rules unchanged (a persisted ON
lands OFF with recovery restore). The feed lines are unchanged. The
internal API's `SET_DUTY` stays and rides the same point gate,
because it is the subsystem bus; the flow is a caller of the same
machinery, not a second path.

### RB+Y is removed — FLAG FOR VETO

The Phase 0 quick duty toggle (**RB held + Y**) is **deleted**. It
was test scaffolding, and a combo that flips duty anywhere
contradicts the locker-room rule — duty at a duty point or nowhere.
The `SET_DUTY` API native stays (above). One word from StarkillerVv
restores the combo; nothing else in this build depends on its
absence.

---

## 2. The outfit removal + the Police Locker (2026-10-19)

### 2.1 The removal (his order, 2026-10-19 07:12)

**Removed: ALL freemode outfit entries — 144 entries / 65 families**
(the whole of the old Character step's catalog: outfits.xml's 10
freemode families / 38 entries + cop_presets_outfits.xml's 55
families / 106 entries), from the shipped tables and every code
path that applied them:

- `kOutfitEntries[144]` + family/slot tables and `kPedGenders[19]`
  are **out of `src/dutyflow_tables.h`** (the generator no longer
  emits them there — grep count in the shipped header: 0).
- The applying code is deleted: the offer rule (`OutfitEntryApplies`
  / `OutfitOfferList`), the component-toggle sets (`BuildToggleSet`
  / `TogCurrentOption`), `ApplyOutfit` and its `FinishDutyOn` call
  (the default component variation is once again the whole
  uniform — exactly the Phase 1 look), and the Character page
  (menu page 9, retired like pages 2/7; `MenuPageInMenu(9)` is
  false forever).

**Reason (his):** the entries are authored for EUP (Emergency
Uniforms Pack) + DLC-era wardrobe components that don't exist in
the port's base data.

**Parked, not deleted:** the generator emits the catalog +
ped-gender table to **`src/parked/outfits_parked.h`** in the same
run (complete: 144 entries / 65 families / 19 genders, with its
own struct definitions and provenance comment). The header is
never included by the build. Re-adding is a data restore: move
the parked block back into `src/dutyflow_tables.h` and rebuild
the applying paths. **The source XMLs in
`~/workspace/lspdfr049-decompiled/data/` are untouched.**

**Kept:** the **36 named character presets** (`cop_presets.xml` —
name + story ped model + agency; now generated as `kCharPresets`,
LSPD 6, LSSD 5, SAHP 4, SAPR 4, NYSP/NOOSE/IAA/DOA/SASPA 3, FIB 2;
the child/tactical agencies have none) and the **Phase 1 agency
ped-model loadouts** (untouched). A preset's `<Outfits>` references
die with the outfits; the preset itself is name/model/agency.

**The LXP5 Outfit store is DORMANT:** `OutfitStore` (tag
`0x4C585035`, `lspdnx-outfit-a.bin` / `lspdnx-outfit-b.bin`, the
256-word layout) stays in the build and still loads at boot —
nothing reads or applies its picks anymore. Its load-time
validation now clamps against the parked catalog's count
(`kParkedOutfitEntryCount = 144`, a literal beside the store),
so old saves stay valid and a future return of the outfits reads
the files unchanged.

**The same day's restore (§2.3) is NOT this catalog:** at
16:59 StarkillerVv ordered "the outfit selection i had in the
original lspdnx" restored, and at 17:01 corrected the source —
"No.. not lspdfr, lspdnx". The selection that came back is the
original LSPDNX uniform selection; **this LSPDFR catalog
stays parked and the LXP5 store stays dormant**, exactly as
this section left them.

### 2.2 The Police Locker (Stage 1, as built)

Per docs/DUTY-FLOW-PREP.md stage 1 (his 07:09 spec + screenshot),
amended by the removal: the rows are **Agency · Character ·
Inventory · Confirm** — Outfit / Variation / Advanced
Customization are out with the outfits and return only with
them. **A selection returned the same day (§2.3) — the
original LSPDNX's, not this catalog's: the rows are now
Agency · Character · Outfit · the seven uniform sliders
(Top · Head · Arms · Accessories · Gear · Insignia · Props)
· Inventory · Confirm**, in the same shell, under the same
camera.

**The scene.** Opening the flow off duty poses **the player ped
himself** (LSPDFR's model — its locker dresses the actual
character) at the duty point on its heading (MRPD: the locker
room 452.57, -992.75, 30.69, heading 180; other stations their
station heading — `kDutyPoints` now carries it), frozen, under a
scripted camera in front of him (~2.6 m, aimed at the torso). The
staging natives are probe-gated in the duty probe set
(`FREEZE_ENTITY_POSITION` / `SET_ENTITY_COORDS` /
`SET_ENTITY_HEADING`, §5); without the camera probes the menu
still opens and the preview plays in the game's own camera.

**Live previsualisation.** Every row change re-dresses the posed
ped in real time: Agency → the agency's selection state (preview
follows to its loadout ped + default variation); Character → the
preset's model; Inventory → the loadout's ped + look (a same-model
hop re-applies the default variation). Model swaps stage through
an async load exactly like the duty machine (request → loaded →
`SET_PLAYER_MODEL` → re-fetch → default variation → re-pose).
**Random** rolls once when dialled in; the preview shows the roll
and Confirm commits that same index — the preview he saw is the
shift he gets.

**Face Camera** flips the camera to the face view (~1.15 m, aimed
at the head) and back. The key is **R3 — control 26,
INPUT_LOOK_BEHIND** — LSPDFR's own (the decomp's locker reads
`GameControl.LookBehind`), confirmed free in the audit input
census (AUDIT-P2 §4: read/disabled nowhere). Hint line per the
screenshot: **Face Camera · Back B · Select A** (drawn as
"R3: Face Camera    A: Select    B: Back").

**The snapshot contract.** The preview dresses the player, so the
scene owns the civilian snapshot while it is up: at open, the
civilian is captured + saved FIRST (a failed save refuses the
locker outright — no scene, no menu) and `lockerSnapHeld` marks
it held. **Confirm** tears the scene down (unfreeze, camera down)
and starts the shift through the shipped path (`SET_DUTY` →
`BeginDutyOn`, which **skips its capture** while the hold is set
and applies the saved selection: agency explicit, `loadoutIdx`,
and the preset model as the duty-model override — the loadout
still supplies the inventory). **Every other exit** (B, LB+Up,
the lapse rule) restores the civilian from the held snapshot and
invalidates it — the `FinishRestore` ped work minus the duty
events (he never went on duty); a ped lost mid-scene (death /
cutscene) tears the scene down WITHOUT touching the snapshot,
leaving it to the boot-style recovery. On duty, no scene stages
at all (the page is the status readout, §1).

**Stage chaining (the end-to-end duty sequence).** Duty point →
**Police Locker** (Confirm: *"Save your selection."*) → shift live
at the locker → walk to the garage zone → **Vehicle Selector**
prompt → Select & Continue → warp out to the lot (§3). Nothing
about Stage 2 changed; the locker hands it a live shift, exactly
as the old Go On Duty row did. One correction the rework makes:
the locker's Agency row resolves against the station he is
actually standing at (the shipped page read the last duty
station) — display, preview and commit now always agree.

**Deviations, stated.** (1) The Character pick is session state,
set at Confirm and cleared at shift end / agency change — no new
persistence: the prep names no store for it, and LXP5 stays
literally dormant per the removal order. (2) Confirm carries no
vehicle-availability refusal (the old row's fleet guard): the
prep's flow is Confirm → the garage step, which owns vehicle
availability. (3) The Character row's description (*Select your
character.*) is authored — LSPDFR's locker has no Character row;
the other three descriptions are its own texts verbatim.

### 2.3 The restore — corrected source (his orders, 2026-10-19 16:59 + 17:01)

**The correction, owned.** The 16:59 order ("implement the
outfit selection i had in the original lspdnx. With all the
variation please") was first built from the wrong source:
the LSPDFR outfits.xml catalog of §2.1 was un-parked and
shipped (build `493a6a73…`). At 17:01 StarkillerVv corrected
it — **"No.. not lspdfr, lspdnx"** — and that build was
superseded the same evening by this one. The LSPDFR catalog
is parked again (the generator's parked emission and
`src/parked/outfits_parked.h` are byte-identical to their
pre-restore state) and LXP5 is dormant again. What follows
is the selection that actually shipped.

**The source.** The original LSPDNX — the original
build's final tree (`~/workspace/lspdfr-nx/upstream/source`,
byte-identical to this project's `reference/original-build/`
snapshot; the loose the original drops in user/files are older
and have no creator at all). Its outfit selection is a
**uniform picker + character creator**, recovered from:

- `lspdnx/the original, lines 23-38` — `LSPDNX_UNIFORM_MODEL`: the
  9-model picker (index → ped model).
- `lspdnx/the original, lines 483-767` — the character creator
  (`LSPDNX_CHAR_MODEL` :486, `LSPDNX_CHAR_SYNC_INDEX` :528,
  `LSPDNX_CHAR_APPLY` :548, `LSPDNX_CHAR_NUDGE` :589,
  `LSPDNX_CHAR_LABEL`/`LSPDNX_CHAR_DRAW` :676-767): agency
  (6: LSPD, LSSD, SAHP, SAPR, FIB, SWAT) × gender → the same
  9 models; seven sliders dressing the ped.
- `lspdnx/the original, lines 335-367` — the duty uniform variation:
  the JBIB drawable, applied the frame after a model swap
  (`LSPDNX_DUTY_TICK` :1237-1247 consumes the pending flag).
- `lspdnx/the original, lines 577-596` — the picker's display names;
  `the original, lines 405-417` — its per-uniform descriptions;
  `the original, lines 902-906` — the creator opens from the Duty tab's
  "Duty Uniform" row; `the original, lines 153-157` — Select &
  Continue applies and closes.
- `lspdnx/the original, lines 31-53` — the state: plain session
  globals, defaults head/top/arms/acc/gear/insig = 0,
  prop = -1, uniform index/variant = 0.

**The data (converted, not hand-copied).**
`tools/gen_uniform_tables.py` parses those sources and
emits `src/uniform_tables.h`: the 9 uniforms (names +
descriptions verbatim; model hashes JOAAT, each asserted
against in-tree data — 8 via the ped-gender table's name
comments, `s_f_y_cop_01` pinned to its `kCharPresets` hash),
the creator map (6 agencies × 2 genders → picker indices;
SAHP/FIB/SWAT have no female model, both columns equal),
the female flags {1,1,0,1,0,0}, the 7 slots (dev_ng ids:
Top = PED_COMP_JBIB 11, Head 0, Arms = PED_COMP_TORSO 3,
Accessories = PED_COMP_SPECIAL 8, Gear = PED_COMP_SPECIAL2
9, Insignia = PED_COMP_DECL 10, Props = ANCHOR_HEAD 0;
-1/None on the last four) and the globals' defaults
{0,0,0,0,0,0,-1}. **Completeness: 9/9 models, 9/9 names,
9/9 descriptions, 12/12 map cells, 7/7 slots — the
generator asserts every count against the sources.**

**The behaviour, faithfully.**
- *Apply* (`CharApplySlot`, the original's rule verbatim): the
  live count is floored at 1; an out-of-range value resets
  to 0 and the state corrects itself; a negative component
  on a None-slot is skipped, a negative prop is CLEARED, a
  prop on a model with no prop drawables becomes None.
  Textures 0, palette 0 throughout.
- *Sliders* (locker rows; `LSPDNX_CHAR_NUDGE` semantics):
  Left/Right wraps within the posed ped's live count —
  below the range wraps to the top, at/above it wraps to
  the bottom (-1 where the slot has one).
- *The Top variation always applies* at dress time
  (locker preview + `FinishDutyOn`, after the default
  variation): it is the original duty path's own variation.
  The other six sliders apply once the selection has been
  touched — in the original, any creator nudge applied the
  whole set to the ped he was wearing and nothing un-applied
  it within the session.
- *Outfit row*: cycles Default + the 9 uniforms. A pick
  makes its model the preview/duty model (the original's
  uniform WAS the model), outranking the Character preset
  via the existing presetModel channel with no preset
  identity. Changing it resets the sliders to the defaults
  — the creator's agency row did exactly that. Default
  leaves the shipped character flow completely untouched.
- *Descriptions*: the Outfit row shows the selected
  uniform's own the original description; the slider lines are
  authored in the same plain voice (the original creator
  panel carried none).

**Deliberately NOT carried, with reasons.** (1) The
off-duty quirk: `LSPDNX_GO_OFF_DUTY` called
`LSPDNX_RANDOM_UNIFORM_VARIATION` — a wrapper whose body is
just the deterministic JBIB cycle — on the restored
civilian model. Our off-duty restore is snapshot-exact by
standing rule; a stray component write on the civilian
would break it. (2) The truly-random variation experiments
(`random_uniform_variation_snippet.sc`, the 1920 drop) were
never in the final tree — the shipped "random" is the
cycle above; no randomness was imported. (3) The creator's
own Agency/Gender rows: their whole output is the 9-model
map, which the Outfit row lists directly (the female
models are their own rows: Cop Female, Sheriff Female,
Ranger Female); this project's Agency row is a different,
loadout-bearing axis and keeps its shipped meaning.
(4) `GO_ON_DUTY`'s reset of the pick to Cop Male: its
creator was an on-duty tool; our locker IS the duty start,
so the dialled selection is what Confirm commits.

**Persistence: NONE — LXP5 stays dormant.** The original
persisted nothing (session globals only, verified across
the whole final tree: no save/settings call touches this
state). The restored selection is session state here too
(`g_charLook`), surviving across shifts within a session
like the original's globals did. The LXP5 judgment is
therefore the reverse of the LSPDFR build's: its shape
would have fit, but reviving it would invent persistence
the original never had.

**Duty interplay.** Confirm → the shipped `SET_DUTY` path,
unchanged; `FinishDutyOn` = default variation →
`ApplyCharLook` → inventory. Abort exits restore +
invalidate as shipped; off duty restores the civilian
snapshot exactly (components + props captured) — the
uniform look never leaks into the civilian.

---

## 3. The Vehicle Selector (corrected 2026-10-19)

CORRECTED per docs/DUTY-FLOW-PREP.md stage 2 (his correction of
2026-10-19 07:00 + the 07:03 skin amendment): the scene this
section originally described was an outdoor pad scene that ended
seated in the garage; the corrected scene is an **indoor garage
preview that ends warped out to the station's parking lot**.

### Opening

At a garage-capable station (9/11 — the existing 12 m 3D zone of
GaragePosition; Beaver Bush and Bolingbroke have no garage data),
**on duty, on foot**, the prompt shows
**`~INPUT_FRONTEND_RIGHT~ Vehicle selection`** and D-pad Right
(the same press as the locker room) opens the scene. **Off duty
there is no prompt at all** — the scene is a duty facility, which
is LSPDFR's behaviour (its garage is part of the duty flow).

### The scene

- **Indoors**: the preview car stands at the station's
  GarageSpawnPosition — for MRPD **(435.76, -1017.744, 28.48,
  heading 90)**, LSPDFR's own hardcoded Downtown pin
  (PoliceStationManager), inside the **underground parking
  garage**, in a bay among the ambient fleet. Stations without a
  garage interior use their exterior lot for both the preview and
  the warp with the same chrome — their GarageSpawn point is
  already outdoors.
- **Camera**: a scripted camera (`CAMERA::CREATE_CAM
  "DEFAULT_SCRIPTED_CAMERA"`, render-script-cams on) whose path
  is the station's **CamStartOffset → CamEndOffset**, dollied
  over ~6 s with a smoothstep, aimed at **CamPointOffset** every
  tick. Offsets are relative to the garage spawn, in the spawn
  heading's frame (x = right, y = forward, z = up, rotated by the
  spawn heading — GTA heading 0 = north, clockwise). MRPD's
  triple is LSPDFR's Downtown set: **start (3,-35,-1), end
  (-20,-37,3.75), point (11,-3,1.5)** — a front-three-quarter
  frame on the car in its bay.
- **Preview**: the selected vehicle stands at GarageSpawnPosition
  with the spawn heading, through the existing garage-preview
  staged-load machinery (REQUEST_MODEL + 5 s deadline, frozen /
  locked showroom car). Cycling swaps it; a model that fails to
  load marks the entry `(unavailable)` and cycling continues. A
  pad occupied by a foreign vehicle (≤ 6 m) is never spawned over.
- **Panel** — his LSPDFR screenshot's STRUCTURE (top-left panel,
  title band, label/value selector rows, Select & Continue as the
  last action row) skinned in the **house menu chrome** (same
  panel geometry/title band/selection band as the menus):
  title `VEHICLE SELECTOR - <station>`; rows, verbatim set:
  - **Vehicle** — the item's duty_selection display name.
    Left/Right or A cycles; swaps the preview. Cycling retires
    any siren audition — the new preview starts silent.
  - **Siren** — **Off / Stage 1 / Stage 2 / Stage 3** (Left/Right
    or A). Auditions the DLS stage ON THE PREVIEW CAR: the siren
    engages **muted** (the bay gets the light show, not the
    noise) and the stage is written through the same `DlsMemSync`
    reconciler the live instance uses — while the scene is up it
    owns the sync (`g_sceneSirenOwnsSync`; the instance's
    per-tick sync stands down), so the write contract's
    snapshot/restore discipline and the lamp-color rule are
    inherited whole. Dialling back to Off, cycling the vehicle,
    a preview swap or leaving the scene releases the desire: the
    block is restored and the native siren switched off. A model
    with no resolved DLS config or no siren setting keeps the
    native engagement only — the stock sequencer plays the stock
    pattern. (No "Siren" row exists in LSPDFR 0.4.9's
    DutyGarageMenu — the decompilation was searched; this row is
    the prep's, semantics as documented here.)
  - **Extra N** — one row per extra that **exists** on the live
    preview (ids 1..12 probed; his screenshot's car had two:
    Extra 1 / Extra 2). A or Left/Right toggles
    `SET_VEHICLE_EXTRA` live on the preview (the native's third
    parameter is TurnOff — dev_ng `commands_vehicle.sch:3145` —
    so the current state is passed to flip it; presence by
    `DOES_EXTRA_EXIST`, :3150). Every toggle is recorded and
    replayed onto a staged-spawn car when the preview itself
    can't be claimed.
  - **Select & Continue** — always the last row.
  The shipped **Livery row is gone** — the prep's verbatim row set
  has no livery: nothing in the scene reads or writes a livery
  any more; the preview shows the model's default livery and no
  path touches it.
- **Name overlay** (his screenshot): bottom-right — the
  vehicle's **display name LARGE** (house title font 4, ~0.95,
  right-justified) with the **agency department line in the
  script font** (font 1, House Script) beneath it: the on-duty
  agency's full `kAgencies` name ("Los Santos Police
  Department", …).
- **Select & Continue (A)**: (a) the preview is the chosen
  vehicle at this station → claim it in place (the existing
  claim: unfreeze, unlock, plate "LSPDNX", previous LSPDNX
  vehicle retired with DLS shutdown — extras dialled on the
  preview carry into the taken car because they are on the
  entity); (b) his current LSPDNX vehicle already is this model
  → use it; (c) the preview is still loading → feed note, stay;
  (d) the pad is blocked → feed note, stay; (e) otherwise the
  staged Take spawn runs and the scene finishes when it lands
  (dialled extras replayed onto the fresh car first). **Every
  finishing path then applies the spawn spec and warps out**:
  - **Spawn spec** (his word): `SET_VEHICLE_MOD_KIT(veh, 0)`
    first — the prerequisite every mod write needs — then
    **ENGINE** (MOD_ENGINE = 11), **BRAKES** (12) and
    **TRANSMISSION** (MOD_GEARBOX = 13) at **LEVEL 4**: mod
    index 3, clamped to the model's own top index where it
    offers fewer (`GET_NUM_VEHICLE_MODS`). Those three slots
    only. Natives verified: dev_ng `commands_vehicle.sch:3657`
    (MOD_KIT), `:3740` (SET_VEHICLE_MOD), `:3767`
    (GET_NUM_VEHICLE_MODS) + the SDK's natives.h hashes; all
    three probe-gated, best-effort like every scene native.
  - **Warp out**: the car is placed at the station's
    **parking-lot pin** — the generated `kStationWarps` table:
    **stations.xml DropOffPosition**, which is the
    PoliceStationManager's "drop off" SpawnPosition (Downtown's
    XML value equals the manager's hardcoded override,
    **477,-1023,28.1**) — in the garage spawn's heading,
    grounded (`SET_VEHICLE_ON_GROUND_PROPERLY`), engine on, and
    the player seated (`SET_PED_INTO_VEHICLE`). The shift goes
    live **in the lot, not in the garage**. The four garage
    stations the XML gives no DropOffPosition (**La Mesa,
    Rockford Hills, Vespucci, Davis**) warp to their
    **GaragePosition** (the outdoor garage apron) instead —
    flagged `fallback=true` in the generated table; no station's
    pin was invented.
- **Cancel (B)** tears the camera down, removes the preview and
  releases any siren audition; his current vehicle state is
  untouched.
- The scene closes itself if he walks >30 m from the garage, goes
  off duty, or the player ped is lost for >2 s. Losing the camera
  natives (probe) degrades the scene to panel + preview without a
  camera — it never blocks on them. Confirm/Cancel **arm only
  after the opening press releases** — the press that opened the
  scene can never confirm or cancel it. Input is the scene's own
  capture (the D-pad + A + B, the placement-mode pattern — the
  game sees none of it).

### The vehicle lists

Per agency, generated: the **union of the agency's loadout
vehicles** (agency.xml, deduped, in loadout order), display names
from **duty_selection.xml's VehicleDescriptions** (the `name`
attribute — "Nightstick", "Interceptor", …). duty_selection.xml
only *names* vehicle lists for 9 agencies; the union rule was
applied to all 16 by the same construction (the agency is already
chosen in the flow — a per-duty_selection-only list would leave 7
agencies with no scene at all). **Both snow vehicles
(policeold1/policeold2) sit at the END of every list where they
appear** (StarkillerVv's 2026-10-18 amendment) — in the data they
appear only in NYSP's list, which is exactly the pair, in source
order.

| Agency | Scene vehicles |
|--------|---------------|
| LSPD | police "Nightstick", police2 "Buffalo", police3 "Interceptor", policet "Transporter" |
| LSSD | sheriff "Sheriff Cruiser" |
| SAHP | policeb "Police Bike" |
| NYSP | **policeold1 "Buffalo (Snow)", policeold2 "Esperanto (Snow)"** |
| LSPD SWAT | police |
| LSSD SWAT | sheriff2 "Sheriff SUV" |
| NOOSE | fbi2 "FIB SUV" |
| LSPD ASU | polmav "Police Maverick" |
| NOOSE ASU | buzzard "Buzzard" |
| LSFD | ambulance "Ambulance" |
| LSFD Fire | firetruk "Fire Truck" |
| FIB | fbi "FIB Buffalo", fbi2 |
| IAA | fbi, fbi2 |
| DOA | — (no vehicles in its data; no scene prompt) |
| SASPA | pbus "Police Bus" |
| SAPR | pranger "Park Ranger" |

**Total 21.** Display names fall back to the model name where
VehicleDescriptions has no entry for a union model (police in the
SWAT list, fbi/fbi2 under IAA).

**Port-absent exclusions (13)**: the union also names models from
GTAO DLC waves after the port's build 2699 — police5, polimpaler5,
polimpaler6, poldorado, polgauntlet, poldominator10, polcoquette4,
polgreenwood, polfaction2, polterminus, polcaracara, policeb2,
policet3. They are excluded from the scene lists (the set is
printed in the generated header, so the exclusion is visible and
reversible in one edit). police5/polcaracara/polgauntlet are
*proven* absent on StarkillerVv's hardware (the fleet test); the
rest are the same post-build waves by model knowledge. A listed
model that nevertheless fails to load degrades to the
`(unavailable)` row state — the scene never wedges on it.

### Per-station camera + warp table (as built)

Cam offsets in the spawn frame (start / end / point); warp = the
Select & Continue parking-lot target:

| Station | Cam data | Start | End | Point | Warp target |
|---------|----------|-------|-----|-------|-------------|
| Vinewood | — fallback | (10, -14, 2.5) | (-12, -16, 3.5) | (0, 3, 1) | (535.2, -28.1, 70.9) DropOff |
| La Mesa | — fallback | (10, -14, 2.5) | (-12, -16, 3.5) | (0, 3, 1) | (871.1, -1350.2, 26.3) **fallback: GaragePosition** |
| Rockford Hills | XML | (2, -5, 1) | (18, -25, 3) | (2, 2, 2) | (-571.3, -143.5, 37.1) **fallback: GaragePosition** |
| Vespucci | — fallback | (10, -14, 2.5) | (-12, -16, 3.5) | (0, 3, 1) | (-1123.2, -838.1, 13.4) **fallback: GaragePosition** |
| Downtown (MRPD) | XML | (3, -35, -1) | (-20, -37, 3.75) | (11, -3, 1.5) | (477, -1023, 28.1) DropOff |
| Davis | XML | (-10, -5, 0) | (-15, 25, 3) | (10, 5, 1) | (378.4, -1629.5, 28.4) **fallback: GaragePosition** |
| Sandy Shores | XML | (0, -15, 0) | (19, -22, 3) | (-2, 5, 1.5) | (1851, 3711.9, 33.2) DropOff |
| Paleto Bay | XML | (3, -14, -1) | (13, -24, 2) | (-2, 3, 1) | (-452.7, 5998, 31.4) DropOff |
| LSIA | XML (start derived) | **(-25.5, -64.5, 5)** | (-17, -43, 3) | (10, -5, 1) | (-864.7, -2363.6, 13.4) DropOff |
| Beaver Bush | no garage | — | — | — | — |
| Bolingbroke | no garage | — | — | — | — |

LSIA's XML carries CamEndOffset + CamPointOffset but **no
CamStartOffset**; the built start is derived (end pulled 1.5×
back horizontally, +2 z), marked in the generated header. The
three garage stations with no cam data at all (Vinewood, La Mesa,
Vespucci) use the **derived arc**: a fixed arc in the spawn
frame — start off the car's front-right quarter (10, -14, 2.5),
end off its rear-left (-12, -16, 3.5), aimed at the nose
(0, 3, 1) — the same 6 s smoothstep dolly. The warp heading is
the station's garage spawn heading (stations.xml carries no
heading on DropOffPosition; Downtown's manager override uses
90, which equals its spawn heading).

### Store is subsumed

The old Garage page's **Store row has no scene counterpart**, by
design: the tracked-vehicle rules never depended on it (one
LSPDNX vehicle; taking another retires it; going off duty leaves
it). Nothing about Store's removal changes off-duty or
tracked-vehicle behaviour — the mapping is: Take → scene
Select & Continue, roster → the selector's full list (§8 —
de-restricted 2026-10-19), Store → (nothing; the vehicle
simply stays yours).
## 4. The main menu now

LB + D-pad Up opens on **DLS** (or the Pullover page during a
stop, as before). The main menu's family holds exactly one page —
there is no tab strip (single-page menus don't draw one), no Duty
page, no Garage page. Page number 2 is retired, never reassigned;
the stop menus (families 1–3) and the duty flow (family 4) are
independent citizens with their own openers. The self-test's menu
check now asserts the family map (0/9 → duty flow, 1 → main) as
well as the 4 duty-flow rows. (Since 2026-10-19 the duty flow is
family 4's page 0 alone — the Police Locker; page 9 is retired
and asserted out of every menu.)

### Self-test (new honest lines)

```
PHASE4 duty points=11 cams=6 warps=9 OK    (points = MRPD locker exact; warps = 9 garage
                                            stations, Downtown pin exact, fallback set exact)
PHASE4 vehicles total=21 snowlast OK OK
PHASE4 locker rows=4 presets=36 parked=144 OK
```

**Superseded by §2.3**: the uniform restore changed the line
to `PHASE4 locker rows=12 presets=36 uniforms=9 parked=144
OK` — `rows=12` is the locker's fixed off-duty frame (Agency /
Character / Outfit / 7 sliders / Inventory / Confirm, a
description on every row), `uniforms=9` the restored picker,
checked against its converted tables (hashes pinned, the
creator map reaching all 9, slot ids/None ranges/defaults
exact), and `parked=144` the dormant LXP5 store again.

**Superseded in part by §6**: the combined fix build removed
the `kStationCams` table with the deleted sweep rig, so the
line now prints `PHASE4 duty points=11 warps=9 OK`.

**Superseded in part by §8**: the selector fix round retired
the warp-out with the flow itself — the `warps=` term is
gone and the conjunction's third term is now the roster
assert (18 cars since the police4 amendment of 2026-10-20,
`police` first, all named, no duplicates; police4's hash is
pinned at roster index 3).
The line now prints `PHASE4 duty points=11 OK`.

(`locker rows=4` = the Police Locker's row count with a
description on every row; `presets=36` = the named character
presets, all named/modelled/on-agency, LSPD holding six;
`parked=144` = the dormant LXP5 store loaded and its picks
validate against the parked catalog's count.) These are Check2
lines: a failure moves the PHASE2 count and the boot verdict,
nothing fails invisibly. The menu check additionally asserts
page 9 is in no menu (retired) and `LockerMenuRowCount() == 4`.
(The `rows=4` / `parked=144` readings are the pre-restore
build's; §2.3 above carries the current line.)

---

## 5. Natives — verification record

Every native this phase touches was verified in dev_ng AND in
shipped/original usage before use, per the standing rule:

- Camera: `CREATE_CAM` (commands_camera.sch:269), `DESTROY_CAM`
  (:284), `SET_CAM_ACTIVE` (:301), `SET_CAM_COORD` (:438),
  `POINT_CAM_AT_COORD` (:673), `RENDER_SCRIPT_CAMS` (:221) — SDK
  namespace is `CAMERA::`, coords are `Vector3`.
- Livery: `SET_VEHICLE_LIVERY` / `GET_VEHICLE_LIVERY` /
  `GET_VEHICLE_LIVERY_COUNT` (commands_vehicle.sch:3335/3345/3355).
- Extras: `SET_VEHICLE_EXTRA` / `IS_VEHICLE_EXTRA_TURNED_ON` /
  `DOES_EXTRA_EXIST` (:3145/3140/3150) — already probed in-tree
  since Phase 2 (g_p2n).
- Locker staging (2026-10-19): `FREEZE_ENTITY_POSITION`
  (commands_entity.sch:657), `SET_ENTITY_COORDS` (:881),
  `SET_ENTITY_HEADING` (:903) — SDK wrappers in
  `ENTITY::`, all `registered: true` in the host's native index;
  probe-gated in the duty probe set. R3 / INPUT_LOOK_BEHIND (26)
  is read through the house `CtrlJust` (groups 0+2, normal +
  disabled).
- Outfit counts: the four `GET_NUMBER_OF_PED_*_VARIATIONS`
  (commands_ped.sch:5889–5907) — their probes remain in the duty
  probe set; the applying code retired with the LSPDFR outfits
  (§2.1) and the counts are live again as the restored LSPDNX
  selection's live-count clamps (§2.3: CharApplySlot /
  CharSlotLiveCount). `SET_PED_COMPONENT_VARIATION` /
  `SET_PED_PROP_INDEX` / `CLEAR_PED_PROP` ride their in-tree
  snapshot-restore call shapes (palette as captured for
  restores, 0 for the uniform look).
- Help text + `DRAW_MARKER`: the stop section's proven hashes,
  re-probed into the duty probe set.
- Trig uses the in-tree `DoorSin`/`DoorCos` (the freestanding link
  has no libm `sinf`/`cosf` — the DoorLock section's lesson,
  re-learned once at link time during this build).

Untouched, by design: the DLS engine and its audits, the pullover
(incl. the §21.8 on-foot fix, the release wander, the blip
graveyard), DoorLock (one precedence term added to its toggle
gate — the duty/scene holds — and nothing else), the snapshot /
restore machinery, and the boot recovery rules.

---

## 6. Correction round 2 — the combined fix build (2026-10-19, `5e00b200…`)

Shipped with the crash fixes (register CR-01/CR-02) and the
self-test check fixes (G-08/G-09) in one NRO: 733,184 B,
ModuleId `2143f0b6…`; fingerprint 5/5, signature PASS,
post-checks PASS, byte-identical double build.

### 6.1 The camera defect class (register G-10)

The SDK's `Vector3` is padded (`{x, _padX, y, _padY, z,
_padZ}`); a brace aggregate `Vector3{a, b, c}` delivers
(a, c, 0). Tree census: **5 three-value brace-init sites, all
camera** — the locker's two `SET_CAM_COORD` /
`POINT_CAM_AT_COORD` calls and the selector rig's three — plus
one safe `Vector3{}` zero. The locker camera was delivered
(452.57, 31.74, 0.0): sea level, "outside the pd, under
ground"; the selector camera sat in a tree canopy. Research:
docs/LOCKER-CAMERA-FINDINGS.md. Standing rule: `MakeVec`
only, forever.

### 6.2 Police Locker camera — LSPDFR's transform (§2.2 superseded in part)

The locker's per-frame aim rig is replaced by LSPDFR 0.4.9's
own locker transform, extracted from the decomp (findings
§2/§6) and set **once at open**:

- Pose: ped at the duty point, heading **(duty heading +
  180) % 360** (MRPD: 0).
- `SET_CAM_FOV(cam, 40)`; position =
  `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, (-0.5, 3.0,
  0.2))` (game-built vector; a hand-composed MakeVec fallback
  covers a missed probe); `SET_CAM_ROT(cam, (-5, 0, pose +
  200), order 2)` — a fixed rotation, **no aim call**;
  `SHAKE_CAM(cam, "HAND_SHAKE", 0.1)`.
- New probes in the duty set: SET_CAM_ROT `0x93150d31…`,
  SET_CAM_FOV `0x0a18c027…`, SHAKE_CAM `0x9bae3263…`,
  GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS `0xcacad935…`
  (SDK natives.h-verified). POINT_CAM_AT_COORD's probe is
  gone — no users remain.
- **Face Camera (R3) turns the ped**, not the camera
  (findings §3): heading = direction ped → stored camera
  position (freestanding atan2), applied via
  SET_ENTITY_HEADING. The 1.15 m face-camera variant is
  deleted. A model swap re-poses at the same point/heading,
  so the static frame stays valid across Agency / Character /
  Inventory changes.
- **Locker menu audit (his ask — he has never seen this menu
  with a working camera)**: chrome = DrawMenu itself (no
  private renderer) — standard font-0 rows, font-4 title,
  description + hints footer incl. the locker hint line; its
  only divergence from his reference was the family-wide
  selection treatment, aligned in §6.4. Sliders: Agency /
  Character / Inventory all adjust through MenuTick's
  `NavStep(kCtrlLeft/Right)` — the same dead group-2 read as
  G-11, fixed by the same CtrlJust/CtrlDown change; each
  row's handler (agency invoke + pick resets, preset cycle,
  loadout cycle with the one-shot Random roll) and the
  preview-dirty follow-through were verified in source.

### 6.3 Vehicle Selector — basic presentation restored (his direction, 15:59)

The LSPDFR CamStart → CamEnd → CamPoint sweep rig is
**deleted whole**: SceneOpen's composition, the dolly block,
the scene cam state, and the `kStationCams` table (the
generator keeps the XML parse but no longer emits the table;
PHASE4's line drops `cams=`). What the stage is now is what
Phase 2 shipped when its preview worked: **the preview car
stands at the station's GarageSpawnPosition bay and the
player views it with the game's own camera** — no scripted
camera, so the "garage doesn't appear" question is moot by
construction (the camera never leaves the player's position
inside the garage; and per §6.1 the old view was a z=0
delivery, not an unloaded interior).

**Garage-stage MakeVec census** (his ask — sites listed
separately from the locker's): the rig's three brace-init
sites (SceneOpen SET_CAM_COORD, the dolly SET_CAM_COORD,
the dolly POINT_CAM_AT_COORD) carried the defect and died
with the rig. Every surviving garage-stage path was already
MakeVec-clean and stays so: preview spawn + swap
(`GaragePreviewTick` CREATE_VEHICLE), the Take spawn
(`GarageTick` CREATE_VEHICLE), warp-out placement
(`SceneWarpOut` SET_ENTITY_COORDS), ped warp
(`SET_PED_INTO_VEHICLE` — no coords), extras replay and the
spawn spec (no vectors at all).

Unchanged in the stage: the rows (Vehicle / Siren / dynamic
Extra rows / Select & Continue), the bottom-right name block
(display name large + agency line in script), ENGINE /
TRANSMISSION / BRAKES at LEVEL 4 on spawn, and the warp OUT
to the PD parking lot on Select & Continue.

### 6.4 Selector chrome — restyled to the family (his correction)

The shipped panel had drifted off-system: thin (0.038) title
band, dim private hairline, blue selection band, accent-
coloured slider values, 0.30 row text, a lone hints line.
It now renders through DrawMenu's geometry and palette
exactly: 0.068 chrome-blue band + font-4 title + accent
hairline, 0.33 rows at the family pitch, three-piece slider
values (accent chevrons, plain value), and the family footer
format (focused-row description + hints line). The bottom-
right name block is untouched (name large font 4, agency
line in House Script — the script font's only home).

The selection treatment itself was aligned **family-wide**
to his reference screenshot (`1000125804_24_uie4.jpg` —
"that's normaly"): `DrawMenu` now draws the selection as a
**light band (233,237,241) with dark text (22,26,32)** and
chrome-blue chevrons on the selected row, superseding chrome
round 3's blue band. One renderer, one revert point, every
menu (locker included) consistent.

### 6.5 The dead sliders (register G-11)

`CtrlJust`/`CtrlDown` read group 2 only; on this port the
frontend group's Left/Right edges (189/190) do not fire in
the mod's menu/scene contexts, while Up/Down/A/B do and the
groups-0+2 helpers fire for the same physical presses. Both
helpers now add the group-0 read for 189/190 only. This
fixes the selector's Vehicle row, the locker's three
sliders, and every menu slider with one change at the
convicted layer.

---

## 7. Outfit restore (corrected source) + duty-marker z (2026-10-19)

Two of his orders, one evening, on top of the CR-03
instrumentation build (`e97408cd…`) — everything in that
build is preserved, including the W-01 enumeration
instrumentation and the TM live-count line.

1. **Outfit selection restored — from the ORIGINAL LSPDNX**
   (his 16:59 order, source corrected 17:01: "No.. not
   lspdfr, lspdnx"; §2.3 carries the full record). The first
   build of the evening (`493a6a73…`) restored the wrong
   source — the LSPDFR outfits.xml catalog — and is
   **superseded**: the catalog is parked again byte-identical,
   LXP5 dormant again. The shipped selection is the
   original uniform picker + character creator,
   converted by `tools/gen_uniform_tables.py` into
   `src/uniform_tables.h`, living in the Police Locker as
   the Outfit row + seven sliders in the same DrawMenu
   shell under the same set-once LSPDFR camera. Session
   state only — the original persisted nothing.
2. **Duty-point marker z** (his 17:00 order, given while
   testing at the station): the duty-flow marker drew at
   `p.z + 0.5f` — 31.19 at MRPD, floating half a metre above
   the locker-room floor. It now draws at the point's own z
   (MRPD 30.69), the rule taken from the point data so every
   station follows it. Marker audit: this was the only
   duty/locker-flow world marker; the locker and garage
   scenes draw none. The pullover stop marker, Mark Position
   pillar/ring and Custody route pillar/ring were checked and
   already draw at their targets' own z — untouched, per the
   order's scope. (**Superseded in part by §9**: at the
   point's own z the base still floated — the cylinder
   renders a half-height above its drawn z — so the draw
   now subtracts the half-height.)

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary). 745,472 B,
SHA256 `5f9c5021…`, ModuleId `53a0ddba…`.

---

## 8. Selector fix round — "Patrol Vehicle" (StarkillerVv, 2026-10-19 18:05)

Five fixes to the Vehicle Selector plus one hardware
observation (the car-switch flicker, 18:10), built on the
CR-03 draws-off TEST build (`e46159df…`) with production
draws restored — `kToolsDrawsOffForCr03Test` is back to
`false`, so this build ships the production Tools draws (the
`draws=OFF` stamp literal is dead-code eliminated; the CR-03
draws experiment needs the `e46159df…` NRO reinstalled if it
is ever run).

1. **Title: "Patrol Vehicle", hero scale.** The panel title
   was `VEHICLE SELECTOR - <station>` drawn at
   `MenuFitScale(…, 0.64, …)`. It is now the exact text
   **Patrol Vehicle** at base scale **0.72** (the welcome
   hero's class), still through MenuFitScale: with the tree's
   metrics `MenuTextEm("Patrol Vehicle")` = 6.169 em and the
   budget is `w − 0.018` = 0.247, so the fit ceiling is
   0.247 / (0.034 × 6.169) = **1.178** — 0.72 draws unshrunk.
   Everything else in the chrome is untouched (0.068 band,
   hairline, 0.33 rows, light selection band, footer format,
   bottom-right name block).
2. **Full roster for every cop.** `SceneList()` returned
   `kAgencyVehicles[agency]`; it now returns the generated
   **`kSceneRoster`** — the union of all 16 agency lists in
   agency order, deduplicated by model, **`police` pinned
   first** (generator: `tools/gen_dutyflow_tables.py` emits
   `kDutyVeh_all` + `kSceneRoster` from the same
   `scene_lists`, one source of truth). **18 cars**: police
   (Police Cruiser) · police2 (Police Buffalo) · police3
   (Police Interceptor) · police4 (Unmarked Cruiser) ·
   policet (Police Transporter) ·
   sheriff (Sheriff Cruiser) · policeb (Police Biker) ·
   policeold1 (Police Roadcruiser) · policeold2 (Police
   Rancher) · sheriff2 (Sheriff SUV) · fbi2 (Unmarked
   Granger) · polmav · buzzard · ambulance · firetruk · fbi
   (Unmarked Buffalo) · pbus · pranger (Park Ranger). The
   scene always opens at index 0 — **police** (the old
   preselect-the-current-car behaviour went with the
   restriction), and both prompt gates read the roster, so
   an agency with no vehicles of its own (DOA) now gets the
   scene too. The agency still drives the locker/loadout and
   the name block's department line — only the list is
   de-restricted.
3. **Level 4 verified on every delivery path.**
   `SceneApplySpawnSpec` is the one spec writer (MOD_KIT 0,
   then slots 11 ENGINE / 12 BRAKES / 13 GEARBOX at index 3,
   clamped per model by `GET_NUM_VEHICLE_MODS`, skipped where
   a slot offers none). It is called on all three selector
   delivery paths: **(a)** the claim path in
   `SceneSelectContinue`, **(b)** the existing-vehicle path
   in `SceneSelectContinue`, **(e)** the staged-spawn
   completion in `GarageSceneTick` (the `wantClaim` block).
   `GarageRequestSpawn` is called only from
   `SceneSelectContinue`, and `GarageTick`'s spawn is the
   only other garage spawn — it serves path (e). No path or
   roster model misses the spec.
4. **Spawn at the preview — warp-out REMOVED.** Select &
   Continue used to warp player + car to the station's
   DropOffPosition pin (`SceneWarpOut`). That function is
   deleted; delivery is now `SceneDeliverInBay` (engine on +
   `SET_PED_INTO_VEHICLE`) where the car stands. Path (a)
   claims **the preview entity itself** — it already stands
   at GarageSpawnPosition with the bay heading, so the
   delivered car IS the preview (the tracked-vehicle contract
   is unchanged: one tracked LSPDNX vehicle, plate
   "LSPDNX", claimed through `GarageClaimPreview` exactly as
   before). Path (b) relocates his existing vehicle TO the
   bay first (`SET_ENTITY_COORDS` at GarageSpawnPosition +
   heading + ground-properly), then specs/colours/delivers.
   Path (e) needed no move: `GarageTick` already spawns at
   GarageSpawnPosition. **`kStationWarps` is RETIRED**: its
   only consumers were `SceneWarpOut` and the self-test
   (custody dropoffs are custody's own `kCustodyDrops`; the
   standalone garage page is retired), so the generator no
   longer emits it — the header carries a retirement note
   where the table was. The PHASE4 self-test line changes
   truthfully with it: the `warps=9` term is removed and the
   conjunction's third term is a new **roster assert**
   (count 17, first model `police` 0x79FBB0C5, every entry
   named with a nonzero model, all models distinct) — the
   line now prints `PHASE4 duty points=11 OK`.
5. **Color row, default White.** New row **Color** between
   the Extra rows and Select & Continue (rows: Vehicle /
   Siren / Extra N / **Color** / Select & Continue;
   `SceneRowCount` = 4 + extras). A slider over a 12-entry
   palette of standard game colour indices, **index 0 =
   White (111)** the default: White 111 · Black 0 · Silver 4
   · Grey 6 · Blue 64 · Midnight Blue 61 · Red 27 · Orange
   38 · Yellow 88 · Green 53 · Purple 145 · Pink 135.
   `SET_VEHICLE_COLOURS` (primary + secondary the same
   index; dev_ng `commands_vehicle.sch:1512`, SDK hash
   0x58dafdeb2f46a5ea, probe-gated like every scene native).
   `SceneColorTick` keeps the standing preview painted (on
   preview-handle change and on dial move); delivery
   re-applies on all three paths (a)/(b)/(e), so the
   delivered car wears the dialled colour. Scene-local
   state — nothing persists; the row resets to White at
   every open. **(The always-White default is superseded
   by §11: the row now defaults to the car's own factory
   colour.)**
6. **Car-switch flicker fixed — the menu simply stays
   open.** Mechanism, convicted in `GaragePreviewTick`: on a
   highlight change the standing preview was deleted up
   front and the replacement staged through a multi-frame
   `REQUEST_MODEL` load; for the whole load the bay stood
   empty and `SceneExtraCount()` read 0, so the panel lost
   its Extra rows (its height snapped shut) and the value
   flipped to "(loading)" — the visible close-and-reopen.
   Fix: a **deferred swap** — cycling now only arms the new
   model's load; the old preview keeps standing (panel,
   rows and name block update in place) until the new model
   has loaded, and is replaced in that same tick. A load
   that times out drops the stale preview with it (the
   honest "(unavailable)" state); scene close / duty change
   still tear the preview down immediately, as before. No
   frame of a switch has the selector unrendered.

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary). **749,568 B,
SHA256 `6d8fb3c22530a08415c2d601e4e3eaefa6b104ebc9f08099e1f0baa1937e9c79`,
ModuleId `a1b5e5f1e7ee5fea470de35310f8d98e23a71c1d`.**

---

## 9. Locker fix round — grounded marker, three rows out, Last Duty Outfit (StarkillerVv, 2026-10-19 18:08–18:12)

Built on the selector fix round (`6d8fb3c2…`); everything in
it is preserved, production draws included. Five orders in
one round:

1. **The duty marker is ON THE GROUND.** Mechanism, found by
   auditing the draw against every proven ground-marker
   reference available: the draw was `DRAW_MARKER` type 1
   (MARKER_CYLINDER), scale (1.8, 1.8, 3.6), bounce/faceCam
   both false (SDK signature checked arg-by-arg — no shifted
   bool, no bob), at the point's own z. **The cylinder does
   not rest its base on the drawn z: its volume renders a
   half-height above it** — for scale height h the geometry
   spans [z + h/2, z + 3h/2], so at the floor z the base
   hovered h/2 = 1.8 m over the floor. Corroboration: LSPDFR
   0.4.9's own marker helper (decomp, its marker class)
   draws every world cylinder at `position.Z − 1.0` against
   heights of 0.35–1.7, and the community ground-marker
   convention is `z − 1` at h = 1 — both are the half-height
   drop plus a small sink margin. Fix: a named constant
   (`kDutyMarkerScaleZ` = 3.6) and the draw at
   **`p.z − h/2`** — base exactly on the point's z at every
   station (MRPD: drawn 28.89, base 30.69, top 34.29). The
   other marker sites (stop pillar/ring, custody pillar)
   were NOT touched: they draw outdoors at placement z with
   h = 6.0 pillars whose buried-or-standing read was never
   reported, and this order named the duty marker.

2. **Agency, Character and Top rows removed.** The locker is
   now, off duty: **Outfit · Last Duty Outfit · Head · Arms ·
   Accessories · Gear · Insignia · Props · Inventory ·
   Confirm** (10 rows); on duty the frame is **Status · Go
   Off Duty** (2 rows — the two readout mirrors of the
   removed rows went with them; Status still names the
   agency). Fallout, decided and recorded:
   - *Agency* is standing state only: the duty path resolves
     it exactly as before (explicit `SET_AGENCY` selection,
     else the station's agency — `LockerAgency()` /
     `BeginDutyOn` unchanged in that respect); the locker
     writes no agency state at Confirm anymore.
   - *Character*: the 36 named presets leave the UI. Their
     generated table stays in the tree as data (the self-test
     census over it is kept as a data assert, like the parked
     outfit catalog's). With no Character row, **Outfit =
     Default resolves to the Inventory pick's loadout ped**
     (`peds[0]` of the picked loadout — the shipped loadout
     channel, the same resolution `BeginDutyOn` applies when
     no uniform overrides it; every loadout's first ped is
     its agency's duty ped, so the model is a sane cop model
     by construction).
   - *Top* (PED_COMP_JBIB 11) is no longer a slider. The
     dress rule is untouched: `ApplyCharLook` still applies
     slot 0 on every dress — locker preview and duty-on
     alike — at its standing value, which now only ever
     holds the default (the Outfit-change reset writes the
     defaults, and nothing else writes slot 0 except a Last
     Duty restore of a look that itself held the default).
     The other six sliders keep the shipped touched-set
     semantics verbatim.

3. **Chevrons on every slider.** Convicted in
   `MenuRowIsSlider`: its page-0 census still named the
   pre-restore rows (0–2), so the seven uniform sliders and
   the Inventory row rendered plain values — no chevrons —
   while Outfit had them. The census now reads the actual
   adjust surface: rows 0 (Outfit), 2–7 (Head..Props) and 8
   (Inventory) render `< value >`; Last Duty Outfit (an
   action row) and Confirm (a button) honestly don't.

4. **Inventory = all inventories.** The row cycles the FULL
   generated set flattened across agencies — **all 30
   loadouts** (agency order), shown as `<Agency> - <Name>`,
   plus **Random** (the roll is over the same flat list).
   A pick carries its owning agency for loadout resolution
   only: new session state `g_core.loadoutAgency` (the
   presetModel pattern — set at Confirm, cleared when the
   agency is re-picked via the API), consumed by
   `DutyLoadoutAgency()` in `BeginDutyOn` (clamp + loadout
   lookup) and `FinishDutyOn` (inventory resolution). The
   shift's agency identity never moves. Across a reboot the
   persisted `loadoutIdx` re-anchors to the standing agency,
   exactly as the shipped agency-scoped pick behaved.

5. **Last Duty Outfit.** Row 1, right under Outfit. A press
   (Left / Right / A all route to the adjust hook) copies the
   stored look into the live selection — uniform index, all
   seven slider values, the touched state — and the preview
   re-dresses with the sliders reflecting the stored values.
   The look is captured in `FinishDutyOn`
   (`LastDutyCapture`) — the selection state the shift
   actually started with, from any duty path (locker Confirm
   or the API), so applying it and Confirming re-saves the
   same look (idempotent). Persistence: a NEW journaled A/B
   store **LXP13** (tag `0x4C585044` = "LXPD", files
   `lastduty-a.bin` / `lastduty-b.bin`, `SavedSettings<16>`)
   — LXP5 was NOT repurposed: its layout is frozen by its
   own header contract for the parked catalog's return and
   its 256 words are fully owned by the per-agency picks.
   Record (16 words): w0 present, w1 uniform+1, w2..w8 the
   seven slider values +1 each, w9 touched, rest 0; load
   validates every field and drops the record whole on any
   violation. No stored look (fresh install): the row shows
   an empty value and the description *"No outfit stored yet
   — the look you wear is saved when a shift starts"*; a
   press does nothing.

**Self-test.** The PHASE4 line's locker term is now
`PHASE4 locker rows=10 presets=36 uniforms=9 parked=144` —
row count updated truthfully, the presets term kept as the
data census it now is, uniforms/parked asserts unchanged;
`lockerOk` additionally pins a description on all ten rows
and the LXP13 store's loaded-record invariant. One fossil
fixed on the way: the PHASE1 `menuOk` conjunction asserted
`LockerMenuRowCount() == 4` — the ON-duty count — inside a
boot test that always runs off duty; the outfit build's
hardware self-test file shows `PHASE1 menu rows=4 FAIL` for
exactly that reason. The term now pins the boot frame
(== 10) with the reason recorded in the comment; no assert
was weakened — the term previously asserted a state the
test could never observe.

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary). **749,568 B,
SHA256 `c9c5fac6f87b3dedd8471068e4254cf0aa99bd1a06814db7ca4bb3eb7b7e753e`,
ModuleId `2de36da9b0a3c78a29ed285fa4b17f0c136a0a4b`.**

---

## 10. Selector panel height latch (StarkillerVv's pick, 2026-10-19 18:32)

The read-only flicker audit of the shipped §8 build found no
close→open cycle anywhere in the switch path — the deferred
swap holds the panel whole for the whole load. One bounded
residue survived: on the swap's **completion frame**, when
the new car's extra count differed from the old car's,
`SceneRowCount()` stepped and the panel's bottom edge
snapped to the new height in a single frame. StarkillerVv
picked the audit's minimal-fix spec: **latch the drawn extra
count for the duration of a switch**.

- **State**: two fields on `SceneState` — `latchExtras`
  (-1 = no latch) and `latchHold`. While latched, layout
  reads `SceneDrawnExtraCount()` (the latched count) instead
  of the live `SceneExtraCount()`; `SceneRowCount()` and
  `SceneColorRow()` — and with them the focus clamp and
  navigation in `GarageSceneTick` — all follow the drawn
  count, so the panel's geometry is one consistent height
  from press to release.
- **Arm**: `GaragePreviewTick` calls `SceneLatchArm()` at
  the exact site it stages a load (`previewStage = 1`),
  recording the **standing** preview's extra count. A
  mid-load re-highlight abandons and re-arms through the
  same site against the same standing preview, so the latch
  never carries an abandoned load's count.
- **Completion + release**: the deferred-swap branch calls
  `SceneLatchComplete()` before the swap, holding the latch
  for that tick's draw; `SceneLatchTick()` — first statement
  of `GaragePreviewTick` — releases it on the following
  tick. The row set then becomes the new car's inside the
  same-height panel; only the rows' content changes, never
  the panel's height during the switch.
- **Completion-frame rows**: drawn rows past the new car's
  real extras render as an inert blank — label "—", no
  value. The latch is layout-only: `SceneExtraIdAtRow` (the
  toggle's authority, in draw and input alike) always reads
  the live preview and returns 0 for those rows, so a blank
  row can never be toggled and no invalid extra id is ever
  read; its footer description is empty for that one frame.
  Focus behaviour on the completion frame: the clamp runs
  against the LATCHED row count, so focus never moves
  during the switch; a focus parked on a now-blank row is
  inert for that frame (A and Left/Right fall through every
  branch), and on the release tick the ordinary clamp lands
  it on Select & Continue — the shipped shrink behaviour.
- **Failure path untouched**: the timeout and create-null
  exits call `SceneLatchRelease()` before returning, so a
  failed load still drops the preview and the panel
  honestly shrinks to its 4 base rows on that very draw —
  byte-for-byte the pre-latch behaviour. (The create-null
  release also undoes the completion hold marked moments
  earlier in the same branch: no swap happened after all.)
- **Nothing else changes**: deferred swap, roster, Color
  row, delivery paths, menus are as §8/§9 left them. The
  PHASE4 self-test terms are roster/points census checks
  over static tables — they never read the runtime row
  count, so the line is unchanged (`PHASE4 duty points=11
  OK`, locker terms as §9).

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary). **749,568 B,
SHA256 `6754b9ccfae48228594785f56be725e9408ef51553e68a69be6fc56334653fa3`,
ModuleId `48dbe3b45434dca36af311a43ed1f9386b789045`.**

Retest: in the selector, cycle between cars with different
extra counts (a plain cruiser ↔ an extra-heavy model) — the
panel's height now stays dead steady through the whole
switch, load and landing included.

---

## 11. Selector tweaks — factory Default + cleaned spawns (StarkillerVv, 2026-10-19 18:57)

Built on the DUI checkpoint fix round (`8cbfe2ae…`);
everything in §§8–10 preserved. Two changes, both his word:

1. **Color default = the car's own factory colour**
   (supersedes §8 item 5's always-White default). The Color
   row is now a 13-stop slider: stop 0 reads **"Default"**,
   stops 1–12 are the shipped palette (White stays in the
   palette as a normal entry). Semantics:
   - **Default writes nothing.** `SceneApplyColor` returns
     before any `SET_VEHICLE_COLOURS` on stop 0, on the
     preview and on all three delivery paths (a)/(b)/(e) —
     the car keeps the colours it stands in.
   - **Factory capture.** At preview creation
     (`GaragePreviewTick`'s completion branch, before any
     paint can land) `SceneCaptureFactory` reads the fresh
     car's pair via `GET_VEHICLE_COLOURS` (dev_ng
     `commands_vehicle.sch:1496`, SDK hash
     0xdca20dba52b32eec, probe-gated in `DutyNat.getColours`)
     and resets the paint bookkeeping to the Default state —
     a fresh preview wears its factory pair by construction.
     The capture is handle-guarded: the pair is only ever
     re-applied to the preview it was read from.
   - **Back to Default restores.** Painting the preview a
     palette colour and cycling back to Default re-applies
     the captured factory pair (`SceneRestoreFactory`, from
     `SceneColorTick` on the dial move).
   - **Per-car reset.** Both vehicle-cycle sites (Left/Right
     and A on the Vehicle row) reset the dial to Default
     alongside the siren-audition reset; `SceneOpen` resets
     it too. Each car starts in its own factory dress.
2. **Spawn cleaned.** Every car the selector hands over
   arrives washed: `SceneWashVehicle` runs the exact pair
   the custody booking hand-over already uses —
   `SET_VEHICLE_FIXED` + `SET_VEHICLE_DIRT_LEVEL` 0.0
   (dev_ng `commands_vehicle.sch:3228` / `:1924`, SDK
   hashes 0x02443408423266f9 / 0x2ec6505629d78cce,
   probe-gated in `DutyNat.setFixed` / `setDirt`) — at
   preview creation (so the claim path's car, delivered
   as-is, is clean) and on all three delivery paths
   (a)/(b)/(e), next to the spawn spec and the colour.

Nothing else changes: roster/order, "Patrol Vehicle" title,
siren audition, extras, height latch, delivery positions,
Level 4 spec. The PHASE4 self-test terms are roster/points
census checks — no colour-count term exists — so the line
is unchanged and truthful (`PHASE4 duty points=11 OK`,
locker terms as §9).

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary). **749,568 B,
SHA256 `025a6625e979529904df747c01790ba3d932cd3d8cba6d9b3d6df5255102083a`,
ModuleId `f83d992928721bb488b3cc341f159bbfc1fd558f`.**

Retest: open the selector — Color reads **Default** and
each car wears its factory colours; pick Red → the preview
paints; back to Default → the factory colours return;
switch cars → Default again; Select & Continue → the car
in the bay, factory or chosen colour, spotless.

---

## 12. Snapshot maxHealth restore (2026-10-20, AUDIT-G F-G1 / register G-F1)

The civilian snapshot always captured `maxHealth`
(`CaptureSnapshot`: `GET_ENTITY_MAX_HEALTH`, serialized as word 3,
parsed, self-test-roundtripped) but no restore path applied it —
`SET_ENTITY_MAX_HEALTH` appeared nowhere in the tree, so a
restored civilian's health was set against the restored model's
default max and any higher captured health was clamped away.

Both restore paths now apply it, in the same shape:
`FinishRestore` (off-duty + boot recovery) and
`LockerFinishRestore` (locker abort) call
`ENTITY::SET_ENTITY_MAX_HEALTH(ped, g_civ.maxHealth)` **before**
`SET_ENTITY_HEALTH` — max first, because health clamps against
the ped's current max — on the same re-fetched ped handle, with
the neighbouring restore calls' discipline (unconditional
core-native calls; no probe gate). Native three-way verified
before use: SDK `include/natives.h:3149` wrapper
`SET_ENTITY_MAX_HEALTH(Entity, int32_t)`, hash
`0x8fbb27c41710f120`; host native-index `registered: true`,
same hash/signature; dev_ng `commands_entity.sch:219`, same
hash. The call is guarded on `g_civ.maxHealth > 0`:
`ParseSnapshot` validates only the model, so a zero word 3
(zero-padded / legacy record) can reach a restore, and setting
a max of 0 would be worse than leaving the model's default.

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary). **802,816 B,
SHA256 `56aa7de014f93bc487c815eb544c3eb7b8ad7d66f10b7ff69843407e844c16d0`,
ModuleId `1dd615a25dffca4cd8e5db3e398986cedc36f119`.**
(This build also carries the G-F3 DoorLock sole-authority fix
at MRPD — see PHASE1-STATIONS.md's 2026-10-20 amendment and
docs/AUDIT-FLAW-REGISTER.md.)

Retest: a civilian snapshot with non-default max health (if
stageable) — off-duty / recovery restore returns health
against the captured max, not the model default.

---

## 13. Small correctness pack: loadoutAgency lifecycle + selector path (b) extras (2026-10-20, AUDIT-G F-G7 + F-G6 / register G-F7, G-F6)

**G-F7 — `loadoutAgency` lifecycle.** The locker's Inventory
pick carries its owning agency in `g_core.loadoutAgency`, and
`DutyLoadoutAgency()` prefers it whenever ≥ 0 — but no
duty-off path cleared it, so after a locker shift with another
agency's inventory, a later duty-on that skipped the locker
(SET_DUTY / menu at a duty point) silently resolved the stale
agency's loadout list. It is now cleared (`= -1`, beside the
`presetModel`/`presetIdx` clears, same shape) at every
duty-off / snapshot-consuming restore exit:
`FinishRestore` (off-duty + boot recovery),
`FinishDutyOffFallback` (the no-snapshot duty-off), and
`LockerFinishRestore` (the locker abort restore).
`ApplyPendingAgency`'s clear on an agency re-pick stands.

Persistence disposition: **not landed — no spare word.** The
LXP1 duty record (`DutyStore`, `SavedSettings<8>`, schema 2)
owns all 8 words (onDuty / agency / station / evTotal /
agencyExplicit / selAgency / loadoutIdx / snapshotState), so
`loadoutAgency` cannot ride next to `loadoutIdx` without a
layout change, which the item forbade. `DutyStore::Load`'s
bounds check for the persisted `loadoutIdx` therefore stays
the standing-agency check (the sanctioned fallback); with the
clear leg landed, a persisted index belongs to the standing
agency's own shift in the normal flow.

**G-F6 — selector path (b) extras.** `SceneSelectContinue`'s
path (b) (his tracked vehicle already is the chosen model)
applied spec/colour/wash only, dropping the extras dialled in
the scene; paths (a) (extras ride on the claimed preview) and
(e) (the `wantClaim` completion replays
`SceneApplyPendingExtras`) were correct. Path (b) now calls
`SceneApplyPendingExtras` on the relocated tracked vehicle at
(e)'s exact point in the sequence: after the move to the bay,
before spec / colour / wash / deliver. No other path changes.

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary); strings census
compulink 0 / compulite 0 / computelink 8. **806,912 B,
SHA256 `101c669d3c4ab665cb0b679b40c2a7eb04be0026802a9926cb6ed1a6cf938766`,
ModuleId `24fbdb273a71ddf536740a50c902d1a345cd76b2`.**
(This build also carries the H-02 civ-invalidate and H-09
boot-marker fixes — see STORAGE-LAYOUT.md's 2026-10-20 note
and docs/AUDIT-FLAW-REGISTER.md.)

Retest: locker shift with another agency's Inventory pick →
off duty → duty-on at a point WITHOUT the locker → the
loadout resolved is the standing agency's, not the stale
one; selector: tracked car already the chosen model + extras
dialled → Select & Continue delivers WITH the extras.

> **§14 PARKED 2026-10-21 (StarkillerVv's order)** — the EUP locker (§§14–14.2) is out of the shipped build; the original locker is the only locker. Parked code: `src/parked/eup_parked.h`; catalog: `src/parked/eup_tables_parked.h`; LXP14 left on disk unread. Exception: §14.1's civilian face pairing (FaceStore LXP15) is shared snapshot infrastructure and stays shipped. See FEATURES.md's parked note.

## 14. EUP outfit pages — catalog bake + pages 25/26/27 (2026-10-20, EUP Locker Stage 1)

StarkillerVv's order (2026-10-20, "Build now"; governing spec
docs/EUP-LOCKER-PREP.md, Stage 1 of its build order): the
locker gains the full LSPDFR/EUP outfit catalog on **new
pages only** — page 0 and every existing page are untouched
(the LockerMenuRow / LockerMenuRowCount bodies are
byte-identical to the previous build; every shared dispatch
switch gained additive cases only).

**Catalog bake** (`tools/gen_eup_tables.py` →
`src/eup_tables.h`, same generated-table treatment as the
penal code). Sources: LSPDFR defaults (`outfits.xml` +
`cop_presets_outfits.xml` from the 0.4.9 decomp data) and
EUP Law & Order 8.3's 18 `outfits_*_eup.xml` custom files,
read from the LML package zip via zipfile (never extracted).
File table (20, in order): LSPDFR Default, LSPDFR Presets,
then LSPD, LSSD, BCSO, SAHP, SASP, SASPA, FIB, DOA, IAA,
NOOSE, NYSP, LSPP, DPPD, RHPD, LSIA, Medics, Fire, Army.
Census: defaults **65 outfits / 144 variations**; L&O
**134 outfits / 616 variations** (the generator asserts
134 exactly); totals **199 outfits / 760 variations /
6,947 resolved components / 401 resolved props**; **129**
multi-value texture specs ("a-b" ranges and comma lists)
contribute their low end. Every variation is fully resolved
at bake time: `<Base>` chains fold in within the same
outfit (base rows overridden per component id / prop
anchor), gender = own `<Gender>`, else the base's, else the
ScriptName prefix, else male. One source typo is handled
explicitly: the three LSPP "Officer III+1" variations name
a Base `m_ofc_31` that does not exist in their outfit; they
resolve through the outfit's gender root (`m_base`) —
identical output, since the missing link's only override
is the decal slot the child overrides itself (3 base
fallbacks counted, unresolved bases 0, asserted).
**Serve & Rescue contributes 0 entries**: its .oiv was
scanned (3 XML files — assembly/content/setup) and carries
no outfit definitions, RPFs only; L&O's own Medics / Fire
files already carry the service sets. The generator fails
loudly if S&R outfit XML ever appears.

**Pages** (family 4 with the locker; `kMenuPageCount`
25 → 28). Page 25 **Outfit Files**: row 0 is **Locker
Mode** (value Standard / EUP Freemode — A flips and
persists; intent only in Stage 1), rows 1..20 are the
files with their outfit counts. Page 26 **Outfits**: the
selected file's outfits with variation counts. Page 27
**Variations**: the selected outfit's variations with
Male/Female values; A applies and stays on the page.
Membership: 25 holds on `DutyFlowContextHolds()`; 26 also
needs a selected file; 27 also needs a selected outfit —
and all three close when the duty-flow context lapses,
page 0's rule. Navigation state (`g_eup`) is session-only.
Because the panel caps at 18 display rows and these pages
run to 21 / 55 rows, DrawMenu windows pages 25..27 only
(`EupDrawFirst` — the slice that keeps the selection
visible); every other page draws from row 0 exactly as
before.

**Apply discipline** (`EupApplyVariation`): an item dresses
the locker-scene player ped only when the ped's live
counts cover it — drawable < `GET_NUMBER_OF_PED_DRAWABLE_
VARIATIONS`, texture < `GET_NUMBER_OF_PED_TEXTURE_
VARIATIONS` (props via the prop pair) — then
`SET_PED_COMPONENT_VARIATION` / `SET_PED_PROP_INDEX`;
a prop drawable of -1 clears the anchor and counts as
applied. Anything else is skipped and counted, never
forced: content whose DLC is not installed reads as
unavailable, exactly the prep's missing-content rule.
All seven natives verified three-way before use (dev_ng
`commands_ped.sch` hashes == SDK `natives.h` hashes ==
host native-index registered:true). On apply: the pick
(file / outfit / variation / gender) persists in the new
**CharStore** and the mode is set to EUP Freemode; the
feed posts `Outfit: <Outfit> - <Variation>` plus
` (<n> items unavailable)` when anything skipped, and
stations.txt gains one `eup apply file=<i> outfit=<i>
var=<i> applied=<a> skipped=<s>` line (catalog indices).
Applying touches neither `g_charLook` nor any page-0
state.

**CharStore** (new journaled store, LXP14): tag
`0x4C585045`, files `char-a.bin` / `char-b.bin`,
`SavedSettings<48>`, schema 1. Layout v1: w0 mode
(0 Standard, 1 EUP freemode), w1 pickFile, w2 pickOutfit,
w3 pickVariation (-1 = none), w4 pickGender; w5..47
reserved zero for Stage 2 skin data. Load validates every
index against the catalog counts and clamps out-of-range
picks to none; every change saves.

**Stage-1 scope**: navigation, the mode row, live apply in
the locker scene, persistence of mode + pick. NOT in this
stage: the freemode duty application (Stage 2 — duty still
dresses via the agency model loadouts and page 0 exactly as
before), the snapshot head-blend/overlay extension, and
the character customization page (Stage 3).

Self-test: the topology pin moves to `kMenuPageCount ==
28` with family-4 terms for 25/26/27; two new Check2 lines
print as `PHASE4 eup catalog files=20 outfits=199
variations=760` and `PHASE4 eup charstore tag=LXP14
words=48`; the stores line now reads tags=14 (LXP1–LXP14).
Headline passed=8 failed=0 unchanged.

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary); strings census
compulink 0 / compulite 0 / computelink 8.
**958,464 B, SHA256
`b4811f1073e0747dd77ba8ae14eb7de26be46c90d5ca16c6350ff51a715ac296`,
ModuleId `2d0a168d8cb371fcc383aee54947b96541726b6a`.**

Retest: at a duty point, open the locker → RB to **Outfit
Files** → pick a file → outfit → variation → A applies
(watch the feed and the stations.txt `eup apply` line; on
the story-model ped most EUP items will read unavailable —
that IS the skip discipline working; the LSPDFR Default
outfits apply the most). The Locker Mode row flips and
persists across a reboot; the pick is remembered (reopen →
mode still EUP Freemode). Page 0's locker is completely
unchanged.

### 14.1 EUP Stage 2 — freemode apply path + snapshot face extension (2026-10-20)

StarkillerVv's order (2026-10-20, "Build now"; governing spec
docs/EUP-LOCKER-PREP.md steps 4+5): the persisted EUP pick now
drives a real shift, and the civilian snapshot carries the
freemode face.

**Precedence (BeginDutyOn).** The duty model resolves exactly
as before — loadout `peds[0]`, then `presetModel` — and then,
only when CharStore mode == EUP Freemode (1) AND a valid
variation pick stands, the freemode model outranks both:
`pickGender == 1 ? 0x9C9EFFD8 (mp_f) : 0x705E61F2 (mp_m)`.
The EUP pages are the newer explicit pick; page 0 stays the
fallback when mode == Standard, and with mode == 0 the added
branch is inert (the original two resolution lines are
verbatim, the override sits after them). REQUEST_MODEL /
dutyStage / deadline are unchanged.

**Apply order (FinishDutyOn).** An EUP shift (the same
mode+pick test, evaluated against CharStore at dress time)
skips `SET_PED_DEFAULT_COMPONENT_VARIATION` and
`ApplyCharLook` entirely; instead: `ApplySkin(ped)` →
`EupApplyVariation(ped, pickVariation)` (the Stage-1 apply,
same count-verified missing-content discipline) → hair tint
(`skinCustomized && hairTint >= 0` → `SET_PED_HAIR_TINT`,
tint2 defaulting to 0 when unset) — applied AFTER the outfit
variation, per spec. One stations.txt line per EUP shift:
`eup duty model=<hex> applied=<a> skipped=<s> skin=<0/1>`.
Inventory weapons, health/armour, relationship group,
wanted, the feed line and LastDutyCapture run exactly as
today for every shift. Note: the officer's agency identity
and loadout inventory still come from the standing agency +
loadoutIdx — only the MODEL and its dress change. A non-EUP
shift takes the original dress branch byte-for-byte (the two
original calls, in order, inside the else).

**CharStore skin section.** The Stage-1 reserved words are
now the frozen skin layout (version stays 1, 48 words):
w5 skinGender, w6 skinCustomized, w7..w12 blend heads/tex,
w13..w15 blend mixes (float bit-cast), w16 eyeColour,
w17..w29 overlay[13] packed (value+1 byte, opacity×100
byte; 0 opacity = unset → apply 1.0), w30..w42
overlayTint[13] packed (ramp/tint/tint2 bytes; all-zero =
no tint call), w43/w44 hairTint/hairTint2 (-1 unset),
w45 hairDrawable (-1 unset), w46 hairTexture, w47 spare
zero. `ApplySkin` is a no-op unless skinCustomized: head
blend with isParent=false, present overlays (+ tint when
its word is present), eye colour when set, hair component
2 count-verified like a variation item. Legacy: Stage-1
saves zero-filled w5..47 → skinCustomized=0 → skin unset,
no-op — pre-Stage-2 behaviour unchanged.

**Civilian face capture/restore.** CivSnapshot gains
`faceToken` at word 121 (first spare word; record stays
128 words, CivStore schema stays 1; pre-EUP records parse
with token 0 = no face). The new **FaceStore (LXP15**,
tag `0x4C585046`, `face-a.bin`/`face-b.bin`,
SavedSettings<48>, schema 1) records: w0 token, w1 present,
w2..w7 blend heads/tex, w8..w10 mixes (float bits), w11
isParent, w12 eyeColour, w13..w25 the raw overlay values,
w26..47 spare. `CaptureFace` runs at EVERY civilian-capture
site that saves the snapshot — BeginDutyOn's non-locker
branch and LockerOpen (the held locker snapshot carries
its face too; BeginDutyOn's held branch re-captures
nothing) — deriving a nonzero token
(`GET_GAME_TIMER ^ model ^ 0xFACE`) and stamping it into
BOTH records in the same flow, before CivStore serializes.
Present only when the civilian model is a freemode hash
AND `GET_PED_HEAD_BLEND_DATA` succeeds; otherwise a
present=0 record with the token still paired (atomic
pair). A present face whose save fails refuses exactly
like a snapshot save failure at that site; a present=0
failure is log-only. Both snapshot-consuming restores
(FinishRestore, LockerFinishRestore) apply the face after
comps/props — token match + present + freemode restored
model → blend (captured isParent), overlays at opacity
1.0 for values >= 0, eye colour — and both invalidate the
FaceStore alongside CivStore (same retry-once H-02
discipline, same `g_civInvalidateFailures` counter).
Stations lines: `civ face restored token=<hex>
overlays=<n>` / `civ face skipped reason=<token|absent|
model>`. Boot recovery rides FinishRestore, so an
interrupted shift restores the face with the civilian.

**Known limitation (recorded, not worked around).**
Overlay opacity/tint and hair tint have NO getters in
dev_ng/SDK on this build (`GET_PED_HAIR_TINT`
0xa17f1e4c38feda3f is registered:false in the host
native-index; no overlay opacity/tint getter exists), so
the civilian capture takes blend + overlay VALUES + eye
colour exactly: overlays restore at opacity 1.0, tints
restore at 0 (no tint calls on the civilian path).

**Native verification.** All eight head/hair natives
verified three-way before use (dev_ng commands_ped.sch
hashes == SDK natives.h hashes == host native-index
registered:true): SET_PED_HEAD_BLEND_DATA
0x58aec6e61e9195c4, GET_PED_HEAD_BLEND_DATA
0xce44afeba40e631e, SET_PED_HEAD_OVERLAY 0xeea4716bed50e70e,
GET_PED_HEAD_OVERLAY 0x524d86f94d41f595,
SET_PED_HEAD_OVERLAY_TINT 0x091c6c826ff1f4bf,
SET_HEAD_BLEND_EYE_COLOR 0xad6af909b76be761,
GET_HEAD_BLEND_EYE_COLOR 0x60aee53eba7fb84e,
SET_PED_HAIR_TINT 0x549d1c729f88a5f3. Blend struct is
dev_ng's scrPedHeadBlendData (commands_ped.sch:14),
40 B with padding — static-asserted in source.

Self-test: new Check2 lines `PHASE1 facestore tag=LXP15
words=48` (tag conjunct added to StoreTagsSelfTest; the
stores line now reads tags=15 LXP1–LXP15) and `PHASE4 eup
charskin roundtrip`; the snapshot roundtrip now also
asserts faceToken at word 121. Headline passed=8 failed=0
unchanged.

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary); strings census
compulink 0 / compulite 0 / computelink 8.
**966,656 B, SHA256
`897184151e93387c91c7c543184417f4dde15093c65385202ffca8fcd6b1c2c1`,
ModuleId `d6f35c6aa4eb1f7694f46eb7b564c9e074f80316`.**

### 14.2 EUP Stage 3 — the Character page (freemode customization, 2026-10-20)

StarkillerVv's order (2026-10-20, "Build now"; governing spec
docs/EUP-LOCKER-PREP.md step 6): the locker gains the
freemode customization page the prep promised, on a NEW
page only — page 0 and every existing page are untouched
(function-body diff vs the Stage-2 source: LockerMenuRow /
RowCount / RowDesc / AdjustRow, LockerOpen, LockerConfirm,
LockerAbort, LockerFinishRestore, LockerSceneTick,
BeginDutyOn and FinishDutyOn are all byte-identical).

**The page.** Page **28 "Character"**, family 4
(`kMenuPageCount` 28 → 29). Membership
(`MenuPageInMenu(28)`): `DutyFlowContextHolds()` AND
CharStore mode == 1 AND a valid pick (`IsEupDutyShift()` —
mode + pick, exactly) — with no pick the page is simply not
in the RB cycle. MenuTick closes it when its context
lapses (the duty-flow point or the mode/pick context), the
25..27 additive pattern extended. All 13 rows are sliders
(`MenuRowIsSlider(28) = true` for every row, so every row
draws chevrons); Left/Right adjust, A advances like Right.

**Rows** (13, `CharMenuRowCount()`):

| # | Row | Field | Range / values |
|---|-----|-------|----------------|
| 0 | Gender | pick + skin gender | Male / Female (rule below) |
| 1 | Shape Parent 1 | blend[0] | 0..45, wraps |
| 2 | Shape Parent 2 | blend[1] | 0..45, wraps |
| 3 | Skin Parent 1 | blend[3] | 0..45, wraps |
| 4 | Skin Parent 2 | blend[4] | 0..45, wraps |
| 5 | Shape Mix | blendMix[0] | 0..100, shown % |
| 6 | Skin Mix | blendMix[1] | 0..100, shown % |
| 7 | Hair Style | hairDrawable | Default (-1) .. liveCount-1 |
| 8 | Hair Colour | hairTint = hairTint2 | Default (-1) .. 63 |
| 9 | Facial Hair | overlay slot 1 | None .. overlay count-1, opacity 100 |
| 10 | Eyebrows | overlay slot 2 | None .. overlay count-1, opacity 100 |
| 11 | Eyebrow Colour | overlayTint[2] | Default (word zero) .. 63, ramp 1, tint = tint2 |
| 12 | Eye Colour | eyeColour | 0..31 (fixed clamp, see natives) |

The third parents (blend[2] / blend[5]) and the third mix
(blendMix[2]) stay 0 always. **Skin-tone mapping note:**
the prep doc's "Skin tone" row is rows 3/4/6 — Skin
Parent 1, Skin Parent 2 and Skin Mix; the blend data has
no separate tone field. Hair Style's liveCount is the
preview ped's `GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped,
2)`, re-read at adjust time (a stored style past a shrunken
count clamps before the step; the texture resets to 0 on a
style change, and Default restores the variation-only hair
the dress captured before the skin's hair went on).
Facial Hair's tint follows Hair Colour (rampType 1, tint =
tint2 = hairTint when a hair colour is set; with none set
there is no tint word and no tint call). Eyebrow Colour is
stored regardless of whether brows are set (it only takes
effect with them). Two live-preview stand-ins are recorded
honestly: returning Hair Colour / Eyebrow Colour to
Default writes tint 0 on the standing ped (the persisted
state is exact — unset = no tint call, which a fresh duty
dress reproduces), and Facial Hair / Eyebrows back to None
blanks the standing overlay at opacity 0 (no proven
removal sentinel exists on this build; the persisted
absent state is exact on a fresh ped).

**Gender rule.** Flipping Gender switches the pick to the
SAME outfit's same-name variation of the other gender
(catalog search over the picked outfit's variations: same
name, other gender). On success pickVariation / pickGender
/ skinGender update together, persist in the one CharStore
save, and the preview re-dresses on the other freemode
model. When no paired variation exists the flip is
REFUSED — feed `No <Male/Female> variation for this
outfit`, nothing changes (no persist, no customization
mark, no re-dress).

**Editing model.** A working copy (`CharEdit()` — lazy
first-use construction into zero-init storage, because a
file-scope `FreemodeSkin` instance's user constructor
would emit the loader-forbidden DT_INIT_ARRAY) initializes
when the char preview activates: from the stored skin if
customized, else defaults (gender = pickGender, blend
parents 0, shape/skin mixes 0.5, everything else unset).
The copy's gender is the pick's gender always — the
Gender row is the only gender writer. EVERY adjust:
mutate copy → customized = 1 → persist the whole
CharStore → apply the changed field live through the
shared per-field appliers. Those appliers are Stage 3's
one refactor of Stage-2 code: `ApplySkin` now runs
`SkinApplyBlend / SkinApplyOverlay / SkinApplyEye /
SkinApplyHairComp` via `ApplySkinData`, and the page's
live applies call the same functions — the preview cannot
drift from the duty dress. A visit with no adjust
persists nothing.

**The live preview.** `CharSceneTick` runs right after
`LockerSceneTick` in Run and the two are mutually
exclusive by page (`LockerSceneTick` stages/dresses only
on its own previewDirty / stageModel state, which page-28
input never sets; its page-0 body is byte-identical and
unmodified). The tick stages like the locker's: wait for
locker staging to settle → request the freemode model for
the pick gender → on load, SET_PLAYER_MODEL, re-fetch,
dress once (default variation → picked variation, its
hair captured as Hair Style's Default → the copy's skin
ONLY when live for this visit: already customized, or any
adjust since — before the first adjust of an uncustomized
visit the game-default face stands → hair tint), stamp
model/gender/variation so nothing re-dresses per tick,
5 s deadline in the locker's timeout shape. An already-
freemode ped dresses in place.

**Exit / restore verification (checked against the code,
not assumed).** Leaving 28 by RB while the menu stays
open: the tick hands the ped back through the locker's
own machinery — `shownModel` is pointed at the ped's
actual (freemode) model and `previewDirty` is armed, so
`LockerPreviewSync` stages LockerWantModel and
LockerSceneTick dresses it (or re-dresses in place through
its same-model branch when the locker want IS that
freemode model) — and the char state fully clears, so a
later page-0 Confirm meets no char residue (BeginDutyOn /
FinishDutyOn are Stage-2 final, untouched). Closing the
menu from 28 needs NO char-side restore on any path, and
each path was traced: B-close and LB+Up close (MenuTick's
two `g_menu.open = false` exits) and the walk-away lapse
(MenuTick's page-28 lapse rule, added this stage) all
land in LockerSceneTick's `!g_menu.open` branch →
LockerAbort → restoreStage → LockerFinishRestore, whose
`SET_PLAYER_MODEL(g_civ.model)` swaps the whole ped
regardless of the preview model it wears — the civilian
returns exactly from the held snapshot (comps/props, the
paired face, health/armour, unfreeze, store invalidate).
The lost-ped path drops the locker scene without touching
the snapshot and the char tick follows `g_locker.active`
down and clears. One scope line: the model swap is gated
on the locker scene being up (off duty); an on-duty visit
to the page (the membership formula is StarkillerVv's,
unchanged) swaps nothing — the rows still edit and
persist the copy, and a standing EUP duty ped already IS
the freemode officer.

**Natives.** The Stage-2 verified set plus
GET_PED_HEAD_OVERLAY_NUM (0x3d91d10f4eb20d19) verified
three-way (dev_ng commands_ped.sch == SDK natives.h ==
host native-index registered:true). GET_NUM_EYE_COLORS
(0xdedf8e927d94a1cf) FAILED verification — dev_ng/SDK
agree, but the host index marks it registered:false — so
it is never called (its only source occurrence is this
note's comment in the page header) and Eye Colour clamps
to the fixed 0..31.

Self-test: the topology pin moves to `kMenuPageCount ==
29` with a family-4 term for 28 in the menu Check1; a new
Check2 line prints `PHASE4 character rows=13`.
Headline passed=8 failed=0 unchanged.

Build gates: fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0 (source + binary); strings census
compulink 0 / compulite 0 / computelink 8.
**983,040 B, SHA256
`06b06a799cd39058f29fc6a9f92bb085196c269631cfed705cc19c30dcabb13c`,
ModuleId `32d1ff3646f1b997c944247f76f58e5d42d1237c`.**

Retest: with an EUP pick armed (Locker Mode = EUP
Freemode, a variation applied), RB to **Character** — the
ped becomes the freemode officer in the picked outfit.
Every slider changes the live ped: parents/mixes reshape
the face, Hair Style/Colour, Facial Hair, Eyebrows +
Eyebrow Colour, Eye Colour. Flip Gender on an outfit with
paired variations → model + variation swap together; on
an unpaired outfit → the refusal feed, nothing changes.
Leave via B → the civilian is restored exactly. Confirm a
shift → the duty officer wears the customized face (check
the stations.txt `eup duty` line reads `skin=1`). Reboot →
the customization persists.
