# LSPDNX Phase 1 — Core/Duty complete: implementation report

Built 2026-10-17. Everything below is written from scratch for the
ScriptHookV-NX rewrite (API-first monolith, queued effects), modeled on
the LSPDFR 0.4.9 decompilation's duty flow. No code was copied from the
SanScript build or the parked slices prototype.

## Build under test

- `build/lspdnx.nro` — **49,152 B**
- SHA256 `46c2653789a0d7ddd6e9bb917668c990b039b29343fc6bdb58999951c9298546`
- **ModuleId `83935b8ec3e4d69854bcd02ea2ffd588c3f6c8c5`** (non-zero, stamped
  automatically by build.sh — see item 4)
- Post-build checks: **PASS** (NRO0 magic, size field == file size and
  4096-aligned, dynamic table terminated with no ctor/dtor tags,
  ModuleId present and non-zero)
- ELF sizes: text 38,705 B, data 4,672 B, **BSS 4,096 B** — far inside
  the published limits (≤2 MiB image, ≤2 MiB BSS)

## Item 1 — Duty is real gameplay

Modeled on LSPDFR's own flow: at the station → go on duty → agency
selection → loadout selection (ped + vehicles) → on duty; off duty
restores the civilian character.

### Station gate (hard requirement)
- Going on **or** off duty — via the menu row **and** the RB+Y quick
  toggle — takes effect only within **`kStationRange = 30.0f` metres**
  (2D distance, tunable constant in `src/main.cpp`) of one of the 11
  station positions in `src/data_tables.h`.
- Out of range: the queued request is refused, nothing changes, and the
  player gets `LSPDNX: You must be at a police station to change duty`.
  The gate is enforced centrally in the duty machine, so every entry
  path (menu, RB+Y, API SET_DUTY) is covered.
- On duty-on, the **nearest** station is assigned and sets the agency —
  unless an explicit agency selection exists (menu / SET_AGENCY),
  which wins.

### Character snapshot (before anything changes)
- On duty-on, the core tick first captures the civilian state:
  model hash; all **12 components** × drawable/texture/palette; all
  **8 props** × drawable/texture; **every owned weapon with ammo**,
  enumerated via `HAS_PED_GOT_WEAPON` over the generated 89-weapon
  table (`kAllWeapons`, capped at 32 snapshot slots); health / armour /
  max health.
- The snapshot is serialized (128-word layout) and persisted to its own
  alternating journaled pair **`civ-a.bin` / `civ-b.bin`** (SD:
  `settings/lspdnx-civ-a.bin` / `lspdnx-civ-b.bin`, tag `0x4C585032`)
  via a second `SavedSettings` record. **If the save fails, duty does
  not start** — the loadout is never applied without a persisted
  snapshot. Only then is the model swap staged.

### Loadout application (staged — SET_PLAYER_MODEL is async)
- Duty-on stages through a small state machine in the core tick:
  `REQUEST_MODEL(loadout ped)` → when loaded (5 s timeout, aborts
  safely): `SET_PLAYER_MODEL`, re-fetch `PLAYER_PED_ID`,
  `SET_PED_DEFAULT_COMPONENT_VARIATION`, give the resolved inventory's
  weapons with per-weapon ammo and components, health to max, armour
  to the inventory value (SWAT 100) or 100.
- Duty treatment per LSPDFR: relationship group → COP, wanted level
  cleared, max wanted 0, police ignore player; an on-duty tick keeps
  the wanted level at 0.
- Duty notification names agency + station, e.g.
  `LSPDNX: On duty - LSPD @ Downtown Police Station`.
- Inventory resolution: the selected loadout's first ped entry's
  inventory → the agency inventory → `"default"`. The player receives
  **all** weapons in the resolved inventory (the XML `chance` values
  are AI-variety data): pistol/combat pistol 120 rounds, pump shotgun
  40, carbine rifle 240, stun gun 100; SWAT components
  (flashlight/grip/scope) are given via `GIVE_WEAPON_COMPONENT_TO_PED`.
- Player model = the selected loadout's **first ped entry**; the
  selected loadout (not always index 0) is what gets applied.

### Go off duty = exact restore
- `REMOVE_ALL_PED_WEAPONS` (after the model swap back — a model change
  wipes inventory), restore the snapshot model, re-apply every
  component and prop exactly (prop drawable −1 → `CLEAR_PED_PROP`),
  re-give weapons with their saved ammo counts, restore health/armour,
  relationship group → PLAYER, max wanted 5, police ignore off.
- The snapshot record is then **invalidated** (zeroed journal write)
  and `EV_SNAPSHOT_RESTORED` is journaled.
- No valid snapshot (edge case): falls back to clearing duty state
  only (relationship/wanted/police-ignore reset, no model change).

### Boot recovery
- At plugin start both records load. Valid civ snapshot + duty off ⇒
  **interrupted shift**: on the first tick with a live player, the
  snapshot is restored through the same staged path, then invalidated.
