# Phase 1 — phone-overlap fix (2026-10-17)

**Bug (hardware):** opening the menu with LB + D-pad Up also opened the
in-game phone, because D-pad Up is the game's phone button — the game
processed the press on the same frames the menu reacted to it.

## What changed — `src/main.cpp` only, two edits

1. **New constants** (frontend control-id block, after `kCtrlLb/kCtrlRb`):
   `kCtrlPhone = 27` (INPUT_PHONE) and `kCtrlCellphoneUp = 172`
   (INPUT_CELLPHONE_UP).

2. **Run loop suppression** (`Run()`, at the top of each iteration,
   immediately after the pause-menu check and before the menu-open /
   combo handling): whenever `INPUT_FRONTEND_LB` (205) is held
   (`PAD::IS_CONTROL_PRESSED(2, kCtrlLb)`), the loop now calls
   `PAD::DISABLE_CONTROL_ACTION` for controls **27 and 172 in groups 0
   and 2** — the same groups the menu already disables into while open.
   Because this runs every tick while LB is held, the suppression is
   already active in the frames *before* the D-pad Up press lands, and
   it applies whether or not the menu is open.

Nothing else changed:

- D-pad Up **without** LB disables nothing — the phone opens as usual.
- The combo detection (LB held + Up just-pressed) and the
  while-menu-open blocked-control list in `MenuTick()` are untouched.
- No other source file was modified; duty, snapshot, API, menu drawing
  and persistence behavior are byte-identical in logic to the Phase 1
  build — the only source delta vs that build is the two edits above
  (one constants line + comment, one 9-line block in `Run()`).

## Build

- [build/lspdnx.nro](../build/lspdnx.nro) — **49,152 B** (same size as the
  Phase 1 build; the page-aligned layout absorbed the small addition)
- SHA256 `5183f10ab3be6a208cf3503202c95fa99d943ae5b2aaff796fed03ad02075723`
- ModuleId `fc5a5b0b84b549c1a0155f129f1a45ed8b4a2e23` (auto-stamped by
  build.sh, non-zero ✓)
- Post-checks: **PASS**
- (Phase 1 build was SHA256 `46c26537…`, ModuleId `83935b8e…`.)

## Hardware retest

1. In game, hold LB and press D-pad Up → menu opens, phone does **not**.
2. Release, press D-pad Up alone → phone opens as usual.
3. Menu open: LB + Up closes it, phone stays closed.
