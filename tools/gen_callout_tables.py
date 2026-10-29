#!/usr/bin/env python3
# Generate src/callout_tables.h for the Callouts subsystem:
#   - the zone table (id -> region class + display name), parsed
#     from the LSPDFR 0.4.9 decompilation's regions.xml (the zone
#     set and region membership are LSPDFR's own data; display
#     names are the game's zone label text, transcribed below);
#   - the EverydayCallouts MVA spawn-point tables, parsed from
#     the pack's shipped XMLs (ported as data, per the prep);
#   - civilian ped / vehicle model hash tables (JOAAT computed
#     here and asserted against constants already proven in the
#     tree: towtruck, flatbed, s_m_m_trucker_01, sheriff2).
# Re-run after editing the sources; the header is checked in.
import re, sys, pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
REGIONS = pathlib.Path.home() / "workspace/lspdfr049-decompiled/data/regions.xml"
MVA_DIR = pathlib.Path.home() / ("workspace/lspdfr-nx/reference/pc-mods/"
    "EverydayCallouts/Plugins/LSPDFR/EverydayCallouts")
STORE_CS = pathlib.Path.home() / ("workspace/lspdfr-nx/reference/pc-mods/"
    "Assorted-Callouts-master/AssortedCallouts/Callouts/StoreRelated/"
    "Store.cs")

def joaat(s):
    h = 0
    for c in s.lower():
        h = (h + ord(c)) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h

# JOAAT self-check against constants proven in the shipped tree
# (src/main.cpp: kSvcTowModel, kSvcFlatbedModel, kSvcDriverModel,
# kCustodyVanCounty).
assert joaat("towtruck") == 0xB12314E0, hex(joaat("towtruck"))
assert joaat("flatbed") == 0x50B0215A
assert joaat("s_m_m_trucker_01") == 0x59511A6C
assert joaat("sheriff2") == 0x72935408
assert joaat("s_m_m_prisguard_01") == 0x56C96FC6

