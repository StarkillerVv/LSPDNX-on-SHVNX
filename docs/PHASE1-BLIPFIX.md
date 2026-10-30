# Phase 1 — Station blips fix (keeper + sprite verification)

StarkillerVv's hardware evidence (2026-10-17), two rounds:

1. With the build that added the station blips, **no station blips
   appeared at all**.
2. A pause-map screenshot at LSIA then refined it: the map legend
   has **no "Police Station" entry** (it would sort between
   "Point Of Interest" and "Ponsonbys"), and a lone **"Point Of
   Interest" pin** sits in the airport area — exactly where the LSX
   station blip belongs. So the blips *are* being created; they
   just render with the default sprite.

This build attacks both halves: blip creation is now a maintained
state (not a one-shot), and the sprite application is verified by
readback and logged, so the next hardware run separates the
remaining causes instead of guessing.

## Diagnosis, part 1 — the creation race (why none appeared)

The original `StationBlipsTick()` created all 11 blips **exactly
once**, on the first tick where the player ped existed, gated by a
session flag set *before* the creation loop ran. In the Run loop,
`MrpdIplTick()` runs immediately before `StationBlipsTick()`, and
on that same first player-ready tick `MrpdIplTick` calls
`DLC::ON_ENTER_MP()` — the ~10 s MP transition that resets the
script/HUD world around it. The fresh blips were created inside
that window; the one-shot flag then guaranteed they never came
back. A blind one-time create racing HUD/session setup has no
recovery by design — the MP window is just the biggest reset in
this plugin's boot sequence.

## Diagnosis, part 2 — the sprite doesn't stick (the LSIA evidence)

The screenshot proves creation itself works (a blip exists at the
LSX position) but renders as sprite 1 (the generic POI pin), and
the legend — which only lists categories actually present — has no
"Police Station" group. So `SET_BLIP_SPRITE(60)` is not taking
effect, at least not durably. The wrapper was audited in
`include/natives.h`: `SET_BLIP_SPRITE(Blip blip, int32_t sprite)`
invoking the SDK's Switch hash `0x1a5b5ba56167d412` with
(blip, sprite) in that order — name, hash, and argument order are
all correct, and a direct `ScriptHook::invoke` with the same hash
would be the identical call, so no fallback branch exists to add.
What discriminates the remaining causes is evidence per call:

- **invoke status** — if `getNativeCallStatus()` after the SET is
  not `NativeCall_Ok` (0), the host/game rejected the call itself;
- **readback** — `GET_BLIP_SPRITE` exists in the SDK
  (`0xf33cd92713fc4e3a`); if the status is Ok but the readback
  stays 1, the call is accepted and this build refuses/ignores
  sprite 60 — a different next step than a failed call.

Both are now captured on every application and logged (below).

## What was built (`src/main.cpp`, station blips section)

**The keeper** (replaces the one-shot):

- **Per-station handles:** `Blip g_stationBlips[11]` (0 = none),
  declared with the station-log code so `stations.txt` can report
  them. The plugin never removes a blip; the keeper only replaces
  ones the game took away.
- **Creation gate:** nothing is created until **both** the MP step
  has been attempted (`g_mrpdMpEntered` — set whether `ON_ENTER_MP`
  ran or was skipped/unavailable) **and** the player ped exists.
  Blips are never born inside the transition window.
- **~2 s maintenance pass** (`kStationBlipCheckMs`, game-timer
  throttled): per station — handle 0 → create; handle fails
  `DOES_BLIP_EXIST` (`0x12dd4a0b247d9b4d`) → zero and recreate in
  the same pass; handle alive → **re-assert sprite and colour**
  (a blip can survive with its properties wiped to defaults, which
  is exactly the LSIA failure shape) and refresh the readback.
