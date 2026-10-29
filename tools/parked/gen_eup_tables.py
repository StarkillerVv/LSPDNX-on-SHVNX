#!/usr/bin/env python3
# PARKED 2026-10-21 with the EUP locker (StarkillerVv's
# order): this generator is out of the shipped tree. It is
# byte-identical to the tools/ copy that generated the
# catalog, apart from this banner. Before running it, move
# it back to tools/gen_eup_tables.py — its ROOT is resolved
# relative to tools/ and it writes src/eup_tables.h (the
# tables' shipped home; the parked copy lives at
# src/parked/eup_tables_parked.h). Inputs: the LSPDFR 0.4.9
# decomp XMLs + the EUP packs under
# ~/workspace/lspdnx_dlcs/police-dlc/source/ (see the
# docstring below).
"""Generate src/eup_tables.h — the EUP outfit catalog, baked
from the LSPDFR outfit XMLs (EUP Locker Stage 1, 2026-10-20;
governing spec docs/EUP-LOCKER-PREP.md).

Sources (read-only; the two packs are read through zipfile,
never extracted into the tree):
  * LSPDFR defaults (~/workspace/lspdfr049-decompiled/data/):
      outfits.xml            -> file 0 "LSPDFR Default"
      cop_presets_outfits.xml -> file 1 "LSPDFR Presets"
  * EUP Law & Order 8.3 (~/workspace/lspdnx_dlcs/police-dlc/
    source/EUP_L_O_8.3_LML_Package.zip), inside
    EUP_L&O_Public/content/configs/lspdfr/data/custom/:
      outfits_<agency>_eup.xml x 18 -> files 2..19 in the
      order LSPD, LSSD, BCSO, SAHP, SASP, SASPA, FIB, DOA,
      IAA, NOOSE, NYSP, LSPP, DPPD, RHPD, LSIA, Medics,
      Fire, Army.
  * EUP Serve & Rescue 1.5 (590900970_EUPSR1.5.oiv, a zip):
    scanned for XML outfit definitions. FINDING (verified
    2026-10-20): none exist — the package carries only its
    assembly/content/setup XML plus the two component-ped
    RPFs — so S&R contributes 0 catalog entries (L&O's own
    medics/fire files already carry the service sets). The
    generator fails loudly if S&R outfit XML ever appears,
    per the build order (report instead of improvising).

Parsing: Outfit(Name, ScriptName) -> Variation(Name,
ScriptName, Base, Gender, Components(id, drawable, texture),
Props(id, drawable, texture)). A value may be a multi-value
spec ("0-4", "0,3-5" — seen in textures): the LOW end (the
first integer) is taken and the spec is counted in the census.
<Base> chains resolve WITHIN the same outfit by ScriptName
(recursive, cycle-safe): the resolved variation is the base's
components/props overridden per component id / prop anchor by
the child's own rows. Gender = own <Gender>, else the base's
(resolved the same way), else the ScriptName prefix (m_/f_),
else male (0 = male, 1 = female).

Source typo handled explicitly: in outfits_lspp_eup.xml the
three "Officer III+1" variations (Class A/B/C) name a Base
"m_ofc_31" that no variation in the outfit carries (their own
ScriptName is "m_senior"; every other agency's III+1 names
itself m_ofc_31 with Base m_base). A Base that does not
resolve falls back to the outfit's gender root (m_base /
f_base) and is counted as a base fallback in the census —
for these three the result is identical either way, because
the missing link's only override (component 10) is the very
slot the child itself overrides. Any Base still unresolved
after the fallback fails the generator loudly.

Asserts (fail loudly): files == 20; L&O outfits == 134
exactly; unresolved bases == 0; component ids in 0..11;
prop ids in 0..7; every outfit/variation has a non-empty
name (falling back to ScriptName).
"""

import re
import sys
import zipfile
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "src/eup_tables.h"
DECOMP = Path.home() / "workspace/lspdfr049-decompiled/data"
LO_ZIP = (Path.home() / "workspace/lspdnx_dlcs/police-dlc/source/"
          "EUP_L_O_8.3_LML_Package.zip")
SR_OIV = (Path.home() / "workspace/lspdnx_dlcs/police-dlc/source/"
          "590900970_EUPSR1.5.oiv")
LO_PREFIX = "EUP_L&O_Public/content/configs/lspdfr/data/custom/"

