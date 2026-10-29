#!/usr/bin/env python3
"""Generate src/uniform_tables.h — the ORIGINAL LSPDNX uniform
selection, converted from the original sources.

Source of truth (StarkillerVv's working tree, final original
build): ~/workspace/lspdfr-nx/upstream/source/ — byte-identical
to this project's reference/original-build/ snapshot. NOT the
LSPDFR outfits.xml catalog (that stays parked, his correction
2026-10-19 17:01: "No.. not lspdfr, lspdnx").

Recovered from:
  lspdnx/the original    LSPDNX_UNIFORM_MODEL (the 9-model picker,
                    :23-38), LSPDNX_CHAR_MODEL +
                    LSPDNX_CHAR_SYNC_INDEX (the character
                    creator's agency x gender map, :486-527),
                    LSPDNX_CHAR_APPLY (the component/prop
                    slots + clamp rules, :529-584),
                    LSPDNX_CHAR_NUDGE (wrap ranges, -1 = None
                    slots, :589-672)
  lspdnx/the original    LSPDNX_DRAW_UNIFORM_ROWS (display names,
                    :577-596) + the submenu-1 descriptions
                    (:405-417)
  lspdnx/the original the g_char_* defaults (:33-41)

Component/prop ids are numeric in this project; the original names
them by dev_ng enum. Id table verified against dev_ng
commands_ped.sch:284 (ANCHOR_HEAD = 0) and :297-308
(PED_COMP_HEAD = 0 ... PED_COMP_JBIB = 11) on 2026-10-19.

Model hashes are JOAAT of the lowercase model name; each is
asserted against independent in-tree data before emission:
the kPedGenders comment names in src/dutyflow_tables.h cover
8 of the 9; s_f_y_cop_01 is pinned to 0x15F8700D (its hash in
kCharPresets — the Jessica Smith / Desiree Huber presets).
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SC = Path.home() / "workspace/lspdfr-nx/upstream/source"
OUT = ROOT / "src/uniform_tables.h"

duty = (SC / "lspdnx/the original").read_text()
menu = (SC / "lspdnx/the original").read_text()
globals_sc = (SC / "lspdnx/the original").read_text()
# the ped-gender table (name comments) lives in the parked
# header since the LSPDFR catalog's removal — it is still the
# in-tree authority for these models' hashes
shipped = (ROOT / "src/parked/outfits_parked.h").read_text()


def joaat(name: str) -> int:
    h = 0
    for ch in name.lower().encode():
        h = (h + ch) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h & 0xFFFFFFFF


def func_body(text: str, header: str) -> str:
    i = text.index(header)
    j = text.index("ENDFUNC", i) if "FUNC" in header else text.index("ENDPROC", i)
    return text[i:j]


# ---- the 9-model picker (the original LSPDNX_UNIFORM_MODEL) --------------------
body = func_body(duty, "FUNC MODEL_NAMES LSPDNX_UNIFORM_MODEL")
picker = {}
for case, model in re.findall(r"CASE (\d+) RETURN (\w+)", body):
    picker[int(case)] = model
assert sorted(picker) == list(range(9)), picker

# ---- display names (the original LSPDNX_DRAW_UNIFORM_ROWS) ---------------------
body = func_body(menu, "PROC LSPDNX_DRAW_UNIFORM_ROWS")
names = {}
for case, name in re.findall(r'CASE (\d+) LSPDNX_ROW\(y, "([^"]+)"', body):
    names[int(case)] = name
assert sorted(names) == list(range(9)), names

# ---- descriptions (the original, the submenu-1 block) ---------------------------
i = menu.index('g_selected_description = "Standard LSPD patrol officer."')
i = menu.rindex("\n", 0, i)  # the CASE 0 line's start
descs = {}
for case, desc in re.findall(
        r'CASE (\d+) g_selected_description = "([^"]+)"', menu[i:i + 1100]):
    if int(case) not in descs:
        descs[int(case)] = desc
assert sorted(descs) == list(range(9)), descs
assert descs[0] == "Standard LSPD patrol officer."

# ---- creator map (the original LSPDNX_CHAR_MODEL) -------------------------------
body = func_body(duty, "FUNC MODEL_NAMES LSPDNX_CHAR_MODEL")
blocks = re.split(r"IF g_char_agency = (\d+)", body)
# blocks: [prefix, agency, text, agency, text, ...]; the last
# agency (5, SWAT) is the function's fallthrough RETURN.
char_map = {}
for k in range(1, len(blocks) - 1, 2):
    agency = int(blocks[k])
    text = blocks[k + 1]
    female = re.search(r"IF g_char_gender = 1 RETURN (\w+)", text)
    male = re.search(r"RETURN (\w+)", text.replace(
        female.group(0), "") if female else text)
    char_map[agency] = (male.group(1), female.group(1) if female else male.group(1))
tail = re.findall(r"RETURN (\w+)", body)
char_map[5] = (tail[-1], tail[-1])
assert sorted(char_map) == list(range(6)), char_map
by_model = {m: i for i, m in picker.items()}
char_idx = {a: (by_model[m], by_model[f]) for a, (m, f) in char_map.items()}
female_ok = {a: int(char_map[a][0] != char_map[a][1]) for a in char_map}

# agency display names + creator row labels (the original
# LSPDNX_CHAR_LABEL; row 7's label sits on its own line)
body = func_body(duty, "PROC LSPDNX_CHAR_LABEL")
agencies = ["LSPD", "LSSD", "SAHP", "SAPR", "FIB", "SWAT"]
for a, name in enumerate(agencies):
    assert f'value = "{name}"' in body or (a == 0 and '"LSPD"' in body), name
row_labels = {}
for row, name in re.findall(
        r'IF row = (\d+)\s*\n?\s*name = "([^"]+)"', body):
    row_labels[int(row)] = name

# ---- slots (the original LSPDNX_CHAR_APPLY + LSPDNX_CHAR_NUDGE) ------------------
PED_COMP = {"PED_COMP_HEAD": 0, "PED_COMP_BERD": 1, "PED_COMP_HAIR": 2,
            "PED_COMP_TORSO": 3, "PED_COMP_LEG": 4, "PED_COMP_HAND": 5,
            "PED_COMP_FEET": 6, "PED_COMP_TEETH": 7, "PED_COMP_SPECIAL": 8,
            "PED_COMP_SPECIAL2": 9, "PED_COMP_DECL": 10, "PED_COMP_JBIB": 11}
body = func_body(duty, "PROC LSPDNX_CHAR_APPLY")
apply_slots = re.findall(
    r"SET_PED_COMPONENT_VARIATION\(ped, (PED_COMP_\w+), (g_char_\w+)", body)
assert len(apply_slots) == 6, apply_slots
assert "SET_PED_PROP_INDEX(ped, ANCHOR_HEAD, g_char_prop" in body
assert "CLEAR_PED_PROP(ped, ANCHOR_HEAD)" in body

nudge = func_body(duty, "PROC LSPDNX_CHAR_NUDGE")
none_vars = set()
for var in ("g_char_acc", "g_char_gear", "g_char_insig", "g_char_prop"):
    assert f"IF {var} < -1" in nudge, var
    none_vars.add(var)
var_label = {"g_char_head": row_labels[2], "g_char_arms": row_labels[3],
             "g_char_acc": row_labels[4], "g_char_gear": row_labels[5],
             "g_char_insig": row_labels[6], "g_char_prop": row_labels[7]}

# locker slot order: Top (JBIB — the uniform variant, applied
# first in CHAR_APPLY's set and the duty path's own variation)
# then the creator's rows in their order.
slot_defs = [("PED_COMP_JBIB", "g_char_top", "Top", 0)]
for enum, var in apply_slots:
    if enum == "PED_COMP_JBIB":
        continue
    slot_defs.append((enum, var, var_label[var], int(var in none_vars)))
slot_defs.append(("ANCHOR_HEAD", "g_char_prop", var_label["g_char_prop"], 1))
assert len(slot_defs) == 7, slot_defs

# ---- defaults (the original) --------------------------------------------------
defaults = {}
for var, val in re.findall(r"INT (g_char_\w+) = (-?\d+)", globals_sc):
    defaults[var] = int(val)
slot_defaults = [defaults[var] for _, var, _, _ in slot_defs]

# ---- hash verification -------------------------------------------------------
known = {}
for h, name in re.findall(r"\{(0x[0-9A-F]+)u, \d+\}, // (\w+)",
                          shipped):
    known[name] = int(h, 16)
known["s_f_y_cop_01"] = 0x15F8700D  # kCharPresets (see docstring)
for idx, model in picker.items():
    want = known[model.lower()]
    got = joaat(model)
    assert got == want, (model, hex(got), hex(want))

# ---- emit ---------------------------------------------------------------------
L = []
L.append("// Single-definition tables (inline) - see docs/TABLES.md.")
L.append("#pragma once")
L.append("// Uniform tables — GENERATED by tools/gen_uniform_tables.py")
L.append("// from the ORIGINAL LSPDNX original sources")
L.append("// (~/workspace/lspdfr-nx/upstream/source — byte-identical")
L.append("// to this project's reference/original-build/ snapshot).")
L.append("// Do not hand-edit; re-run the generator.")
L.append("//")
L.append("// The original build's outfit selection, restored")
L.append("// into this project's Police Locker 2026-10-19 at")
L.append("// StarkillerVv's order — his correction the same day:")
L.append("// the source is the original LSPDNX (this data), NOT")
L.append("// the LSPDFR outfits.xml catalog (which stays parked in")
L.append("// src/parked/outfits_parked.h).")
L.append("//")
L.append("// Sources: the original LSPDNX_UNIFORM_MODEL (the picker),")
L.append("// LSPDNX_CHAR_MODEL / LSPDNX_CHAR_SYNC_INDEX (the")
L.append("// creator's agency x gender map), LSPDNX_CHAR_APPLY")
L.append("// (slots + clamps), LSPDNX_CHAR_NUDGE (wrap ranges);")
L.append("// the original LSPDNX_DRAW_UNIFORM_ROWS (names) + submenu-1")
L.append("// descriptions; the original g_char_* defaults.")
L.append("// Component ids are dev_ng's PED_COMPONENT enum")
L.append("// (commands_ped.sch:297-308; ANCHOR_HEAD = 0 at :284),")
L.append("// verified 2026-10-19. Model hashes are JOAAT, each")
L.append("// asserted by the generator against in-tree data.")
L.append("")
L.append("#include <stdint.h>")
L.append("")
L.append("// ---- the uniform picker (the original, lines 23-38) ---------------------------")
L.append("struct UniformDef {")
L.append("    const char* name;  // the original's row label")
L.append("    const char* desc;  // the original's submenu description")
L.append("    uint32_t model;    // the uniform's ped model")
L.append("};")
L.append("inline const UniformDef kUniforms[] = {")
for i in range(9):
    L.append(f'    {{"{names[i]}", "{descs[i]}", 0x{joaat(picker[i]):08X}u}},'
             f" // {picker[i]}")
L.append("};")
L.append(f"static const int32_t kUniformCount = {len(picker)};")
L.append("")
L.append("// ---- the character creator's agency x gender map ------------------")
L.append("// the original LSPDNX_CHAR_MODEL, resolved through the picker")
L.append("// (LSPDNX_CHAR_SYNC_INDEX states the same map in indices).")
L.append("// Agencies: 0 LSPD, 1 LSSD, 2 SAHP, 3 SAPR, 4 FIB, 5 SWAT.")
L.append("// Gender exists only where the agency has a female model")
L.append("// (SAHP / FIB / SWAT force male — both columns equal).")
L.append("inline const int32_t kCharMap[6][2] = {")
for a in range(6):
    m, f = char_idx[a]
    L.append(f"    {{{m}, {f}}}, // {agencies[a]}")
L.append("};")
L.append("inline const int32_t kCharFemaleOk[6] = {")
L.append("    " + ", ".join(str(female_ok[a]) for a in range(6)) + "};")
L.append("")
L.append("// ---- the creator's component/prop slots -----------------------------")
L.append("// Locker row order: Top first (PED_COMP_JBIB — the duty")
L.append("// uniform's shirt/badge variation, LSPDNX_APPLY_UNIFORM_")
L.append("// VARIANT's slot), then the creator's rows in their own")
L.append("// order (Head / Arms / Accessories / Gear / Insignia /")
L.append("// Props). kind: 0 = component, 1 = prop anchor. allowNone")
L.append("// = the slot's range includes -1 (\"None\"): the -1 slots")
L.append("// are skipped at apply for components and CLEAR the prop")
L.append("// (the original LSPDNX_CHAR_APPLY verbatim).")
L.append("struct CharSlotDef {")
L.append("    const char* label;")
L.append("    int32_t kind, id, allowNone;")
L.append("};")
L.append("inline const CharSlotDef kCharSlots[] = {")
for enum, var, label, none in slot_defs:
    cid = 0 if enum == "ANCHOR_HEAD" else PED_COMP[enum]
    kind = 1 if enum == "ANCHOR_HEAD" else 0
    L.append(f'    {{"{label}", {kind}, {cid}, {none}}}, // {enum} ({var})')
L.append("};")
L.append(f"static const int32_t kCharSlotCount = {len(slot_defs)};")
L.append("// The g_char_* defaults (the original, lines 35-41), same order.")
L.append("inline const int32_t kCharDefaults[] = {")
L.append("    " + ", ".join(str(v) for v in slot_defaults) + "};")
L.append("")

OUT.write_text("\n".join(L))
print(f"wrote {OUT}: {len(picker)} uniforms, creator map 6x2, "
      f"{len(slot_defs)} slots, defaults {slot_defaults}")
