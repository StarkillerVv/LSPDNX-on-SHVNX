#!/usr/bin/env python3
"""Generate src/dutyflow_tables.h from the LSPDFR 0.4.9 decomp XML.

Phase 4 (the LSPDFR duty flow): locker-room duty points, the garage
vehicle-selection scene's camera offsets and per-agency vehicle
lists, the Police Locker's named character presets, and — PARKED
since the 2026-10-19 removal — the freemode outfit catalog.

Sources (read-only):
  ~/workspace/lspdfr049-decompiled/data/stations.xml
      (station positions + CamStart/End/PointOffset on 6 stations)
  ~/workspace/lspdfr049-decompiled/data/agency.xml
      (per-loadout vehicle lists; unioned per agency for the scene)
  ~/workspace/lspdfr049-decompiled/data/duty_selection.xml
      (the vehicle agencies + VehicleDescriptions display names)
  ~/workspace/lspdfr049-decompiled/data/cop_presets.xml
      (the 36 named character presets: name + story ped model +
      agency — the Police Locker's Character row)
  ~/workspace/lspdfr049-decompiled/data/outfits.xml
      (freemode outfit families: full bases + delta variations)
  ~/workspace/lspdfr049-decompiled/data/cop_presets_outfits.xml
      (56 preset outfits for the non-freemode cop peds)

Decisions baked in here (PHASE4-DUTYFLOW.md carries the full text):
  * The MRPD duty point is LSPDFR's hardcoded locker-room position
    (452.57, -992.75, 30.69), NOT the station's XML Position; every
    other station's duty point is its XML Position.
  * LSX carries CamEndOffset + CamPointOffset but no CamStartOffset;
    its start is derived (end pulled 1.5x back horizontally, +2 z).
  * The scene lists are the agencies' loadout-vehicle unions minus
    the models added by GTA Online DLC waves after the port's build
    (police5 / polcaracara / polgauntlet are proven absent on his
    hardware; the rest are the same 2023-24 waves). The excluded
    names are printed in the header comment so the cut is visible
    and reversible in one edit.
  * The two snow vehicles (policeold1 / policeold2 — the North
    Yankton cars of s_m_m_snowcop_01) sort to the END of every list
    they appear in (StarkillerVv, 2026-10-18).
  * Outfit variations are RESOLVED here: a delta variation's entry
    is its base's table with the delta's slots overridden, exactly
    as the XML encodes. Entries carry their applicability: a
    freemode model hash (outfits.xml) or an agency-group id
    (presets, from the ScriptName prefix — the mapping the data
    itself spells).
  * REMOVAL (2026-10-19, StarkillerVv): the freemode outfit catalog
    (144 entries / 65 families) and the loadout-ped gender table
    are NO LONGER emitted into the shipped header — they are
    authored for EUP / DLC-era wardrobe components that do not
    exist in the port's base data. They are emitted to the PARKED
    header src/parked/outfits_parked.h instead (never included by
    the build): re-adding the outfits is a data restore — move
    the parked block back and rebuild the applying paths per
    PHASE4-DUTYFLOW.md. The source XMLs stay untouched.
  * Duty points carry a heading (the pose the locker stages):
    the station's own heading from data_tables.h, except MRPD,
    whose point is LSPDFR's hardcoded locker room and whose
    heading is its hardcoded 180 (PoliceStationManager).
"""
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = Path.home() / "workspace/lspdfr049-decompiled/data"
OUT = ROOT / "src/dutyflow_tables.h"


def joaat(text: str) -> int:
    h = 0
    for ch in text.lower():
        h = (h + ord(ch)) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h


assert joaat("WEAPON_PISTOL") == 0x1B06D571, "joaat self-check failed"
assert joaat("mp_m_freemode_01") == 0x705E61F2, "joaat model self-check failed"
FREEMODE_M = joaat("mp_m_freemode_01")
FREEMODE_F = joaat("mp_f_freemode_01")

