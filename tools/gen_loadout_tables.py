#!/usr/bin/env python3
"""Generate src/loadout_tables.h from the LSPDFR 0.4.9 decomp XML.

Sources (read-only):
  ~/workspace/lspdfr049-decompiled/data/agency.xml     (agencies + loadouts)
  ~/workspace/lspdfr049-decompiled/data/inventory.xml  (weapon inventories)
  ~/workspace/lspdfr-nx/upstream/source/util/util_weapons.sch
      (REFILL_ALL_OWNED_WEAPONS — the verified owned-weapon enumeration)

All model/weapon hashes are GTA joaat, computed here and self-checked
(joaat("WEAPON_PISTOL") == 0x1B06D571). Agency order follows
src/data_tables.h (kAgencies) so indices line up.
"""
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = Path.home() / "workspace/lspdfr049-decompiled/data"
WEAPONS_SCH = Path.home() / "workspace/lspdfr-nx/upstream/source/util/util_weapons.sch"
OUT = ROOT / "src/loadout_tables.h"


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

# ---------------------------------------------------------------- inventories
AMMO = {
    "WEAPON_PISTOL": 120,
    "WEAPON_COMBATPISTOL": 120,
    "WEAPON_PUMPSHOTGUN": 40,
    "WEAPON_CARBINERIFLE": 240,
    "WEAPON_STUNGUN": 100,
}

inventories = []  # (script, [ (weapon, [components]) ], stun, armor)
inv_index = {}
inv_root = ET.parse(DATA / "inventory.xml").getroot()
for inv in inv_root.iter("Inventory"):
    script = inv.findtext("ScriptName").strip()
    weapons = []
    for w in inv.findall("Weapon"):
        model_el = w.find("Model")
        name = (model_el.text if model_el is not None else w.text).strip()
        comps = [c.text.strip() for c in w.findall("Component")]
        weapons.append((name, comps))
    stun_el = inv.find("StunWeapon")
    stun = stun_el.text.strip() if stun_el is not None and stun_el.text else None
    armor_el = inv.findtext("Armor")
    armor = int(armor_el) if armor_el else 0
    inv_index[script] = len(inventories)
    inventories.append((script, weapons, stun, armor))

# ------------------------------------------------------------------- agencies
# Agency order must match kAgencies in src/data_tables.h.
tables_h = (ROOT / "src/data_tables.h").read_text()
agency_order = re.findall(r'\{"(\w+)",\s*"', tables_h.split("kStations")[0])
assert len(agency_order) == 16, agency_order

ag_root = ET.parse(DATA / "agency.xml").getroot()
agencies = {}
short_names = {}
for ag in ag_root.iter("Agency"):
    script = ag.findtext("ScriptName").strip()
    short_names[script] = ag.findtext("ShortName").strip()
    inv_el = ag.findtext("Inventory")
    agency_inv = inv_el.strip() if inv_el else None
    loadouts = []
    for lo in ag.findall("Loadout"):
        name = lo.findtext("Name").strip()
        vehicles = [v.text.strip() for v in lo.find("Vehicles").findall("Vehicle")] \
            if lo.find("Vehicles") is not None else []
        peds = []
        peds_el = lo.find("Peds")
        if peds_el is not None:
            for p in peds_el.findall("Ped"):
                # B-3/B-5 (EXTENDED-SCAN X-12): the entry chance
                # rides the table (0 = attribute absent). B-4's
                # outfit attribute is deliberately NOT carried:
                # it exists only on freemode entries, which the
                # backup candidacy excludes (2026-10-19 doctrine),
                # and no NPC-model entry carries one.
                peds.append((p.text.strip(), p.get("inventory"),
                             p.get("chance")))
        # B-3: the loadout's own chance (absent = -1). B-2:
        # NumPeds min/max (absent = 1..1).
        lchance = lo.get("chance")
        np_el = lo.find("NumPeds")
        npmin = int(np_el.get("min", "1")) if np_el is not None else 1
        npmax = int(np_el.get("max", "1")) if np_el is not None else 1
        loadouts.append((name, vehicles, peds, lchance, npmin, npmax))
    agencies[script] = (agency_inv, loadouts)

missing = [s for s in agency_order if s not in agencies]
assert not missing, f"agencies missing from XML: {missing}"

# -------------------------------------------------------------------- weapons
sch = WEAPONS_SCH.read_text()
proc = sch.split("PROC REFILL_ALL_OWNED_WEAPONS")[1].split("ENDPROC")[0]
wt_names = re.findall(r"WEAPONTYPE_(\w+)", proc)
weapon_names = []
for name in wt_names:
    if name.startswith("DLC_"):
        wname = "WEAPON_" + name[4:]
    else:
        wname = "WEAPON_" + name
    if wname == "WEAPON_STUNGUNG_MP":  # spelling in the .sch source
        wname = "WEAPON_STUNGUN_MP"
    weapon_names.append(wname)
weapon_names = list(dict.fromkeys(weapon_names))  # dedupe, keep order
assert "WEAPON_UNARMED" not in weapon_names and "WEAPON_GROUP" not in [
    w.replace("WEAPON_", "WEAPONTYPE_") for w in weapon_names]

# ----------------------------------------------------------------------- emit
def hx(name: str) -> str:
    return f"0x{joaat(name):08X}u"


