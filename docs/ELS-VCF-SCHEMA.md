# ELS V1.05 — VCF schema note (Phase 2 groundwork)

Research note, 2026-10-17. Sources — the actual upload, extracted from
`~/workspace/user/files/ELS_V1.05_14_4r06.rar` (RAR v2.0, extracted via
libarchive to /tmp):

- `INSTALLATION FILES/Grand Theft Auto V/ELS.ini` — global config
- `INSTALLATION FILES/Grand Theft Auto V/ELS/pack_default/POLICE.xml` — the
  one production VCF shipped
- `INSTALLATION FILES/Grand Theft Auto V/ELS/pack_default/@ UNUSED/SAMPLE VCF.xml`
  — the sample/template VCF (body identical to POLICE.xml)
- `INSTALLATION FILES/Grand Theft Auto V/ELS/@ INFO.txt`,
  `ELS/pack_default/@ INFO.txt`, `ELS/pack_default/@ UNUSED/@ INFO.txt`
- `DOCUMENTATION/USER GUIDE (ELS-V).pdf` — 1,576 lines as text; stage
  semantics, pattern system, feature behaviour quoted from there
- `DOCUMENTATION/ELS EXTRA PART MAP.pdf` — graphical chart; only group↔extra
  mappings were legible as text (used as corroboration only)
- Binaries shipped but not schema-relevant: `ELS.asi`, `AdvancedHookV.dll`

Headline finding for the engine design: **a VCF does not contain flash
sequences.** Per light group it stores *integer pattern IDs* (presets per
stage, forced patterns per trigger, a scan pool). The actual timed
extra-on/off sequences behind each ID are compiled into ELS.asi, keyed by
group + lighting format. Our engine therefore needs its own pattern tables
(reconstructed or approximated); the VCF layer only selects them.

---

## 1. The VCF format as shipped

Root: `<vcfroot Description="..." Author="...">`. Both shipped files carry
`Description="Sample VCF" Author="Luxart"` — POLICE.xml is the sample
content under a production filename (see §5 for why the filename is what
matters).

### 1.1 INTERFACE

| Element | Values seen | Meaning |
|---|---|---|
| `LstgActivationType` | `manual` | how Toggle_LSTG cycles stages: `manual` / `invert` / `auto` / `euro` (guide p.12) |
| `DefaultSirenMode` | `standby` | siren behaviour at stage 3 |
| `InfoPanelHeaderColor` | `grey` | ELS info panel cosmetics |
| `InfoPanelButtonLightColor` | `orange` | ELS info panel cosmetics |

Info-panel colours are PC-UI concerns; the parser can read-and-ignore them.

### 1.2 EOVERRIDE — per-extra control + environmental light anchors

One `<ExtraNN IsElsControlled="true" .../>` element per vehicle extra,
NN = 01–12. Extras present but not ELS-controlled keep random game
behaviour; `IsElsControlled="true"` hands the extra to the lighting engine.

For extras 01–09 the shipped files also carry the env-light (corona spill)
descriptor as attributes:

| Attribute | Example | Meaning |
|---|---|---|
| `AllowEnvLight` | `true` | this extra emits environmental light when lit |
| `Color` | `red` / `blue` / `amber` | env-light colour name |
| `OffsetX` / `OffsetY` / `OffsetZ` | `-0.70` / `-0.20` / `0.50` | env-light anchor offset from vehicle origin (m) |

Mapping in the shipped config: extras 1,2 = red (left lightbar), 3,4 =
blue (right lightbar), 5 = red, 6 = blue (rear deck), 7,8,9 = amber
(traffic-advisor row). Extras 10–12 carry only `IsElsControlled` — they
belong to no pattern group (see §3); on suitably modelled vehicles they
serve model features (steady burn / takedowns / scene / arrowboard are
dummy-positioned parts, not fixed extra numbers in the VCF).

Note: the USER GUIDE prose (p.21) describes a separate `ENV_LIGHTS`
section with fields ordered [toggle, color, offsetX, offsetY, offsetZ].
**The V1.05 files as shipped have no such section** — the same data lives
in EOVERRIDE attributes. Trust the files, not the guide prose.

### 1.3 MISC