# Agency order must match kAgencies in src/data_tables.h.
tables_h = (ROOT / "src/data_tables.h").read_text()
agency_order = re.findall(r'\{"(\w+)",\s*"', tables_h.split("kStations")[0])
assert len(agency_order) == 16, agency_order
station_order = re.findall(r'\{"(\w+)",\s*"', tables_h.split("kStations")[1])
assert len(station_order) == 11, station_order
# kStations rows: {script, name, agency, x, y, z, heading, ...} —
# the 4th float on each row is the station heading.
station_headings = []
for line in tables_h.split("kStations")[1].splitlines():
    m = re.match(r'\s*\{"\w+",\s*"', line)
    if not m:
        continue
    fields = [f.strip() for f in line.strip().rstrip(",").strip("{}").split(",")]
    # {script, name, agency, x, y, z, heading, ...}
    assert len(fields) >= 7, line
    station_headings.append(float(fields[6]))
assert len(station_headings) == 11, station_headings


def parse_vec(text):
    """'434.07f, -1014.013f, 28.7524ff; 90f' -> (x, y, z) floats."""
    nums = re.findall(r"-?\d+\.?\d*", text.split(";")[0])
    assert len(nums) >= 3, text
    return tuple(float(n) for n in nums[:3])


def fnum(v):
    s = f"{v:.2f}"
    return s if "." in s else s + ".0"


# ------------------------------------------------------------------ stations
st_root = ET.parse(DATA / "stations.xml").getroot()
stations = {}
for s in st_root.findall("Station"):
    script = s.findtext("ScriptName").strip()
    cam = {}
    for tag in ("CamStartOffset", "CamEndOffset", "CamPointOffset"):
        el = s.find(tag)
        cam[tag] = parse_vec(el.text) if el is not None else None
    extra = {}
    for tag in ("DropOffPosition", "GaragePosition"):
        el = s.find(tag)
        extra[tag] = parse_vec(el.text) if el is not None else None
    stations[script] = {"pos": parse_vec(s.findtext("Position")), "cam": cam,
                        **extra}
assert [s for s in station_order if s not in stations] == []

# LSPDFR's hardcoded MRPD locker-room duty point (PoliceStationManager).
MRPD_LOCKER = (452.57, -992.75, 30.69)
assert station_order[4] == "downtownInterior"

duty_points = []
cam_rows = []
for i, script in enumerate(station_order):
    pos = MRPD_LOCKER if script == "downtownInterior" else stations[script]["pos"]
    # The locker pose heading: LSPDFR's hardcoded 180 at MRPD,
    # the station's own heading everywhere else.
    heading = 180.0 if script == "downtownInterior" else station_headings[i]
    duty_points.append((*pos, heading))
    cam = stations[script]["cam"]
    start, end, point = cam["CamStartOffset"], cam["CamEndOffset"], cam["CamPointOffset"]
    if end is not None and point is not None and start is None:
        # LSX: end + point authored, no start — derive the start by
        # pulling the end offset back (documented in the header).
        start = (round(end[0] * 1.5, 2), round(end[1] * 1.5, 2), round(end[2] + 2.0, 2))
    has = start is not None and end is not None and point is not None
    cam_rows.append((has, start, end, point))

# Warp-out targets for the corrected vehicle selection (2026-10-19):
# on Select & Continue the player + chosen car warp to the station's
# outdoor parking lot. The decomp pin is stations.xml's
# DropOffPosition — the manager's "{name} drop off" SpawnPosition
# (PoliceStationManager factory; Downtown's matches its hardcoded
# override 477, -1023, 28.1 exactly). Garage stations the XML gives
# no DropOffPosition (La Mesa, Rockford Hills, Vespucci, Davis) fall
# back to their GaragePosition (the station's outdoor garage apron),
# flagged per row. Stations with neither have no scene and no warp.
warp_rows = []
for i, script in enumerate(station_order):
    drop = stations[script]["DropOffPosition"]
    gar = stations[script]["GaragePosition"]
    if drop is not None:
        warp_rows.append((True, drop, False))
    elif gar is not None:
        warp_rows.append((True, gar, True))
    else:
        warp_rows.append((False, (0.0, 0.0, 0.0), False))

