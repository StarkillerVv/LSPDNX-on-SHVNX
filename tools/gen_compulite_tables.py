#!/usr/bin/env python3
# Generate src/compulite_tables.h from Lucianboi's "CompuLite Charge
# and Citation Update" pack (the penal-code data source StarkillerVv
# picked for Records & Court, 2026-10-18) — the same mechanical
# extraction pattern as gen_loadout_tables.py / gen_tm_tables.py:
# the XMLs are parsed as-is, every entry is validated against the
# model the C++ side consumes, and anything that does not fit is a
# hard failure here, never a silent drop.
#
# Model notes (from the XML header comments, which are the pack's
# own documentation):
#   Charges:   fine is the MAXIMUM fine (fine_k = thousands, fine =
#              dollars; never both). Jail range is months XOR years
#              (years are converted to months x12); max_years may be
#              "life" (encoded -1). probation_chance is a percent.
#              traffic="true" charges also carry susp_chance /
#              min_susp / max_susp (months) / revoke_chance.
#   Citations: name + fine (dollars); a few carry arrestable="true".
#   Items:     RedItems / YellowItems / GreenItems severity tiers
#              (StopThePed's pools). Items ship in tier order
#              (Red, Yellow, Green); the frisk/search draw ranges
#              cover Red+Yellow only (the "of interest" tiers — the
#              draw semantics in main.cpp are unchanged from the
#              interim tables'; Green is carried for completeness
#              and future flavor use).
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

SRC = Path.home() / ("workspace/lspdfr-nx/reference/pc-mods/"
                     "CompuLite-Charge-Citation-Update-Lucianboi/"
                     "Plugins/LSPDFR")
OUT = Path(__file__).resolve().parent.parent / "src" / "compulite_tables.h"


def fail(msg):
    raise SystemExit(f"gen_compulite_tables: {msg}")


def cstr(s):
    if '"' in s or "\\" in s:
        fail(f"name needs escaping we do not perform: {s!r}")
    return '"' + s + '"'


def num(a, key, name, required=False, default=None):
    v = a.get(key)
    if v is None:
        if required:
            fail(f"{name}: missing required attribute {key}")
        return default
    try:
        return int(v)
    except ValueError:
        fail(f"{name}: attribute {key}={v!r} is not an integer")


# ---------------- Charges ----------------
root = ET.parse(SRC / "CompuLite" / "Charges.xml").getroot()
charge_groups = []   # (name, [charge dicts])
charges = []
for g in root.findall("ChargeGroup"):
    items = []
    for c in g.findall("Charge"):
        a = c.attrib
        name = a.get("name")
        if not name:
            fail("charge without a name")
        if ("fine" in a) == ("fine_k" in a):
            fail(f"{name}: exactly one of fine / fine_k required")
        fine = num(a, "fine_k", name) * 1000 if "fine_k" in a \
            else num(a, "fine", name)
        if ("min_months" in a or "max_months" in a) and \
           ("min_years" in a or "max_years" in a):
            fail(f"{name}: months and years ranges are exclusive")
        if "min_years" in a or "max_years" in a:
            jmin = num(a, "min_years", name, required=True) * 12
            raw_max = a.get("max_years")
            if raw_max is None:
                fail(f"{name}: years range without max_years")
            jmax = -1 if raw_max == "life" else int(raw_max) * 12
        elif "min_months" in a or "max_months" in a:
            jmin = num(a, "min_months", name, required=True)
            jmax = num(a, "max_months", name, required=True)
        else:
            fail(f"{name}: no jail range")
        if jmax != -1 and jmax < jmin:
            fail(f"{name}: jail max < min")
        probation = num(a, "probation_chance", name, required=True)
        if not 0 <= probation <= 100:
            fail(f"{name}: probation_chance out of range")
        traffic = a.get("traffic") == "true"
        if traffic:
            susp = num(a, "susp_chance", name, required=True)
            smin = num(a, "min_susp", name, required=True)
            smax = num(a, "max_susp", name, required=True)
            revoke = num(a, "revoke_chance", name, required=True)
            if smax < smin:
                fail(f"{name}: suspension max < min")
        else:
            if "susp_chance" in a:
                fail(f"{name}: susp_chance without traffic=true")
            susp, smin, smax, revoke = -1, 0, 0, 0
        d = dict(name=name, group=len(charge_groups), fine=fine,
                 probation=probation, jmin=jmin, jmax=jmax,
                 susp=susp, smin=smin, smax=smax, revoke=revoke)
        items.append(d)
        charges.append(d)
    charge_groups.append((g.attrib["name"], items))