# ---- zones -------------------------------------------------------------
# Display names: the game's zone label text for each id in
# regions.xml (what LSPDFR shows on PC through the label system;
# the port's dev_ng carries no GET_LABEL_TEXT, so the text ships
# as data — first-use cosmetic check on hardware).
DISPLAY = {
    # Los Santos City
    "AIRP": "Los Santos International Airport", "ALTA": "Alta",
    "BANNING": "Banning", "BEACH": "Vespucci Beach",
    "BURTON": "Burton", "CMSW": "Chiliad Mountain State Wilderness",
    "CHAMH": "Chamberlain Hills", "CYPRE": "Cypress Flats",
    "DTVINE": "Downtown Vinewood", "DELBE": "Del Perro Beach",
    "DELPE": "Del Perro", "DELSOL": "La Puerta", "DOWNT": "Downtown",
    "EBURO": "El Burro Heights", "EAST_V": "East Vinewood",
    "ELYSIAN": "Elysian Island", "GOLF": "Los Santos Golf Club",
    "HAWICK": "Hawick", "HORS": "Vinewood Racetrack",
    "KOREAT": "Little Seoul", "LMESA": "La Mesa",
    "LEGSQU": "Legion Square", "LOSPUER": "Los Santos River",
    "MIRR": "Mirror Park", "MORN": "Morningwood",
    "MOVIE": "Richards Majestic", "MURRI": "Murrieta Heights",
    "NOOSE": "NOOSE Headquarters", "PBOX": "Pillbox Hill",
    "PBLUFF": "Pacific Bluffs", "RANCHO": "Rancho",
    "RICHM": "Richman", "ROCKF": "Rockford Hills", "SKID": "Skid Row",
    "STRAW": "Strawberry", "STAD": "Maze Bank Arena",
    "TEXTI": "Textile City", "TERMINA": "Terminal",
    "VCANA": "Vespucci Canals", "VESP": "Vespucci",
    "VINE": "Vinewood", "WVINE": "West Vinewood",
    "ZP_ORT": "Port of Los Santos",
    # Los Santos County
    "DAVIS": "Davis", "BANHAMC": "Banham Canyon",
    "BANHAMCA": "Banham Canyon", "BAYTRE": "Baytree Canyon",
    "BHAMCA": "Banham Canyon", "CHIL": "Mount Chiliad",
    "CHU": "Chumash", "GREATC": "Great Chaparral",
    "HUMLAB": "Humane Labs", "LACT": "Land Act Reservoir",
    "LDAM": "Land Act Dam", "OBSERV": "Galileo Observatory",
    "PALHIGH": "Palomino Highlands",
    "PALMPOW": "Palmer-Taylor Power Station", "RGLEN": "Richman Glen",
    "RTRAK": "Redwood Lights Track", "TATAMO": "Tataviam Mountains",
    "TONGVAH": "Tongva Hills", "TONGVAV": "Tongva Valley",
    "WINDF": "Ron Alternates Wind Farm", "ZQ_UAR": "Zancudo River",
    # Blaine County
    "ALAMO": "Alamo Sea", "ARMYB": "Fort Zancudo",
    "BRADP": "Braddock Pass", "BRADT": "Braddock Tunnel",
    "CANNY": "Raton Canyon", "CCREAK": "Cassidy Creek",
    "CALAFB": "Calafia Bridge", "DESRT": "Grand Senora Desert",
    "ELGORL": "El Gordo Lighthouse", "GALFISH": "Galilee",
    "GALLI": "Galilee", "GRAPES": "Grapeseed", "HARMO": "Harmony",
    "JAIL": "Bolingbroke Penitentiary", "LAGO": "Lago Zancudo",
    "MTCHIL": "Mount Chiliad", "MTGORDO": "Mount Gordo",
    "MTJOSE": "Mount Josiah", "NCHU": "North Chumash",
    "PALCOV": "Paleto Cove", "PALFOR": "Paleto Forest",
    "PALETO": "Paleto Bay", "PROCOB": "Procopio Beach",
    "SANCHIA": "San Chianski Mountain Range", "SANDY": "Sandy Shores",
    "SLAB": "Stab City", "ZANCUDO": "Fort Zancudo",
    # North Yankton / Cayo Perico
    "PROL": "Ludendorff", "ISHEISTISLAND": "Cayo Perico",
    "CAYO": "Cayo Perico",
}
# Region class per regions.xml <Region> order: 0 LosSantosCity ->
# class 1 (city); 1 LosSantosCounty, 2 BlaineCounty, 4
# MountChiliad -> class 2 (county); 3 NorthYankton, 5 CayoPerico
# -> class 0 (no flavor gate).
REGION_CLASS = [1, 2, 2, 0, 2, 0]

xml = REGIONS.read_text()
zones = {}   # upper id -> (region class, display)
order = []
for ri, block in enumerate(re.findall(r"<Region>(.*?)</Region>", xml, re.S)):
    for z in re.findall(r"<Zone>([^<]+)</Zone>", block):
        key = z.strip().upper()
        if key in zones:
            continue
        disp = DISPLAY.get(key)
        assert disp, f"no display name for zone {key}"
        zones[key] = (REGION_CLASS[ri], disp)
        order.append(key)
assert len(order) == len(zones) and len(order) >= 90, len(order)

# ---- MVA spawn points ---------------------------------------------------
def parse_mva(fname):
    txt = (MVA_DIR / fname).read_text()
    pts, seen = [], set()
    for m in re.finditer(
            r"new Vector3\((-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\);"
            r" // Heading: (-?[\d.]+)f", txt):
        x, y, z, h = (float(v) for v in m.groups())
        key = (round(x), round(y))
        if key in seen:
            continue
        seen.add(key)
        pts.append((x, y, z, h))
    return pts

mva1 = parse_mva("MotorVehicleAccidentSpawnpoints.xml")
mva2 = parse_mva("MotorVehicleAccident2Spawnpoints.xml")
assert len(mva1) > 100 and len(mva2) > 50, (len(mva1), len(mva2))

