# ELS vehicle compatibility — what "ELS-compatible" actually means, and what it means for our fleet

Research note, 2026-10-17. Commissioned by StarkillerVv after the Phase 2
hardware test ("for els to work, i think we need els compatible car pack").
No plugin code was changed for this note. Companion doc:
[ELS-VCF-SCHEMA.md](ELS-VCF-SCHEMA.md) (the VCF format itself).

**Verdict up front:** he is right. ELS does not light up a vehicle by
configuration alone — it flashes *model parts* (extras 1–12) that a
modeler must have built into the vehicle as light components. Every stock
GTA V emergency vehicle — the entire fleet our Phase 2 currently targets —
lights up through a completely different, built-in system (carcols
"sirens"), and its extras, where they exist at all, are accessories, not
lights. ELS's own user guide says so in terms: default game models "are
to be considered incompatible with ELS." Our embedded POLICE.xml is the
ELS *sample template* under a production filename, not a tuned config for
the Rockstar Stanier. Phase 2's fleet support should therefore be
re-based on the hybrid path ELS itself defines (stock siren lights under
ELS stage control), with the extras-pattern engine reserved for models
proven — by test, not assumption — to carry light extras. Details and
evidence below; §5 is the concrete recommendation.

---

## 1. The mechanism

### 1.1 There are two unrelated lighting systems in GTA V

