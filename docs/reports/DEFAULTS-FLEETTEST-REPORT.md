# Defaults OFF + Fleet Test removal + Radar Mode removal + Tools row reorder — candidate `9c55eb51`

**Candidate:** `9c55eb51`
- SHA-256: `9c55eb514c70ed9502f61fbbcf18d1d3687b1559fcdddc3bddb3ba12fff07ea4`
- Size: 1,302,528 B — a new size, **no collision** with the
  1,318,912 B family (`d0398ad1`, `b6d6a7fb`, `18fc33ad`,
  `5d9c8816`); SHA-256 remains the distinguisher of record.
- ModuleId: `db516afd00d4f20a690efe789eb2d49d1ac02a14`
- Base: `d0398ad1` (SHA-256 `d0398ad1f69c…`, 1,318,912 B),
  reproduced byte-for-byte with `build.sh` before editing.
- Source ZIP: `lspdnx-src-9c55eb51.zip` (SHA-256
  `d4e1d7840d7b216e482207424eb9be411851aa763912b0c0881f16b5b0fbf695`),
  extract-diffed byte-identical to the built tree.

Four of StarkillerVv's orders (2026-11-16), one candidate:
(1) Speed Radar + ALPR default OFF; (2) remove the Fleet Test
entirely; (3) Radar Mode always Auto — remove the option;
(4) reorganise the Tools menu rows to his handwritten order.

## Change 1 — Radar + ALPR defaults OFF

The compiled-in defaults are the `ToolsStore` field
initializers in `src/core.h`; `Load()` only overwrites them
when a saved LXP9 record exists (`if (!store.Load(w))
return;`). One seam changed:

- `core.h` `ToolsStore`: `radarOn = 1, alprOn = 1` →
  `radarOn = 0, alprOn = 0`, with a comment naming the order.
- `tools.cpp` settings comment: the "Defaults match the PC
  INIs" line rewritten — defaults are now radar + ALPR OFF,
  threshold 70, MPH.

Nothing else moved: the toggles still flip and persist
through the same rows and the same `Save()` path; Radar
Threshold / Units and the shared Radius defaults are
untouched; an existing saved tools store loads verbatim and
keeps whatever it holds — defaults only, no migration, no
forced overwrite.

## Change 2 — Fleet Test removed entirely

### What was deleted

- **`src/dls_mem.cpp` — the whole fleet-test section
  (758 lines, file tail):** the runner/state machine
  (`FleetTestState` / `g_fleetTest`, the `FtPhase` walk:
  load → attach → stage dwell 1→2→3→0 → retire, pause
  overlay, end-state Stanier respawn), `FleetTestStart`,
  `FleetTestTick`, `FleetTestActive`, `FleetTestRowValue`,
  the report writer (`FleetWriteReport` →
  `scriptSaveFile("fleettest.txt", …)`, `FleetAppendLine`,
  `FleetNoteFailed`, `FleetFinalize`), the riot2 spawn-only
  census line (`kFleetCensusIdx`, all `riot2 spawn=…` report
  lines), the per-model order table (`kFleetTestOrder`), the
  clear-spot placement ring (`FleetSpawnClear`,
  `FleetSpotClear`, `FleetModelRadius`, `FtSqrt`,
  `kFtDirF/kFtDirR`), the vehicle lifecycle helpers
  (`FleetDeleteVehicle`, `FleetStepOut`, `FleetRetireCurrent`),
  the progress feed (`FleetNotify`, `g_fleetFeedHandle`,
  `g_fleetFeedPosted`), `FleetModelHash`, `FtCopy`, and the
  `kFt*` timing constants. Every one of these helpers was
  grep-verified to have **zero callers outside the section**
  before deletion.
- **The menu row:** `DlsMenuRow` case 2 ("Fleet Test") in
  `dls_mem.cpp`; `kDlsMenuRows` 4 → 3; the DLS master switch
  moves from row 3 to row 2 in both `DlsMenuRow` and
  `DlsMenuAdjustRow` (whose `if (FleetTestActive()) return;`
  page-ownership guard is also gone). `kDlsFleetTestRow`
  deleted from `dls.h`.