if len(charge_groups) != 22 or len(charges) != 255:
    fail(f"charges: got {len(charges)} in {len(charge_groups)} groups, "
         "expected 255 in 22")

# DEVIATION from the pack (StarkillerVv's pick 2026-11-14,
# Decision 6): the pack carries revoke_chance 500 for
# "(F)Hit and Run (Victim Injured)", which the C++ consumer
# clamps to always-revoke. The shipped table carries 100
# instead — the normal felony revoke rate (the modal value
# among the pack's traffic felonies, and the rate the
# sibling "(F)Hit and Run (Victim Died)" carries). Applied
# here, after parsing, so a regeneration keeps the deviation
# instead of silently restoring the spike.
REVOKE_OVERRIDES = {"(F)Hit and Run (Victim Injured)": 100}
for d in charges:
    if d["name"] in REVOKE_OVERRIDES:
        d["revoke"] = REVOKE_OVERRIDES[d["name"]]
for d in charges:
    if not (0 < d["fine"] <= 2_000_000):
        fail(f"{d['name']}: fine out of model range")
    if not (0 <= d["jmin"] <= 32767) or d["jmax"] > 32767:
        fail(f"{d['name']}: jail range out of int16 model range")

# ---------------- Citations ----------------
root = ET.parse(SRC / "CompuLite" / "Citations.xml").getroot()
cit_groups = []
citations = []
for g in root.findall("CitationGroup"):
    items = []
    for c in g.findall("Citation"):
        a = c.attrib
        name = a.get("name")
        if not name:
            fail("citation without a name")
        fine = num(a, "fine", name, required=True)
        d = dict(name=name, group=len(cit_groups), fine=fine,
                 arrestable=1 if a.get("arrestable") == "true" else 0)
        items.append(d)
        citations.append(d)
    cit_groups.append((g.attrib["name"], items))
if len(cit_groups) != 9 or len(citations) != 118:
    fail(f"citations: got {len(citations)} in {len(cit_groups)} groups, "
         "expected 118 in 9")

# ---------------- Item pools ----------------
def items(fn):
    root = ET.parse(SRC / "StopThePed" / fn).getroot()
    out = []
    for sev, tag in enumerate(("RedItems", "YellowItems", "GreenItems")):
        cat = root.find(tag)
        if cat is None:
            fail(f"{fn}: missing {tag}")
        for it in cat.findall("Item"):
            text = (it.text or "").strip()
            if not text:
                fail(f"{fn}: empty item in {tag}")
            out.append((text, sev, len(out)))
    tiers = [sum(1 for _, s, _ in out if s == t) for t in range(3)]
    return out, tiers


pat_items, pat_tiers = items("PatDownItems.xml")
veh_items, veh_tiers = items("VehicleItems.xml")
if len(pat_items) != 63 or len(veh_items) != 98:
    fail(f"items: pat={len(pat_items)} veh={len(veh_items)}, "
         "expected 63 / 98")

