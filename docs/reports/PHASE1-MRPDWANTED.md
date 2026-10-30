# Phase 1 — MRPD wanted-free zone

StarkillerVv's direction (2026-10-17): *"When mod is loaded, even off
duty, shouldn't be wanted anywhere inside mrpd."* While the player is
inside MRPD, they can never be wanted — mod loaded, any duty state.

## Implementation (`src/main.cpp`)

New section "MRPD wanted-free zone" with `MrpdWantedTick()`, called
from the Run loop right after `StationBlipsTick()` (with the other
station/MRPD ticks, before the duty queue processing).

- **Zone:** the Downtown Police Station (Mission Row) from the
  station table — `kStations[4]` ("downtownInterior", 450.07,
  -993.06, 30). Inside = 2D (x/y) distance to the station Position
  ≤ `kMrpdZoneRadius` = **65.0f** (named tunable constant). 2D on
  purpose: the roof and garage levels share the building's x/y, so
  they count as inside.
- **ENTER** (positional edge): `SET_MAX_WANTED_LEVEL(0)` →
  `SET_PLAYER_WANTED_LEVEL(player, 0, false)` +
  `CLEAR_PLAYER_WANTED_LEVEL(player)` → `SET_POLICE_IGNORE_PLAYER(
  player, true)`. Any stars the player carried in are dropped on the
  doorstep, the cap makes new ones impossible, and police ignore the
  player while inside.
- **INSIDE:** re-assert every ~500 ms (`kMrpdZoneReassertMs`, game
  timer): re-apply `SET_MAX_WANTED_LEVEL(0)` +
  `SET_POLICE_IGNORE_PLAYER(player, true)`, and if
  `GET_PLAYER_WANTED_LEVEL(player) > 0`, clear it the same way as on
  entry. (If the GET native were unregistered, the periodic clears
  unconditionally instead.)
- **EXIT** (positional edge): restore the no-zone baseline —
  off duty: `SET_MAX_WANTED_LEVEL(5)` +
  `SET_POLICE_IGNORE_PLAYER(player, false)` (vanilla, exactly);
  on duty: the duty baseline (see the interaction check below).
- **Duty-independent:** the tick reads only the player position; it
  runs identically on and off duty. Zone membership
  (`g_mrpdZoneInside`) is purely positional, recomputed from the
  live position each tick, so it cannot desync from the player's
  actual location (e.g. dying inside and respawning at a hospital
  outside fires the normal EXIT transition on the next live tick).

## Native verification

All five natives verified in Bap's `include/natives.h` (PLAYER
namespace) and each call is guarded by a one-time
`nativeIsAvailable` probe (cached in `g_mrpdWantedNat`), like the
other sections — a native the runtime does not register skips its
call silently. **None were missing; nothing degraded.**

| Native | Hash |
|---|---|
| `SET_PLAYER_WANTED_LEVEL` | `0xbcd99b4edae55be6` |
| `CLEAR_PLAYER_WANTED_LEVEL` | `0xba5d7196eacb9282` |
| `GET_PLAYER_WANTED_LEVEL` | `0xc378b7f0d175a5b0` |
| `SET_MAX_WANTED_LEVEL` | `0xc0f70a3cdec87ece` |
| `SET_POLICE_IGNORE_PLAYER` | `0xb5b3aae149fc278d` |

## Duty-code interaction check

The duty machine writes the same two natives at its transitions:

| Site | Writes |
|---|---|
| `FinishDutyOn()` | MAX 0, IGNORE on (+ wanted cleared) — global on-duty suppression for the whole shift |
| `FinishRestore()` | MAX 5, IGNORE off (vanilla) |
| `FinishDutyOffFallback()` | MAX 5, IGNORE off (vanilla) |
| Run loop (on duty, per frame) | clears wanted level to 0 |

Findings:

1. **Go on duty inside the zone:** `FinishDutyOn` writes MAX 0 /
   IGNORE on — byte-identical to the zone's inside state. No fight.
2. **Go off duty inside the zone:** `FinishRestore` /
   `FinishDutyOffFallback` land vanilla values (MAX 5 / IGNORE off)
   on a player still standing in MRPD. The zone's ≤500 ms re-assert
   owns the inside state and repairs this automatically; the player
   cannot hold stars in the gap (the re-assert clears any wanted
   level, and the next crime inside starts from the restored cap).
   This is the one deliberate overlap, and it resolves in the zone's
   favor while inside — which is the feature.
3. **Exit while on duty:** the brief's vanilla restore would strip
   the duty machine's global suppression mid-shift (the Run loop's
   per-frame clear would still eat stars, but police would stop
   ignoring the player and the cap would be 5). So EXIT restores the
   **no-zone baseline**: on duty it re-applies the duty values
   (MAX 0 / IGNORE on); off duty it restores vanilla exactly
   (MAX 5 / IGNORE off). Either way the state after exit is exactly
   what the player would have had if the zone did not exist.
4. The Run loop's per-frame on-duty wanted clear is complementary,
   not competing: while on duty it clears the *level*, the zone
   additionally owns the *cap* and *ignore* flags inside MRPD.

## Build

- `build/lspdnx.nro` — **73,728 B** (same size as the door-policy
  build; the addition fit in the existing page-rounded size),
  SHA256 `6a5b53cc7d439b9e4c1c4958d35c19d91bf5dda19e4c8b55670921de08de13ae`,
  ModuleId `cdd9d1f4426fb43b9facf68ee876d1a7db8d86b7`
  (auto-stamped by build.sh, non-zero verified by the post-checks),
  SDK post-checks **PASS**. No other behavior changed — the only
  source delta is the new section + one call in the Run loop.
- Not hardware-tested — that's StarkillerVv's side, per the usual
  loop.

## Hardware retest

1. **Off duty, carrying stars in:** off duty, earn a wanted level
   anywhere in the city (2–3 stars), then drive/run into Mission
   Row (inside the building footprint — lobby, garage, or roof all
   count). On entry the stars must clear immediately and the wanted
   HUD must stay empty.
2. **Off duty, crime inside:** inside MRPD, fire a weapon / attack
   someone — no wanted level may appear, and police must not engage.
   Repeat upstairs and in the garage (2D zone check).
3. **Walk out:** leave the building (past ~65 m from its center).
   Commit a crime outside — the wanted system must behave 100%
   vanilla again (stars appear, police respond, stars decay
   normally).
4. **On duty:** go on duty at Downtown, walk out of MRPD — on-duty
   suppression must be intact outside (no wanted anywhere, as
   before this change). Commit a crime outside, walk back in, then
   go OFF duty while standing inside — within a second the inside
   protection must own the state again (fire a weapon: still no
   wanted). Walk out off duty → vanilla (step 3 again).
