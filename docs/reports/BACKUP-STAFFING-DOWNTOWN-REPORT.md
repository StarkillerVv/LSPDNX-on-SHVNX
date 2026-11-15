# BACKUP STAFFING — DOWNTOWN DENIAL: source pass, conviction, fix

**Candidate:** `6e45fab5436d577daad2f2590620c92fcb08a031adc86cdc8efca7877912b578`
· 1,118,208 B · ModuleId `982bff115205a8a3d78fbcacad4a3050fbf7f71a`
**Base:** `5f83d7bb452950f78e78f30c26ac66a764720cc045d87f65b63c49edb30ca6df`, reproduced byte-for-byte from the untouched tree before any edit. Badge stays v0.9.4.
⚠ **Size collision:** 1,118,208 B is a **six-way** collision among delivered NROs on disk — the SHA-256 is the only identity.
**Diff vs the `5f83d7bb` source ZIP: exactly one file, `src/backup_pursuit.cpp`.**

## The hardware report

Downtown Los Santos, 2026-11-14: backup requested at Code 2, Code 3,
and K9 — all three denied with the staffing feed ("…not available in
this region"). One region refusing three different unit types at once
points at the region/agency resolution, not at real staffing. He was
right; the break is convicted below, in the ped pick, for every agency
whose loadout roster is freemode-only — downtown LSPD is the one he hit.

## Source pass — a downtown request, end to end

The request path is `BackupRequestUnitImpl`
(`src/backup_pursuit.cpp:1091` in the base): region →
`BackupAgencyFor(type, region)` (`:420`) → `BackupPickVehicle`
(`:494`) → `BackupPickPed` (`:549`). A false from either pick is the
denial ("no vehicle staffed in this region" / "no officer staffed in
this region").

### Stage 1 — region: ACQUITTED

`BackupPlayerRegion` / `BackupRegionAt` resolve the game's zone name
through `BackupRegionForZone` against `kBackupZones`
(`src/backup_tables.h:143`). Every zone whose polygon covers downtown
LS maps to region **0 (City)**: DOWNT (MRPD, 449,-989; the Alta St
corridor), LEGSQU (Legion Square), PBOX (Pillowbox Hill), ALTA, SKID,
STRAW, TEXTI, CHAMH, MIRR, MURRI, LOSPUER, DELSOL, BANNING, ELYSIAN,
CYPRE, LMESA, STAD, TERMINA, VESP, VCANA, DTVINE, HAWICK… Both error
paths also land on City: a missing zone probe returns `kBkRegCity`
(`BackupPlayerRegion`, base `:470`), and an unknown zone name returns
`kBkRegCity` ("unknown zone: the city answers",
`BackupRegionForZone`, base `:413`). Zone lookup is a 2-D polygon test
(the table's only height-sensitive rows are the island regions), so no
downtown coordinate at any z can resolve to anything but City.
**Region = 0 for the whole downtown bounding area, systematically.**

### Stage 2 — agency: as designed

`kBackupMatrix` (`backup_tables.h:30`): Patrol[City] = **0 (LSPD)**,
K9[City] = **0 (LSPD)** — LSPDFR's own matrix. Correct.

### Stage 3 — vehicle pick: PASSES downtown

Patrol/City division pool (`kBackupDivs[0][0]`) = {police3, police,
police2}; all three are in the LSPD fleet list `kVeh_lspd_0`
(`src/loadout_tables.h:42`) → **3 of 3 survive the intersection**, the
weighted pick lands. K9/City pool = {police3} → 1 of 1. No denial can
come from this stage downtown.

### Stage 4 — ped pick: CONVICTED

`BackupPickPed` keeps a division-pool ped only if it also appears in
the resolved agency's loadout peds (the intersection), unless the type
is a service type. Patrol/City pool (`kBackupDivs[0][0]`) =
{`mp_m_freemode_01`, **`s_m_y_cop_01`**, `mp_f_freemode_01`}:

- both freemode entries are excluded by the standing rule
  (StarkillerVv, 2026-10-19: freemode peds spawn in randomized
  civilian clothes, never backup candidacy);
- `s_m_y_cop_01` (0x5E3DA4A4) appears **nowhere** in agency 0's
  loadouts — grep of `loadout_tables.h` finds that hash only in
  agency 4 (LSPD SWAT, `:164-166`). All five LSPD loadouts
  (`kPed_lspd_0..4`) list only the freemode pair.

→ primary pool: **0 survivors**. Fallback: scan loadout 0's peds for
the first non-freemode — `kPed_lspd_0` is four freemode entries → **0**.
`BackupPickPed` returns false → **"no officer staffed in this
region."** K9/City is identical: pool {`s_m_y_cop_01`,
`s_f_y_cop_01`}, neither in any LSPD loadout, same dead fallback.

**Root cause.** The agency loadout tables are LSPDFR agency.xml
locker data. For LSPD they dress the *player's* freemode character —
the lists contain no NPC officer models at all, by design. The pick
treats them as an NPC roster to intersect against. Downtown's pool
cops are real NPC models, so the intersection is empty; and the
freemode-exclusion rule, applied to the fallback as well, makes the
dead end total. The conjunction that breaks a cell is exactly:
**non-service type × agency whose loadouts are freemode-only.**

Control case: Coroner @ City resolves to the same agency 0 and worked
all along — service types are exempt from the loadout term
(`BackupPickPed`, base `:566`), so its pool ped survives. Same
agency, same region; only the intersection term differs.

Coverage hole that shipped it: the boot battery `BackupPickSelfTest`
asserted the city **vehicle** pick and the **county** ped pick — never
a city ped pick.

### The other regions (same hand-trace, patrol + K9)

Run mechanically: the pick functions were extracted **verbatim** from
the base source and host-compiled against the real table headers; the
full 11-type × 6-region grid, 4 rolls per cell. **12 of 66 cells fail,
all at the ped stage, all resolving to agencies 0, 6 or 8 — the only
three agencies in the table whose loadouts are freemode-only:**

| Cell | Agency | | Cell | Agency |
|---|---|---|---|---|
| Patrol @ City | 0 | | NOOSE SWAT @ City/County/Blaine/NY/Cayo | 6 |
| K9 @ City | 0 | | NOOSE Air @ City/County/Blaine/NY/Cayo | 8 |

Patrol/K9 elsewhere staff: County/Blaine → LSSD (agency 1; sheriff
pool peds are in the LSSD loadouts, 2 primary survivors); NY → NYSP
(agency 3; the snowcop is in its loadout); Chiliad/Cayo → SAPR
(agency 15; the intersection empties there too — sheriff pools vs the
ranger fleet — but SAPR's loadout 0 holds non-freemode rangers, so the
fallback rescues it). **For Patrol and K9, City is the only region
whose agency is freemode-only-rostered — downtown is uniquely broken
for the types he tried; the NOOSE types share the same root break in
five regions each and are fixed by the same term.**

## The fix

One guard in `src/backup_pursuit.cpp`, no table edits, matrix
untouched:

- New pure helper `BackupAgencyHasNpcRoster(agency)`: true iff any of
  the agency's loadout peds is a non-freemode model. Out-of-range
  agencies return true, preserving the old behaviour off the known
  map exactly.
- In `BackupPickPed`, the per-entry `inLoadout` now seeds from
  `!BackupAgencyHasNpcRoster(agency)`: where the agency keeps **no**
  NPC roster, the intersection term is vacuous and the division pool
  — the PR/LSPDFR staffing intent for that region — stands as
  written, exactly as a service type's entry already did. The
  freemode exclusion still applies to pool entries themselves (the
  city pools' freemode entries, carrying the big weights, stay
  excluded; the vanilla cops win on their own weights).

Agencies with a real roster (LSSD, SAHP, NYSP, both SWAT agencies,
FIB, SAPR, the services…) take the identical code path as before:
intersection, then loadout-0 fallback, byte-for-byte the old logic.

Post-fix grid, same verbatim-extraction harness re-run on the patched
source: **66/66 cells staff both picks at every roll.** City patrol →
`s_m_y_cop_01`; city K9 → `s_m_y_cop_01` / `s_f_y_cop_01`; NOOSE cells
→ `s_m_y_swat_01` (or their region's pool ped, Cayo).

## Battery

The convicted cells are now pinned in the boot battery
`BackupPickSelfTest` (same battery — assertions added, none removed):
city patrol ped == `s_m_y_cop_01`; city K9 ped is one of the two pool
cops; NOOSE SWAT city ped == `s_m_y_swat_01`; plus a full
11 × 6 × 3-roll sweep asserting both picks staff every cell the
matrix can produce. **Census: 115, unchanged** (the battery count does
not move; the `passed=8` headline is untouched).

Host suite: **162 passed / 0 failed, unchanged** — by construction it
assembles extractions of `src/dls.cpp` / `src/dls_mem.cpp` only (the
DLS decision functions); the backup picks have no extraction path
there. Their battery home in this tree is the boot self-test above,
and the source-pass numbers in this report come from the
verbatim-extraction harness described in Stage 4's grid trace.

## Gates

- Base reproduced byte-for-byte before editing: `5f83d7bb…` ✓
- Fingerprint audit **5/5** · signature audit **PASS** · post-checks
  **PASS** (clean and incremental)
- Clean == incremental **byte-identical** (sha256 + cmp)
- Census **115** (delta 0, explained above) · host suite **162/0**

## Deliverables

- `lspdnx-6e45fab5.nro` — SHA-256
  `6e45fab5436d577daad2f2590620c92fcb08a031adc86cdc8efca7877912b578`,
  1,118,208 B, ModuleId `982bff115205a8a3d78fbcacad4a3050fbf7f71a`
- `lspdnx-src-6e45fab5.zip` — SHA-256
  `44de5c35b893db52a92b99c5548502cb88c8ad8222235dbf0e16c8871635b440`,
  915,323 B, 82 entries, manifest identical to the `5f83d7bb` ZIP;
  contents differ in exactly `src/backup_pursuit.cpp`; every member
  verified byte-identical to the built tree.

## Hardware rows

Source-implemented only until these run:

- **(a)** Downtown LS (e.g. at MRPD) → request **Patrol, Code 3**:
  dispatches and arrives (vanilla LSPD cop in a marked city unit).
- **(b)** Downtown → request **Patrol, Code 2**: dispatches
  (lights-on/sound-off behaviour as built in BACKUP-MECH-12).
- **(c)** Downtown → request **K9**: dispatches, and the dog arrives
  with the unit.
- **(d)** Spot-check **Sandy Shores** (Blaine) → Patrol dispatches
  exactly as before (sheriff unit, unchanged path).
- **(e)** Denials still speak: after this fix **no (type, region)
  cell anywhere in the 11×6 grid denies on staffing** — a staffing
  denial now requires a future table edit that re-empties a pool.
  The standing named denial is the capacity gate: downtown, put 4
  ground units out, then request a 5th ground unit → feed answers
  **"Backup: Patrol - at capacity (4 ground) - dismiss one first"**;
  a second air unit while one is up answers **"at capacity (1 air) -
  dismiss one first."**