# ---------------- Section 19 mapping ----------------
# The Traffic Policer offence table (PHASE3-PULLOVER.md section
# 19) files into this backend under the closest Lucianboi
# citation, by name/tier. Authored here so a data shift breaks
# the build loudly: each entry asserts the citation at the index
# carries the expected name fragment. The case records the
# section 19 offence's OWN fine (the fine actually issued — the
# stop's behaviour is unchanged); the citation index names what
# it was filed as.
OFFENCE_MAP = [
    # (section 19 offence, citation index, expected name fragment)
    ("Speeding - Under 15 Over", 15, "Speeding (Between 10-15)"),
    ("Speeding - 15 to 30 Over", 16, "Speeding (Between 16-30)"),
    ("Speeding - 30+ Over", 17, "Speeding (Over 30+)"),
    ("Running a Red Light", 31, "Failure to Stop at a Traffic Signal"),
    ("Careless Driving", 24, "Careless Driving"),
    ("Reckless Driving", 42, "Reckless Driving"),
    ("No Seatbelt", 48, "Safety Belt Violation"),
    ("Using a Mobile Phone", 37, "Telecommunications Device"),
    ("DUI - Alcohol", 45, "Driving under the Influence"),
    ("DUI - Drugs", 45, "Driving under the Influence"),
    ("Driving Unlicensed", 63, "No Drivers License"),
    ("Expired Licence", 61, "Expired Drivers License"),
    ("Driving While Suspended", 44, "DWLS/R With Knowlege"),
    ("No Insurance", 55, "Failure to Present/No Insurance"),
    ("Expired Registration", 59, "Expired Registration"),
]
if len(OFFENCE_MAP) != 15:
    fail("offence map must cover all 15 section 19 offences")
for off, idx, frag in OFFENCE_MAP:
    if frag not in citations[idx]["name"]:
        fail(f"offence map: {off} -> [{idx}] is "
             f"{citations[idx]['name']!r}, expected fragment {frag!r}")

# ---------------- Emit ----------------
L = []
L.append("// Single-definition tables (inline) - see docs/TABLES.md.")
L.append("// GENERATED by tools/gen_compulite_tables.py from")
L.append("// Lucianboi's \"CompuLite Charge and Citation Update\" pack")
L.append("// (Charges.xml / Citations.xml / StopThePed item pools) —")
L.append("// do not edit by hand; re-run the generator. Counts are")
L.append("// the pack's own: 255 charges in 22 groups, 118 citations")
L.append("// in 9 groups, 63 pat-down items, 98 vehicle items.")
L.append("//")
L.append("// Charge model: fine = the MAXIMUM fine in dollars")
L.append("// (fine_k x 1000 where the pack used fine_k); jail range")
L.append("// in months (year ranges converted x12); jailMax = -1 is")
L.append("// a life maximum. suspChance = -1 marks a non-traffic")
L.append("// charge (no license consequences); traffic charges carry")
L.append("// suspChance / suspMin / suspMax (months) / revokeChance.")
L.append("// Item severity: 0 Red, 1 Yellow, 2 Green (the pack's")
L.append("// tiers, stored in tier order); the draw counts cover")
L.append("// Red+Yellow, the tiers a search reports as a find.")
L.append("#pragma once")
L.append("")
L.append("struct ClChargeDef {")
L.append("    const char* name;")
L.append("    int32_t fine;      // maximum fine, dollars")
L.append("    int16_t group;     // kClChargeGroups index")
L.append("    int16_t probation; // percent")
L.append("    int16_t jailMin;   // months")
L.append("    int16_t jailMax;   // months, -1 = life")
L.append("    int16_t suspChance;  // percent, -1 = not traffic")
L.append("    int16_t suspMin;     // months")
L.append("    int16_t suspMax;     // months")
L.append("    int16_t revokeChance; // percent")
L.append("};")
L.append("struct ClCitationDef {")
L.append("    const char* name;")
L.append("    int32_t fine; // dollars")
L.append("    int16_t group;")
L.append("    int16_t arrestable;")
L.append("};")
L.append("struct ClItemDef {")
L.append("    const char* name;")
L.append("    int16_t sev; // 0 Red, 1 Yellow, 2 Green")
L.append("};")
L.append("")
L.append(f"constexpr int32_t kClChargeCount = {len(charges)};")
L.append(f"constexpr int32_t kClChargeGroupCount = {len(charge_groups)};")
L.append("inline constexpr const char* kClChargeGroups[kClChargeGroupCount] = {")
for name, _ in charge_groups:
    L.append(f"    {cstr(name)},")
L.append("};")
L.append("inline constexpr int32_t kClChargeGroupFirst[kClChargeGroupCount + 1] = {")
firsts, acc = [], 0
for _, items_ in charge_groups:
    firsts.append(acc)
    acc += len(items_)
