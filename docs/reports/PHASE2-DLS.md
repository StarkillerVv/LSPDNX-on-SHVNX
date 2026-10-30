# PHASE2-DLS — DLS lighting backend; ELS removed

**Build:** `build/lspdnx.nro` — **110,592 B**, SHA256
`a085d6cecfcdbe4bf0320a18771b82a89e6229edb71e5ca9e6de414a23e13a55`,
ModuleId `ddc560ee03515c58c4bfbbbde53ab83a4348f134` (build.sh post-checks
PASS). Previous build was 135,168 B — the NRO shrank: the ELS extras
engine was bigger than the DLS engine that replaced it.

Per StarkillerVv's 2026-10-17 16:56 call ("No more ELS — stock cars and
DLS only"), DLS (Dynamic Lighting System, Cyan) is now the plugin's
**only** lighting system.

## What was removed (ELS)

- **VCF store and parser**: `ParseVcfText`, the VCF data model
  (`Vcf`/`VcfExtra`/`VcfGroup`/`VcfCorona`), the embedded `POLICE.xml`,
  per-model SD lookups (`vcf-<model>.xml`), and the 1B generic fallback.
  The settings-folder VCF files (`lspdnx-vcf-*.xml`, incl. the Houston
  pack imports) are no longer read by anything.