- **The triggers:** `menu.cpp` page 1 and page 13 A-press
  branches that called `FleetTestStart()`.
- **The duty-toggle refusal:** the `MenuActivateDuty()`
  guard block in `menu.cpp` ("Fleet test running — finish
  or abort it first") — duty toggling no longer consults
  any test state.
- **The tick + declarations:** `FleetTestTick()` call in
  `core.cpp`'s Run() loop; the forward declarations in
  `core.cpp` and the three declarations in `core.h`
  (`FleetTestStart`, `FleetTestActive`, `FleetTestRowValue`).
- **The refusal blocks in `traffic_manager.cpp`:**
  `TmPlaceStart`'s "fleet test running" refusal and the DUI
  checkpoint's "DUI Checkpoint — fleet test running"
  refusal.
- **Guard terms (21 call sites):** every
  `FleetTestActive()` term in suspend/context predicates —
  `callouts.cpp` ×2, `duty.cpp` ×2, `tools.cpp` ×1
  (`ToolsSuspended`), `records_computelink.cpp` ×1,
  `traffic_manager.cpp` ×1, `ped_menus.cpp` ×10,
  `pullover.cpp` ×1 (`StopScenarioRoll`) — removed term by
  term. This is behaviour-identical: the predicate could
  only ever be true while a test ran, and no test can now
  start. Stale prose mentions in comments were cleaned at
  the same sites (and in `core.cpp`, `pullover.cpp`,
  `ped_menus.cpp` context notes).

### What was deliberately kept (shared, not fleet-test code)

`OfficerVehicle`, `PlayerReady`, `ProbePhase2Natives`,
`DlsShutdownInstance`, `DlsSettingIdForModel`,
`DlsEmbeddedTextFor`, the `kVehicleNames` table and the
garage state — all defined outside the deleted section and
called by other subsystems. The DLS fleet colour tables
(`kDlsFleet`, `DlsFleetFor`) are the lighting system's data,
not the fleet test, and are untouched.

### Residue proof

- Source: `grep -rn 'FleetTest|fleettest|Fleet test|g_fleet|
  kFleet|FtSqrt|kFt'` over `src/*.cpp`/`*.h` → **no hits**
  (the only remaining "fleet" strings are the DLS fleet
  tables and the `VehicleModelKey` "emergency-fleet"
  predicate comment, both unrelated).
- Binary: the strings `fleettest.txt`, `Fleet Test`,
  `Fleet test`, `riot2 spawn`, `Fleet test running` are
  present in the base NRO (1/1/3/4/1 occurrences) and
  **absent (0)** in the candidate NRO.

## Change 3 — Radar Mode always Auto

- **Row removed:** `ToolsMenuRow` case 1 ("Radar Mode") and
  the matching `ToolsMenuAdjustRow` case (the
  Auto/Front/Left/Rear cycle) in `tools.cpp`;
  `kToolsModeNames` deleted with them (it existed only for
  that row). `kToolsDlsBase` 7 → 6 (`tools.h`) — the DLS
  section sits one row higher on the Tools page.
- **Behaviour pinned to Auto:** `ToolsActiveZones`
  (`tools.cpp`) no longer reads any mode: the manual
  single-zone branches (Front / Left / Rear) are deleted,
  and the Auto split is the only path — cruiser stopped
  (< 0.5 m/s): Front + Rear; moving: Front + Left. The
  speedgun never consulted the mode and is unchanged.
- **Store handling (no format change):** the cleaner seam
  was taken — the `radarMode` field is **removed** from
  `ToolsStore` entirely. The LXP9 layout is unchanged (8
  words, same tags/files): word 2 keeps its slot as a
  retired word — `Load()` unpacks it but never consults it
  (a comment marks it retired), and `Save()` writes the
  literal `0` (Auto) into the slot, so new saves carry
  Auto and an old save holding Front/Left/Rear behaves as
  Auto from the first sweep. `ToolsPack`/`ToolsUnpack` are
  untouched, so the pack/unpack self-test semantics stand.
- **Slider predicate:** `MenuRowIsSlider` case 13
  (`menu.cpp`) bound updated `row <= 6` → `row <= 5` — all
  six remaining tool rows still adjust with Left/Right;
  the DLS-section rows on the page still do not, as before.

## Change 4 — Tools rows reorganised (his handwritten order)

Row count unchanged (six tool rows; the DLS section's base
and internals untouched — it simply sits below them).
Behaviour follows the control, not the slot: each row keeps
its own label, value rendering and adjust handler, remapped
in both `ToolsMenuRow` and `ToolsMenuAdjustRow`; the one
cross-referencing comment (the speedgun's "one-sweep rule"
note) now points at row 1, where the radar toggle lives.

Before (base `d0398ad1`):

| Row | Tools page |
|----:|------------|
| 0 | Speed Radar |
| 1 | Radar Mode |
| 2 | Radar Threshold |
| 3 | Radar Units |
| 4 | Radius |
| 5 | Speedgun |
| 6 | ALPR |
| 7 | DLS section: Stage |
| 8 | DLS section: Vehicle |
| 9 | DLS section: Fleet Test |
| 10 | DLS section: DLS |

After (candidate `9c55eb51`):

| Row | Tools page |
|----:|------------|
| 0 | ALPR |
| 1 | Speed Radar |
| 2 | Speedgun |
| 3 | Radius |
| 4 | Radar Threshold |
| 5 | Radar Units |
| 6 | DLS section: Stage |
| 7 | DLS section: Vehicle |
| 8 | DLS section: DLS |

## Gates

- Base `d0398ad1` reproduced byte-for-byte before editing.
- Fingerprint audit: **5/5**. Signature audit: **PASS**.
  Post-build checks: **PASS**.
- Clean build == incremental build: **byte-identical**
  (both `9c55eb51…`; the incremental run recompiled the
  16 units the header edits touch).
- Host suite: **238 passed / 0 failed — held, no
  adjustment.** No battery covered the removed seams:
  the suite compiles `dls.cpp` + the pure functions
  `extract.py` pulls from `dls_mem.cpp`, and its WANTED
  closure contains no fleet-test function, no menu hook
  and no store default.
- Boot self-test census: **held at 129, delta 0.**
  `src/selftest.cpp` is byte-identical to the base; a
  pre-edit grep confirmed no self-test line references
  the fleet test, the tools defaults, or the radar mode
  (`ToolsStoreSelfTest` exercises pack/unpack only, which
  are untouched).

## Hardware rows (his verdicts)

1. **Fresh boot, no tools save** (delete `tools-a/b.bin`
   or boot a clean card): Tools page shows **Speed Radar
   Off** and **ALPR Off**; both toggles still switch on,
   work, and persist across a reboot.
2. **Existing tools save:** whatever radar/ALPR states the
   save holds are what boots — no forced reset.
3. **Tools page order:** ALPR, Speed Radar, Speedgun,
   Radius, Radar Threshold, Radar Units, then the DLS
   section (Stage, Vehicle, DLS). No Radar Mode row, no
   Fleet Test row anywhere (Tools page or the standalone
   DLS page). Every row adjusts what its label says —
   including the radar/speedgun one-sweep rule (switching
   one on still switches the other off).
4. **Radar behaviour:** with the radar on, a stopped
   cruiser clocks Front + Rear and a moving cruiser clocks
   Front + Left (Auto), regardless of what an old save
   held as its mode.
5. **Nothing else moved:** duty toggling, TM placement,
   DUI checkpoint, stop/callout contexts all behave as
   before (their fleet-test guard terms were inert in
   every state reachable now).