**The built-in system ("default siren lights", community name "Non-ELS").**
Every stock emergency vehicle flashes through configuration objects
called **Sirens** in `carcols.meta`. A siren is a dummy (empty object)
in the model hierarchy; emissive light meshes are parented to it. Each
siren has a 32-bit **sequencer** (a binary pattern) and a BPM; the game
steps the sequencer and **scales the siren dummy up/down**, which makes
the child emissive meshes appear to flash. A vehicle references one
siren setting via `<sirenSettings value="N"/>` in carcols; a setting
bundles up to **20 sirens** (siren1–siren20) in the base game. One
setting = one fixed pattern set per vehicle — the game has exactly one
"show" per stock car, switched as a whole by the vehicle's siren state.
[Dawnstar Docs, "What is Non-ELS?" — docs.dwnstr.com/tutorials/what-is-non-els;
cfx.re tutorial "Fix Broken Lights And Sirens"; GTA5-Mods, SirenSetting
Limit Adjuster page: "The per-vehicle siren limit is raised from 20 to
32" — i.e. 20 is the stock limit.]

**ELS.** ELS ignores that system for its own lights. It toggles
**extras** — optional model components named `extra_1`…`extra_12`
(`extra_ten` for 10) — on timed pattern steps (38 ms main clock):
SET_VEHICLE_EXTRA on/off, nothing more. For that to *look* like a
lightbar, the modeler must have built each extra as a flat emissive
mesh with `lightsemissive` material, positioned as a light module, and
allocated to the ELS groups: PRML = extras 1–4, WRNL = 5–6, SECL = 7–9,
steady-burn = extra_ten, scene = extra_11, takedowns = extra_12.
[ELS User Guide (his upload), "How ELS Works" / "Extra Part
Allocation" / "Model Hierarchy".]

The guide's own framing, verbatim (Operation and Limitations):

> "ELS makes use of the vehicle components available to GTA V vehicle
> models commonly referred to as 'extras'. By toggling these parts on
> pro-ELS models in various sequences, ELS simulates emergency lighting
> patterns. Thus, ELS must be used in conjunction with pro-ELS vehicle
> models. Non-ELS models (or vehicle models not specifically configured
> to make use of ELS features), such as the default game vehicle models,
> are to be considered incompatible with ELS."

And on what extras are on a normal car ("How ELS Works"):

> "Parts named 'extra' are those which will appear randomly on a vehicle
> as it spawns in the game. On default game vehicles, extra parts are
> normally ads (as on busses or taxis), roof scoops, supplemental
> grilles, and other such vehicular accessories."

### 1.2 What our engine does today on a stock car

Our Phase 2 resolution (src/main.cpp, `ElsResolveVcf`) is: SD VCF →
embedded POLICE.xml for model `police` → the same POLICE.xml body as a
"generic fallback" for all 30 other known models. So on every stock
vehicle we currently:

- **Toggle extras 1–9 as if they were a lightbar** (POLICE.xml's
  EOVERRIDE marks all of 1–12 ELS-controlled). On a model where extra N
  doesn't exist, SET_VEHICLE_EXTRA is a silent no-op. On a model where
  extra N is an accessory, the accessory blinks in and out on the
  pattern clock — parts appearing/vanishing, not lights. Either way
  there is no lightbar, because there are no emissive light extras to
  toggle. (This is presumably the nothing/nonsense result the hardware
  test showed.)
- **Draw env-light spill at POLICE.xml's offsets** — anchor positions
  measured for a Stanier-shaped lightbar (±0.70/±0.25 m, z +0.50). On a
  Granger SUV, a Transporter, or the police bike, those points are in
  empty air or inside bodywork: floating red/blue glows.
- **Run ACORONAS wig-wags** through the headlight/indicator light
  natives. This part is model-agnostic and genuinely works on stock
  housings — it is the one layer of a VCF that transfers to any car.
- **At stage 3, SET_VEHICLE_SIREN(true)** — which switches on the car's
  *real* built-in light show (its carcols sequencers), in parallel with
  the fake extras above. The VCF field meant to govern exactly this,
  `DfltSirenLtsActivateAtLstg`, is parsed (src/main.cpp:3144) but never
  consulted; stage 3 is hardcoded.

### 1.3 How ELS itself handles stock lighting: the hybrid is a designed feature

ELS does not pretend the built-in system away — it integrates it:

- **Hybrid vehicles** are a first-class concept: "ELS supports vehicles
  that use both ELS (extra lights) and default siren lights… The
  `DfltSirenLtsActivateAtLstg` option… allows the user to select at
  which LSTG the vehicle's default siren lights will activate (default
  is 3)." [User Guide, "Default Siren Lights".]
- The **DRO1–3 PRML formats** exist solely to manage stock rotator
  emissives on hybrid models — a static extra hides the default
  rotators' emissive textures until stage 3 — and the guide warns the
  two systems *conflict* if unmanaged ("in order to avoid the default
  siren lights/coronas from being visible and conflicting with the ELS
  lights…"). [User Guide, DRO sections.]
- Independent corroboration: "Instead of using siren objects, ELS
  toggles extra components. ELS vehicles are not compatible with
  vehicles using the default lights or DLS… As ELS allows enabling the
  default lights, it is possible to combine both ELS and default lights
  on a single car." [modding-forum.com, "Setting Up Emergency Lights".]

### 1.4 What control the built-in system exposes to a plugin on this port

Census of Bap's SDK (`~/workspace/ScriptHookV-NX/include/natives.h`,
all 13 siren functions): `SET_VEHICLE_SIREN(veh, on)`,
`IS_VEHICLE_SIREN_ON`, `IS_VEHICLE_SIREN_AUDIO_ON`,
`SET_VEHICLE_HAS_MUTED_SIRENS(veh, muted)` (siren lights with the audio
muted — the "lights only" state), `SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON`,
plus audio/driver helpers. Extras surface: `SET_VEHICLE_EXTRA`,
`IS_VEHICLE_EXTRA_TURNED_ON`. **No native swaps a vehicle's carcols
siren setting or sequencers.** That matters because it caps what
"stages" can mean for a stock car here: the built-in pattern is fixed;
we can gate it (off / lights-muted / lights+audio) but not re-choreograph
it. (On PC, DLS — Dynamic Lighting System — gets multiple stages on
default-light vehicles by holding several sirensettings per vehicle in
an XML and switching the active one [modding-forum.com, ibid.; DLS
v1.0.2 feature list: "Multiple custom stages for non-ELS vehicles
without taking up the vehicle's extras"]. DLS is a RAGE-Plugin-Hook
plugin with memory-level access; nothing equivalent exists in the
SHVNX native surface. DLS-style staged patterns on stock cars are
therefore **not reachable on this port** with the tools we have; a
gated hybrid is.)

---

## 2. The stock fleet audit

Our engine's known-model table (`kVehicleNames`, src/main.cpp:2618) has
31 entries. "Built-in lighting" below means the model carries a carcols
siren setting, i.e. its lightbar/glass flashes through §1.1's built-in
system. The per-setting assignments are from a widely-used LCPDFR forum
reference listing which stock vehicles use each sirenSettings value
[TheF3nt0n, lcpdfr.com/forums/topic/50909 — "sirenSettings value=1 …
used by Police Buffalo, Police Riot, Park Ranger SUV and Sheriff
Granger", etc.]. That list is a modder's working reference, not a
Rockstar document; treat the IDs as well-attested community data.

**"Light extras" column:** for every stock model, no authoritative
source documents *any* extra as a light component — consistent with the
guide's blanket statement (§1.1) that default models are ELS-incompatible
and their extras are accessories. No public per-model extra inventory
exists for the stock fleet (extras live in the .yft hierarchies, which
community documentation never tabulated for stock cars). Entries are
therefore "none documented" rather than a fabricated per-index list;
§4(a) describes how to get ground truth on this port.

| Model | Vehicle | Built-in siren lighting | Light extras | Notes |
|---|---|---|---|---|
| police | Police Cruiser (Stanier), LSPD | **Yes — sirenSettings 13** (shared with sheriff) | None documented | The model POLICE.xml is named for; see §3 |
| police2 | Police Cruiser (Buffalo), LSPD | **Yes — sirenSettings 1** | None documented | |
| police3 | Police Interceptor, LSPD | **Yes — sirenSettings 2** | None documented | |
| police4 | Unmarked Cruiser (Stanier slicktop) | **Yes** (listed among GTA V emergency-light vehicles [GTA Wiki, Vehicle Features/Lights]); setting ID not in the reference list — unknown | None documented | No lightbar by design (hidden grille/deck lights) |
| sheriff | Sheriff Cruiser (Stanier) | **Yes — sirenSettings 13** | None documented | |
| sheriff2 | Sheriff SUV (Granger) | **Yes — sirenSettings 1** ("Sheriff Granger") | None documented | |
| policet | Police Transporter (Stockade) | **Yes — sirenSettings 5** ("LSPD Police Transporter") | None documented | |
| policeold1 | Police Rancher (NYSP, North Yankton) | **Yes — sirenSettings 5** ("NYSP Police Rancher") | None documented | Prologue-only content in stock SP |
| policeold2 | Police Roadcruiser (NYSP, North Yankton) | **Yes — sirenSettings 5** ("NYSP Police Roadcruiser") | None documented | Prologue-only content in stock SP |
| policeb | Police Bike | **Yes — sirenSettings 6** | None documented | A motorcycle: POLICE.xml's car-sized env offsets are meaningless here |
| riot | Police Riot | **Yes — sirenSettings 1** | None documented | |
| pranger | Park Ranger (Granger) | **Yes — sirenSettings 1** ("Park Ranger SUV") | None documented | |
| fbi | FIB Buffalo (unmarked) | **Yes** (GTA Wiki emergency-lights list: "FIB Buffalo"); setting ID unknown | None documented | Hidden lights (grille/deck), no bar |
| fbi2 | FIB Granger (FIB SUV) | **Yes** (GTA Wiki list: "FIB (Granger)"); setting ID unknown | None documented | |
| ambulance | Ambulance | **Yes — sirenSettings 4** | None documented | |
| firetruk | Fire Truck | **Yes — sirenSettings 7** | None documented | |
| pbus | Prison Bus | **No evidence of any** — no lightbar, absent from emergency-light listings; treated as none | None documented | In the loadouts as transport, not a lighting vehicle |
| buzzard | Buzzard (civilian attack heli) | **No** — not an emergency vehicle, no siren setting | n/a | In the table as an air asset, not a lighting vehicle |
| polmav | Police Maverick (heli) | **Uncertain** — GTA Wiki's list includes "Police Maverick", but its visible equipment is a searchlight; no sirenSettings assignment in the reference list | Unknown | Do not promise lighting for it either way |
| police5 | Stanier LE Cruiser | **Yes on PC** (police vehicle with sirens/lighting options) | Unknown | **GTA Online DLC** (The Chop Shop, Dec 2023) [GTA Wiki, "Stanier LE Cruiser"]. **Presence in the Switch port's data: unverified** |
| policeb2 | Police bike variant (Online-era) | Unknown | Unknown | Online-era model in LSPDFR's data; **port presence unverified** |
| polimpaler5, poldorado, polcaracara, polterminus, polgauntlet | Police variants of Impaler/Dorado/Caracara/Terminus/Gauntlet | Yes on PC (full police vehicles) | Unknown | **GTA Online DLC** (The Chop Shop, Dec 2023). In our tables only because LSPDFR's current agency data lists them. **Port presence unverified** |
| polimpaler6, poldominator10, polcoquette4, polgreenwood, polfaction2 | Police variants (Bottom Dollar Bounties, Jun 2024) | Yes on PC | Unknown | Same caveat, one DLC later. **Port presence unverified** |

Two structural findings fall out of the table:

1. **Every patrol-relevant stock model lights up built-in.** There is
   no stock model in the fleet whose lightbar is extras. The extras
   backend has *zero* confirmed vehicles to run on today.
2. **Eleven of the 31 models are GTA Online DLC vehicles** that entered
   our tables via LSPDFR's agency data (which targets current PC GTA).
   Whether the Switch port's data contains them at all is unverified —
   a separate question from lighting, but it means the loadout/garage
   lists may promise cars the port cannot spawn. Worth its own check;
   flagged here, not answered here.

---

## 3. Did ELS ship VCFs for stock models? What POLICE.xml really is

The V1.05 release ships **exactly one production VCF**: `POLICE.xml`,
plus the identical-bodied `SAMPLE VCF.xml` in `@ UNUSED`
[ELS-VCF-SCHEMA.md §5]. Both files carry
`Description="Sample VCF" Author="Luxart"` — POLICE.xml **is** the
sample/template, placed under a real model name. Its content is a
generic lightbar layout (all groups `leds`, every preset/forced/scan
entry `Enabled="false"`, cruise on extras 1+4) — a starting point for
configuring a model, not a tuned profile of anything.

Why the `police` filename, then? Because the VCF contract is
*filename = model name* [pack_default `@ INFO.txt`: "a VCF must bear
the name of a valid game vehicle model"], and on PC the standard
install pattern is that ELS vehicle packs **replace the default slots**
(a modeled Stanier goes into the `police` slot) and ship matching
VCFs into `ELS\pack_default` [e.g. LCPDFR download pages: "copy the
supplied XML files from ELS\pack_default into your game's
ELS\pack_default folder"]. POLICE.xml is pre-positioned for the
ELS-modeled Stanier that replaces the stock one.

**Answer to the question as posed:** no — ELS did not ship a VCF *for
the stock Stanier* in any meaningful sense; it shipped its template
under the Stanier's slot name, meaningful only once an ELS-modeled car
occupies that slot. On this port, with the Rockstar model in the slot,
our embedded POLICE.xml is — as a lightbar map — fiction. What remains
genuinely useful in it: the ACORONAS defaults (headlight wig-wag
pattern 1), the env-light colour scheme, `DfltSirenLtsActivateAtLstg=3`,
and its role as the parser's reference file and the fallback's data
source.

---

## 4. Options for the Switch port, ranked

### (b) Hybrid first — ELS stage control over the stock siren system [+ extras where proven]
Re-base the per-model backend on what ELS itself defines for hybrid
vehicles: stages gate the **built-in** lights via the natives this port
exposes (§1.4): stage 1–2 = siren lights on with audio muted
(`SET_VEHICLE_SIREN` + `SET_VEHICLE_HAS_MUTED_SIRENS`), full lights +
audio at the VCF's `DfltSirenLtsActivateAtLstg` (default 3) — honoring
the field we already parse. Keep the model-agnostic layers that work on
any car: ACORONAS wig-wags and drawn env-light spill (with per-model
anchor offsets curated instead of borrowed from the Stanier). The
extras-pattern engine stays, but engages **only** for models with a
proven light-extra map (see (a)) or an SD VCF that explicitly opts the
model in.
*Tradeoffs:* every fleet vehicle gets working, staged emergency
lighting immediately, using the lightbars Rockstar actually built —
the patterns are the stock sequencers, so stage *content* variety is
limited (one pattern, gated three ways) and nothing like DLS's
per-stage re-choreography is possible (§1.4). This is an approximation
of ELS's stage model, honestly labeled — but it is also exactly the
fallback real ELS defines for hybrid cars.

### (a) Curate per-model extra maps for the stock fleet
Author per-model VCFs that drive only extras genuinely made of lights.
*The blocker is ground truth:* nobody has tabulated stock extras
(§2). On this port it can be obtained two ways: (i) a **hardware
probe** — spawn each model, toggle extras 1–12 one at a time via
SET_VEHICLE_EXTRA, screenshot each state (the user's screenshot loop
is built for this; `IS_VEHICLE_EXTRA_TURNED_ON` confirms which indices
exist); (ii) extracting the port's .yft hierarchies — no RPF/YFT
tooling for this port exists in the workspace today.
*Tradeoffs:* cheap to run for the ~10 patrol-core models, decisive
either way — but the expected yield is low: the guide's categorical
statement says stock extras are accessories, so most models will map
to "no light extras" (which is itself valuable: it converts (b) from
a guess into a settled fact, and any model that surprises us — a
genuine light extra — gets promoted to the full extras backend with
an authored VCF).

### (d) Evidence probe as a standalone next step
Run (a)'s probe **before** committing the engine rework, as a small
diagnostic build (the project has done this pattern before — cf. the
SHVNX probes). It answers, for this port specifically: which extras
exist per core model, and whether any are lights. *Tradeoff:* one
hardware session of tedium before Phase 2 settles; in exchange, no
further fleet decisions rest on PC-community generalizations.

### (c) An ELS car pack via RPF model replacement — out of scope
What it would actually involve here: PC ELS packs are PC-format
`.yft`/`.ytd` models + metas, installed via OpenIV into PC RPFs /
dlcpacks. This port's models live in its own RPF set (romfs
`common.rpf`, `switch*.rpf`, `update.rpf`/`update2.rpf`); the user's
proven pipeline replaces **script** archives (update2.rpf's
script_rel via the MEGATARD toolchain). There is no PC→Switch model
conversion path in the workspace tooling, no evidence PC .yft assets
load in this engine build (the port's assets were produced for it),
and ELS packs' licenses generally forbid redistribution. Each of those
is independently blocking for Phase 2; together they make (c) a
separate research project with format unknowns, not a fleet fix.
Revisit only if a Switch-native ELS-modeled fleet ever exists.

---

## 5. Recommendation — what Phase 2's fleet support should be

1. **Change the default backend now (option b).** The generic fallback
   stops applying POLICE.xml's extras map to stock models. Every known
   model defaults to the hybrid: built-in lights gated by stage
   (muted at 1–2, full at `DfltSirenLtsActivateAtLstg`), ACORONAS
   wig-wags on, env-light spill with per-model anchors (start with
   roof-center defaults sized per vehicle class, curated as we learn).
   Siren audio behavior at stage 3 stays as built.
2. **Keep the extras engine, gate it on proof.** A model uses the
   extras-pattern backend only when it has a curated extra map
   (shipped: none yet) or an SD VCF whose EOVERRIDE opts in — the SD
   path stays the user's escape hatch for experimentation.
3. **Keep POLICE.xml embedded, relabel what it is:** the template and
   fallback data source (corona defaults, colours, siren stage), not
   "the Stanier's configuration."
4. **Run the probe (option d) for the patrol core** — police, police2,
   police3, police4, sheriff, sheriff2, policeb, policet, fbi, fbi2,
   riot, pranger, ambulance, firetruk — and publish the resulting
   extra map as data in the project. Promote any model with genuine
   light extras to an authored per-model VCF (option a) at that point.
5. **Do not pursue (c)** in Phase 2. Separately, verify whether the 11
   Online-DLC models exist in the port at all (§2, finding 2); if they
   don't, they should come out of the loadout/garage lists regardless
   of lighting.

Net effect: the fleet gets real, staged lighting on the hardware that
exists; the ELS extras engine remains ready for the first model that
can actually use it; and no part of the shipped behavior depends on
extras that aren't lights.

---

## Sources

- ELS V1.05 User Guide + `@ INFO.txt` files — his upload,
  `~/workspace/user/files/ELS_V1.05_14_4r06.rar` (extracted /tmp/els):
  "Operation and Limitations", "How ELS Works", "Extra Part
  Allocation", "Model Hierarchy", "Default Siren Lights", DRO sections.
- [ELS-VCF-SCHEMA.md](ELS-VCF-SCHEMA.md) — POLICE.xml inventory,
  verbatim appendix, filename contract.
- Dawnstar Docs, "What is Non-ELS?" —
  https://docs.dwnstr.com/tutorials/what-is-non-els (carcols Sirens,
  dummies, 32-bit sequencers, scale-to-flash).
- modding-forum.com, "Setting Up Emergency Lights" —
  https://www.modding-forum.com/guide/18-setting-up-emergency-lights/
  (ELS vs default vs DLS; multiple sirensettings per stage in DLS;
  hybrid combination possible).
- cfx.re, "[Tutorial] Fix Broken Lights And Sirens" —
  https://forum.cfx.re/t/tutorial-fix-broken-lights-and-sirens/1071060
  (siren1–siren20 emissives scaled per carcols when the built-in
  lights activate; siren-ID rules).
- LCPDFR forum, "Adding a new emergency vehicle is possible now"
  (TheF3nt0n) — https://www.lcpdfr.com/forums/topic/50909-adding-a-new-emergency-vehicle-is-possible-now/
  (stock sirenSettings assignments quoted in §2).
- GTA Wiki — "Vehicle Features/Lights"
  (https://gta.fandom.com/wiki/Vehicle_Features/Lights; emergency-light
  vehicle list incl. Unmarked Cruiser, FIB Buffalo, FIB Granger) and
  "Stanier LE Cruiser" (https://gta.fandom.com/wiki/Stanier_LE_Cruiser;
  police5 = Chop Shop DLC vehicle).
- GTA5-Mods, "SirenSetting Limit Adjuster" —
  https://www.gta5-mods.com/scripts/sirensetting-limit-adjuster
  (base-game limits: 20 sirens/vehicle, setting IDs ≤255).
- Bap's SDK, `~/workspace/ScriptHookV-NX/include/natives.h` — siren
  native census (§1.4) and SET_VEHICLE_EXTRA / IS_VEHICLE_EXTRA_TURNED_ON.
- `~/workspace/LSPDNX-on-SHVNX/src/main.cpp` — kVehicleNames (2618),
  ElsResolveVcf (3201), sirenLtsAtLstg parse (3144) vs hardcoded
  stage-3 siren (3789–3796), extras application (3513–3530).

## Explicit unknowns (not guessed anywhere above)

- Per-model extra inventories for every stock model (what extras 1–12
  physically are) — undocumented publicly; obtainable via §4(a)/(d).
- sirenSettings IDs for police4, fbi, fbi2, polmav.
- Whether policeb2 and the ten `pol*` Online-DLC models exist in the
  Switch port's data at all.
- Whether any stock model happens to carry an accessory extra whose
  toggling is visually acceptable as a "light" — a judgment the probe
  screenshots, not this doc, should make.