- Duty persisted ON ⇒ the snapshot is left in place for the eventual
  off-duty restore.

## Item 2 — API v1 additions (`src/api.h`, v0 frozen)

| Native | Hash | Behavior |
|---|---|---|
| SET_AGENCY "LSPDNX11" | `0x4C5350444E583131` | (agency idx) queues a selection; applied by the tick **off duty only**; sets the explicit selection |
| GET_LOADOUT "LSPDNX12" | `0x4C5350444E583132` | → current loadout index within the agency |
| GET_SNAPSHOT_STATE "LSPDNX13" | `0x4C5350444E583133` | → 0 none, 1 saved, 2 restored-ok |

New journal events: `EV_AGENCY_CHANGED = 3` (a = agency, b = 1 explicit),
`EV_SNAPSHOT_SAVED = 4` (a = snapshot weapon count, b = model hash),
`EV_SNAPSHOT_RESTORED = 5` (a = 1 ok, b = 1 if boot recovery).
Handlers stay thin: POD state / queue only — no natives, no I/O.

Duty persistence was extended in the same record (schema 1 → **2**,
4 → 8 words: + explicit flag, selected agency, loadout index, snapshot
state). A phase-0 record fails the word-count check and is ignored
once; duty state starts fresh on first phase-1 boot.

## Item 3 — Menu (the phase-1 interface, written fresh)

- **LB held + D-pad Up just pressed** toggles the menu; the Run loop is
  the combo's **only** toggle owner (the phase-0 RB+Y duty toggle
  remains as a second path into the same queued SET_DUTY).
- Single **Duty page**, native text/rect drawing, 4 rows:
  1. `Go On Duty` / `Go Off Duty` — A activates (station-gated, same
     queued duty path as the API)
  2. `Agency: <short name>` — Left/Right cycles the 16 agencies,
     routed through the SET_AGENCY queue/event
  3. `Loadout: <name>` — Left/Right cycles the displayed agency's
     loadouts; GET_LOADOUT reflects it; duty-on applies it
  4. `Station: <nearest station name>` (+ `(here)` when in range) —
     display only
