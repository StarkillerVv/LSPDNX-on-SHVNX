# LSPDNX — Table structure (single-definition rule)

Written 2026-10-25, alongside the duplicated-table fix
(base: post-split build `b79e30d9…`, 1,019,904 B →
final: build `71984a4b…`, 921,600 B).

## The rule

Every namespace-scope table array that lives in a header is declared
**`inline`** — `inline constexpr` or `inline const`:

```cpp
// Single-definition tables (inline) - see docs/TABLES.md.
inline constexpr ClChargeDef kClCharges[kClChargeCount] = { … };
```

- `inline` gives the array external linkage. Every translation unit
  (TU) may emit a copy, but the copies are weak/COMDAT: the linker
  keeps exactly **one** and discards the rest. Verified in the final
  ELF: zero duplicated OBJECT symbols of any kind.
- The table stays in the header, stays usable in constant
  expressions, and needs no companion .cpp file and no build.sh
  change. The whole pattern is one keyword.
- **Counts and scalars stay plain `constexpr`** in the header
  (`kClChargeCount`, `kInventoryCount`, `kDoorModelCount`, …).
  They have no storage, so they can never duplicate, and they stay
  available for array bounds and loop limits everywhere.
- The first line of every table header is the banner:
  `// Single-definition tables (inline) - see docs/TABLES.md.`

### Why (the bug this fixes)

Before the split, all tables lived in one TU, so namespace-scope
`constexpr` / `static const` arrays (internal linkage) existed once.
The main.cpp split put the same headers into up to 7 TUs; internal
linkage means **each TU that runtime-reads a table emits its own
private copy**. Measured duplication at the split: **46,588 B** of
extra object data (45,832 B in objects ≥16 B + 756 B of small
loadout arrays), and the NRO grew 892,928 → 1,019,904 B overall.

### How to add a new table

1. Put the array in the appropriate `*_tables.h` (or `names.h` /
   `data_tables.h` / `core.h` if it belongs there), declared
   `inline constexpr` (POD/constexpr-friendly types) or
   `inline const` (types with pointers/relocations).
2. Keep its count as a plain `constexpr` scalar next to it.
3. If the table is generated, the generator must emit the `inline`
   form and the banner line — all ten `tools/gen_*.py` do (see
   below). Never hand-edit a generated header into the old form.
4. **A table that must be writable must never live in a header at
   all** — not as `static`, not as `inline`. Declare it `extern` in
   the header and define it once in one .cpp (the core.h state
   pattern). A writable per-TU copy is split state: a correctness
   bug, not a size issue.

## Pilot verdict — `inline` PROVEN by measurement

Pilot: `compulite_tables.h` (9 arrays: kClCharges, kClCitations,
kClPatItems, kClVehItems, kClChargeGroups, kClCitationGroups,
kClChargeGroupFirst, kClCitationGroupFirst, kClOffenceCitation).

- Final ELF after the pilot: exactly **one** copy of each of the
  9 tables. (Object files still carry weak COMDAT copies pre-link;
  object-level census tools count those, so the ground truth is the
  final ELF symbol count + NRO size, not per-object counts.)
- NRO 1,019,904 → 1,003,520 B on the pilot alone.
- No fallback was needed: the toolchain + linker script merge
  inline/COMDAT data correctly — no duplicate-symbol errors, no
  link noise, gates green. The `extern` + companion-.cpp fallback
  was therefore not used for any table.

## Census (measured pre-fix, object symbols)

**Writability verdict: no writable-table bug exists.** No
non-const statics in any header; every duplicated table was const.
core.h's `extern` globals are the split's single-definition state
(defined once in core.cpp) — not duplication.

**Compile-time-use verdict: nothing constrains the mechanism.**
No static_asserts on tables, no constexpr functions reading tables,
no template-argument uses — only runtime loop bounds on the scalar
counts, which stay `constexpr`.

