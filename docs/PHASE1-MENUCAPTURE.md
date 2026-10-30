# Phase 1 — menu input capture + MRPD IPL

Two changes in `src/main.cpp`, nothing else touched.

## Menu input capture

Requirement (StarkillerVv, hardware): while the LSPDNX menu is open, the
D-pad and the A and B buttons belong to the menu exclusively — no press
may leak through to the game while navigating.

### What the old code did

`MenuTick()` disabled the controls — but only on the frames it reached
the disable block. Order inside the old `MenuTick()`:

1. LB held + D-pad Up just pressed → close menu, **return** (no
   `DISABLE_CONTROL_ACTION` calls at all on that frame).
2. Disable block (groups 0 and 2).
3. B just pressed → close, return; navigation; A activate.

So exactly one frame per menu session ran with the menu open and zero
controls disabled: the frame the menu closed via LB+Up. The frame the
menu *opened* also ran no disables (the Run loop set `g_menu.open` and
moved on; `MenuTick` starts the next frame).

### What it does now

The disable block is extracted into `MenuCaptureInput()` and runs:

- **First thing in `MenuTick()`**, unconditionally, before either close
  check — every tick while the menu is open is a capture tick, including
  the tick that closes it.
- **On the frame the menu opens** (Run loop, right after `g_menu.open`
  is set).

Controls disabled, in both control groups 0 and 2, on every capture
tick: FRONTEND_UP 188, FRONTEND_DOWN 187, FRONTEND_LEFT 189,
FRONTEND_RIGHT 190, FRONTEND_ACCEPT 201, FRONTEND_CANCEL 202 — plus the
same extras phase 1 already blocked (FRONTEND_X 203, FRONTEND_Y 204,
LB 205, RB 206). Nothing else added or removed.

The menu's own input reading is unchanged: it reads group 2 via
`IS_CONTROL_*` OR'd with `IS_DISABLED_CONTROL_*` (`CtrlJust`/`CtrlDown`),
which still see disabled controls — navigation, the 280/70 ms hold
repeat, and B-to-close behave exactly as before. While the menu is
closed nothing is disabled (the separate LB-held phone suppression from
PHASE1-PHONEFIX is untouched).

## MRPD IPL

Mission Row's full interior (locker room, cells, back rooms) lives in
the heist police-station IPL, which base SP does not stream. The plugin
now keeps it loaded:

- `MrpdIplTick()` runs once per Run-loop iteration. The first time the
  player ped exists in the world, it calls
  `STREAMING::REQUEST_IPL("hei_dt1_19_interior_0_heist_police_dlc_milo")`
  and sets the session flag `g_mrpdIplRequested` — requested exactly
  once per session at that point.
- After that, whenever the player is within 300 m of the Downtown
  Police Station position (station table, 450.07, -993.06) and
  `STREAMING::IS_IPL_ACTIVE` for the IPL returns false, it re-requests
  it.
- `REMOVE_IPL` is never called — the interior stays for the session.

## Build

- `build/lspdnx.nro` — 53,248 B (phase-1 + fixes build was 49,152 B)
- SHA256 `6283fa4911097acf40b75562e29002340f6889406a71743cc93fd826302beac8`
- ModuleId `e0f4f3b64bbfd79c213c3353f44cc645af555810` (auto-stamped by
  build.sh, verified non-zero on disk)
- Post-checks PASS

## Hardware retest

Menu capture:
1. At a station, open the menu (LB + D-pad Up).
2. Navigate with the D-pad (up/down rows, left/right on Agency/Loadout)
   and press A and B — confirm no game actions fire from D-pad/A/B
   while navigating: no phone, no jumping/selecting in the game,
   camera and character unaffected.
3. Press B to close the menu — controls return to the game immediately
   (D-pad Up opens the phone again, A/B act normally).

MRPD interior:
4. Enter Mission Row and check the full interior is present: locker
   room / cells / back rooms.