- Agency/loadout rows are editable **only while off duty and at a
  station** (per LSPDFR's station-based duty flow). Footer line shows
  the focused agency's full name, or the station-range status; second
  footer line is the help text (`D-Pad: navigate / adjust   A: select
  B: close`).
- Navigation: D-pad Up/Down move (280 ms initial / 70 ms held repeat),
  Left/Right adjust, A activate, B close. While open, the consumed
  controls (D-pad, LB/RB, A/B/X/Y) are disabled in control groups 0
  and 2.

## Item 4 — Self-test extension

Same `lspdnx-selftest.txt`, appended PHASE1 section. The phase-0 stages
now prove the agency queue instead of duty (SET_AGENCY → GET_AGENCY +
EV_AGENCY_CHANGED in the journal): **the boot self-test no longer
toggles duty**, because duty changes are station-gated — duty itself is
proven by the hardware script below, at a station. New PHASE1 checks:

- Agency table: 16 agencies, **all with loadouts, 30 total**; station
  table = 11; inventories = 5.
- API v1: GET_LOADOUT agrees with core state; GET_SNAPSHOT_STATE ∈ 0..2.
- Menu state machine initialized: row count = 4, cursor in range.
- **Non-destructive snapshot roundtrip**: capture the live player into
  a scratch record, serialize + re-parse, verify model, all 12
  components (+ 8 props), first weapon entry (hash + ammo), and
  health/armour/max health. Nothing is applied to the player.

Report lines (example):
```
LSPDNX self-test (phase 1)
passed=<n>
failed=0
PHASE1 tables agencies=16 loadouts=30 stations=11 inventories=5 OK
PHASE1 snapshot model=0x........ comps=12 weapons=<n> health=<n> roundtrip OK
PHASE1 menu rows=4 OK
PHASE1 PASS
```

## Item 5 — Build hygiene: ModuleId stamp

`build.sh` now stamps the NRO **ModuleId (header offset 0x40, 20
bytes) with the SHA1 of the file** right after elf2nro, then re-reads
the file and asserts the stamp is present and non-zero before printing
the build JSON (which reports `module_id`). This is the permanent fix
for the 2026-10-17 `ResultNroAlreadyLoaded` failure (all-zero ModuleId
from Linux builds that drop `--build-id=sha1`). Phase-0 constraints
kept: thin handlers, SavedSettings objects as stack locals in `Run()`
(the tick reaches them via POD pointers), no global constructors.

## Generated table provenance (`src/loadout_tables.h`)

Generated by `tools/gen_loadout_tables.py` (do not hand-edit) from:

- `~/workspace/lspdfr049-decompiled/data/agency.xml` — **16 agencies,
  30 loadouts, 79 ped entries, 61 vehicle entries** (per agency:
  lspd 5, lssd 4, sahp 5, nysp 1, lspd_swat 1, lssd_swat 1, noose 1,
  lspd_asu 1, noose_asu 1, lsfd 1, lsfd_fire 2, fib 3, iaa 1, doa 1,
  saspa 1, sapr 1), plus agency short names and agency inventories.
  `lsfd_fire` names an inventory `"fire"` that `inventory.xml` does
  not define → generator falls back to `"default"`; `lsfd` has no
  agency inventory (its loadout ped entry resolves it).
- `~/workspace/lspdfr049-decompiled/data/inventory.xml` — **5
  inventories** (patrol, patrol_stun, biker, default, swat) with
  weapons, components, stun weapon, armour.
- `~/workspace/lspdfr-nx/upstream/source/util/util_weapons.sch`
  (`REFILL_ALL_OWNED_WEAPONS`) — **89 weapons** for snapshot
  enumeration (`WEAPONTYPE_X` → `WEAPON_X`, `WEAPONTYPE_DLC_Y` →
  `WEAPON_Y`; the source's `STUNGUNG_MP` spelling is normalized to
  `WEAPON_STUNGUN_MP`).
- All hashes are joaat computed by the generator, self-checked
  (`WEAPON_PISTOL` = `0x1B06D571`, `mp_m_freemode_01` = `0x705E61F2`).

Known phase-1 simplifications (deliberate): duty model gets
`SET_PED_DEFAULT_COMPONENT_VARIATION` (uniform outfits/component-level
duty appearance are a later phase); vehicles in loadouts are tabulated
but not spawned yet; snapshot weapon capacity is 32 (enumeration order
is the .sch list order).

## Hardware test script

Install: replace `switch/gtav-scripthook/plugins/lspdnx.nro` with this
build (49,152 B, SHA256 above) alongside the mount-fixed host. Keep
hello.nro in place if desired — distinct ModuleIds now coexist.

1. **Boot / self-test** — launch Story Mode. Expect the notification
   `LSPDNX self-test: PASS` within the first seconds. Check
   `settings/lspdnx-selftest.txt`: `failed=0`, the three `PHASE1 ...`
   lines OK, final line `PHASE1 PASS`. (No duty change happens at
   boot anymore — that's expected.)
2. **Station gate (negative test)** — stand anywhere away from a
   police station. Press **RB+Y**: expect
   `LSPDNX: You must be at a police station to change duty` and **no**
   state change. Open the menu (**LB + D-pad Up**): the Station row
   names the nearest station without `(here)`; Left/Right on the
   Agency and Loadout rows do nothing; A on the Duty row refuses with
   the same notification. Close with B.
3. **Go on duty at a station** — drive to **Downtown Police Station**
   (Mission Row, 450.07, -993.06) and stand within ~30 m. Note your
   civilian look first (model, outfit, weapons + ammo, health/armour)
   — a phone screenshot helps. Open the menu: Station row shows
   `Downtown Police Station (here)`. While off duty, use Left/Right
   on **Agency** to pick e.g. **SAHP** and on **Loadout** to pick a
   non-first loadout; the footer shows the agency's full name. Press A
   on the Duty row (or close the menu and press **RB+Y**). Expect:
   - notification `LSPDNX: On duty - SAHP @ Downtown Police Station`
   - player model changes to the loadout's ped model with default
     variation, inventory weapons in the weapon wheel (SAHP patrol:
     pump shotgun + combat pistol + pistol + stun gun), health/armour
     full, wanted level stays 0 even if you earn one.
4. **Off duty = exact restore** — still at the station, RB+Y (or menu
   → Go Off Duty). Expect `LSPDNX: Off duty - civilian restored` and
   your character back **exactly**: same model, same outfit, same
   weapons with the same ammo counts, same health/armour as step 3's
   screenshot.
5. **Station-derived agency** — the explicit selection from step 3
   persists across restarts and keeps winning (by design). To test the
   station-derived path cleanly, first delete
   `settings/lspdnx-state-a.bin` / `lspdnx-state-b.bin` with the game
   closed, then go on duty at the **Davis Sheriff Station**: the
   notification should name **LSSD**.
6. **Reboot mid-shift** — go on duty at any station, then fully
   restart the game while on duty. Relaunch: duty state persists ON
   and the civilian snapshot is kept (you are still the duty model).
   Go off duty at a station → civilian restored exactly, as in step 4.
7. **Interrupted-shift recovery** — the automatic path fires when a
   boot finds a valid civ snapshot with duty OFF (e.g. the game died in
   the first moments of going on duty, after the snapshot was written
   but before the duty record persisted). To force it: go on duty and
   **immediately** close the game (within ~1 s). Relaunch: expect the
   notification `LSPDNX: Interrupted shift - civilian restored` and
   your civilian character back untouched, without pressing anything.