# (display name, source kind, source key) in file-table order.
FILES = [
    ("LSPDFR Default", "disk", "outfits.xml"),
    ("LSPDFR Presets", "disk", "cop_presets_outfits.xml"),
    ("LSPD", "zip", "lspd"), ("LSSD", "zip", "lssd"),
    ("BCSO", "zip", "bcso"), ("SAHP", "zip", "sahp"),
    ("SASP", "zip", "sasp"), ("SASPA", "zip", "saspa"),
    ("FIB", "zip", "fib"), ("DOA", "zip", "doa"),
    ("IAA", "zip", "iaa"), ("NOOSE", "zip", "noose"),
    ("NYSP", "zip", "nysp"), ("LSPP", "zip", "lspp"),
    ("DPPD", "zip", "dppd"), ("RHPD", "zip", "rhpd"),
    ("LSIA", "zip", "lsia"), ("Medics", "zip", "medics"),
    ("Fire", "zip", "fire"), ("Army", "zip", "army"),
]

census_range = 0        # multi-value specs (all in textures)
census_range_dash = 0   #   of which "a-b" ranges
census_range_comma = 0  #   of which comma lists


def parse_value(raw):
    """One XML attribute value -> int; a multi-value spec
    ("0-4", "0,3-5") yields its low end (first integer)."""
    global census_range, census_range_dash, census_range_comma
    s = raw.strip()
    if re.fullmatch(r"-?\d+", s):
        return int(s)
    m = re.match(r"-?\d+", s)
    assert m, f"unparseable value {raw!r}"
    census_range += 1
    if "," in s:
        census_range_comma += 1
    else:
        census_range_dash += 1
    return int(m.group(0))


def parse_rows(var_el, tag, item_tag, id_lo, id_hi, what):
    rows = {}
    holder = var_el.find(tag)
    if holder is None:
        return rows
    for el in holder.findall(item_tag):
        cid = parse_value(el.get("id"))
        assert id_lo <= cid <= id_hi, \
            f"{what} id {cid} out of {id_lo}..{id_hi}"
        rows[cid] = (parse_value(el.get("drawable")),
                     parse_value(el.get("texture")))
    return rows


def text_of(el, tag):
    t = el.findtext(tag)
    return t.strip() if t and t.strip() else None


class Variation:
    def __init__(self, el):
        self.name = text_of(el, "Name")
        self.script = text_of(el, "ScriptName")
        self.base = text_of(el, "Base")
        g = text_of(el, "Gender")
        self.gender = None
        if g is not None:
            gl = g.lower()
            assert gl in ("male", "female"), f"gender {g!r}"
            self.gender = 0 if gl == "male" else 1
        self.comps = parse_rows(el, "Components", "Component",
                                0, 11, "component")
        self.props = parse_rows(el, "Props", "Prop", 0, 7, "prop")


def resolve_outfit(variations, outfit_name):
    """Return (resolved rows per variation, unresolved count,
    fallback count). Each resolved row: (gender, comps dict,
    props dict)."""
    by_script = {}
    for v in variations:
        if v.script and v.script not in by_script:
            by_script[v.script] = v  # first wins: the duplicate
            # "emt_jacket" leaves (medics) are never a Base
            # target, so the choice is unobservable.
    resolved = {}
    unresolved = 0
    fallbacks = 0

    def resolve(v, stack):
        key = id(v)
        if key in resolved:
            return resolved[key]
        assert key not in stack, \
            f"base cycle in outfit {outfit_name!r} at {v.script!r}"
        stack = stack | {key}
        comps, props, gender = {}, {}, v.gender
        base_name = v.base
        base = by_script.get(base_name) if base_name else None
        if base_name and base is None:
            # Gender-root fallback (the LSPP m_ofc_31 typo,
            # see the module docstring).
            root = None
            if v.gender == 1 or (v.script and
                                 v.script.startswith("f_")) or \
                    base_name.startswith("f_"):
                root = "f_base"
            elif v.gender == 0 or (v.script and
                                   v.script.startswith("m_")) or \
                    base_name.startswith("m_"):
                root = "m_base"
            if root and root in by_script:
                base = by_script[root]
                nonlocal_fallback()
            else:
                nonlocal_unresolved()
        if base is not None:
            b_gender, b_comps, b_props = resolve(base, stack)
            comps.update(b_comps)
            props.update(b_props)
            if gender is None:
                gender = b_gender
        comps.update(v.comps)
        props.update(v.props)
        if gender is None:
            if v.script and v.script.startswith("f_"):
                gender = 1
            else:
                gender = 0  # m_ prefix, or the male default
        out = (gender, comps, props)
        resolved[key] = out
        return out

    # nonlocal counters via a mutable cell (resolve is nested).
    def nonlocal_fallback():
        nonlocal fallbacks
        fallbacks += 1

    def nonlocal_unresolved():
        nonlocal unresolved
        unresolved += 1

    rows = [resolve(v, frozenset()) for v in variations]
    return rows, unresolved, fallbacks


