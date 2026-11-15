# AGENCY FOLLOWS THE OUTFIT — build report

**Order:** StarkillerVv, 2026-11-01 — "Should be associated with the outfit u take."
**Candidate:** `443095a7577ba08d082243cd03b3b70ce8c5061af50a10e9ff3389e22c310cb8`
**Size:** 991,232 B — ⚠ **same size as `369e7af9`, `091c777a` and `df1874da`; SHA-256 is the only distinguisher**
**ModuleId:** `3c32fa4593d20a94160a88603b06a2b67f785669`
**Stacked on:** `df1874da` (ID card icon candidate) — tree verified byte-identical to `lspdnx-src-df1874da.zip` before the first edit.
**Changed files: exactly 1 of 48** — `src/duty.cpp`. `ped_menus.cpp` untouched.

## The problem this fixes

The duty agency resolved at `BeginDutyOn` as `agencyExplicit ? selAgency : station.agency`, and his persisted duty store holds `agencyExplicit=1, selAgency=2` (SAHP) — so he was SAHP at every station no matter what he wore (proven from his own `state-a.bin` + his photos: LSPD cop taken, banner read "On duty - SAHP"). There is no in-game agency selection surface: the locker's Agency row died in an older rework (the menu.cpp comments contradict each other about it), and the only writer of the selection was the API handler (`H_SetAgency` → `ApplyPendingAgency`), exercised by the boot self-test. The player could not change or clear the selection in-game. His ruling replaces that model: **the outfit taken in the locker owns the agency.**

## The outfit → agency mapping

File-local table in duty.cpp, indexed by `kUniforms` index:

| Uniform | Agency |
|---|---|
| Cop Male / Cop Female | LSPD (0) |
| Highway | SAHP (2) |
| Sheriff / Sheriff Female | LSSD (1) |
| FIB Agent | FIB (11) |
| SWAT | NOOSE (6) |
| Ranger / Ranger Female | SAPR (15) |