| Element / attribute | Shipped value | Meaning |
|---|---|---|
| `VehicleIsSlicktop` | `false` | adjusts PRML env-light spread/intensity for slicktop models |
| `ArrowboardType` | `off` | `off` / `BONNET` / `BOOT` / `BOOT2` / `BOOTS` (guide p.22–23): which vehicle component is the raisable arrow board |
| `UseSteadyBurnLights` | `false` | enables steady-burn (SBRN) lights |
| `DfltSirenLtsActivateAtLstg` | `3` | stage at which the vehicle's stock (non-ELS) siren lights activate, for hybrid models |
| `Takedowns AllowUse` / `Mirrored` | `true` / `true` | takedowns (forward flood) permitted; env light duplicated mirrored |
| `SceneLights AllowUse` / `IlluminateSidesOnly` | `true` / `true` | scene lights permitted; sides-only projected light vs all-around sphere |

### 1.4 CRUISE

```xml
<CRUISE>
    <DisableAtLstg3>true</DisableAtLstg3>
    <UseExtras Extra1="true" Extra2="false" Extra3="false" Extra4="true" />
</CRUISE>
```

Cruise = the selected PRML extras held ON steady (no flashing) at reduced
env-light intensity. `DisableAtLstg3` kills cruise automatically when
stage 3 is reached. Cruise is only offered for LED-type PRML formats
(guide p.15).

### 1.5 ACORONAS — auxiliary coronas (wig-wags)

Five groups mirroring the stock light housings, each with a default
pattern ID and independent left/right colours:

```xml
<ACORONAS>
    <Headlights    DfltPattern="1" ColorL="white" ColorR="white" />
    <TailLights    DfltPattern="0" ColorL="red"   ColorR="red" />
    <IndicatorsF   DfltPattern="0" ColorL="white" ColorR="white" />
    <IndicatorsB   DfltPattern="0" ColorL="red"   ColorR="red" />
    <ReverseLights DfltPattern="0" ColorL="white" ColorR="white" />
</ACORONAS>
```

Pattern ID space is the built-in corona table (guide p.13–14): **0 = off,
1–10 halogen, 11–20 strobe, 21–30 LED** (30 patterns). Corona groups are
independent of each other and of PRML/SECL/WRNL (patterns do not sync
across groups). Colours are fixed at load (cannot change in game).
Activation is stage-tied, not toggled: strobe/LED-pattern coronas go live
at LSTG 2, halogen-pattern coronas at LSTG 3 (see §4).

### 1.6 SOUNDS

Every entry is `AllowUse` + an `AudioString` naming a stock game sound —
the strings are plain game audio names, directly reusable:

- `MainHorn InterruptsSiren="true" AudioString="SIRENS_AIRHORN"`
- `ManTone1/2` — `VEHICLES_HORNS_SIREN_1`, `VEHICLES_HORNS_SIREN_2`
- `SrnTone1..4` — `VEHICLES_HORNS_SIREN_1`, `VEHICLES_HORNS_SIREN_2`,
  `VEHICLES_HORNS_POLICE_WARNING`, `VEHICLES_HORNS_AMBULANCE_WARNING`
- `AuxSiren` — `VEHICLES_HORNS_SIREN_1`
- `PanicMde` — `VEHICLES_HORNS_POLICE_WARNING`

### 1.7 The three light-group sections: WRNL / PRML / SECL

Identical inner structure; the section element carries the group's
configuration attributes:

```xml
<WRNL LightingFormat="leds" >
<PRML LightingFormat="leds" ExtrasActiveAtLstg2="1and4" >
<SECL LightingFormat="leds" DisableAtLstg3="false" >
```

| Attribute | On | Meaning |
|---|---|---|
| `LightingFormat` | all three | pattern family for the group. Guide p.11: WRNL — `leds`, `strb`, `chp`; PRML — `leds`, `strb`, `rota`, `dro1`, `dro2`, `dro3`, `chp`; SECL — `leds`, `strb`, `traf`, `arrw`, `marq` (+ `drct` in prose), `chp`. Formats select the pattern table and alter env-light character. DRO1–3 make extra 1 (or 1+2) static for stock rotator emissives. |
| `ExtrasActiveAtLstg2` | PRML | which two of the four primaries run in stage-2 "LO" mode, e.g. `1and4` (extras 1 and 4) |
| `DisableAtLstg3` | SECL | if `true`, secondary lights switch off at stage 3 |