- **Extras engine**: the whole pattern library (44 group patterns +
  corona families), `ElsStepGroup`/`ElsApplyExtras`/`ElsRunCoronas`/
  `ElsDrawEnv` (takedown/scene spotlights included), `SET_VEHICLE_EXTRA`
  stepping, and the ELS global lighting table (the "Better ELS
  Reflections" multipliers).
- **ELS menu page**: SECL / WRNL / Cruise tri-state rows and the
  Takedowns / Scene Lights toggles are gone; the page is now the **DLS
  page** (below). Menu title and page name updated ("LSPDNX - DLS").
- Garage spawn/store paths no longer shut down an ELS instance; they
  shut down the DLS instance on the same condition.
- The Phase-2 self-test's VCF checks were replaced with DLS checks
  (below). Unused VCF-era XML helpers (`XmlText`, `XmlAttrInt`,
  `XmlAttrFloat`, …) were trimmed; the find-based XML reader itself is
  shared and stays.

**Untouched:** duty/stations/snapshot, DoorLock, station blips, MRPD
wanted zone, garages (behavior), menu input model (selective capture,
Page row, LB/RB page cycling), the API natives, persona store.

## DLS config — schema supported

Parser (`ParseDlsText`) accepts the DLS v2 subset the engine drives:

- `<Model vehicles="police">` — the comma list is honored: a file whose
  list doesn't name the model being resolved is rejected for that model.
- `<Modes>` → `<Mode name="Stage 1|2|3">` with optional
  `apply_default_siren_settings="true"`.
- `<Sequences><Item id="…" sequence="…"/></Sequences>` — ids are siren
  ids 1–20, the special ids `leftHeadLight`, `rightHeadLight`,
  `leftTailLight`, `rightTailLight`, `leftIndicator`, `rightIndicator`,
  or **comma lists** mixing them (`"leftHeadLight,rightHeadLight,1,6"`);
  every id in a list shares the item's sequence (DLS semantics).
  Sequences are 32-step 0/1 strings; bit k = step k.
- **Parsed but dormant (v1)**: TA Left / Diverge / Right / Warn, alley
  LA / RA, door-kill modes, indicator and brake modes, "Stage 3 Yelp",
  `<Audio>` (flagged `hasAudio` — PC RPH audio has no SHVNX equivalent),
  `<ControlGroups>` (the Stages/TA/Alley groupings; v1 drives the three
  Stage modes directly), `<Yield>`, `<Triggers>`, `<Requirements>`.
  Non-stage modes are counted (`dormantModes`) — the real template
  yields exactly **12**. PC DLS config files drop in unmodified.

**File convention** (mirrors the old VCF store): SD override at
`switch/gtav-scripthook/settings/lspdnx-dls-<model>.xml` (plugin-side
`dls-<model>.xml`); otherwise the embedded default; otherwise no
lighting control for that model. There is no other precedence left to
specify — DLS is the only backend. Note the XML carries light **ids**,
never colors (on PC the colors live in carcols too), so an SD config
inherits the fleet table's colors for its model; an SD config for a
model with no fleet table (e.g. a DLC car) gets a documented
alternating red/blue fallback palette.

## Per-model light tables (from the port's own carcols)

Source: `update.rpf` → `switch/data/carcols.nmt` (the port's compiled
carcols) decoded via CodeWalker's PSO→XML conversion, plus each model's
`sirenSettings` id from the decoded `switch/data/carvariations.nmt`.
Every stock siren setting defines exactly **20 lights**; the table
below is the full embedded fleet (colors are stored per light in
carcols order in `src/main.cpp`, `kDlsFleet`).

| model | setting | setting name | provenance |
|---|---|---|---|
| police | 13 | police dual lightbar | carvariations (extracted) |
| police2 | 1 | police/sheriff | carvariations (extracted) |
| police3 | 2 | police3 | carvariations (extracted) |
| police4 | 1 | police/sheriff | carvariations (extracted) |
| sheriff | 13 | police dual lightbar | researched (not in port carvariations) |
| sheriff2 | 1 | police/sheriff | carvariations (extracted) |
| pranger | 1 | police/sheriff | researched |
| fbi | 12 | fbi | setting name + PC data |
| fbi2 | 12 | fbi | setting name + PC data |
| ambulance | 4 | ambulance | researched |
| firetruk | 7 | firetruck | carvariations (extracted) |
| policet | 5 | police van | carvariations (extracted) |
| policeb | 6 | policebike | carvariations (extracted) |
| policeold1 | 5 | police van | carvariations (extracted) |
| policeold2 | 8 | police old | carvariations (extracted) |
| riot | 1 | police/sheriff | researched |

**Positions are not in carcols** — verified in the decoded file: a
siren setting carries colors/corona/sequencer data only; the game
resolves each light from the vehicle model's **siren bones**. The
engine does the same: at attach it resolves bone indices for
`siren1`..`siren20` (with a `siren_1`.. underscore fallback per light)
via `GET_ENTITY_BONE_INDEX_BY_NAME`, and draws at
`GET_WORLD_POSITION_OF_ENTITY_BONE`. A light whose bone doesn't exist
on the model is skipped — which is exactly how filler slots behave
(e.g. policet's white ids 9–20: the van only models 8 lights).

**Flagged:** `police5`, `policeb2`, `pbus` are in the name table (from
LSPDFR data) but have **no embedded DLS config** — police5 is a gen9
model absent from this port's carvariations entirely. They get no
lighting control unless an SD config is dropped in.

## Embedded choreography

- **police = the DLS template verbatim** (`TEMPLATE/default.xml` ships
  for the Stanier): Stage 1 = rear deck ids 11–14 alternating; Stage 2
  adds lightbar ids 2/5/9/10 (the template's own Red/Blue Top/Bottom —
  cross-checked against setting 13's real colors: 2 red, 5 blue,
  9 red, 10 blue ✓); Stage 3 = `apply_default_siren_settings` + the
  template's head/tail wig-wags.
- **Other models**: a color-group choreography over each model's REAL
  colors — red lights vs blue lights alternate on the template's
  rhythms. Stage 1 lights only the layout's second half (rear-biased,
  like the template's deck lights); if a model has no colored lights
  there (policet), stage 1 uses the full set. Stage 2 lights every
  colored light on the double-blink pair; white/amber lights ride the
  red phase. A model with no blue lights (ambulance, all-red) splits
  its reds by parity so the alternation survives. Stage 3 mirrors the
  template everywhere: native siren handover + wig-wags.

## Engine

- **Clock: 30 ms per step** (32 steps = a 960 ms loop), one global
  phase — DLS sequences are absolute loops, so all items share the
  step counter `(now / 30) % 32`.
- **Rendering path reused**: `GRAPHICS::DRAW_LIGHT_WITH_RANGE` — the
  retired ELS engine's aux-light call — at the tuned extra-light
  levels from the ELS blowout fix (range 2.45 m, intensity 1.8 per
  light). No new rendering path was invented.
- **Special ids**: headlights/tails are pair-driven (no per-side
  native exists), each pair following its two items' OR via
  `SET_VEHICLE_LIGHTS` / `SET_VEHICLE_TAIL_LIGHTS` — the same
  composition the ELS corona code used. Indicators are per-side via
  `SET_VEHICLE_INDICATOR_LIGHTS`. All imposed states are restored on
  stage-off, detach, and garage store/delete.
- **Stage 3 = native handover**: when the active Stage 3 mode has
  `apply_default_siren_settings`, the stock siren system
  (`SET_VEHICLE_SIREN`, while the player is seated) joins — full stock
  pattern + siren audio, exactly as real DLS. Stages 1–2 stay silent:
  the sequences replace the stock light show.
- **Controls**: D-pad Left cycles Off → 1 → 2 → 3 → Off (DLS.ini's
  `CYCLE_STAGES` binding — the same control the ELS stage control
  used), driver only, menu closed; announces "DLS: Stage N". One
  instance, bound to the last DLS vehicle entered (a lit vehicle keeps
  running where it was left).
- **Bone natives probed** like everything else (`nativeIsAvailable`):
  if they're missing, sequences silently don't draw and the rest of
  the subsystem (stage control, siren handover, specials) still works.

## DLS menu page

Three rows: **Stage** (Off/1/2/3; Left/Right sets the attached
vehicle's stage directly), **Config** (SD file / built-in / none),
**Vehicle** (model name). Footer mirrors the old ELS footer:
`DLS: <model> stage <n> (config: SD file|built-in)`, or
`DLS: no equipped vehicle - vehicles without a DLS config are not
lighting-controlled`.

Config cycling (2026-10-18, extended 2026-10-22): the Config row
cycles Embedded → SD slot 1 → **Extra 1..10** → **Livelights
1..10** → back to Embedded,
over the slots whose files exist. Extra files are universal
(force-bound to the current car): `lspdnx-dls-extra.xml` (Extra 1),
`lspdnx-dls-extra-2.xml` … `lspdnx-dls-extra-10.xml`. Livelights
files are per model (force-bound to the model in the name, like
the Extras): the stem is the Livelights editor's export name —
on the card they are `lspdnx-Livelights-<model>.xml` (Livelights
1), `lspdnx-Livelights-<model>-2.xml` …
`lspdnx-Livelights-<model>-10.xml`, because the settings API
prefixes the calling plugin's id: the editor's own exports land
as `Livelights-<model>*.xml` under its id, so the copies this
plugin reads are those exports renamed with the `lspdnx-`
prefix. The pick is
persisted per model in the LXP3 store (selection codes 1..22;
the store's per-entry word held the wider range unchanged).

## Verification (host-side, pre-hardware)

The shipped parser/builder code was compiled on the host against the
**real** `TEMPLATE/default.xml`: parses as `police` with S1 = 4 items,
S2 = 8 items (first items id 2 → `0x55555555`, id 5 → `0xAAAAAAAA`),
S3 = 4 special items (kinds head-L/head-R/tail-L/tail-R, seq
`0x33333333`) + `applyDefaultSiren`, **dormant = 12**, Audio detected;
the same file is **rejected for `sheriff`** (vehicles scoping). All 16
embedded fleet configs build with 20 lights and populated stages. The
in-plugin self-test (`lspdnx-selftest.txt`, "phase 2") checks the same
properties on-device: embedded police table, template-exact stage-2
head, stage-3 handover flag, parser behavior on a PC-style sample
(comma ids, special id, dormant TA, Audio), sheriff resolution,
garages = 9.

## Hardware test script

1. Boot, go on duty at Mission Row, take the **stock Stanier** (police)
   from the garage. Wait for night (or test in a tunnel/parking
   garage — the lights are environmental glow, best seen in the dark).
2. **D-pad Left → Stage 1**: only the rear deck lights sequence
   (red/blue alternating), **silent** — no siren, no stock lightbar
   pattern. Step out: the car keeps sequencing where it was left.
3. **D-pad Left → Stage 2**: lightbar top/bottom join (ids 2/5/9/10 +
   deck), still silent.
4. **D-pad Left → Stage 3**: the **stock Stanier pattern + siren audio**
   join (native handover), and the head/tail lights wig-wag.
5. **D-pad Left → Off**: everything stops clean — no stuck headlights,
   tails, indicators, or siren.
6. Menu → DLS page: Stage row reads the current stage, Config reads
   "built-in", Vehicle reads "police"; Left/Right on the Stage row
   changes the stage. Footer matches.
7. Repeat stages 1–3 in a **sheriff2** (Granger) and a **police3**:
   sequences follow each car's own colors/layout; stage 3 hands over
   on both.
8. Get in a civilian car: D-pad Left does nothing; DLS page footer
   shows the no-config note.
9. Send back `lspdnx-selftest.txt` (expect `PHASE2 PASS` + the three
   `PHASE2 dls … OK` lines).

**One unverified link:** the siren bone names (`siren1..siren20`, with
`siren_1..` fallback) are the standard GTA V vehicle-rig names but are
not yet proven on this port. If stages 1–2 show **no sequenced glow at
all** while stage 3 (native) works, the bone names are the suspect —
say so and the position source gets reworked (offset-table fallback).