| Header | Duplicated tables (measured extras) | Emitting TUs |
|---|---|---|
| compulite_tables.h | kClCharges 8,160×3, kClCitations 1,888×3, kClVehItems 1,568×3, kClPatItems 1,008×3, kClChargeGroupFirst 92×2, kClOffenceCitation 60×2, kClCitationGroupFirst 40×2 (extras 25,440 B) | backup_pursuit, callouts, core, ped_menus, pullover, records_computelink, selftest |
| loadout_tables.h | kAgencyLoadouts 256×4, kLoadouts_lspd 200×4, _sahp 200×4, _lssd 160×4, _fib 120×4, 11 more kLoadouts_* 40×4, kInventories 160×3, kInv_patrol/kInv_swat 72×3, kInv_patrol_stun 48×3, kInv_default/kInv_biker 24×3, dozens of kPed_*/kVeh_* ×4 (incl. 756 B sub-16 B), kAgencyShort 128×2 | backup_pursuit, core, dls_mem, duty, selftest |
| core.h | kCalloutDescs 3,984×2; kStpQuestionNames[3] (small) | callouts, backup_pursuit |
| names.h | kFirstMale / kFirstFemale / kLastNames 800×2 each | records_computelink, pullover |
| data_tables.h | kStations 880×2; kAgencies 256×2 | selftest, duty / callouts, duty |
| tm_tables.h | kTmCatalog 1,152×4 (+ kTmFamilyNames) | selftest, traffic_manager, callouts, backup_pursuit |
| dui_tables.h | kDuiTpl1Props 740×2, kDuiTpl0Props 500×2, kDuiTemplates 168×2 | traffic_manager, duty |
| uniform_tables.h | kUniforms 216×2, kCharSlots 168×3, kCharMap, kCharFemaleOk, kCharDefaults | — |
| dutyflow_tables.h | kDutyVeh_all 288×2, kDutyPoints 176, kAgencyVehicles 256, kCharPresets 576 (single-copy pre-fix), kSceneRoster (aggregate object pointing at kDutyVeh_all) | — |
| callout_tables.h | zones 2,256, MVA1 5,040, MVA2 2,400, spotsStore 624, spotsBank, ped/veh tables — **single-copy pre-fix** (only callouts emits); converted anyway | callouts |
| backup_tables.h | kBackupDivs 5,016, kBackupZones 1,536, kBackupMatrix 264, type flags/names — **single-copy pre-fix**; converted anyway | backup_pursuit |
| door_models.h | kDoorModels 2,984 (746 hashes) — **single-copy pre-fix**; converted anyway | doorlock |
| dw_tables.h | kDwWeapons 320 — **single-copy pre-fix**; converted anyway | backup_pursuit |

Single-copy tables were converted anyway on purpose: the cost of a
second reader appearing later is exactly the bug this fix removed,
and the `inline` form costs nothing today.

**Not duplication, left alone:** function-local `static const`
tables inside .cpp files (e.g. kEmsHospitals, kCalloutLockedDescs,
kOffences) and single-TU tables (kDlsFleet in dls.cpp, kSigMasked
in dls_mem.cpp) are single-copy by construction. `src/parked/` is
not built — left alone (see the parked exception below).

## Reclaim, per step (gated roll-out)

| Step | NRO size | Δ |
|---|---|---|
| Baseline (post-split b79e30d9) | 1,019,904 | — |
| Pilot: compulite_tables.h (9 arrays) | 1,003,520 | −16,384 |
| names.h (3 arrays) | 958,464 | −45,056 |
| loadout_tables.h (84 arrays) | 942,080 | −16,384 |
| callout_tables.h (11) + core.h (2) | 933,888 | −8,192 |
| data_tables.h (2) + dutyflow_tables.h (19 + kSceneRoster) | 933,888 | 0 (extras under one page) |
| backup_tables.h (5) + dw_tables.h (1) | 933,888 | 0 (already single-copy; future-proofing) |
| door_models.h (1) + tm_tables.h (2) + dui_tables.h (3) + uniform_tables.h (5) | 921,600 | −12,288 |
| **Final: 71984a4b…, ModuleId 3220d858…** | **921,600** | **−98,304 total** |

Honest accounting: per-step NRO deltas are page-granular and do not
match the per-step object extras byte-for-byte (segment layout).
The object-measured duplication was 46,588 B; the total NRO reclaim
is 98,304 B. The residual vs the pre-split 892,928 B is **28,672 B**
— that is the split's documented cross-TU inlining/string cost,
**not** table duplication (the final ELF contains zero duplicated
table objects), and it is out of scope for a linkage-only change.

## Generators

All ten generators emit the `inline` form + the banner line, so
regeneration cannot reintroduce duplication:

gen_backup_tables.py, gen_callout_tables.py,
gen_compulite_tables.py, gen_door_models.py, gen_dui_tables.py,
gen_dutyflow_tables.py, gen_dw_tables.py, gen_loadout_tables.py,
gen_tm_tables.py, gen_uniform_tables.py

Regeneration was proven in a scratch tree: all ten generators ran
and their outputs diffed **byte-identical** to the converted src
headers.

**Parked exception (deliberate):** gen_dutyflow_tables.py's
emissions for `src/parked/outfits_parked.h` were NOT converted —
the parked file must stay byte-identical. Convert them only if the
locker is ever unparked.

## Gates (final build)

Fingerprint 5/5 · signature PASS · post-checks PASS ·
byte-identical double build · zero warnings · self-test census 149
unchanged · Run() tick order byte-identical · strings
compulite/compulink 0 / computelink 8 · TASK_ARREST_PED census 0 ·
final ELF: zero duplicated OBJECT symbols · tests NRO
`82d2bda5…` preserved/restored.
