# Phase 1 — DoorLock UX: no standing prompt, 1 m interaction range

Two refinements from StarkillerVv's hardware testing (2026-10-17),
applied to the DoorLock subsystem in `src/main.cpp` (section "door
lock"). Everything else — duty, menu, stations, MRPD wanted zone —
is untouched.

## 1. No standing prompt — feedback only on the state change

His words: *"I don't want to see the state of a door every time I
pass in front. Only the state change. And put it as a helper text
over the minimap."*

- The per-tick help-text prompt is **deleted**: while a door is
  targeted, nothing is displayed at all. The
  `BEGIN/END_TEXT_COMMAND_DISPLAY_HELP` block in `DoorLockTick` is
  gone, along with the now-unused help natives — the
  `kHashDoorHelpBegin` / `kHashDoorHelpEnd` constants, the
  `DoorNatives::help` field, and its availability probe.
- On an actual toggle (Right D-pad flips the state), exactly **one**
  message is posted through the plugin's existing `Notify()` path —
  the same `BEGIN_TEXT_COMMAND_THEFEED_POST` / `..._POST_TICKER`
  ticker the duty messages use, which renders bottom-left, **over
  the minimap**:
  - `"Door locked"` / `"Door unlocked"` for a single door
  - `"Doors locked"` / `"Doors unlocked"` when the pair partner
    flipped in the same press (tracked by a `paired` flag set when
    the cached pair leaf is applied and recorded).
- The default-unlock on first acquisition and the pair-partner sync
  stay **silent** — walking past doors never shows anything, ever.
- Targeting and toggling are otherwise unchanged: same acquisition
  (camera raycast, then proximity fallback), same-floor gate,
  default-unlocked policy, session records, enforcement pass, and
  the menu-open / in-vehicle safety all stand.

## 2. Interaction range is 1 m

His words: *"3m is too far, set it at 1m."*

- New named constant: `kDoorInteractRange = 1.0f` — the
  player ↔ door interaction distance, on **both** paths:
  - **Raycast path:** the acceptance gate in `DoorRayTick` (door
    must stand within the range of the player) now tests against
    `kDoorInteractRange` instead of the old 4 m. The shape-test cast
    itself stays at `kDoorRayLength = 12 m` — the 1 m gate is what
    defines the interaction range.
  - **Proximity fallback:** the sweep radius
    `kDoorFallbackRange` now equals `kDoorInteractRange` (was
    3.0 m), so `GET_CLOSEST_OBJECT_OF_TYPE` only acquires doors
    within 1 m.
- Deliberately **not** changed, per scope: the pair-probe distances
  (the `kDoorUseRange = 4 m` cast length that searches leaf-to-leaf,
  `kDoorPairMaxHoriz`, the ±0.9 m probe offset) and the 80 m
  enforcement radius — state maintenance, not interaction.

## Build

- `build/lspdnx.nro` — **73,728 B**,
  SHA256 `92381294a1e04130d55eaacd9366a01fc5e8137e97622bb0b0479168f3b00905`,
  ModuleId `f4559c11fa2eff15f7ff72165fafa1699a59450a`
  (auto-stamped by build.sh), post-checks **PASS**.
- Binary verified: all four strings (`Door locked`, `Door
  unlocked`, `Doors locked`, `Doors unlocked`) are present; the old
  `"Right D-pad: Lock door"` / `"Right D-pad: Unlock door"` prompt
  strings are gone.
- Not hardware-tested — that's StarkillerVv's side, as usual.

## Hardware retest

1. **Silence on approach.** Walk past ordinary doors (and the MRPD
   lobby doors). Nothing is displayed at any point — no prompt, no
   help box, nothing over the minimap.
2. **Toggle within 1 m.** Stand within 1 m of a door, aim at it
   (or face it for the fallback), press Right D-pad → exactly one
   line appears over the minimap: `Door locked`. The door now
   refuses to open. Press Right D-pad again → one line:
   `Door unlocked`, and the door opens.
3. **Out of range.** Step back to ~2 m from the same door and press
   Right D-pad → **no toggle is possible**: the state does not
   change and no message appears. Same for aiming at a door 2–4 m
   away with the camera — the ray may reach it, but the 1 m gate
   rejects it.
4. **Pair.** At the MRPD lobby double doors, stand within 1 m of
   one leaf and toggle → one line: `Doors locked`, and **both**
   leaves refuse to open. Toggle again → `Doors unlocked`, both
   open.
5. **Default-unlock stays quiet.** Approach a door DoorLock has
   never touched: it is silently set unlocked on acquisition (the
   policy from PHASE1-DOORPOLICY.md) — no message appears; only
   your own Right D-pad press ever produces one.
6. **Negatives still hold.** Open the Duty menu near a door: Right
   D-pad only navigates the menu, no door message. In a vehicle
   near a door: no toggle, no message.
