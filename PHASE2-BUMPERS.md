# Phase 2 — LB/RB page cycling restored (2026-10-17)

StarkillerVv's order: bring back LB/RB page cycling in the menu. The
Page row from the 12:58 input rework stays fully working alongside.

## Change (src/main.cpp only)

- MenuTick, after the close checks and the garage-zone drop
  (lines 855–863):
  - `CtrlJust(kCtrlRb)` → `MenuSetPage(1)`, return — next page.
  - `CtrlJust(kCtrlLb)` → `MenuSetPage(-1)`, return — previous page.
- Section header comment (lines 707–712) updated to match.

Everything else is inherited from the existing `MenuSetPage`, so the
rules are identical to a Page-row flip: pages wrap Duty → ELS →
Garage, Garage is skipped outside its zone, leaving the zone on the
Garage page drops back to Duty (existing per-frame check), and the
selection lands on the Page row after a flip.

## Non-interactions (verified in code)

- **Close combo**: `CtrlDown(LB) && CtrlJust(D-pad Up)` is checked
  first in MenuTick and returns, so LB + Up still closes; a bare LB
  press reaches the bumper code and flips. On the opening frame
  MenuTick isn't called, and LB was pressed before the menu opened,
  so opening can never trigger a flip.
- **RB + X quick duty toggle**: lives in the menu-closed branch of
  the main loop only; untouched, and unreachable while the menu is
  open.
- **Capture list**: unchanged (the same 11 ids). LB/RB are read, not
  disabled — the game still sees them, same pass-through as before.
- **Phone suppression while LB is held**: unchanged (main loop, runs
  before MenuTick).
- Sticks, triggers, X, Y, vehicle enter/exit: untouched.
- Footer text unchanged ("D-Pad: navigate / adjust  A: select  B:
  close") — deliberate; the bumper flip is additive.

## Build

Cumulative from current source (includes the ELS env-light fix);
supersedes the ELS-fix NRO (`eaaa3dfe…`).

- `build/lspdnx.nro` — 135,168 B
- SHA256 `a7267cccdb4efc82eebef9896113550b1af603be5d51569c858fb2ade59be385`
- ModuleId `7ae09e78ebe8792ed653db867167d161d6b160c6`
- build.sh post-checks: PASS (magic, size, ModuleId stamp, no ctor/dtor tags)

## Hardware check

Open the menu: RB walks Duty → ELS (→ Garage in a garage zone) → back
to Duty; LB walks backwards; selection sits on the Page row after
each flip; LB + D-pad Up still closes; B still closes.