# ---- named places (coherence Tier B, B1) --------------------------------
# Store anchors: AssortedCallouts' shipped store census — the
# shopkeeper spawn (inside the store, at the counter) and the
# store's name, one entry per store. Bank anchors: the bob74
# IPL database's street-level bank interiors (v_genbank /
# v_finalebank Fleeca branches, v_bank4 = Blaine County Savings
# Bank, Paleto). The Pacific Standard's interior points sit at
# z ~106 inside an IPL shell and are NOT used as anchors.
store_txt = STORE_CS.read_text()
names_block = re.search(r"StoreNames = new List<string>\(\)\s*\{(.*?)\};",
                        store_txt, re.S).group(1)
store_names = re.findall(r'"([^"]+)"', names_block)
keeper_block = re.search(
    r"StoreShopKeeperSpawnData = new List<TupleList<Vector3, float>>\(\)"
    r"(.*?)(?=private static|public static|#endregion|\n        private )",
    store_txt, re.S).group(1)
store_pts = []
for grp in re.finditer(
        r"new TupleList<Vector3, float>\s*\{\s*"
        r"\{ new Vector3\((-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\), "
        r"(-?[\d.]+)f \}", keeper_block):
    store_pts.append(tuple(float(v) for v in grp.groups()))
assert len(store_pts) == len(store_names), (len(store_pts),
                                            len(store_names))
assert len(store_pts) >= 20, len(store_pts)
BANKS = [
    (147.47, -1043.59, 30.04, 0.0, "Fleeca Bank"),
    (-2.95, -681.88, 26.29, 0.0, "Fleeca Bank"),
    (-105.97, 6468.64, 32.48, 0.0, "Blaine County Savings Bank"),
]

# ---- ped / vehicle model pools ------------------------------------------
# Civilian ped models (names from MG's shipped ped catalog,
# util_ped_catalog.sch). county = the rural/Salton flavor set the
# county scenes draw from; the city set serves everywhere else.
PED_CITY = [
    "a_m_y_business_01", "a_m_y_business_02", "a_m_y_business_03",
    "a_f_y_business_01", "a_f_y_business_02", "a_f_y_business_04",
    "a_m_y_hipster_01", "a_m_y_hipster_02", "a_f_y_hipster_01",
    "a_f_y_hipster_02", "a_m_y_beach_01", "a_m_y_beach_02",
    "a_f_y_beach_01", "a_m_m_beach_01", "a_m_m_beach_02",
    "a_f_m_beach_01", "a_m_y_downtown_01", "a_f_m_downtown_01",
    "a_m_m_eastsa_01", "a_m_m_eastsa_02", "a_f_m_eastsa_01",
    "a_f_m_eastsa_02", "a_m_y_eastsa_01", "a_f_y_eastsa_01",
    "a_m_y_latino_01", "a_m_y_stbla_01", "a_m_y_stbla_02",
    "a_m_y_tourist_01", "a_f_y_tourist_01", "a_m_y_mexthug_01",
]
PED_COUNTY = [
    "a_m_m_salton_01", "a_m_m_salton_02", "a_m_m_salton_03",
    "a_m_m_salton_04", "a_f_m_salton_01", "a_m_o_salton_01",
    "a_m_y_salton_01", "a_f_y_salton_01", "a_m_m_tramp_01",
    "a_m_m_farmer_01", "a_m_y_farmer_01",
]
# Named role models (indices into this list from the code).
PED_ROLE = [
    "s_m_y_construct_01",  # 0 construction / road worker
    "s_m_y_construct_02",  # 1 construction / road worker
    "s_m_m_trucker_01",    # 2 truck driver (tree-proven hash)
    "s_m_y_cop_01",        # 3 officer flavor (supervisor stop /
                           # bank guard)
]
VEHICLES = [
    "asea", "asterope", "baller", "blista", "buffalo", "dilettante",
    "emperor", "fq2", "fugitive", "glendale", "ingot", "intruder",
    "issi2", "oracle", "panto", "premier", "primo", "radi",
    "rocoto", "schafter2", "stanier", "stratum", "surge",
    "tailgater", "tornado", "voodoo2", "washington", "warrener",
]
VEH_TRUCKS = ["benson", "mule", "biff"]
VEH_BIKE = ["sanchez"]

