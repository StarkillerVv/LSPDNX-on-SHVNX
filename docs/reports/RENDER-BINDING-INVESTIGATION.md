# RENDER-BINDING INVESTIGATION — how a vehicle resolves its siren-setting block

Read-only. Source of truth: the extracted build-2699 game source at
`~/workspace/gtav-source/GTAV Source/src/dev_ng/`, the port's own data files
(`~/workspace/siren-lamp-map/work/carcols.nmt` / `carvariations.nmt`, extracted
from the stock `update.rpf`, SHA-256 in `~/workspace/siren-lamp-map/SIREN-LAMP-MAP.md` §1),
and the mod's own hardware-verified records (`DLS-MEMORY.md` §5j/§5k, the
`9937c53c` probe session, the `6bb6726b` slot hunt). No code was changed.

**Headline verdict: in the game source, the binding is id → index → one
compact array, and on the port's own data the index equals the id for every
setting — so the block the mod writes for setting 12 IS the block the source
renderer reads for fbi/fbi2. The source model predicts the FIB cars must
render our writes. Hardware says they do not. The falsified premise is
therefore not the data and not our addressing: it is the port binary's
binding/render path, which already provably diverges from this source tree in
this very struct. The split render has no path in the source at all — it is
itself evidence of that divergence. §6 names the runtime reads that settle
which seam diverges.**

---

## Q1 — Runtime storage of carcols siren settings

**Verdict: a compact array indexed by POSITION (carcols declaration order).
The setting's `id` maps to a slot through a static id→index table built once
at load. It is not sparse-by-id and not a linked list.**

- `CVehicleModelInfoVarGlobal::m_Sirens` is `rage::atArray<sirenSettings>` —
  `game/modelinfo/VehicleModelInfoColors.h:313`; the file schema agrees:
  `<array name="m_Sirens" type="atArray">` — `game/modelinfo/VehicleModelInfoColors.psc:799-801`.
- The id→index map is a static 256-entry byte table:
  `static u8 m_SirensIdMap[256]` — `VehicleModelInfoColors.h:330`;
  `GetSirenIndexById(id)` returns `m_SirensIdMap[id]`, or
  `INVALID_SIREN_SETTINGS_ID (0xFF)` on a miss — `VehicleModelInfoColors.h:270-274`.
- The map is initialised to `0xFF` (`VehicleModelInfoColors.cpp:446-449`) and
  built by `UpdateSirenIds(0, m_Sirens.GetCount())` from
  `CVehicleModelInfoVarGlobal::OnPostLoad` (`VehicleModelInfoColors.cpp:503-513`):
  for each entry in declaration order, `m_SirensIdMap[m_Sirens[i].id] = i`
  (`VehicleModelInfoColors.cpp:580-607`). An entry whose id field is `0xFF`
  is assigned the first free id (`GenerateSirenId`, `VehicleModelInfoColors.cpp:484-501`).
  A duplicate id does **not** overwrite the existing map slot — the newcomer
  is reassigned a fresh id (`VehicleModelInfoColors.cpp:596-601`). DLC
  carcols appends extend the same array at the end and run the same map build
  for the appended range (`CVehicleModelInfo::AppendVehicleColors`,
  `game/modelinfo/VehicleModelInfo.cpp:923-946`) — so no DLC can remap a base
  setting's index.
- The runtime struct is `sirenSettings` (`game/modelinfo/VehicleModelInfoSirens.h:109`):
  header (id, name, falloff/cone/intensity fields, `sequencerBpm`, the four
  head/tail `sequencerData` — `VehicleModelInfoSirens.psc:54-57`) plus
  `sirens`, an `atFixedArray` of **20** `sirenLight` records
  (`VehicleModelInfoSirens.psc:66`). Each `sirenLight`
  (`VehicleModelInfoSirens.h:75-107`) is: `rotation`, `flashiness`, `corona`,
  `color`, `intensity`, `lightGroup`, `scaleFactor`, and the bool flags
  `scale/rotate/flash/light/spotLight/castShadows`.