# ------------------------------------------------------------------ vehicles
# Models added by GTA Online DLC after the port's build: they are not
# in the game's streaming registration, so they can never spawn (the
# RCV precedent). police5/polcaracara/polgauntlet are proven absent on
# StarkillerVv's hardware; the rest are the same DLC waves.
PORT_ABSENT = {
    "police5", "polimpaler5", "polimpaler6", "poldorado", "polgauntlet",
    "poldominator10", "polcoquette4", "polgreenwood", "polfaction2",
    "polterminus", "polcaracara", "policeb2", "policet3",
}
SNOW = {"policeold1", "policeold2"}  # the North Yankton snow cars

ds_root = ET.parse(DATA / "duty_selection.xml").getroot()
descriptions = {}
for d in ds_root.find("VehicleDescriptions").findall("Description"):
    descriptions[d.text.strip()] = d.get("name") or d.get("fullName")

ag_root = ET.parse(DATA / "agency.xml").getroot()
agency_vehicles = {}
ped_models = set()
for ag in ag_root.iter("Agency"):
    script = ag.findtext("ScriptName").strip()
    union = []
    for lo in ag.findall("Loadout"):
        ve = lo.find("Vehicles")
        if ve is not None:
            for v in ve.findall("Vehicle"):
                name = v.text.strip()
                if name not in union:
                    union.append(name)
        pe = lo.find("Peds")
        if pe is not None:
            for p in pe.findall("Ped"):
                ped_models.add(p.text.strip())
    agency_vehicles[script] = union

scene_lists = {}
excluded_seen = {}
for script in agency_order:
    raw = agency_vehicles.get(script, [])
    kept, dropped = [], []
    for name in raw:
        (dropped if name in PORT_ABSENT else kept).append(name)
    if dropped:
        excluded_seen[script] = dropped
    normal = [n for n in kept if n not in SNOW]
    snow = [n for n in kept if n in SNOW]
    scene_lists[script] = normal + snow  # snow last (his amendment)


def ped_gender(name):
    parts = name.split("_")
    if len(parts) > 1 and parts[1] == "f":
        return 1
    if name == "ig_karen_daniels":
        return 1
    return 0


# ------------------------------------------------------- character presets
# cop_presets.xml: the 36 named characters (name + story ped model
# + agency). Their <Outfits> references die with the outfit
# removal; the preset itself is name/model/agency only.
cp_root = ET.parse(DATA / "cop_presets.xml").getroot()
char_presets = []  # (name, model hash, agency index)
for p in cp_root.findall("Preset"):
    name = p.findtext("Name").strip()
    model = p.findtext("Model").strip()
    agency = p.findtext("Agency").strip()
    assert agency in agency_order, (name, agency)
    char_presets.append((name, joaat(model), agency_order.index(agency)))
assert len(char_presets) == 36, len(char_presets)

# ------------------------------------------------------------------ outfits
GROUPS = ["lspd", "lssd", "sahp", "nysp", "noose", "fib", "iaa", "doa",
          "saspa", "sapr"]
GROUP_ID = {g: i for i, g in enumerate(GROUPS)}


def preset_group(script, name):
    s = script
    if s.startswith("preset_"):
        s = s[len("preset_"):]
    if s.startswith("f_"):
        s = s[len("f_"):]
    for g in GROUPS:
        if s.startswith(g):
            return GROUP_ID[g]
    # The LSPD Class A/B preset sets (white/black/hispanic + female)
    # carry no agency token in the ScriptName; their <Name> does.
    for g in GROUPS:
        if name.upper().startswith(g.upper()):
            return GROUP_ID[g]
    raise AssertionError(f"preset group unmapped: {script} ({name})")


