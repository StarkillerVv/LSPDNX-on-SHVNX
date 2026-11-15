#!/usr/bin/env python3
# gen_backup_tables.py -> src/backup_tables.h
#
# Sources (all read-only inputs):
#   LSPDFR 0.4.9 decomp data/backup.xml   - the foundation agency matrix
#                                           (8 unit types x 6 regions).
#   LSPDFR 0.4.9 decomp data/regions.xml  - zone -> region membership.
#   PolicingRedefined V1.0.0.5 Backup/DefaultRegions.xml + SpecialUnits.xml
#                                         - matrix v2 (patch B4): per
#                                           (type, region) spawn distance,
#                                           weighted vehicle pool with
#                                           pax_chance, weighted ped pool.
#
# Unit types (11): the 8 foundation types + K9 (PR LocalK9Patrol data,
# agency from the LocalPatrol row) + Bike (PR SpecialUnits "Police Bike",
# agency from the StatePatrol row) + Coroner (PR Coroner divisions,
# agency from the LocalPatrol row; not in backup.xml).
#
# Matrix gaps: backup.xml has no MountChiliad cell for StatePatrol /
# LocalSWAT / NooseSWAT / air / services. A missing cell resolves to the
# region's LocalPatrol agency (documented in BACKUP.md). PR has no
# MountChiliad region at all: its division data falls back to
# BlaineCounty.
#
# Capability flags (patch B3) are doctrine constants in this generator:
# bit0 pursuit, bit1 felony_stop, bit2 code_2. PR states them only on
# SpecialUnits (Bike: all three true); the rest follow the patch text
# (patrol/state/K9 all three; SWAT pursuit+felony, no code_2; air
# pursuit only; services none).
import sys, os
import xml.etree.ElementTree as ET

DECOMP = os.path.expanduser("~/workspace/lspdfr049-decompiled/data")
PRDIR = os.path.expanduser(
    "~/workspace/lspdfr-nx/reference/pc-mods/PolicingRedefined/"
    "PolicingRedefined V1.0.0.5/! GTAV MAIN DIRECTORY/plugins/LSPDFR/"
    "PolicingRedefined/Backup")
OUT = os.path.join(os.path.dirname(__file__), "..", "src",
                   "backup_tables.h")

REGIONS = ["LosSantosCity", "LosSantosCounty", "BlaineCounty",
           "NorthYankton", "MountChiliad", "CayoPerico"]
# types: (enum name, backup.xml tag or None, PR tag, flags)
# flags: mask 1 pursuit, mask 2 felony_stop, mask 4 code_2,
# mask 8 roadblock (PURSUIT-PREP section 2b: the deploying unit
# for an automatic/manual roadblock must be a patrol-family car
# unit — LocalPatrol, StatePatrol, K9; a bike cannot block a
# road and services/air never deploy).
TYPES = [
    ("kBkLocalPatrol", "LocalPatrol", "LocalPatrol", 0xF),
    ("kBkStatePatrol", "StatePatrol", "StatePatrol", 0xF),
    ("kBkLocalSWAT",   "LocalSWAT",   "LocalSWAT",   0x3),
    ("kBkNooseSWAT",   "NooseSWAT",   "NooseSWAT",   0x3),
    ("kBkK9",          None,          "LocalK9Patrol", 0xF),
    ("kBkBike",        None,          None,          0x7),  # SpecialUnits
    ("kBkLocalAir",    "LocalAir",    "LocalAir",    0x1),
    ("kBkNooseAir",    "NooseAir",    "NooseAir",    0x1),
    ("kBkAmbulance",   "Ambulance",   "Ambulance",   0x0),
    ("kBkFiretruck",   "Firetruck",   "FireDepartment", 0x0),
    ("kBkCoroner",     None,          "Coroner",     0x0),
]
TYPE_NAMES = ["Patrol", "State", "SWAT", "NOOSE SWAT", "K9", "Bike",
              "Air Support", "NOOSE Air", "EMS", "Fire", "Coroner"]
# agency fallback row for types without their own backup.xml row
AGENCY_ROW = {"kBkK9": "LocalPatrol", "kBkBike": "StatePatrol",
              "kBkCoroner": "LocalPatrol"}


def joaat(s):
    h = 0
    for c in s.lower():
        h = (h + ord(c)) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= (h >> 6)
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= (h >> 11)
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h


