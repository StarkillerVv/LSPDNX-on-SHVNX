# Phase 2 — Menu input rework: targeted capture + Page row

StarkillerVv's hardware feedback (2026-10-17): with the LSPDNX menu open,
the player must still be able to **use both joysticks, both bumpers, and
enter/exit vehicles**. The phase-1.5 capture (`DISABLE_ALL_CONTROL_ACTIONS`
in groups 0 and 2, every frame) made that impossible — it paralyzed the
player for as long as the menu was up. This build replaces it.

## 1. Targeted disables only (`MenuCaptureInput`)

While the menu is open, exactly the controls the menu consumes are
disabled, per frame, in groups 0 **and** 2 — nothing else is touched:

| ID  | Name                  | Why it's in the set                    |
|-----|-----------------------|----------------------------------------|
| 187 | INPUT_FRONTEND_DOWN   | D-pad Down (menu navigation)           |
| 188 | INPUT_FRONTEND_UP     | D-pad Up (navigation + LB+Up close)    |
| 189 | INPUT_FRONTEND_LEFT   | D-pad Left (adjust / page cycle)       |
| 190 | INPUT_FRONTEND_RIGHT  | D-pad Right (adjust / page cycle)      |
| 201 | INPUT_FRONTEND_ACCEPT | A (select)                             |
| 202 | INPUT_FRONTEND_CANCEL | B (close)                              |
| 27  | INPUT_PHONE           | D-pad Up's group-0 gameplay alias      |
| 172 | INPUT_CELLPHONE_UP    | D-pad Up, cellphone set                |
| 173 | INPUT_CELLPHONE_DOWN  | D-pad Down, cellphone set              |
| 174 | INPUT_CELLPHONE_LEFT  | D-pad Left, cellphone set              |
| 175 | INPUT_CELLPHONE_RIGHT | D-pad Right, cellphone set             |

The group-0 aliases are the hard-won lesson from PHASE1-MENUCAPTURE2:
during gameplay the same physical D-pad surfaces in group 0 under the
phone/cellphone ids (dev_ng `commands_pad.sch`), not the frontend ids —
a frontend-only list leaked the phone. Disabling stays per-frame, so
closing the menu hands the whole set straight back to the game, and the
menu's own reads still work through the disabled-control queries
(`CtrlJust` / `CtrlDown`).

**Passes through untouched:** both stick axes (move + camera), LB, RB,
LT, RT, X, Y, and the vehicle enter/exit controls (INPUT_ENTER /
INPUT_VEH_EXIT are simply not in the set). The player can walk, drive,
swing the camera, tap the bumpers, and get in and out of a car while the
menu stays up.

Unchanged around it: LB held + D-pad Up opens/closes (single toggle
owner), B closes, and the out-of-menu LB phone suppression in `Run()`
still runs whenever LB is held.

## 2. Page row — pages move off the bumpers

Bumpers no longer flip pages (the `CtrlJust(LB/RB)` flip handling is
gone). Every page now has a **Page row at the top**:

- Display row 0 on every page: label `Page`, value = the current page
  name (**Duty** / **ELS** / **Garage**).
- **Left/Right on the Page row cycles pages**, reusing `MenuSetPage`:
  pages wrap, and Garage is skipped unless the player is inside a
  garage zone (same availability rule as before).
- A page switch lands with the selection **still on the Page row**, so
  repeated Left/Right taps walk the page list; D-pad Down steps into the
  page's own rows.
- The pages keep their existing rows below the Page row, unchanged:
  Duty keeps Duty/Agency/Loadout/Station, ELS keeps
  SECL/WRNL/Cruise/Takedowns/Scene Lights, Garage keeps its vehicle
  rows plus Store Vehicle. All row handlers now index the page's rows
  from display row 1.
- Opening the menu lands on the Page row of the Duty page (one D-pad
  Down reaches Go On/Off Duty).

Footer text updated accordingly (no more "LB/RB: page"):

```
D-Pad: navigate / adjust    A: select    B: close
```

## 3. Moving with the menu open — Garage/ELS behavior

Because the player can now walk and drive with the menu up, page
availability is live by position rather than by where the menu was
opened:

- **Garage**: the zone clamp is kept — if the Garage page is open and
  the player walks/drives out of the 12 m garage zone, the menu drops
  back to the Duty page on the next tick (`MenuTick` forces page 0 when
  `GarageMenuAvailable()` goes false). Walking into a zone with the menu
  open makes Garage reachable from the Page row immediately.
- **ELS**: no positional gate — it stays available anywhere, and its
  rows keep reflecting the current vehicle (e.g. after getting into a
  police car with the menu open, the footer picks up the ELS vehicle
  and stage as before). The D-pad Left stage key remains a
  menu-closed, driver-only control, so it never fights menu navigation.

## Build

- `build/lspdnx.nro` — **131,072 B**
- SHA256 `290b9f1aed6ae8e3478e65deadef0ac066eb78dea4a70f09c319d56511049e8f`
- ModuleId `bde633c52f1fe37e1126cb884406235c42c135cd`
- build.sh post-checks: **PASS**. Cumulative single NRO (Phase 1 +
  Phase 1.5 + Phase 2 content, with this input rework).

## Hardware retest

1. Open the menu (LB hold + D-pad Up). It opens on the Duty page with
   the **Page** row selected.
2. **Left stick**: walk around with the menu up. **Right stick**: swing
   the camera. Neither should be blocked.
3. **Tap LB and RB**: nothing menu-related happens (no page flip, no
   close); the game sees the bumpers as usual.
4. **Enter/exit a car** with the menu open — F (enter/exit) works, the
   menu stays up.
5. Menu still drives normally: D-pad Up/Down moves the selection,
   D-pad Left/Right adjusts Agency/Loadout on the Duty page, A on the
   Duty row toggles duty (at a station), B closes, LB + D-pad Up
   closes. No phone pops up from D-pad Up, and A/B presses don't leak
   into the game (no jumping/interacting from menu presses).
6. On the Page row, tap D-pad Right: Duty → ELS (→ Duty again outside a
   garage zone; Garage is skipped). At a station garage, the cycle
   includes Garage.
7. Open the Garage page inside the MRPD garage zone, then walk out of
   the zone with the menu still open: the page drops back to Duty on
   its own.