def slots_of(var_el, tag):
    out = {}
    holder = var_el.find(tag)
    if holder is not None:
        for c in holder.findall(tag[:-1]):  # Components->Component, Props->Prop
            out[int(c.get("id"))] = (int(c.get("drawable")), int(c.get("texture")))
    return out


def resolve_outfit(outfit_el):
    """Return [(entryName, gender, comps{slot:(d,t)}, props{...})]."""
    variations = outfit_el.find("Variations").findall("Variation")
    resolved = {}   # base script name -> (comps, props)
    entries = []
    # Pass 1: the bases (variations carrying their own <ScriptName>).
    for v in variations:
        sn = v.findtext("ScriptName")
        if sn:
            resolved[sn.strip()] = (slots_of(v, "Components"), slots_of(v, "Props"))
    assert resolved, "outfit with no base variation"
    # Pass 2: every variation becomes an entry; deltas merge over
    # their named base (which must exist in the same outfit).
    for v in variations:
        name = v.findtext("Name").strip()
        sn = v.findtext("ScriptName")
        base = v.findtext("Base")
        if sn:
            base_name = sn.strip()
            comps, props = resolved[base_name]
            comps, props = dict(comps), dict(props)
        else:
            assert base, f"variation {name} has neither ScriptName nor Base"
            base_name = base.strip()
            assert base_name in resolved, \
                f"delta {name} references unknown base {base_name}"
            bc, bp = resolved[base_name]
            comps, props = dict(bc), dict(bp)
            comps.update(slots_of(v, "Components"))
            props.update(slots_of(v, "Props"))
        gender_el = v.findtext("Gender")
        gender = 1 if base_name.startswith("f_") else 0
        if gender_el:
            assert (gender_el.strip() == "female") == (gender == 1), \
                f"gender mismatch on {name}"
        entries.append((name, gender, comps, props))
    return entries


outfit_entries = []  # (family, name, familyIdx, gender, model, group, comps, props)
family_idx = 0
fam_root = ET.parse(DATA / "outfits.xml").getroot()
n_freemode_families = 0
for o in fam_root.iter("Outfit"):
    fam_name = o.findtext("Name").strip()
    n_freemode_families += 1
    for name, gender, comps, props in resolve_outfit(o):
        model = FREEMODE_F if gender == 1 else FREEMODE_M
        outfit_entries.append((fam_name, name, family_idx, gender, model, -1,
                               comps, props))
    family_idx += 1
pre_root = ET.parse(DATA / "cop_presets_outfits.xml").getroot()
n_preset_families = 0
for o in pre_root.iter("Outfit"):
    fam_name = o.findtext("Name").strip()
    script = o.findtext("ScriptName").strip()
    group = preset_group(script, fam_name)
    n_preset_families += 1
    for name, gender, comps, props in resolve_outfit(o):
        outfit_entries.append((fam_name, name, family_idx, gender, 0, group,
                               comps, props))
    family_idx += 1

# ----------------------------------------------------------------------- emit
def hx(name):
    return f"0x{joaat(name):08X}u"


