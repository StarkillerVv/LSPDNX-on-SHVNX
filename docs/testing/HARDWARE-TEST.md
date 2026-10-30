# LSPDNX Phase 1 — hardware test

Build under test — verified on disk 2026-10-17:
- `build/lspdnx.nro` — 49,152 B
- SHA256 `46c2653789a0d7ddd6e9bb917668c990b039b29343fc6bdb58999951c9298546`
- ModuleId `83935b8ec3e4d69854bcd02ea2ffd588c3f6c8c5` (non-zero — coexists
  with hello.nro and any other stamped plugin)
- If the file on the SD doesn't hash to that, it's not this build.

Prerequisite: the mount-fixed SHVNX host (the one that made phase 0
run). Full rationale + design notes: `PHASE1-REPORT.md`.

## Install
1. Close GTA. Put `lspdnx.nro` in `switch/gtav-scripthook/plugins/`
   (auto-start name — no `.manual` / `.disabled` suffix), replacing
   the phase-0 build.
2. Launch Story Mode with MEGATARD v1.0.6 (subsdk5) as usual.

## Steps, in order
1. **Boot / self-test** — expect `LSPDNX self-test: PASS` shortly after
   Story Mode loads. Then check
   `switch/gtav-scripthook/settings/lspdnx-selftest.txt`: `failed=0`,
   the three `PHASE1 ...` lines end OK, last line `PHASE1 PASS`.
   Note: no duty change happens at boot anymore (duty is
   station-gated) — that is expected, not a failure.
2. **Station gate (negative test)** — away from any police station,
   press RB+Y: expect `LSPDNX: You must be at a police station to
   change duty` and no state change. Open the menu (LB held + D-pad
   Up): Station row names the nearest station without `(here)`;
   Left/Right on Agency/Loadout rows do nothing; A on the Duty row
   refuses with the same notification. B closes.
3. **On duty at a station** — go to Downtown Police Station (Mission
   Row), stand within ~30 m. Screenshot your civilian character
   (model, outfit, weapons + ammo, health/armour) for step 4. Open
   the menu: Station row shows `Downtown Police Station (here)`.
   Cycle Agency to SAHP and Loadout to a non-first entry (footer shows
   the agency's full name). Press A on the Duty row (or close + RB+Y).
   Expect: notification `LSPDNX: On duty - SAHP @ Downtown Police
   Station`; model becomes the loadout ped with default variation;
   weapons = pump shotgun + combat pistol + pistol + stun gun;
   health/armour full; wanted level will not stick while on duty.
4. **Off duty = exact restore** — at the station, RB+Y (or menu → Go
   Off Duty). Expect `LSPDNX: Off duty - civilian restored` and your
   character identical to the step-3 screenshot: model, outfit,
   weapons with the same ammo, health/armour.
5. **Station-derived agency** — delete `settings/lspdnx-state-a.bin`
   and `lspdnx-state-b.bin` with the game closed (clears the step-3
   explicit selection, which otherwise persists by design). Go on
   duty at Davis Sheriff Station: notification names **LSSD**.
6. **Reboot mid-shift** — go on duty, fully restart the game while on
   duty. Relaunch: still on duty (duty model). Go off duty at a
   station → civilian restored exactly.
7. **Interrupted-shift recovery** — go on duty and immediately close
   the game (within ~1 s, before the duty record persists). Relaunch:
   expect `LSPDNX: Interrupted shift - civilian restored` and your
   civilian character back untouched without pressing anything.

## Report back
One line per step: PASS/FAIL. On any FAIL, send `lspdnx-selftest.txt`
plus `switch/gtav-scripthook/loader-report.txt` contents and say which
step and what the screen showed.
