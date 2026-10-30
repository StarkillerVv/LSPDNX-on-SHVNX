# PHASE1-DOORFEED — door feed messages replace themselves

StarkillerVv (2026-10-17): "Door lock/unlock feed should erase the
last lock status so only one appears at the time." Toggling doors
quickly stacked one ticker entry per toggle; now a new door status
removes the previous door item from the feed before posting, so at
most ONE door message is ever visible.

## Mechanism

The SDK's ticker post returns the feed item's handle and the
removal native exists, so no drawn-text fallback was needed:

- `HUD::END_TEXT_COMMAND_THEFEED_POST_TICKER` returns `int32_t`
  (hash `0x187df98ed95e5557`) — the shared `Notify()` was discarding
  that return value.
- `HUD::THEFEED_REMOVE_ITEM(int32_t)` (natives.h:5634, hash
  `0x35a0954fc4dc4cad`) retires a posted item by handle.

DoorLock now posts through a dedicated `NotifyDoor()` (next to
`Notify()` in src/main.cpp) which:

1. keeps the handle of the last door post (`g_doorFeedHandle`,
   plus a posted flag so the first post never removes),
2. before each new door post, removes the previous handle —
   guarded by a one-time `nativeIsAvailable` probe of the removal
   hash, per project idiom,
3. posts the new status and stores its handle.

Retiring a handle whose item already scrolled out of the feed is a
harmless no-op in this native family, so the stored handle is
removed blind at the next toggle — there is no expiry tracking.
If the removal native were unregistered, `NotifyDoor` degrades to
the old stacking post (nothing breaks).

Scope: **door messages only** — "Door locked" / "Door unlocked" /
"Doors locked" / "Doors unlocked" from the toggle site (the only
caller). Duty, ELS and garage notifications still go through the
shared stacking `Notify()`, untouched. The silent paths (default
unlock on first acquisition, pair sync) stay silent.

## Build

- `build/lspdnx.nro` — **135,168 B**, SHA256
  `49711c6b3bb59874d9fe1261f058d05b59ed307348af253c5f569567d38bf658`,
  ModuleId `62da430e58c2d5b8f01831559492fdf523dc6119`,
  build.sh post-checks **PASS** (cumulative with all Phase 1/1.5/2
  content). The removal-native hash constant is confirmed present
  in the compiled ELF.

## Retest (hardware)

1. Stand at any catalog door (MRPD lobby pair is the easy one) and
   toggle it several times in quick succession with Right D-pad.
2. Expected: the feed never shows more than one door line — each
   toggle visibly replaces the previous status ("Door locked" →
   "Door unlocked" → …) instead of a growing stack.
3. Toggle a paired door: same behavior with the plural forms.
4. Sanity: trigger a duty notification in between — it still posts
   normally and does not disturb the door line's replacement
   behavior on the next toggle.
