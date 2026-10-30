# Phase 1 — Menu input capture #2 (full-group disable)

Fixes the leak left by PHASE1-MENUCAPTURE.md's per-control disable list.
Hardware verdict on that build (2026-10-17): the menu opens phone-free,
but pressing D-pad Up while navigating opens the phone anyway (the menu
then renders behind the phone UI), and A/B presses still fire game
actions while the menu is open.

## Why the id-list approach leaked

The disable list used FRONTEND_* control ids (FRONTEND_UP 188,
FRONTEND_ACCEPT 201, FRONTEND_CANCEL 202, …). Those ids only exist in
the frontend context. During gameplay, the same physical buttons
surface in **control group 0 under gameplay ids** — D-pad Up is
INPUT_PHONE 27 there, and the face buttons map to gameplay actions —
none of which appear in a frontend-id list. `DISABLE_CONTROL_ACTION`
only suppresses the exact (group, id) pairs it is given, so every
gameplay alias of a menu button stayed live: the phone opened on
D-pad Up, and A/B reached the game. No finite list maintained by hand
stays complete — each newly noticed alias is another leak (the phone
suppression while LB is held needed two ids for the same button for
exactly this reason).

## What changed (`src/main.cpp`, two edits)

1. **`MenuCaptureInput()` — full-group disable.** The per-control loop
   is replaced by:
   ```cpp
   PAD::DISABLE_ALL_CONTROL_ACTIONS(0);
   PAD::DISABLE_ALL_CONTROL_ACTIONS(2);
   ```
   (`PAD::DISABLE_ALL_CONTROL_ACTIONS(int32_t control)` — group only,
   natives.h hash 0x58699da34f83b510.) It stays the single capture
   point, called the same way as before: first thing in every
   `MenuTick()` — including frames that close the menu — and on the
   frame the menu opens. Disabling is per-frame, so when the menu
   closes the calls simply stop and control returns to the game on the
   next frame; no re-enable state was added.
2. **`MenuTick()` combo-close read.** The LB+Up close check read LB
   with the plain `PAD::IS_CONTROL_PRESSED(2, kCtrlLb)` — under a full
   group-2 disable that query alone can miss the held button. It now
   reads through `CtrlDown(kCtrlLb)`, the existing
   `IS_CONTROL_PRESSED ∥ IS_DISABLED_CONTROL_PRESSED` helper.

Nothing else changed. Verified reads: combo close (CtrlDown ∥
CtrlJust), B-close (CtrlJust), navigation and the 280/70 ms repeat
(NavStep on CtrlJust/CtrlDown) all already went through the
disabled-aware pattern — disabled controls remain readable through the
`IS_DISABLED_CONTROL_*` half, so the menu's own input is unaffected.
The LB-held phone suppression while the menu is **closed** is
untouched, as are duty, the MRPD IPL, and all menu content.

## Build

- [build/lspdnx.nro](../build/lspdnx.nro) — **53,248 B** (unchanged size;
  was 53,248 B), SHA256
  `55958fe4bb91137a96d4402b6e50ed8e213973bec0a450b6d338690bbd93e9b2`
  (was `6283fa49…`), ModuleId
  `deb1ed7a1f7f9fbd92ca3364bc4be40ed4bd8a0f` (auto-stamped, verified
  non-zero on disk), post-checks **PASS**.

## Hardware retest

1. At a station, LB + D-pad Up → menu opens, no phone.
2. With the menu open, press D-pad in all four directions repeatedly,
   then A and B (on non-duty rows / repeatedly): the selection moves
   and adjusts, the **phone never opens**, and no game action fires —
   no jumping, no interacting, no phone UI behind the menu.
3. LB + D-pad Up also closes the menu.
4. B closes the menu → immediately walk around and press D-pad Up
   alone: the phone opens as usual — controls are back with the game.