Derived from two in-tree tables that agree on every model: the inverse of `kCharMap` (uniform_tables.h — the creator's agency × gender map: LSPD/LSSD/SAHP/SAPR/FIB/SWAT) converted into kAgencies indices (SAPR 3→15, FIB 4→11, SWAT 5→6), cross-checked against `kCharPresets`' per-model home agencies (the SWAT model's preset characters carry home agency 6, NOOSE). Coverage is total: all 9 uniforms map; there is no uniform without a determinable agency. `UniformIndexForModel` recovers the uniform from a model (the table's models are unique).

## Where the selection is now written (the application points)

One writer, `OutfitAgencySelect(a)`: writes the same fields `ApplyPendingAgency` writes (`g_core.agency`, `g_core.selAgency`, `g_core.agencyExplicit = true`), persisted through the same dirty channel, and pushes `EV_AGENCY_CHANGED` when the selection actually moves. It is called from exactly two points:

1. **LockerConfirm** — the locker's one commit point. A uniform outfit commits `UniformAgency(uniform)`; a **Default** outfit commits the inventory pick's decomposed agency (`ag`), because with Default the worn model IS that pick's loadout ped (`LockerWantModel`). The Outfit cycle, the component sliders and the **Last Duty Outfit wear** (row 1 — Left/Right/A all land in `LockerMenuAdjustRow`, which only stages `g_charLook` and re-dresses the preview) deliberately do **not** write the selection: every other selection effect in the locker (presetModel, loadoutAgency) is likewise written only at Confirm, and an aborted locker visit (B / lapse) must move no agency — a wear-point write would survive an abort that restores the civilian exactly. Wear → Confirm is one breath in practice, and the commit covers it.
2. **BeginDutyOn** — the enforcement point (below).

**Per-field side-effect decisions** (vs `ApplyPendingAgency`, which also resets `presetModel`/`presetIdx`/`loadoutAgency` and clamps `loadoutIdx`):

- `presetModel` / `presetIdx` — **NOT reset.** ApplyPendingAgency resets them because an abstract agency change orphans a character pick; here the outfit pick is the *cause* of the write — at LockerConfirm both were set one breath earlier by the same commit, and resetting them would kill the very outfit that owns the agency. (Confirm's own pre-existing `presetIdx = -1` line is untouched.)
- `loadoutAgency` — **NOT reset.** It is the gear channel (the task's explicit fence): at Confirm it was just written from the player's own inventory pick; resetting it would break the gear he chose in the same breath.
- `loadoutIdx` clamp — **NOT applied.** The index is indexed within `DutyLoadoutAgency()`'s list, not the shift agency's; BeginDutyOn's existing clamp against `la` already guards it. Clamping against the outfit agency's list could corrupt a valid cross-agency pick.

## BeginDutyOn — the enforcement point

The old two-line resolution is replaced:

1. `presetModel != 0` → the uniform worn (BeginDutyOn's own precedence for the duty model) → `UniformAgency(UniformIndexForModel(presetModel))`.
2. Else, `loadoutAgency >= 0` → a Default outfit with a loadout pick in flight → the pick's agency owns the worn ped.
3. Else → no outfit evidence this shift (a locker-skipping duty-on; the F-G7 clears guarantee `loadoutAgency = -1` and `presetModel = 0` there) → the legacy resolution stands verbatim: explicit selection, else the station's agency.

An outfit-resolved agency is written back as the selection via `OutfitAgencySelect` before `DutyLoadoutAgency()` is computed, so gear resolution and every reader (banner, locker Status, `DisplayAgency`) see the outfit's agency from the same state. Consequence: **a stale `selAgency` can never outrank the worn outfit again** — his SAHP-locked save heals itself the first time he goes on duty wearing another agency's outfit, with no save editing. A preset model that is somehow not a uniform model (defensive case; `presetModel` is only ever written from `kUniforms` by LockerConfirm) falls through to the next rule instead of guessing.

## Untouched, by design

- `ApplyPendingAgency` / the API path / the boot self-test's capture-restore machinery — byte-identical. No self-test check pins the altered behaviour (no check references `LockerConfirm`, `BeginDutyOn` or `SET_DUTY`); the Phase 0 agency-API checks exercise the queue path only, which this change does not touch.
- The Inventory pick's gear resolution (`DutyLoadoutAgency` / `loadoutAgency`) — read, never written, by the new code paths (beyond Confirm's pre-existing write).
- Component sliders after a pick do not change agency — only the base outfit (or the Default outfit's loadout ped) owns it.
- `LockerAgency()`, `DisplayAgency()`, the banner and the Status row — unchanged readers; they now read a selection the outfit owns.

## Gates

- Incremental build: recompiled **exactly 1 unit** (duty.cpp); fingerprint 5/5 + signature PASS + post-checks PASS.
- Clean `./build.sh`: **byte-identical** to the incremental build (`cmp` direct), same audits PASS.
- Census **181 UNCHANGED** (Check 9 / Check1 10 / Check2 162) — no check added, removed or edited.
- Tests NRO preserved (`82d2bda5…`). `TASK_ARREST_PED` census 0 in source and binary.
- 48-file `src/` manifest vs the `df1874da` snapshot: only `src/duty.cpp` differs; `tools/` + build scripts byte-identical too.

## Hardware rows (simple words)

- Take the **LSPD** outfit in the locker, Confirm — the banner says **On duty - LSPD**.
- Take the **Sheriff** outfit — the banner says **LSSD**. Highway → **SAHP**, Ranger → **SAPR**.
- Your current save (stuck on SAHP): take any other agency's outfit and go on duty once — it heals itself, no file editing.
- Wear **Last Duty Outfit**, Confirm — the shift carries that outfit's agency.
- **Default** outfit + an inventory pick — the agency follows the pick whose ped you wear.
- Go on duty at a station **without** opening the locker — unchanged: the station's agency (or your standing selection) as before.

Hardware NOT TESTED — source-proven only.