L = []
L.append("// Single-definition tables (inline) - see docs/TABLES.md.")
L.append("#pragma once")
L.append("// Duty-flow tables — GENERATED by tools/gen_dutyflow_tables.py")
L.append("// from the LSPDFR 0.4.9 decomp XML (stations.xml, agency.xml,")
L.append("// duty_selection.xml, cop_presets.xml). Do not hand-edit;")
L.append("// re-run the generator. PHASE4-DUTYFLOW.md documents every")
L.append("// decision baked into these tables. The freemode outfit")
L.append("// catalog is NOT here: removed 2026-10-19 and parked in")
L.append("// src/parked/outfits_parked.h (same generator run).")
L.append("")
L.append("#include <stdint.h>")
L.append("")
L.append("// ---- duty points (kStations order) -------------------------------")
L.append("// Where duty changes happen: the station's own Position, except")
L.append("// Downtown/MRPD, whose point is LSPDFR's hardcoded locker room")
L.append("// (452.57, -992.75, 30.69). No proximity gate anywhere else.")
L.append("// heading = the pose the Police Locker stages there: LSPDFR's")
L.append("// hardcoded 180 at MRPD, the station's own heading elsewhere.")
L.append("struct DutyPointDef { float x, y, z, heading; };")
L.append("inline const DutyPointDef kDutyPoints[11] = {")
for i, (x, y, z, h) in enumerate(duty_points):
    tag = " // MRPD locker room (LSPDFR hardcoded)" if i == 4 else ""
    L.append(f"    {{{fnum(x)}f, {fnum(y)}f, {fnum(z)}f, {fnum(h)}f}},{tag}")
L.append("};")
L.append("")
# The stations.xml garage camera offsets (CamStart/End/Point)
# are NOT emitted any more: the Vehicle Selector's sweep rig
# was deleted on StarkillerVv's direction (2026-10-19) and the
# selector keeps no scripted camera. The XML parse above still
# reads them (cam_rows) so a future rig can re-derive the
# table from the same generator run.
L.append("")
# The warp-out target table (kStationWarps, stations.xml
# DropOffPosition pins) is RETIRED (StarkillerVv, 2026-10-19):
# Select & Continue no longer warps player + car out to the
# parking lot — the delivered car spawns where the preview
# stands, at the station's GarageSpawnPosition. The warp_rows
# parse above stays (the XML read is harmless) but nothing is
# emitted; the DropOff data still reaches the game through the
# custody dropoffs (kCustodyDrops in main.cpp, its own table).
L.append("// ---- vehicle selection warp-out targets — RETIRED -----------------")
L.append("// Select & Continue used to warp player + car out to the")
L.append("// station's DropOffPosition pin (the kStationWarps table).")
L.append("// StarkillerVv (2026-10-19): the delivered car now spawns")
L.append("// where the preview stands, at the station's")
L.append("// GarageSpawnPosition — the warp table is retired with")
L.append("// the flow. stations.xml DropOffPosition data still feeds")
L.append("// the custody dropoffs (kCustodyDrops, main.cpp).")
L.append("")
L.append("// ---- vehicle selection lists (kAgencies order) -------------------")
L.append("// The agency's loadout-vehicle union (agency.xml), display names")
L.append("// from duty_selection.xml VehicleDescriptions, snow vehicles")
L.append("// (policeold1/policeold2) moved to the end. Models from GTAO")
L.append("// DLC waves after the port's build are EXCLUDED — they are not")
L.append("// in the game's streaming registration and can never spawn:")
for script in agency_order:
    if script in excluded_seen:
        L.append(f"//   {script}: " + ", ".join(excluded_seen[script]))
L.append("struct DutyVehDef { uint32_t model; const char* name; };")
L.append("struct AgencyVehiclesDef { const DutyVehDef* items; int32_t count; };")
for script in agency_order:
    items = scene_lists[script]
    if not items:
        continue
    L.append(f"inline const DutyVehDef kDutyVeh_{script}[] = {{")
    for name in items:
        disp = descriptions.get(name, name)
        L.append(f'    {{{hx(name)}, "{disp}"}}, // {name}')
    L.append("};")
L.append("inline const AgencyVehiclesDef kAgencyVehicles[16] = {")
for script in agency_order:
    items = scene_lists[script]
    if items:
        L.append(f"    {{kDutyVeh_{script}, {len(items)}}}, // {script}")
    else:
        L.append(f"    {{nullptr, 0}}, // {script} (no vehicles in the data)")
L.append("};")
L.append("")