Inside each group section, three sub-blocks:

```xml
<PresetPatterns>
    <Lstg2 Enabled="false" Pattern="0" />   <!-- WRNL: only Lstg3;
                                                  PRML: Lstg2+Lstg3;
                                                  SECL: Lstg1+Lstg2+Lstg3 -->
</PresetPatterns>
<ForcedPatterns>
    <MainHorn Enabled="false" Pattern="0" />
    <SrnTone1 ... /> <SrnTone2 ... /> <SrnTone3 ... /> <SrnTone4 ... />
    <PanicMde ... /> <OutOfVeh ... />
</ForcedPatterns>
<ScanPatternCustomPool Enabled="false" Sequential="true">
    <Pattern>0</Pattern>   <!-- up to 100 entries, duplicates allowed -->
</ScanPatternCustomPool>
```

- **PresetPatterns** — the default pattern ID for the group at each stage
  where the group is normally active. Re-applied every time the group is
  switched on; the user may change pattern in game, but the preset
  returns on the next activation.
- **ForcedPatterns** — pattern ID imposed while a trigger is active
  (main horn, one of the four siren tones, panic mode, driver out of
  vehicle). While a forced pattern is active the group's pattern cannot
  be changed in game. This is the mechanism that synchronises light
  behaviour with siren tones.
- **ScanPatternCustomPool** — if enabled, the group's "scan" mode cycles
  only these pattern IDs (sequentially if `Sequential="true"`, else
  randomly) instead of the full table. Default scan behaviour (pool
  disabled): cycle all patterns randomly every ~5–10 s (guide p.13).

Pattern ID `0` is a valid ID (the first table entry), not "none" —
`Enabled="false"` is what disables a preset/forced entry.

---

## 2. ELS.ini — global defaults that shape the engine

From `ELS.ini` as shipped:

**[ ADMIN ]**
- `VcfContainerFolder = pack_default` — exactly one VCF container folder
  is active at a time; all VCFs inside it load at game start.

**[ LIGHTING ]** — the timing core:
- `LightFlashDelayMainLts = 38` — **ms per pattern step for the main
  lights (PRML/SECL/WRNL)**.
- `LightFlashDelayCoronas = 40` — **ms per pattern step for aux coronas**.
- Env-light multipliers, all `1.0` as shipped, four classes ×
  (Size, Range, Intensity): `EnvLtMultExtraLts_*` (extra lights),
  `EnvLtMultTakedwns_*`, `EnvLtMultCrnaHalo_*` (corona halos),
  `EnvLtMultCrnaOthr_*` (other coronas).
- `LodCoronaInitDistance = 10.0` — distance under which coronas
  initialise.

**[ GENERAL ]**
- `MaxActiveVehs = 40` — max simultaneous ELS vehicles.
- `ElsMaxRangePl = 800` / `ElsMaxRangeAi = 500` — activation ranges (m).
- `ElsActiveOnAi = true`, `ElsTrafCtrlOn = true` (traffic control =
  nearby traffic reacting to ELS vehicles).

**[ AUDIO ]** — button click toggles between tone changes.

**[ CONTROL ]** — PC keyboard key codes (DIK numbers): Toggle_LSTG=74,
Toggle_SECL=75, Toggle_WRNL=76, Toggle_CRSL=219, Toggle_TKDL=221,
Toggle_BLKT=220, Toggle_SIRN=71, ChgPat_PRML=85, ChgPat_SECL=73,
ChgPat_WRNL=79, siren tones on 49–54, etc. Informational only for us —
our inputs are gamepad controls — but it enumerates the full user-facing
function set the UI must cover: stage, SECL, WRNL, cruise, takedowns,
blackout, siren, per-group pattern change, airhorn, manual tones, tones
1–4, scan, panic, info panel, keys lock.

---

## 3. Group ↔ extra map (what a "pattern" actually drives)

From the guide p.11 and the EXTRA PART MAP chart:

| Group | Extras | Notes |
|---|---|---|
| PRML | 1, 2, 3, 4 | primary lightbar |
| WRNL | 5, 6 | warning lights (rear deck / secondary bar) |
| SECL | 7, 8, 9 | secondary; LEDS/STRB formats mainly use 7+9, extra 8 follows 7 or 9 per pattern |
| (none) | 10, 11, 12 | ELS-controllable via EOVERRIDE but in no pattern group; model-defined features |