lines = []
lines.append("// Single-definition tables (inline) - see docs/TABLES.md.")
lines.append("#pragma once")
lines.append("// Loadout / inventory / weapon tables — GENERATED by")
lines.append("// tools/gen_loadout_tables.py from the LSPDFR 0.4.9 decomp XML")
lines.append("// (agency.xml, inventory.xml) and the the original LSPDNX weapon")
lines.append("// enumeration (util_weapons.sch REFILL_ALL_OWNED_WEAPONS).")
lines.append("// Do not hand-edit; re-run the generator.")
lines.append("")
lines.append("#include <stdint.h>")
lines.append("")
lines.append("struct InvWeaponDef { uint32_t weapon; int32_t ammo; uint32_t comp[3]; int32_t compCount; };")
lines.append("struct InventoryDef { const char* script; const InvWeaponDef* weapons; int32_t weaponCount; uint32_t stunWeapon; int32_t armor; };")
lines.append("struct LoadoutPedDef { uint32_t model; int32_t inventory; int32_t chance; }; // inventory: kInventories idx or -1; chance: agency.xml entry chance, 0 = absent")
lines.append("struct LoadoutDef { const char* name; const LoadoutPedDef* peds; int32_t pedCount; const uint32_t* vehicles; int32_t vehicleCount; int32_t chance; int32_t numPedsMin; int32_t numPedsMax; }; // chance: loadout chance, -1 = absent; numPeds: agency.xml NumPeds (absent = 1..1)")
lines.append("struct AgencyLoadoutsDef { const LoadoutDef* items; int32_t count; int32_t inventory; }; // inventory: agency-level default or -1")
lines.append("")

for script, weapons, stun, armor in inventories:
    lines.append(f"inline const InvWeaponDef kInv_{script}[] = {{")
    for name, comps in weapons:
        comp_vals = [hx(c) for c in comps] + ["0u"] * (3 - len(comps))
        lines.append(
            f'    {{{hx(name)}, {AMMO.get(name, 120)}, {{{", ".join(comp_vals)}}}, {len(comps)}}}, // {name}')
    lines.append("};")

lines.append("")
lines.append("inline const InventoryDef kInventories[] = {")
for script, weapons, stun, armor in inventories:
    stun_v = hx(stun) if stun else "0u"
    lines.append(
        f'    {{"{script}", kInv_{script}, {len(weapons)}, {stun_v}, {armor}}},')
lines.append("};")
lines.append(f"static const int32_t kInventoryCount = {len(inventories)};")
lines.append("")

total_loadouts = total_peds = total_vehicles = 0
for script in agency_order:
    _, loadouts = agencies[script]
    for li, (name, vehicles, peds, lchance, npmin, npmax) in enumerate(loadouts):
        total_loadouts += 1
        total_peds += len(peds)
        total_vehicles += len(vehicles)
        if vehicles:
            lines.append(f"inline const uint32_t kVeh_{script}_{li}[] = {{ "
                         + ", ".join(f"{hx(v)} /* {v} */" for v in vehicles) + " };")
        lines.append(f"inline const LoadoutPedDef kPed_{script}_{li}[] = {{")
        for model, pinv, pchance in peds:
            pidx = inv_index[pinv] if pinv in inv_index else -1
            pcv = int(pchance) if pchance is not None else 0
            lines.append(f"    {{{hx(model)}, {pidx}, {pcv}}}, // {model}"
                         + (f" inv={pinv}" if pinv else "")
                         + (f" chance={pcv}" if pchance is not None else ""))
        lines.append("};")
    lines.append(f"inline const LoadoutDef kLoadouts_{script}[] = {{")
    for li, (name, vehicles, peds, lchance, npmin, npmax) in enumerate(loadouts):
        veh = f"kVeh_{script}_{li}" if vehicles else "nullptr"
        lines.append(
            f'    {{"{name}", kPed_{script}_{li}, {len(peds)}, {veh}, {len(vehicles)}, '
            f'{int(lchance) if lchance is not None else -1}, {npmin}, {npmax}}},')
    lines.append("};")
    lines.append("")

lines.append("// Agency short names (agency.xml <ShortName>), kAgencies order.")
lines.append("inline const char* kAgencyShort[16] = {")
for script in agency_order:
    lines.append(f'    "{short_names[script]}", // {script}')
lines.append("};")
lines.append("")
lines.append("// Per-agency loadout lists, indexed exactly like kAgencies.")
lines.append("inline const AgencyLoadoutsDef kAgencyLoadouts[16] = {")
for script in agency_order:
    agency_inv, loadouts = agencies[script]
    aidx = inv_index.get(agency_inv, -1) if agency_inv else -1
    if agency_inv and aidx < 0:
        aidx = inv_index["default"]  # e.g. lsfd_fire names undefined "fire"
    lines.append(f'    {{kLoadouts_{script}, {len(loadouts)}, {aidx}}}, // {script}'
                 + (f" agency inventory={agency_inv}" if agency_inv else " no agency inventory"))
lines.append("};")
lines.append("")

lines.append(f"// Owned-weapon enumeration for the character snapshot: {len(weapon_names)}")
lines.append("// weapons from util_weapons.sch REFILL_ALL_OWNED_WEAPONS")
lines.append("// (WEAPONTYPE_X -> WEAPON_X, WEAPONTYPE_DLC_Y -> WEAPON_Y).")
lines.append("inline const uint32_t kAllWeapons[] = {")
for i in range(0, len(weapon_names), 4):
    chunk = weapon_names[i:i + 4]
    lines.append("    " + " ".join(f"{hx(w)},/*{w[7:]}*/" for w in chunk))
lines.append("};")
lines.append(f"static const int32_t kAllWeaponCount = {len(weapon_names)};")
lines.append("")

OUT.write_text("\n".join(lines))
print(f"wrote {OUT}: {len(inventories)} inventories, {total_loadouts} loadouts, "
      f"{total_peds} ped entries, {total_vehicles} vehicle entries, "
      f"{len(weapon_names)} weapons")