# ---- the selector's flattened roster: every car, every cop --------
# StarkillerVv (2026-10-19): the Vehicle Selector offers the FULL
# roster to every officer regardless of agency; the list starts
# with `police`. Flatten the per-agency lists in agency order,
# deduplicated by model name, `police` pinned first (it already
# leads agency 0, so the pin is a no-op in practice).
_roster = []
_roster_seen = set()
for script in agency_order:
    for nm in scene_lists[script]:
        key = nm.lower()
        if key in _roster_seen:
            continue
        _roster_seen.add(key)
        _roster.append(nm)
_roster.sort(key=lambda nm: 0 if nm.lower() == "police" else 1)
# Roster amendment (StarkillerVv, 2026-10-20: "We miss police4
# in the garage menu"): police4 — the unmarked cruiser — IS
# described in duty_selection.xml ("Unmarked Cruiser") but
# appears in NO agency's loadout vehicle list, so the union
# above never picks it up. Insert it in the interceptor
# sequence, directly after police3 and before policet, so the
# police cars stay grouped at the head of the roster. Its
# display name resolves from the same VehicleDescriptions
# table as every sibling's. The per-agency lists are NOT
# amended — this is a selector-roster entry only.
if "police4" not in _roster_seen:
    _roster.insert(_roster.index("police3") + 1, "police4")
    _roster_seen.add("police4")
L.append("// ---- vehicle selector roster (full list, every cop) ------------------")
L.append("// The selector offers every car to every officer (StarkillerVv,")
L.append("// 2026-10-19): the union of the per-agency lists above in")
L.append("// agency order, deduplicated by model, `police` pinned first.")
L.append("// Amendment (2026-10-20): police4 (\"Unmarked Cruiser\") is")
L.append("// inserted after police3 — it is described in the data but")
L.append("// sits in no agency's loadout list, so the union missed it.")
L.append("// Generated from the same scene_lists — one source of truth.")
L.append("inline const DutyVehDef kDutyVeh_all[] = {")
for nm in _roster:
    disp = descriptions.get(nm, nm)
    L.append(f'    {{{hx(nm)}, "{disp}"}}, // {nm}')
L.append("};")
L.append(f"inline const AgencyVehiclesDef kSceneRoster = "
         f"{{kDutyVeh_all, {len(_roster)}}};")
L.append("")

L.append("// ---- character presets (the Police Locker's Character row) -------")
L.append("// The 36 named characters of cop_presets.xml: name + story ped")
L.append("// model + home agency (kAgencies index). A preset is a MODEL")
L.append("// pick only — its <Outfits> references died with the outfit")
L.append("// removal (2026-10-19); the agency's loadout still supplies")
L.append("// the inventory at duty-on.")
L.append("struct CharPresetDef { const char* name; uint32_t model; int32_t agency; };")
L.append("inline const CharPresetDef kCharPresets[] = {")
for name, model, agency in char_presets:
    L.append(f'    {{"{name}", 0x{model:08X}u, {agency}}}, // {agency_order[agency]}')
L.append("};")
L.append(f"static const int32_t kCharPresetCount = {len(char_presets)};")
L.append("")

