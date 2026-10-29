# LSPDNX — foundation rewrite (one NRO, API-first)

## AI disclaimer

This project was made with **Muse on Android**. No line of code in
this repository has been written by hand — every line was written by
AI (Muse), directed, reviewed and hardware-tested by StarkillerVv.

From-scratch rewrite of LSPDNX on ScriptHookV-NX, based on the LSPDFR
0.4.9 decompilation's architecture — **not** a port of the SanScript mod
(that build, and the C++ slices 1–4 prototype in `~/workspace/lspdnx-shvnx/`,
are references only).

Spec: `~/workspace/goals/build-lspdfr-nx-for-switch/files/LSPDNX-FOUNDATION-SPEC.md`

## Phase 0 — foundation (hardware-proven 2026-10-17)

- One plugin, id `lspdnx`, hand-written descriptor with an `Initialize`
  that registers the custom natives in `src/api.h` (the public
  contract, hashes frozen): API version, duty get/set (queued),
  agency/station getters, persona ensure/get/set, event count/get.
- Handlers are thin by design: they touch core state only. Anything
  needing game natives (persona generation, duty side effects) is
  queued and executed by the core tick.
- **Data tables** extracted mechanically from the decomp XML
  (`src/data_tables.h`): 16 agencies, 11 stations with entrance /
  drop-off / garage / spawn positions and headings.
- **Persona store**: 16 stored records (name indices, gender, license
  state per LSPDFR's ELicenseState, wanted, citations, times stopped,
  contraband, identified). Generated deterministically on first sight,
  then stored and mutable through the API.
- **Event journal**: ring buffer of the last 32 events, polled via
  natives — the SHVNX translation of LSPDFR's Events.cs.
- Duty state persists via journaled SavedSettings (`state-a/b.bin`).

## Phase 1 (current) — Core/Duty complete

See `PHASE1-REPORT.md` for the full report and hardware test script.

- **Station-gated duty**: on/off duty (menu + RB+Y) only within 30 m
  of one of the 11 stations; out of range refuses with a notification.
- **Civilian snapshot**: model, 12 components, 8 props, all owned
  weapons + ammo, vitals — captured and journaled to
  `civ-a/b.bin` *before* the loadout is applied; restored exactly on
  go-off-duty; boot recovery after an interrupted shift.
- **Loadouts**: generated tables (`src/loadout_tables.h`, via
  `tools/gen_loadout_tables.py`) from the decomp `agency.xml` /
  `inventory.xml` — 30 loadouts, 5 inventories; duty-on applies the
  selected loadout's ped model + inventory (staged model swap).
- **Duty menu** (LB + D-pad Up): Go On/Off Duty, Agency and Loadout
  selection (off duty, at a station), nearest-station display.
- **API v1**: SET_AGENCY / GET_LOADOUT / GET_SNAPSHOT_STATE + journal
  events EV_AGENCY_CHANGED / EV_SNAPSHOT_SAVED / EV_SNAPSHOT_RESTORED.
- `build.sh` stamps the NRO ModuleId (SHA1 of file @ 0x40) — a zero
  ModuleId makes every plugin after the first fail to load.

Build: `./build.sh` → `build/lspdnx.nro` (SDK post-checks included).
Status: builds clean (49,152 B, post-checks PASS), NOT yet
hardware-tested. Phase 1 acceptance is the HARDWARE-TEST.md script.

## Attribution

**Built on ScriptHookV-NX by Geekmaxxer** ("Bap", MEGATARD) — the host
framework, SDK and runtime this mod runs on. LSPDNX would not exist on
Switch without his work.
Original source: https://github.com/Geekmaxxer/ScriptHookV-NX
(ScriptHookV-NX Attribution License 1.0.)

Full credits for every creator whose plugins, configs and tools LSPDNX
builds on — BejoIjo, Albo1125/Sparky, TheMaybeast, PNWParksFan and many
more — are in [CREDITS.md](CREDITS.md).