def main():
    agencies = []
    ag_root = ET.parse(os.path.join(DECOMP, "agency.xml")).getroot()
    for a in ag_root.iter("Agency"):
        agencies.append(a.findtext("ScriptName").strip())
    ag_idx = {n: i for i, n in enumerate(agencies)}

    bk = ET.parse(os.path.join(DECOMP, "backup.xml")).getroot()
    matrix = {}  # (type tag, region) -> agency name
    for unit in bk:
        for reg in unit:
            ag = reg.findtext("Agency")
            if ag:
                matrix[(unit.tag, reg.tag)] = ag.strip()

    pr = ET.parse(os.path.join(PRDIR, "DefaultRegions.xml")).getroot()
    pr_units = {u.tag: u for u in pr}
    su = ET.parse(os.path.join(PRDIR, "SpecialUnits.xml")).getroot()
    bike = None
    for u in su:
        if u.attrib.get("name") == "Police Bike":
            bike = u

    def division(unit_elem, region):
        """-> (spawnDist, [(veh, w, pax)], [(ped, w)], k9name) or None."""
        if unit_elem is None:
            return None
        reg_elem = None
        for r in unit_elem:
            if r.tag == region:
                reg_elem = r
                break
        if reg_elem is None:
            return None
        vehs, peds, dist, k9name = {}, {}, None, None
        for div in reg_elem:
            if div.tag != "VehicleDivision":
                continue
            dc = int(div.attrib.get("chance", "100"))
            if dist is None and div.attrib.get("spawn_distance"):
                dist = int(div.attrib["spawn_distance"])
            # B-9 (EXTENDED-SCAN X-12): the division's own dog.
            if k9name is None and div.attrib.get("k9_model"):
                k9name = div.attrib["k9_model"].strip().upper()
            vel = div.find("Vehicles")
            if vel is not None:
                for v in vel:
                    w = dc * int(v.attrib.get("chance", "100")) // 100
                    pax = int(v.attrib.get("pax_chance", "0"))
                    name = v.text.strip().upper()
                    if name in vehs:
                        vehs[name][0] += w
                        vehs[name][1] = max(vehs[name][1], pax)
                    else:
                        vehs[name] = [w, pax]
            pel = div.find("Peds")
            if pel is not None:
                for p in pel:
                    w = dc * int(p.attrib.get("chance", "100")) // 100
                    name = p.text.strip().upper()
                    peds[name] = peds.get(name, 0) + w
        if dist is None:
            dist = 250
        vl = sorted(vehs.items(), key=lambda kv: -kv[1][0])[:4]
        pl = sorted(peds.items(), key=lambda kv: -kv[1])[:3]
        return (dist, [(n, w, px) for n, (w, px) in vl],
                [(n, w) for n, w in pl], k9name)

    lines = []
    lines.append("// Single-definition tables (inline) - see docs/TABLES.md.")
    lines.append("// GENERATED by tools/gen_backup_tables.py - do not "
                 "edit by hand.")
    lines.append("// Sources: LSPDFR 0.4.9 backup.xml + regions.xml;")
    lines.append("// PolicingRedefined V1.0.0.5 DefaultRegions.xml +")
    lines.append("// SpecialUnits.xml (matrix v2, patch B4).")
    lines.append("#pragma once")
    lines.append("")
    lines.append("enum BackupRegion : int32_t { kBkRegCity = 0, "
                 "kBkRegCounty = 1, kBkRegBlaine = 2, kBkRegNY = 3, "
                 "kBkRegChiliad = 4, kBkRegCayo = 5, kBkRegionCount = 6 "
                 "};")
    lines.append("enum BackupType : int32_t {")
    for i, (en, _, _, _) in enumerate(TYPES):
        lines.append(f"    {en} = {i},")
    lines.append("    kBkTypeCount = 11 };")
    lines.append("")
    lines.append("// Capability flags (patch B3 + PURSUIT-PREP 2b): "
                 "mask 1 pursuit, mask 2 felony_stop, mask 4 code_2, "
                 "mask 8 roadblock.")
    flags = ", ".join(str(t[3]) for t in TYPES)
    lines.append(f"inline const int32_t kBackupTypeFlags[kBkTypeCount] "
                 f"= {{ {flags} }};")
    names = ", ".join(f'"{n}"' for n in TYPE_NAMES)
    lines.append(f"inline const char* const kBackupTypeNames[kBkTypeCount]"
                 f" = {{ {names} }};")
    lines.append("")
    lines.append("// Foundation agency matrix (backup.xml), agency index "
                 "per")
    lines.append("// [type][region]; missing cells resolved to the "
                 "region's")
    lines.append("// LocalPatrol agency at generation time (BACKUP.md).")
    lines.append("inline const int32_t kBackupMatrix[kBkTypeCount]"
                 "[kBkRegionCount] = {")
    for en, tag, _, _ in TYPES:
        row = []
        for reg in REGIONS:
            src = tag or AGENCY_ROW[en]
            ag = matrix.get((src, reg)) or matrix.get(
                ("LocalPatrol", reg))
            row.append(str(ag_idx[ag]))
        lines.append(f"    {{ {', '.join(row)} }},  // {en}")
    lines.append("};")
    lines.append("")
    lines.append("struct BackupDivDef {")
    lines.append("    int32_t spawnDist;")
    lines.append("    uint32_t vehModel[4]; int32_t vehWeight[4]; "
                 "int32_t vehPax[4];")
    lines.append("    uint32_t pedModel[3]; int32_t pedWeight[3];")
    lines.append("    uint32_t dogModel;  // B-9: the K9 division's own")
    lines.append("    // k9_model (PR DefaultRegions); 0 = no dog data")
    lines.append("    // (non-K9 rows); the K9 row always resolves,")
    lines.append("    // falling back to the UB/PR default SHEPHERD.")
    lines.append("};")
    lines.append("inline const BackupDivDef kBackupDivs[kBkTypeCount]"
                 "[kBkRegionCount] = {")
    for en, tag, prtag, _ in TYPES:
        lines.append(f"    {{  // {en}")
        for reg in REGIONS:
            prreg = reg if reg != "MountChiliad" else "BlaineCounty"
            elem = bike if en == "kBkBike" else pr_units.get(prtag or "")
            d = division(elem, prreg)
            if d is None and prtag == "LocalK9Patrol":
                d = division(pr_units.get("StateK9Patrol"), prreg)
            if d is None:
                d = division(pr_units.get("LocalPatrol"), prreg)
            dist, vl, pl, k9name = d if d else (250, [], [], None)
            # B-9: the K9 row's dog comes from the K9 divisions
            # themselves — the supplying division first, then the
            # other K9 division for the region (PR's NY/Cayo local
            # divisions name no dog; the state ones name none
            # either), then the UB/PR documented default.
            dog = "0u"
            if en == "kBkK9":
                name = k9name
                if name is None:
                    for alt in ("LocalK9Patrol", "StateK9Patrol"):
                        da = division(pr_units.get(alt), prreg)
                        if da is not None and da[3] is not None:
                            name = da[3]
                            break
                if name is None:
                    name = "SHEPHERD"
                dog = f"0x{joaat('a_c_' + name.lower()):08X}u"
            vm = [f"0x{joaat(n):08X}u" for n, _, _ in vl] + \
                 ["0u"] * (4 - len(vl))
            vw = [str(w) for _, w, _ in vl] + ["0"] * (4 - len(vl))
            vp = [str(p) for _, _, p in vl] + ["0"] * (4 - len(vl))
            pm = [f"0x{joaat(n):08X}u" for n, _ in pl] + \
                 ["0u"] * (3 - len(pl))
            pw = [str(w) for _, w in pl] + ["0"] * (3 - len(pl))
            lines.append(
                f"        {{ {dist}, {{ {', '.join(vm)} }}, "
                f"{{ {', '.join(vw)} }}, {{ {', '.join(vp)} }}, "
                f"{{ {', '.join(pm)} }}, {{ {', '.join(pw)} }}, "
                f"{dog} }},"
                f"  // {reg}")
        lines.append("    },")
    lines.append("};")
    lines.append("")
    # Zone table: priority Cayo > NY > Chiliad > Blaine > County > City.
    rg = ET.parse(os.path.join(DECOMP, "regions.xml")).getroot()
    zone_region = {}
    prio = ["CayoPerico", "NorthYankton", "MountChiliad", "BlaineCounty",
            "LosSantosCounty", "LosSantosCity"]
    region_of = {}
    for r in rg.iter("Region"):
        name = r.findtext("Name").strip()
        zs = r.find("Zones")
        region_of[name] = [z.text.strip() for z in zs] if zs is not None \
            else []
    for name in prio:
        for z in region_of.get(name, []):
            if z not in zone_region:
                zone_region[z] = REGIONS.index(name)
    lines.append("// Zone id -> region (regions.xml; overlap priority "
                 "Cayo > NY >")
    lines.append("// Chiliad > Blaine > County > City).")
    lines.append("struct BackupZoneDef { const char* zone; int32_t "
                 "region; };")
    # Emission order matters: the runtime lookup
    # (BackupRegionForZone / BackupZoneEq in main.cpp) is
    # case-insensitive and first-match, so within a case-variant
    # collision group (regions.xml spells the same zone id with
    # different case in two regions) the priority winner — the
    # region inserted first above, per the prio list — must be
    # EMITTED first, or its row is dead. Plain sorted() puts the
    # all-caps Blaine spellings (MTCHIL / PALFOR) ahead of the
    # Chiliad spellings (MTChil / PalFor), so both zones always
    # resolved Blaine and the Chiliad rows were unreachable
    # (audit F-D01). Only the collision groups move; every
    # other row keeps its sorted position.
    zone_order = sorted(zone_region)
    zone_groups = {}
    for z in zone_order:
        zone_groups.setdefault(z.lower(), []).append(z)
    emitted = []
    emitted_groups = set()
    for z in zone_order:
        key = z.lower()
        if key in emitted_groups:
            continue
        emitted_groups.add(key)
        members = zone_groups[key]
        if len(members) > 1:
            winner = next(w for w in zone_region
                          if w.lower() == key)
            emitted.append(winner)
            emitted.extend(m for m in members if m != winner)
        else:
            emitted.append(z)
    lines.append("inline const BackupZoneDef kBackupZones[] = {")
    for z in emitted:
        lines.append(f'    {{ "{z}", {zone_region[z]} }},')
    lines.append("};")
    lines.append(f"static const int32_t kBackupZoneCount = "
                 f"{len(zone_region)};")
    lines.append("")
    with open(OUT, "w") as f:
        f.write("\n".join(lines))
    print(f"wrote {OUT}: {len(zone_region)} zones, "
          f"{len(TYPES)} types x {len(REGIONS)} regions")


if __name__ == "__main__":
    main()