firsts.append(acc)
L.append("    " + ", ".join(str(v) for v in firsts) + "};")
L.append("inline constexpr ClChargeDef kClCharges[kClChargeCount] = {")
for d in charges:
    if d["name"] in REVOKE_OVERRIDES:
        L.append("    // DEVIATION from the pack (his pick "
                 "2026-11-14, Decision")
        L.append("    // 6): the pack carries revokeChance 500 "
                 "here, which the")
        L.append("    // consumer clamps to always-revoke; the "
                 "row carries 100")
        L.append("    // instead — the normal felony revoke "
                 "rate (the modal")
        L.append("    // value among the table's traffic "
                 "felonies, and the rate")
        L.append("    // its own sibling \"(F)Hit and Run "
                 "(Victim Died)\" carries).")
        L.append("    // tools/gen_compulite_tables.py applies "
                 "the same override,")
        L.append("    // so a regeneration keeps it.")
    L.append(f"    {{{cstr(d['name'])}, {d['fine']}, {d['group']}, "
             f"{d['probation']}, {d['jmin']}, {d['jmax']}, {d['susp']}, "
             f"{d['smin']}, {d['smax']}, {d['revoke']}}},")
L.append("};")
L.append("")
L.append(f"constexpr int32_t kClCitationCount = {len(citations)};")
L.append(f"constexpr int32_t kClCitationGroupCount = {len(cit_groups)};")
L.append("inline constexpr const char* kClCitationGroups[kClCitationGroupCount] = {")
for name, _ in cit_groups:
    L.append(f"    {cstr(name)},")
L.append("};")
L.append("inline constexpr int32_t kClCitationGroupFirst[kClCitationGroupCount + 1] = {")
firsts, acc = [], 0
for _, items_ in cit_groups:
    firsts.append(acc)
    acc += len(items_)
firsts.append(acc)
L.append("    " + ", ".join(str(v) for v in firsts) + "};")
L.append("inline constexpr ClCitationDef kClCitations[kClCitationCount] = {")
for d in citations:
    L.append(f"    {{{cstr(d['name'])}, {d['fine']}, {d['group']}, "
             f"{d['arrestable']}}},")
L.append("};")
L.append("")
L.append(f"constexpr int32_t kClPatItemCount = {len(pat_items)};")
L.append(f"constexpr int32_t kClPatDrawCount = "
         f"{pat_tiers[0] + pat_tiers[1]}; // Red+Yellow")
L.append("inline constexpr ClItemDef kClPatItems[kClPatItemCount] = {")
for text, sev, _ in pat_items:
    L.append(f"    {{{cstr(text)}, {sev}}},")
L.append("};")
L.append(f"constexpr int32_t kClVehItemCount = {len(veh_items)};")
L.append(f"constexpr int32_t kClVehDrawCount = "
         f"{veh_tiers[0] + veh_tiers[1]}; // Red+Yellow")
L.append("inline constexpr ClItemDef kClVehItems[kClVehItemCount] = {")
for text, sev, _ in veh_items:
    L.append(f"    {{{cstr(text)}, {sev}}},")
L.append("};")
L.append("")
L.append("// The section 19 Traffic Policer offences (the offence id")
L.append("// IS the index, as in main.cpp's kOffences) filed into")
L.append("// this backend: the Lucianboi citation each offence is")
L.append("// recorded as (closest by name/tier; DUI - Drugs shares")
L.append("// the pack's single DUI citation). The recorded fine is")
L.append("// the offence's own — the stop's behaviour is unchanged.")
L.append("inline constexpr int32_t kClOffenceCitation[15] = {")
L.append("    " + ", ".join(str(idx) for _, idx, _ in OFFENCE_MAP) + "};")
L.append("")

OUT.write_text("\n".join(L) + "\n")
print(f"wrote {OUT}: charges {len(charges)}/{len(charge_groups)} groups, "
      f"citations {len(citations)}/{len(cit_groups)} groups, "
      f"pat items {len(pat_items)} (draw {pat_tiers[0] + pat_tiers[1]}), "
      f"veh items {len(veh_items)} (draw {veh_tiers[0] + veh_tiers[1]})")