out = []
out.append("// Single-definition tables (inline) - see docs/TABLES.md.")
out.append("// GENERATED by tools/gen_callout_tables.py — do not edit by hand.")
out.append("// Sources: LSPDFR 0.4.9 regions.xml (zone set + region")
out.append("// membership; display names are the game's zone label text),")
out.append("// EverydayCallouts 1.1.0's shipped MVA spawn-point XMLs")
out.append("// (ported as data), MG's shipped ped catalog (model names).")
out.append("#pragma once")
out.append("")
out.append("struct CalloutZoneDef { const char* id; int32_t cls; const char* display; };")
out.append("// cls: 0 = no flavor gate, 1 = city, 2 = county.")
out.append(f"constexpr int32_t kCalloutZoneCount = {len(order)};")
out.append("inline constexpr CalloutZoneDef kCalloutZones[kCalloutZoneCount] = {")
for z in order:
    cls, disp = zones[z]
    out.append(f'    {{"{z}", {cls}, "{disp}"}},')
out.append("};")
out.append("")
out.append("struct CalloutSpotDef { float x, y, z, heading; };")
out.append(f"constexpr int32_t kCalloutMva1Count = {len(mva1)};")
out.append("inline constexpr CalloutSpotDef kCalloutMva1[kCalloutMva1Count] = {")
for x, y, z, h in mva1:
    out.append(f"    {{{x:.3f}f, {y:.3f}f, {z:.3f}f, {h:.3f}f}},")
out.append("};")
out.append(f"constexpr int32_t kCalloutMva2Count = {len(mva2)};")
out.append("inline constexpr CalloutSpotDef kCalloutMva2[kCalloutMva2Count] = {")
for x, y, z, h in mva2:
    out.append(f"    {{{x:.3f}f, {y:.3f}f, {z:.3f}f, {h:.3f}f}},")
out.append("};")
out.append("")
out.append("struct CalloutPlaceDef { float x, y, z, heading; "
           "const char* name; };")
out.append(f"constexpr int32_t kCalloutSpotsStoreCount = "
           f"{len(store_pts)};")
out.append("inline constexpr CalloutPlaceDef "
           "kCalloutSpotsStore[kCalloutSpotsStoreCount] = {")
for (x, y, z, h), nm in zip(store_pts, store_names):
    out.append(f'    {{{x:.3f}f, {y:.3f}f, {z:.3f}f, {h:.3f}f, "{nm}"}},')
out.append("};")
out.append(f"constexpr int32_t kCalloutSpotsBankCount = {len(BANKS)};")
out.append("inline constexpr CalloutPlaceDef "
           "kCalloutSpotsBank[kCalloutSpotsBankCount] = {")
for x, y, z, h, nm in BANKS:
    out.append(f'    {{{x:.3f}f, {y:.3f}f, {z:.3f}f, {h:.3f}f, "{nm}"}},')
out.append("};")
out.append("")
def emit_models(name, names, comment):
    out.append(f"// {comment}")
    out.append(f"constexpr int32_t k{name}Count = {len(names)};")
    out.append(f"inline constexpr uint32_t k{name}[k{name}Count] = {{")
    for n in names:
        out.append(f"    0x{joaat(n):08x}u, // {n}")
    out.append("};")
    out.append("")
emit_models("CalloutPedCity", PED_CITY, "Civilian ped pool — city flavor.")
emit_models("CalloutPedCounty", PED_COUNTY, "Civilian ped pool — county flavor.")
emit_models("CalloutPedRole", PED_ROLE,
            "Role peds: 0/1 construction, 2 trucker, 3 officer flavor.")
emit_models("CalloutVeh", VEHICLES, "Civilian vehicle pool (cars).")
emit_models("CalloutVehTruck", VEH_TRUCKS, "Civilian vehicle pool (trucks).")
emit_models("CalloutVehBike", VEH_BIKE, "Civilian vehicle pool (dirt bike).")

hdr = "\n".join(out) + "\n"
(ROOT / "src/callout_tables.h").write_text(hdr)
print(f"stores={len(store_pts)} banks={len(BANKS)} "
      f"zones={len(order)} mva1={len(mva1)} mva2={len(mva2)} "
      f"peds={len(PED_CITY)}+{len(PED_COUNTY)}+{len(PED_ROLE)} "
      f"vehs={len(VEHICLES)} -> src/callout_tables.h ({len(hdr)} B)")