- **Creation properties, unchanged:** `ADD_BLIP_FOR_COORD` at the
  table Position, sprite **60**, colour **3** (BLIP_COLOUR_BLUE),
  display **4** (DISPLAY_BOTH), `SET_BLIP_AS_SHORT_RANGE(blip,
  false)`, station name via the `BEGIN_TEXT_COMMAND_SET_BLIP_NAME`
  pattern. A 0 from `ADD_BLIP_FOR_COORD` leaves the slot at 0 for
  the next pass.

**Sprite verification + logging:**

- `ApplyStationBlipSprite()` is the single place the sprite is
  set — at creation and on every keeper re-assert. It captures
  `getNativeCallStatus()` immediately after the SET invoke and
  then reads `GET_BLIP_SPRITE`, storing both in
  `g_stationBlipDiag[i]` (`spriteStatus`, `spriteRead`).
- `stations.txt` gains a **"Station blips:"** section (buffer
  bumped 1024 → 2048 to fit it): one line per station —
  `name: handle=<h> spriteSet=<status> spriteNow=<readback>`
  (`-` = never called/read). The log is marked dirty on creation
  and whenever a status/readback value changes, so the file
  carries the latest truth without being overwritten every pass.
- **Native safety:** all nine HUD hashes (the original seven +
  `DOES_BLIP_EXIST` + `GET_BLIP_SPRITE`) verified in
  `include/natives.h`, probed once into `StationBlipNatives`.
  Degradation: no `ADD_BLIP_FOR_COORD` → keeper inert; no
  `DOES_BLIP_EXIST` → created handles are trusted (blind
  re-creation would duplicate); no `GET_BLIP_SPRITE` → readback
  stays "never read" but the status is still logged; a missing
  property/name setter → the **bare blip is still created**.
- No other behavior changed. The stale one-shot description in
  PHASE1-DOORPOLICY.md carries a superseded pointer to this file.

## Build

- `build/lspdnx.nro` — **77,824 B**, SHA256
  `78537c672786ebd27e74350d005aee1af0c100bd3304b1b6c70808be7e90a972`,
  ModuleId `a2e0a03bf05bafd28c28b815f201da3d2fb527ff`
  (auto-stamped by build.sh, verified non-zero on disk),
  post-checks **PASS**.
- Verified in the built ELF: the `ADD_BLIP_FOR_COORD`,
  `DOES_BLIP_EXIST`, `SET_BLIP_SPRITE`, and `GET_BLIP_SPRITE`
  hash constants are all materialized.

## Hardware retest

1. **Boot and wait out the MP transition** (the usual ~10 s
   "entering online" freeze, exactly once).
2. **Pause map:** all **11 stations** show the **blue
   police-station blip (sprite 60)** — and the legend now has a
   "Police Station" entry — each blip labelled with its station
   name, far ones (Paleto, Sandy, Beaver Bush) visible from across
   the map.
3. **Minimap:** drive to any station — its blip shows nearby.
4. **Endurance:** play 10+ minutes, cross the map, die/respawn —
   blips all still there, no duplicates.
5. **Send back `stations.txt`** (in `switch/gtav-scripthook/
   settings/`): the "Station blips:" section is the verdict —
   `spriteSet=0` + `spriteNow=60` means the sprite path is
   healthy end to end; `spriteSet=0` + `spriteNow=1` means the
   game accepts the call but won't hold sprite 60 (next step is
   then about the sprite id/build, not the call); a non-zero
   `spriteSet` names the rejection directly.

**Superseding note (2026-10-17, hardware direction):** the keeper fix
above works — blips render as blue police badges — but with
`SET_BLIP_AS_SHORT_RANGE` **false** they edge-clamped along the
minimap border from anywhere on the map, which StarkillerVv rejected.
The short-range value is now **true** in both the creation path and
the keeper's per-pass re-assert (existing blips are corrected without
recreation): the frontend map still shows every station from
anywhere (display 4, DISPLAY_BOTH), while the minimap only shows a
station blip once it is within minimap range.