def load_root(kind, key, lo_zip):
    if kind == "disk":
        return ET.parse(DECOMP / key).getroot()
    return ET.fromstring(lo_zip.read(f"{LO_PREFIX}outfits_{key}_eup.xml"))


def scan_serve_and_rescue():
    """Return (xml files scanned, outfit definitions found)."""
    z = zipfile.ZipFile(SR_OIV)
    xmls = [n for n in z.namelist() if n.lower().endswith(".xml")]
    found = 0
    for n in xmls:
        data = z.read(n)
        if b"<Outfit" in data or b"<Variation" in data:
            found += 1
    return len(xmls), found


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    sr_xmls, sr_outfits = scan_serve_and_rescue()
    print(f"Serve & Rescue: scanned {sr_xmls} XML files in the "
          f".oiv, outfit definitions found = {sr_outfits} "
          f"(package carries RPFs only) -> 0 catalog entries")
    assert sr_outfits == 0, \
        "S&R outfit XML found — stop and report, do not improvise"

    lo_zip = zipfile.ZipFile(LO_ZIP)
    files = []      # display names
    outfits = []    # (file idx, name)
    variations = []  # (outfit idx, name, gender, comps, props)
    per_file = []
    total_unresolved = 0
    total_fallbacks = 0

    for file_idx, (disp, kind, key) in enumerate(FILES):
        root = load_root(kind, key, lo_zip)
        o_count = 0
        v_count = 0
        for o_el in root.findall("Outfit"):
            o_name = text_of(o_el, "Name") or text_of(o_el, "ScriptName")
            assert o_name, f"file {disp}: outfit with no name"
            vars_el = o_el.find("Variations")
            raw_vars = ([Variation(v) for v in
                         vars_el.findall("Variation")]
                        if vars_el is not None else [])
            rows, unres, fb = resolve_outfit(raw_vars, o_name)
            total_unresolved += unres
            total_fallbacks += fb
            outfit_idx = len(outfits)
            outfits.append((file_idx, o_name))
            o_count += 1
            for v, (gender, comps, props) in zip(raw_vars, rows):
                v_name = v.name or v.script
                assert v_name, \
                    f"file {disp} outfit {o_name}: variation with no name"
                variations.append((outfit_idx, v_name, gender,
                                   comps, props))
                v_count += 1
        files.append(disp)
        per_file.append((disp, o_count, v_count))

    assert len(files) == 20, len(files)
    lo_outfits = sum(c for _, c, _ in per_file[2:])
    assert lo_outfits == 134, lo_outfits
    assert total_unresolved == 0, total_unresolved
    default_outfits = per_file[0][1] + per_file[1][1]
    default_vars = per_file[0][2] + per_file[1][2]
    lo_vars = sum(c for _, _, c in per_file[2:])

    # Flatten the resolved rows.
    comp_rows = []
    prop_rows = []
    var_rows = []
    for outfit_idx, name, gender, comps, props in variations:
        cs = sorted(comps.items())
        ps = sorted(props.items())
        var_rows.append((outfit_idx, name, gender,
                         len(comp_rows), len(cs),
                         len(prop_rows), len(ps)))
        for cid, (d, t) in cs:
            comp_rows.append((cid, d, t))
        for aid, (d, t) in ps:
            prop_rows.append((aid, d, t))

    print("EUP catalog census:")
    print(f"  files = {len(files)}")
    for disp, oc, vc in per_file:
        print(f"    {disp}: outfits={oc} variations={vc}")
    print(f"  defaults: outfits={default_outfits} "
          f"variations={default_vars}")
    print(f"  L&O: outfits={lo_outfits} variations={lo_vars}")
    print(f"  totals: outfits={len(outfits)} "
          f"variations={len(variations)} comps={len(comp_rows)} "
          f"props={len(prop_rows)}")
    print(f"  range-texture values (low end taken) = {census_range} "
          f"(dash ranges {census_range_dash}, comma lists "
          f"{census_range_comma})")
    print(f"  base fallbacks (gender root) = {total_fallbacks}; "
          f"unresolved bases = {total_unresolved}")

    L = []
    L.append("#pragma once")
    L.append("// EUP outfit tables — GENERATED by "
             "tools/gen_eup_tables.py")
    L.append("// from the LSPDFR outfit XMLs: the LSPDFR 0.4.9")
    L.append("// defaults (outfits.xml + cop_presets_outfits.xml,")
    L.append("// ~/workspace/lspdfr049-decompiled/data/) and the")
    L.append("// 18 custom outfits_*_eup.xml files inside EUP Law")
    L.append("// & Order 8.3's LML package zip (read via zipfile,")
    L.append("// never extracted). Do not hand-edit; re-run the")
    L.append("// generator. Spec: docs/EUP-LOCKER-PREP.md (EUP")
    L.append("// Locker Stage 1, built 2026-10-20).")
    L.append("//")
    L.append("// Every variation is FULLY RESOLVED at bake time:")
    L.append("// <Base> chains (within the same outfit, by")
    L.append("// ScriptName) are folded in — a resolved row is the")
    L.append("// base's components/props overridden per component")
    L.append("// id / prop anchor by the child's own rows. Gender:")
    L.append("// own <Gender>, else the base's, else the ScriptName")
    L.append("// prefix (m_/f_), else male. Multi-value texture")
    L.append(f"// specs (\"a-b\" / comma lists, {census_range} of them)")
    L.append("// contribute their low end. The three LSPP")
    L.append("// \"Officer III+1\" variations name a Base m_ofc_31")
    L.append("// that does not exist in their outfit (a source")
    L.append("// typo); they resolve through the outfit's gender")
    L.append("// root (m_base) — identical output, since the")
    L.append("// missing link's only override is the slot the")
    L.append("// child overrides itself.")
    L.append("//")
    L.append("// EUP Serve & Rescue contributes 0 entries: its .oiv")
    L.append(f"// carries no outfit XML ({sr_xmls} XML files scanned,")
    L.append("// 0 outfit definitions — RPFs only); L&O's own")
    L.append("// Medics / Fire files carry the service sets.")
    L.append("")
    L.append("#include <stdint.h>")
    L.append("")
    L.append("struct EupFileDef {")
    L.append("    const char* name;")
    L.append("};")
    L.append("struct EupOutfitDef {")
    L.append("    int32_t file;  // index into kEupFiles")
    L.append("    const char* name;")
    L.append("};")
    L.append("struct EupVariationDef {")
    L.append("    int32_t outfit;  // index into kEupOutfits")
    L.append("    const char* name;")
    L.append("    int32_t gender;  // 0 = male, 1 = female")
    L.append("    int32_t compStart, compCount;  // into kEupComps")
    L.append("    int32_t propStart, propCount;  // into kEupProps")
    L.append("};")
    L.append("struct EupCompDef {")
    L.append("    int32_t id, drawable, texture;  // id 0..11")
    L.append("};")
    L.append("struct EupPropDef {")
    L.append("    int32_t anchor, drawable, texture;  // anchor 0..7;")
    L.append("    // drawable -1 = clear the prop")
    L.append("};")
    L.append("")
    L.append("static const EupFileDef kEupFiles[] = {")
    for name in files:
        L.append(f"    {{{cstr(name)}}},")
    L.append("};")
    L.append(f"static const int32_t kEupFileCount = {len(files)};")
    L.append("")
    L.append("static const EupOutfitDef kEupOutfits[] = {")
    for file_idx, name in outfits:
        L.append(f"    {{{file_idx}, {cstr(name)}}},")
    L.append("};")
    L.append(f"static const int32_t kEupOutfitCount = {len(outfits)};")
    L.append(f"static const int32_t kEupDefaultOutfits = {default_outfits};")
    L.append(f"static const int32_t kEupLoOutfits = {lo_outfits};")
    L.append("")
    L.append("static const EupVariationDef kEupVariations[] = {")
    for outfit_idx, name, gender, cs, cc, ps, pc in var_rows:
        L.append(f"    {{{outfit_idx}, {cstr(name)}, {gender}, "
                 f"{cs}, {cc}, {ps}, {pc}}},")
    L.append("};")
    L.append(f"static const int32_t kEupVariationCount = {len(var_rows)};")
    L.append("")
    L.append("static const EupCompDef kEupComps[] = {")
    for cid, d, t in comp_rows:
        L.append(f"    {{{cid}, {d}, {t}}},")
    L.append("};")
    L.append(f"static const int32_t kEupCompCount = {len(comp_rows)};")
    L.append("")
    L.append("static const EupPropDef kEupProps[] = {")
    for aid, d, t in prop_rows:
        L.append(f"    {{{aid}, {d}, {t}}},")
    L.append("};")
    L.append(f"static const int32_t kEupPropCount = {len(prop_rows)};")
    L.append("")

    OUT.write_text("\n".join(L))
    print(f"wrote {OUT}: {len(files)} files, {len(outfits)} outfits, "
          f"{len(var_rows)} variations, {len(comp_rows)} comps, "
          f"{len(prop_rows)} props")


if __name__ == "__main__":
    sys.exit(main())