A pattern is a timed sequence of on/off states across its group's extras,
stepped on the 38 ms main clock (40 ms for coronas). Stage-2 LO mode runs
only the two PRML extras named by `ExtrasActiveAtLstg2` and halves PRML
env light.

## 4. Stage semantics (stock ELS, guide p.12)

| Stage | Live |
|---|---|
| **LSTG 0** | All ELS lighting off. |
| **LSTG 1** | SECL on (+ steady burn if the VCF/model supports it). |
| **LSTG 2** | SECL on; PRML in **LO** (two extras per `ExtrasActiveAtLstg2`, env glow halved); aux coronas whose pattern is a strobe or LED pattern on. |
| **LSTG 3** | SECL (unless `DisableAtLstg3`), PRML full, WRNL on; **all** aux coronas on (halogen patterns join here); siren may be used. Cruise auto-off if `DisableAtLstg3`. |

Rules that cut across stages:

- SECL and WRNL can also be toggled manually independent of stage
  (Toggle_SECL / Toggle_WRNL keys); the stage table is the *default*
  composition.
- **Steady burn (SBRN)**: on from LSTG 1 upward whenever
  `UseSteadyBurnLights` is set and the model supports it; never flashes;
  not independently toggleable.
- **Cruise**: steady-on PRML subset at low env intensity, independent of
  stage until LSTG 3 disables it (per VCF flag). LED formats only.
- **Takedowns / scene lights**: independent toggles, not stage-bound.
  Takedowns = forward flood (mirrored env light per VCF); scene =
  side (or all-around) illumination.
- **Arrowboard**: raised/lowered on command (Alt+Toggle_SECL on PC);
  SECL TRAF/ARRW formats are the directional patterns used with it.
- **Blackout**: kills all non-emergency vehicle lights; unavailable
  while any emergency lighting is active; auto-off when emergency
  lighting starts.
- **Siren**: tones/horn interplay is stage-3 only (airhorn and manual
  tones work at any stage). Dropping out of LSTG 3 kills the siren.
  `DfltSirenLtsActivateAtLstg` separately decides when the *stock* siren
  lights of a hybrid model join.
- **Forced patterns** (§1.7) can override any group's pattern at any
  stage the group is active, driven by horn/tones/panic/out-of-vehicle.

## 5. Inventory — what the upload actually carries

The V1.05 release package is the *program*, not a vehicle pack:

| File | Size | Role |
|---|---|---|
| `ELS/pack_default/POLICE.xml` | 5,386 B | production VCF for model **`police`** (the LSPD Stanier) |
| `ELS/pack_default/@ UNUSED/SAMPLE VCF.xml` | 5,386 B | template VCF (identical body) |

**Exactly one vehicle model is covered: `police`.** There is no fleet of
VCFs in the upload — community packs supply those separately. Phase 2's
test fleet therefore starts with the stock `police` model, and any other
model (sheriff, police2, fbi, ambulance…) needs a VCF authored from the
sample. POLICE.xml's config is a plain lightbar layout (extras 1–6 bar +
7–9 amber advisor, all groups `leds`, no presets/forced/scan enabled,
cruise on extras 1+4, headlight wig-wag default pattern 1).

## 6. Constraints for our SD storage design

From the `@ INFO.txt` files + ELS.ini, the PC loading contract is:

- **Filename = model name.** "In order to load correctly, a VCF must bear
  the name of a valid game vehicle model, to which its data will then be
  applied." → `POLICE.xml` maps to model `police`. No in-file model
  field exists; the mapping is purely by filename. (Case in the shipped
  file is upper; model names are lower-case hashes in game — a loader
  should match case-insensitively.)
- **One container folder active at a time**, chosen by name in the INI;
  every VCF directly inside it loads at startup; subfolders are ignored
  (the `@ UNUSED` folder is explicitly a storage area whose files are
  skipped).
- **Size**: a full-featured VCF is ~5.4 KiB. Against the SHVNX file API
  (flat names ≤63 chars, ≤64 KiB per file, under
  `switch/gtav-scripthook/settings/<plugin-id>-<file>`) a VCF per model
  fits with an order of magnitude to spare; dozens of models are a
  non-issue for storage. Model names are short ASCII — no naming
  conflict with the flat-namespace rule.