- Port geometry (hardware-verified, `DLS-MEMORY.md` §5j/§5k): on the Switch
  build the record is `0x48` bytes with the colour at `+0x38` (matching the
  tree's computed layout), the block header is `0x48` bytes, and the block
  pitch is exactly `0x5E8 = 0x48 + 20×0x48`. One divergence from this tree is
  already proven: the port's block carries two extra words before the
  head/tail sequencer words (`+0x38/+0x3C` on the port vs `+0x30/+0x34`
  computed from the tree header, §5j) — the port build's struct is not
  byte-identical to this tree. Remember this in Q5.

## Q2 — How a vehicle gets its setting, and the render path

**Verdict: carvariations names the setting by ID; at load the id is converted
once to an array INDEX, and the model info stores the index. The renderer
subscripts the compact array with that index and reads ONE block for every
lamp of the vehicle.**

1. **The file stores the id, not the index.** `CVehicleVariationData`'s
   parser schema serialises exactly one siren field:
   `<u8 name="m_sirenSettings" init="0xFF"/>`
   (`game/modelinfo/VehicleModelInfoVariation.psc`). The C++ class holds both
   an id (`m_sirenSettings`) and an index (`m_sirenSettingsIndex`) —
   `VehicleModelInfoVariation.h:453-456` — but only the id is in the file.
2. **Load-time conversion.** `CVehicleVariationData::OnPostLoad`
   (`VehicleModelInfoVariation.cpp:2422-2433`): if the stored id is `0xFF`,
   the id is derived from the index; otherwise
   `m_sirenSettingsIndex = GetSirenIndexById(m_sirenSettings)`.
   `GetSirenSettings()` on the variation data returns the **index**
   (`VehicleModelInfoVariation.h:414-415`).
3. **Model info stores the index.** When variations are applied,
   `CVehicleModelInfo::m_sirenSettings = varData.GetSirenSettings()`
   (`VehicleModelInfo.cpp:1352-1353`, called from the variation load loop at
   `VehicleModelInfo.cpp:904`). Despite its name,
   `CVehicleModelInfo::GetSirenSettingsId()` also returns this index
   (`VehicleModelInfo.h:1164`), and `HasSirenSettings()` is `m_sirenSettings > 0`
   (`VehicleModelInfo.h:1162`).
4. **Per-vehicle state is state only.** At vehicle init,
   `m_nVehicleFlags.bHasSiren = pModelInfo->HasSirenSettings()` and a
   `sirenInstanceData` is allocated (`game/Vehicles/Vehicle.cpp:3731-3737`
   and `:4148-4152`; `UsesSiren()` is that flag, `game/Vehicles/vehicle.h:635`).
   `m_sirenData` (`vehicle.h:3010`) holds beat/flash timers — it never holds
   a copy of the settings.
5. **The lookup.** `CVehicleModelInfo::GetSirenSettings()`
   (`VehicleModelInfo.cpp:7376-7389`):
   `if (m_sirenSettings > 0) return &ms_VehicleColours->m_Sirens[m_sirenSettings]; return NULL;`
   — the stored index used directly as the array subscript.
6. **The render path.** `CVehicle::DrawLights` calls
   `DoSirenLightsEffect(...)` only when `UsesSiren() && siren on`, then
   fetches the same block again for the head/tail words
   (`Vehicle.cpp:19577-19585`). Inside `DoSirenLightsEffect`:
   - `const sirenSettings *settings = pModelInfo->GetSirenSettings();`
     (`Vehicle.cpp:18531`) — one pointer for the whole vehicle;
   - the beat is derived from that block's `sequencerBpm` (`:18538-18544`);
   - head/tail sequencers come from the same block
     (`settings->leftHeadLight/rightHeadLight/leftTailLight/rightTailLight`,
     `:18552-18581`);
   - the lamp loop runs over hierarchy bones `VEH_SIREN_1..VEH_SIREN_MAX`,
     `idx` 0..19 in lockstep; a lamp renders only if its bone exists on the
     model (`pModelInfo->GetBoneIndex(boneId) > -1`) and is not
     damage-disabled, and it reads `settings->sirens[idx]` — colour,
     flashiness, corona, all from the one block (`:18582-18589` and the loop
     body through `:18867`);
   - a lamp's on/off state is driven by its **flashiness sequencer**
     (`:18662-18709`), which drives both the corona intensity (`:18713`) and,
     for `scale` lamps, the lens bone matrix (`:18724-18750`); the pooled
     dynamic light is gated on the same flash/rotate state (`:18753`).
   These are the only two consumers of `GetSirenSettings()`/`sirens[]` in
   game code (`Vehicle.cpp:18531`, `:19584`).

## Q3 — Fallback on a lookup miss

**Verdict: there is no fallback setting. Index 0 means "no sirens", and a
missed id produces an out-of-range index that a release build indexes
blindly. Nothing ever substitutes setting 1 (or any other entry).**

- Index `0` → `GetSirenSettings()` returns `NULL` (`VehicleModelInfo.cpp:7378-7388`),
  `HasSirenSettings()` is false, `bHasSiren` is false, no `m_sirenData` is
  allocated, and `DoSirenLightsEffect` is never called. That is why carcols
  entry 0 exists as a dummy (on the port it is literally named `0_unused`,
  Q5). "No siren entry" and "setting 0" are the same state: no siren lamps
  at all — not another setting's lamps.
- Id not present in carcols → `m_SirensIdMap[id] == 0xFF` → the variation's
  index becomes `0xFF` (`VehicleModelInfoColors.h:270-274`,
  `VehicleModelInfoVariation.cpp:2430`). The model info then holds `255`,
  `HasSirenSettings()` is true, and `GetSirenSettings()` returns
  `&m_Sirens[255]` — past the end of a 14-entry array. The only guard is a
  `!__FINAL` repair block that resets a bad index to 0
  (`VehicleModelInfo.cpp:1393-1398`); a final build compiles it out. In
  source terms a miss is undefined behaviour, not a default.
- A vehicle whose carvariations entry leaves the byte at `0xFF` takes the
  other `OnPostLoad` branch (id derived from index, `VehicleModelInfoVariation.cpp:2424-2428`);
  with both at their file defaults the index stays `0xFF` and lands in the
  same blind-index case. Shipping data always sets the byte.

## Q4 — The split (visor + rear deck from one setting, grille from another)

**Verdict: no path in the source produces a split. Every candidate mechanism
is killed below. A split render is impossible under the source model — and,
as shown in Q5, under any single-block model — so the observed split is
positive evidence that the port's render path diverges from this tree.**

Killed one by one:

1. **Two siren sub-systems (main vs "extra"/bumper lamps).** There is exactly
   one siren render function. The head/tail sequencer drive and the lamp
   loop are in the same function, fed by the same `settings` pointer
   (`Vehicle.cpp:18531`, `:18552-18589`). The only other fetch
   (`Vehicle.cpp:19584`) reads the same block for the same vehicle's
   head/tail words. No second settings source exists anywhere in game code.
2. **A per-lamp source/select flag.** `sirenLight`'s full member list
   (`VehicleModelInfoSirens.h:75-107`) contains no source, fallback, or
   block-select field. `lightGroup` is the only grouping field, and it only
   pools dynamic lights: lamps feed `lights[curSiren.lightGroup].Add(pos,
   color, intensity)` with their **own** block's colour, and each group is
   emitted as one averaged point light (`Vehicle.cpp:18862`, `:18871-18878`).
   It cannot change a corona's colour, a lens state, or which block a lamp
   reads.
3. **Lamps beyond an index bound falling back.** The loop bound is the bone
   enum, not the settings array. A lamp whose bone is absent is skipped
   entirely (`Vehicle.cpp:18585-18589`) — it renders nothing, not a fallback
   record. A lamp whose bone exists always reads `sirens[idx]` of the one
   block. Damage state (`GetSirenState`) can only suppress a lamp.
4. **Visor/deck driven by the vehicle's own light data.** The visor and
   rear-deck lamps on fbi/fbi2 **are** siren bones (`siren1..siren18` present
   in the models' skeletons — `~/workspace/siren-lamp-map/bone_positions.json`:
   fbi2 visor = ids 1,2,5,6,7,8,17,18; rear top set = 11,12,13,14; grille =
   9,10). Siren bones are drawn only by `DoSirenLightsEffect`. The vehicle
   light-settings system (`vehicleLightSettings`, the `m_Lights` array)
   drives head/tail/fog lamp assemblies and never touches a siren bone; the
   tail lamps staying red in the hunt video is that separate system behaving
   normally and is not part of the split.
5. **A per-model cached block pointer resolved elsewhere.** The model info
   stores only the index byte (Q2.3); the block pointer is recomputed from
   the singleton array on every `GetSirenSettings()` call. There is no
   second siren array in the source for a cache to point at: one
   `CVehicleModelInfoVarGlobal` singleton is loaded
   (`VehicleModelInfo.cpp:545-548`), and DLC appends extend its one array
   (Q1).

What the hunt actually showed, restated against the source: the hunt wrote
flash-sequencer `0xFFFFFFFF` + the slot colour into every lamp record of
every populated block (`src/dls_mem.cpp:1562-1569`). Under the source model
the FIB must then render **whichever single block it reads** as one solid
colour (its flash state is the written sequencer, Q2.6). It rendered visor +
rear deck steady **white** (slot 1's colour — the only white in the palette),
grille flashing the stock red/blue pattern, and no lamp in slot 12's yellow.
No single block — painted, authored, or stock — produces that partition, and
the partition is not contiguous in lamp index (grille ids 9,10 sit between
visor ids ≤8 and rear ids ≥11), which also kills any record-offset/straddle
explanation on our side: a shifted read of uniformly painted blocks yields
two solid colours split at one contiguous index boundary, never
painted-stock-painted.

## Q5 — Reconciliation with our scan

**Verdict: the block at origin + 12×pitch is `m_Sirens[12]`, the genuine
"fbi" entry, and it is the block the source renderer reads for fbi/fbi2. Our
scan's sparse-by-id picture and the game's compact-by-position picture
coincide on the port's data, because the port's carcols declares its siren
settings densely in ascending id order. The FIB failure therefore does not
live in the addressing at all.**

Evidence, in order:

1. **The port's carcols declares 14 siren settings, positions 0-13.** The
   decoded fleet settings are ids {1,2,4,5,6,7,8,12,13}
   (`~/workspace/siren-lamp-map/siren_settings.json`), and the setting-name
   strings in `carcols.nmt` appear in save order — which for a parser-saved
   array is declaration order — as a single run:
   `0_unused` (file offset 0x4649), `police/sheriff` (0x4652), `police3`
   (0x4661), `fbiold` (0x4669), `ambulance` (0x4670), `police van` (0x467a),
   `policebike` (0x4685), `firetruck` (0x4690), `police old` (0x469a),
   `orange_globes` (0x46a5), `orange_lightbar` (0x46b3), `foglights`
   (0x46c3), `fbi` (0x46cd), `police dual lightbar` (0x46d1).
   The nine fleet names land exactly on their decoded ids, and the five
   non-fleet names fill precisely the remaining positions — including
   `0_unused` at position 0, the dummy the source's index-0-means-none rule
   requires (Q3). Position == id for all 14 entries.
2. **Therefore `GetSirenIndexById(12) == 12`.** `UpdateSirenIds` maps each id
   to its declaration position (Q1); with position == id throughout, the map
   is the identity on this data set. The port's carvariations assigns fbi and
   fbi2 the id 12, and sheriff2/pranger the id 1
   (`~/workspace/siren-lamp-map/vehicle_to_setting.csv`, decoded from
   `carvariations.nmt`).
3. **Therefore the mod's grid is the array.** Block at `origin + id×0x5E8`
   is `m_Sirens[id]` — same object the renderer subscripts. This is exactly
   what the mod's own verification already proved from the other side:
   `DmCheckBlock` matches header id word + all 20 carcols colours at every
   fleet pitch (`src/dls_mem.cpp` ~:1160), id 3's pitch is present between 2
   and 4 (`DLS-MEMORY.md` §5k), and the `9937c53c` probe showed setting 12's
   block taking and keeping authored writes (`rev=0` on every recheck).
   There is no "past the populated entries" region in play: the array has
   14 entries, not 9 — the fleet's nine are a subset, and pitches 3, 9, 10,
   11 hold `fbiold`, `orange_globes`, `orange_lightbar`, `foglights`.
4. **So why doesn't the FIB render it?** Under the source model it must.
   The hardware facts falsify the model at exactly one place: the step from
   "model info index" to "rendered block" **in the port binary**. That step
   is code, and this tree is already proven not to be the port's code for
   this subsystem (the +8-byte header divergence, Q1). The candidate seams,
   in the order the observations in §6 discriminate them:
   - **(a) The port's model info for fbi/fbi2 holds an index ≠ 12** — its
     `OnPostLoad`/map build or its carvariations handling differs from the
     tree, so the renderer subscripts a different (stock) entry. Fits the
     plain authored-write failure. Does not by itself fit the split.
   - **(b) The port renderer reads a different array instance than the one
     the PSO loader filled and the mod scans** (a second `m_Sirens` — e.g. a
     duplicated var-global from a second carcols load in the port's data
     set). Fits the authored-write failure (writes land in the loader's
     copy, persist, verify — and are never read). A split still needs the
     two copies to differ per-lamp-group, which a plain duplicate does not
     give; (b) alone does not fit the split either.
   - **(c) The port's `DoSirenLightsEffect` itself differs** (the port team
     touched this function — it is the same build that changed the struct).
     Only (c) can produce a per-lamp-group split from one block pointer,
     e.g. if the port resolves some bones' records through a different base.
     The split is the fingerprint of (c)-class divergence; the plain failure
     is consistent with any of (a)/(b)/(c).

## The plain-language model

A car's siren look lives in one shared table with one row per setting. The
row a car uses is chosen once, when the game loads: the car's entry in
carvariations names a setting **id**; the game translates the id to the
row's **position** in the table and remembers the position on the car's
model info. Every frame, the renderer takes that position, pulls the row,
and paints every siren lamp on the car from that row — same row for the
visor, the grille, and the rear deck; there is no other place a lamp's
colour or pattern can come from, and no backup row if the position is
wrong: position 0 means "this car has no sirens", full stop.

On this port the table's rows happen to be laid out so that each row's
position equals its id (row 0 is a dummy called `0_unused`, row 1 is
`police/sheriff`, row 12 is `fbi`). That coincidence is why our engine's
"id × pitch" addressing is correct — the block we write for the FIB cars is
the genuine `fbi` row, the same row the sheriff cars' working case parallels
at row 1. By the source, toggling a stage on an FIB car must repaint it from
that row, exactly as it does on a sheriff car. It doesn't, and during the
slot hunt the car even showed two different rows' worth of behaviour at
once — something the source says one car cannot do. So the thing that
differs is not the table, not the data, and not our writes: it is the port
build's own binding/render code between the model info and the lamp loop,
which we already know is not identical to this source tree. The source has
taken the hunt as far as it can; the next step is reading the port's actual
values at runtime (§6).

## §6 — Runtime observations that settle it (not built; for the next probe)

1. **The FIB model info's stored index.** Read `m_sirenSettings` on an
   fbi/fbi2 model info at runtime (the mod already located the model-info
   siren field — veh+0x20 / veh+0x828, `DLS-MEMORY.md` §5k gate 2) and
   compare `&m_Sirens[index]` with the mod's block-12 address.
   Index ≠ 12 → seam (a) convicted, and the true render block is
   `origin + index×pitch`. Index == 12 with a matching address → the
   divergence is inside the port's render function (seam (c)).
2. **The map itself.** One read of the static `m_SirensIdMap[12]` at runtime
   separates a map-build divergence from an OnPostLoad divergence.
3. **The hunt's own paint log, captured.** In the `6bb6726b` session the
   per-slot paint lines scrolled out of the 24-line probe ring before
   upload. Whether slot 12 was painted or skipped (its snapshot gate refuses
   a non-stock block, `src/dls_mem.cpp:1416-1422`) is still unknown; if slot
   12 was skipped because an earlier apply in that boot had already dirtied
   it, part of the hunt evidence needs re-reading. A re-run with the lines
   preserved settles it.
4. **A second run census with content comparison.** If a second sirens run
   exists in memory (the §5k note of two setting-1 blocks differing in the
   `+0x10` name-hash word), diff its block 12 against the mod's: if the
   second run's block 12 is stock while ours carries writes, seam (b) is
   convicted and the renderer follows the second run.

## Smallest fix shape (described only, conditional on §6)

- If §6.1 shows a resolved index `k ≠ 12` for the FIB models: the seam is
  ours after all, and the fix is one lookup — the engine should key the
  block it writes by the vehicle's **resolved index read from its model
  info** (the field §5k already located) instead of assuming index == the
  carvariations id, keeping the id purely for config selection. Every other
  part of the engine (scan, verify, compose) is unchanged, because on this
  data the two keyings agree everywhere except where the port's binding
  diverges.
- If §6.4 convicts a second array: the fix is to anchor the scan on the run
  the renderer reads — discriminated by painting one run and watching which
  one the sheriff cars follow (today they follow ours, so a second-array
  fix would also have to explain the shared setting-1 behaviour before it
  is safe to build).
- If §6.1 shows index 12 at the right address (seam (c)): there is no
  addressing fix on our side; the hunt moves into the port's render code
  (game_nx decompile of `DoSirenLightsEffect`), not the table.
