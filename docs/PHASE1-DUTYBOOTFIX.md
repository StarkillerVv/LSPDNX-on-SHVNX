# Phase 1 — boot duty desync fix (2026-10-17)

**Bug (hardware):** after a reboot, the Duty menu row showed
"Go Off Duty" even though the player was off duty — civilian character,
no loadout applied this session. The previous session had ended while
on duty (NYSP).

## Diagnosed root cause — `src/main.cpp`, boot path in `Run()`

State desync between the persisted duty record and the game, in two
steps:

1. `DutyStore::Load()` restores the persisted record verbatim:
   `g_core.onDuty = w[0] != 0`. Ending a session on duty persists
   `onDuty = 1`, so the next boot came up with duty state ON.
2. The boot recovery block only armed the civilian restore when duty
   persisted **off**:

   ```cpp
   if (civStore.Load(loaded)) {
       ...
       // If duty persisted ON, the snapshot stays for the off-duty restore.
       if (!g_core.onDuty) g_core.recoveryPending = true;
   }
   ```

   With duty persisted ON, no restore ran and duty state stayed ON —
   but the game always spawns the **civilian** character, never the
   duty model. Live state (civilian ped, no loadout) and plugin state
   (on duty) disagreed from the first frame.

The menu label itself was **not** buggy: `DrawMenu()` renders
`g_core.onDuty ? "Go Off Duty" : "Go On Duty"` and `MenuActivateDuty()`
reads `IS_ON_DUTY` — both faithfully reflect live duty state. There is
no init-default bug either (`CoreState::onDuty` defaults to `false`;
only the persisted load flipped it). The fix therefore corrects the
state at boot, not the label.

## The change — `src/main.cpp` only, three edits

LSPDFR semantics: **duty never carries across a game restart as
active — every boot lands OFF duty.**

1. **New field** in `CoreState`: `int32_t bootDuty` (0 = duty
   persisted off, 1 = persisted on → forced off). Not part of the
   persisted record — `DutyStore` saves explicit words, so the record
   schema is unchanged.

2. **Boot correction** in `Run()`, immediately after
   `dutyStore.Load()`:

   ```cpp
   if (g_core.onDuty) {
       g_core.onDuty = false;
       g_core.bootDuty = 1;
       g_core.dirty = true; // persist the corrected OFF state
   }
   ```

   A persisted ON is now treated as an interrupted shift. The civ
   snapshot load below it is untouched: with duty now OFF, a valid
   snapshot arms `recoveryPending`, and the existing first-tick path
   runs the stage-2 recovery restore (`restoreBoot = true` →
   `FinishRestore()` restores the civilian exactly — model, weapons,
   outfit, vitals — and invalidates the snapshot), identical to the
   persisted-off interrupted-shift shape. If no valid snapshot exists,
   nothing restores and duty simply stays OFF. The stale comment in
   that block ("If duty persisted ON, the snapshot stays…") was
   updated to match.

3. **Self-test line** (stage 3 report in `lspdnx-selftest.txt`):

   ```
   PHASE1 boot duty: persisted=on -> recovered/off
   ```
   or
   ```
   PHASE1 boot duty: persisted=off
   ```

Nothing else changed: duty transitions, station gating, snapshot
capture/restore, menu, API, and persistence format are as in the
Phase 1 + phone-fix build (the only other difference in the binary is
the new auto-stamped ModuleId, as on every rebuild).

## Build

- [build/lspdnx.nro](../build/lspdnx.nro) — **49,152 B** (same size as the
  phone-fix build)
- SHA256 `9c95550dee76dec641435e9760d1c3cb883c8f75c608c56ba3698729b251add6`
- ModuleId `979bcfb23c8676e51eab49166c69c5daccb239e8` (auto-stamped by
  build.sh, non-zero ✓, verified on disk)
- Post-checks: **PASS**
- (Phone-fix build was SHA256 `5183f10a…`, ModuleId `fc5a5b0b…`.)

## Hardware retest

1. Go on duty at a station, then quit the game **while still on duty**.
2. Reboot and open the menu (LB + D-pad Up): the Duty row must read
   **"Go On Duty"**, the player is the civilian again (recovery
   restore hands back model/outfit/weapons), and
   `switch/gtav-scripthook/settings/lspdnx-selftest.txt` shows
   `PHASE1 boot duty: persisted=on -> recovered/off`.
3. At a station, toggle duty on and off — both directions still work
   and the menu label follows the live state.