P = []
P.append("#pragma once")
P.append("// PARKED — the freemode outfit catalog (144 entries / 65 families)")
P.append("// and the loadout-ped gender table, GENERATED by")
P.append("// tools/gen_dutyflow_tables.py from outfits.xml +")
P.append("// cop_presets_outfits.xml + agency.xml (LSPDFR 0.4.9 decomp).")
P.append("//")
P.append("// REMOVED from the shipped build 2026-10-19 (StarkillerVv):")
P.append("// the entries are authored for EUP / DLC-era wardrobe")
P.append("// components that do not exist in the port's base data.")
P.append("// This header is NEVER included by the build. Re-adding the")
P.append("// outfits is a data restore: move this block back into")
P.append("// src/dutyflow_tables.h and rebuild the applying paths per")
P.append("// PHASE4-DUTYFLOW.md (the removal record). The dormant LXP5")
P.append("// Outfit store still validates picks against the parked")
P.append("// entry count (144) so old saves stay loadable.")
P.append("")
P.append("#include <stdint.h>")
P.append("")
P.append("// ---- outfit catalog (the retired Character step) -------------------")
P.append("// One entry per RESOLVED variation (delta = base table + its own")
P.append("// slots) of outfits.xml (freemode families; model = the freemode")
P.append("// ped the entry applies to) and cop_presets_outfits.xml (preset")
P.append("// families; group = the agency group the entry applies to, the")
P.append("// runtime also matching the duty ped's gender and non-freemode")
P.append("// model). familyIdx groups a family's entries for the toggle")
P.append("// sets. Agency groups: 0 lspd, 1 lssd, 2 sahp, 3 nysp, 4 noose,")
P.append("// 5 fib, 6 iaa, 7 doa, 8 saspa, 9 sapr (children fold to their")
P.append("// parent: lspd_swat/lspd_asu -> 0, lssd_swat -> 1, noose_asu -> 4).")
P.append("struct OutfitSlotDef { int32_t slot, drawable, texture; };")
P.append("struct OutfitEntryDef {")
P.append("    const char* family; const char* name;")
P.append("    int32_t familyIdx, gender; // gender: 0 male, 1 female")
P.append("    uint32_t model;            // freemode applies-to, 0 = group entry")
P.append("    int32_t group;             // agency group when model == 0")
P.append("    const OutfitSlotDef* comps; int32_t compCount;")
P.append("    const OutfitSlotDef* props; int32_t propCount;")
P.append("};")
for ei, (fam, name, fidx, gender, model, group, comps, props) in enumerate(outfit_entries):
    for kind, table in (("comps", comps), ("props", props)):
        if table:
            body = ", ".join(
                f"{{{slot}, {d}, {t}}}" for slot, (d, t) in sorted(table.items()))
            P.append(f"static const OutfitSlotDef kOutfit_{kind}_{ei}[] = {{ {body} }};")
P.append("static const OutfitEntryDef kOutfitEntries[] = {")
for ei, (fam, name, fidx, gender, model, group, comps, props) in enumerate(outfit_entries):
    cp = f"kOutfit_comps_{ei}" if comps else "nullptr"
    pp = f"kOutfit_props_{ei}" if props else "nullptr"
    P.append(f'    {{"{fam}", "{name}", {fidx}, {gender}, '
             f'{"0x%08Xu" % model if model else "0u"}, {group}, '
             f'{cp}, {len(comps)}, {pp}, {len(props)}}},')
P.append("};")
P.append(f"static const int32_t kOutfitEntryCount = {len(outfit_entries)};")
P.append(f"static const int32_t kOutfitFamilyCount = {family_idx};")
P.append("")
P.append("// ---- loadout ped genders (agency.xml ped models) ------------------")
P.append("struct PedGenderDef { uint32_t model; int32_t gender; };")
P.append("static const PedGenderDef kPedGenders[] = {")
for name in sorted(ped_models):
    P.append(f"    {{{hx(name)}, {ped_gender(name)}}}, // {name}")
P.append("};")
P.append(f"static const int32_t kPedGenderCount = {len(ped_models)};")
P.append("")

PARKED = ROOT / "src/parked/outfits_parked.h"
PARKED.parent.mkdir(exist_ok=True)

OUT.write_text("\n".join(L))
PARKED.write_text("\n".join(P))
total_veh = sum(len(scene_lists[s]) for s in agency_order)
print(f"wrote {OUT}: 11 duty points, {total_veh} scene vehicles "
      f"across 16 agencies, {len(char_presets)} character presets")
print(f"wrote {PARKED} (PARKED, not shipped): "
      f"{n_freemode_families} freemode + {n_preset_families} preset outfit "
      f"families, {len(outfit_entries)} outfit entries, "
      f"{len(ped_models)} ped genders")