- **What a parser must tolerate**: XML comments between sections,
  attributes in any order, whitespace-heavy formatting, spaced filenames
  on PC (`SAMPLE VCF.xml`) — our own pack should stick to bare model
  names, but the parser shouldn't choke on the sample as shipped.
- **INI surface we need to mirror**: the two flash delays (38/40 ms),
  the env-light multiplier set, and the container choice. Everything
  else in ELS.ini is PC input/UI/audio detail.

## Appendix — POLICE.xml verbatim (the production VCF)

```xml
<?xml version="1.0" encoding="utf-8"?>
<!-- ELS VEHICLE CONFIGURATION FILE -->
<vcfroot Description="Sample VCF" Author="Luxart" >
	<!-- INTERFACE -->
	<INTERFACE>
		<LstgActivationType>manual</LstgActivationType>
		<DefaultSirenMode>standby</DefaultSirenMode>
		<InfoPanelHeaderColor>grey</InfoPanelHeaderColor>
		<InfoPanelButtonLightColor>orange</InfoPanelButtonLightColor>
	</INTERFACE>
	<!-- EXTRAS OVERRIDE AND ENV LIGHTING-->
	<EOVERRIDE>	
		<Extra01 IsElsControlled="true" AllowEnvLight="true" Color="red" OffsetX="-0.70" OffsetY="-0.20" OffsetZ="0.50" />
		<Extra02 IsElsControlled="true" AllowEnvLight="true" Color="red" OffsetX="-0.25" OffsetY="-0.20" OffsetZ="0.50" />
		<Extra03 IsElsControlled="true" AllowEnvLight="true" Color="blue" OffsetX="0.25" OffsetY="-0.20" OffsetZ="0.50" />
		<Extra04 IsElsControlled="true" AllowEnvLight="true" Color="blue" OffsetX="0.70" OffsetY="-0.20" OffsetZ="0.50" />
		<Extra05 IsElsControlled="true" AllowEnvLight="true" Color="red" OffsetX="-0.70" OffsetY="-0.20" OffsetZ="0.50" />
		<Extra06 IsElsControlled="true" AllowEnvLight="true" Color="blue" OffsetX="0.70" OffsetY="-0.20" OffsetZ="0.50" />
		<Extra07 IsElsControlled="true" AllowEnvLight="true" Color="amber" OffsetX="-0.40" OffsetY="-0.80" OffsetZ="0.40" />
		<Extra08 IsElsControlled="true" AllowEnvLight="true" Color="amber" OffsetX="0.00" OffsetY="-0.80" OffsetZ="0.40" />
		<Extra09 IsElsControlled="true" AllowEnvLight="true" Color="amber" OffsetX="0.40" OffsetY="-0.80" OffsetZ="0.40" />
		<Extra10 IsElsControlled="true" />
		<Extra11 IsElsControlled="true" />
		<Extra12 IsElsControlled="true" />
	</EOVERRIDE>
	<!-- MISC -->
	<MISC>
		<VehicleIsSlicktop>false</VehicleIsSlicktop>
		<ArrowboardType>off</ArrowboardType>
		<UseSteadyBurnLights>false</UseSteadyBurnLights>
		<DfltSirenLtsActivateAtLstg>3</DfltSirenLtsActivateAtLstg>
		<Takedowns AllowUse="true" Mirrored="true" />
		<SceneLights AllowUse="true" IlluminateSidesOnly="true" />	
	</MISC>
	<!-- CRUISE -->
	<CRUISE>
		<DisableAtLstg3>true</DisableAtLstg3>
		<UseExtras Extra1="true" Extra2="false" Extra3="false" Extra4="true" />
	</CRUISE>
	<!-- AUX CORONAS -->
	<ACORONAS>
		<Headlights DfltPattern="1" ColorL="white" ColorR="white" />
		<TailLights DfltPattern="0" ColorL="red" ColorR="red" />
		<IndicatorsF DfltPattern="0" ColorL="white" ColorR="white" />
		<IndicatorsB DfltPattern="0" ColorL="red" ColorR="red" />
		<ReverseLights DfltPattern="0" ColorL="white" ColorR="white" />
	</ACORONAS>
	<!-- SOUNDS -->
	<SOUNDS>
		<MainHorn InterruptsSiren="true" AudioString="SIRENS_AIRHORN" />
		<ManTone1 AllowUse="true" AudioString="VEHICLES_HORNS_SIREN_1" />
		<ManTone2 AllowUse="true" AudioString="VEHICLES_HORNS_SIREN_2" />
		<SrnTone1 AllowUse="true" AudioString="VEHICLES_HORNS_SIREN_1" />
		<SrnTone2 AllowUse="true" AudioString="VEHICLES_HORNS_SIREN_2" />
		<SrnTone3 AllowUse="true" AudioString="VEHICLES_HORNS_POLICE_WARNING" />
		<SrnTone4 AllowUse="true" AudioString="VEHICLES_HORNS_AMBULANCE_WARNING" />
		<AuxSiren AllowUse="true" AudioString="VEHICLES_HORNS_SIREN_1" />
		<PanicMde AllowUse="true" AudioString="VEHICLES_HORNS_POLICE_WARNING" />
	</SOUNDS>
	<!-- WRNL -->
	<WRNL LightingFormat="leds" >
		<PresetPatterns>
			<Lstg3 Enabled="false" Pattern="0" />
		</PresetPatterns>
		<ForcedPatterns>
			<MainHorn Enabled="false" Pattern="0" />
			<SrnTone1 Enabled="false" Pattern="0" />
			<SrnTone2 Enabled="false" Pattern="0" />
			<SrnTone3 Enabled="false" Pattern="0" />
			<SrnTone4 Enabled="false" Pattern="0" />
			<PanicMde Enabled="false" Pattern="0" />
			<OutOfVeh Enabled="false" Pattern="0" />
		</ForcedPatterns>
		<ScanPatternCustomPool Enabled="false" Sequential="true" >
			<Pattern>0</Pattern>
			<Pattern>0</Pattern>
			<Pattern>0</Pattern>
		</ScanPatternCustomPool>
	</WRNL>
	<!-- PRML -->
	<PRML LightingFormat="leds" ExtrasActiveAtLstg2="1and4" >
		<PresetPatterns>
			<Lstg2 Enabled="false" Pattern="0" />
			<Lstg3 Enabled="false" Pattern="0" />
		</PresetPatterns>
		<ForcedPatterns>
			<MainHorn Enabled="false" Pattern="0" />
			<SrnTone1 Enabled="false" Pattern="0" />
			<SrnTone2 Enabled="false" Pattern="0" />
			<SrnTone3 Enabled="false" Pattern="0" />
			<SrnTone4 Enabled="false" Pattern="0" />
			<PanicMde Enabled="false" Pattern="0" />
			<OutOfVeh Enabled="false" Pattern="0" />
		</ForcedPatterns>
		<ScanPatternCustomPool Enabled="false" Sequential="true">
			<Pattern>0</Pattern>
			<Pattern>0</Pattern>
			<Pattern>0</Pattern>
		</ScanPatternCustomPool>
	</PRML>
	<!-- SECL -->
	<SECL LightingFormat="leds" DisableAtLstg3="false" >
		<PresetPatterns>
			<Lstg1 Enabled="false" Pattern="0" />
			<Lstg2 Enabled="false" Pattern="0" />
			<Lstg3 Enabled="false" Pattern="0" />
		</PresetPatterns>
		<ForcedPatterns>
			<MainHorn Enabled="false" Pattern="0" />
			<SrnTone1 Enabled="false" Pattern="0" />
			<SrnTone2 Enabled="false" Pattern="0" />
			<SrnTone3 Enabled="false" Pattern="0" />
			<SrnTone4 Enabled="false" Pattern="0" />
			<PanicMde Enabled="false" Pattern="0" />
			<OutOfVeh Enabled="false" Pattern="0" />
		</ForcedPatterns>
		<ScanPatternCustomPool Enabled="false" Sequential="true" >
			<Pattern>0</Pattern>
			<Pattern>0</Pattern>
			<Pattern>0</Pattern>
		</ScanPatternCustomPool>
	</SECL>
</vcfroot>
```

(One transcription guard: Extra08/Extra09 offsets in the extracted text
stream are as printed by the file read; the SAMPLE VCF.xml in `@ UNUSED`
is byte-identical in structure and can be diffed against this appendix if
an exact byte-level copy is ever needed — both files are 5,386 B.)
