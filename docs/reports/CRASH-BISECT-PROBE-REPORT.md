# Crash bisect probe — render-thread crash, whole-mod draw census

**Candidate:** `3c9814eb0da6e04043b49b92ee9cca2b062ac1798b0e18cc003f7468bcaf8795`
**Size:** 1,253,376 B — NEW unique size, no collision (the 1,241,088 B four-way
set — `65070a5c` / `7adccec6` / `2aab6932` / `e5793349` — does not apply here).
Verify by SHA-256 before booting, as always.
**ModuleId:** `68b42f53f8477301d9ba5a2a5d281f81bd412571`
**Base:** `e5793349` (locker cycle fix, the current tip), reproduced byte-for-byte
before editing.
**NRO:** `lspdnx-3c9814eb.nro` · **Source ZIP:** `lspdnx-src-3c9814eb.zip`
(SHA-256 `35bc1a10bde14490bab7993569e2dfeb5d86fcdd3d2c59b574f8949394e13786`)

**Gates:** fingerprint audit 5/5 · signature audit PASS · post-checks PASS ·
clean == incremental byte-identical (cmp) · self-test census **129 (held)** ·
host suite **182/0 (held, nothing removed or weakened)**.

## Tree reconciliation

The cancelled probe build (builder `1117f7f5`, stopped mid-way 2026-11-15 15:23)
left partial edits in `src/callouts.cpp`, `src/callouts.h` and `src/duty.cpp`
(`src/core.cpp` matched). The tree was restored to the clean `e5793349` state
from `~/workspace/lspdnx-src-e5793349.zip` (all 75 files match the ZIP), then
`./build.sh` reproduced `e5793349` byte-for-byte
(SHA-256 `e5793349780e0adee017ec5ce24ed6317d6cae9316c81db860d688f8dc94b12a`,
ModuleId `32e60a33`) before any edit was made. The partial edits were reverted,
not adopted — the one design they contained (`entPos[6][3]` on the scene) was
re-derived and re-implemented below with its own comment.

## What was built

Five items, from `~/workspace/FOURTH-CRASH-INVESTIGATION.md` §5 plus the
helptext inventory, as ordered 2026-11-15 15:24 and broadened twice the same
day ("blips on the map may also count" / "Not just dispatch or callout, every
system").

### 1. Entity-watch distance fix (plan item 1)

The third-crash loss line read `dist=446` — officer-to-ANCHOR — for a car that
cruises at 18 m/s and had long left its spawn point. The anchor distance said
nothing about where the car actually was.

- New `CalloutScene::entPos[6][3]` (`callouts.h`): the last-known position of
  each scene entity while it existed. `CalloutEntityWatch` records it on every
  tick the entity exists (alive or dead — a corpse is recorded where it died).
- The loss line now carries three new fields, in both `stations.txt`
  (`callout entity lost …`) and `callout-phase.txt` (`entity lost …`):
  - `ent=<m>` — officer-to-ENTITY distance from the last-known position
    (`-1` = no position was ever recorded: the entity was already gone at the
    first post-build tick).
  - `op=<x>,<y>` — the officer's position at the loss tick.
  - `age=<ms>` — time since the scene was built.
- `dist=` (officer-to-anchor) is kept unchanged beside them, so old and new
  readings stay comparable.

### 2. Whole-mod draw census (plan item 2, broadened twice)

The snapshot used to name only the callout's own drawables. The fault is in
the game's draw-list recording (CR-03 in October was tripped by the radar
panel draws downtown), so the next crash's phase file now names the FULL
per-frame load. `CalloutDrawablesSnapshot` (which rides the accept, approach
band 220/120/50 m, arrive-latch and entity-loss stamps) now appends:

- `frame=<n>` — the frame counter (`g_frameNo`), so the stamp is placed in
  the frame sequence.
- `tools=<mask>` — bit 1 = the radar/speedgun readout drew, bit 2 = the ALPR
  cards drew. New `ToolsDrawMask()` (`tools.cpp`/`tools.h`) mirrors the draw
  site's own gates exactly (suspend included, CR-03 test switch included).
- `dls=<on>/<stage>` — siren sounding (1/0) + the staged stage number
  (`-1` = off). New `DlsCensusState()` (`dls_mem.cpp`/`dls.h`). DLS draws no
  panel; the October CR-03 firings correlated with DLS stage 3, so the state
  is the frame's context. One native read — the same read `DlsSirenTick`
  makes every tick.
- `pbox=<0/1>` — the pursuit panel draws while a pursuit is active
  (`PursuitActive()`). It is the live box's sibling construction and stays ON
  in the bisect build — see the verdict reading below.
- `hint=<0/1>` — the CornerHint bar draws this frame (a hint posted in this
  frame, non-empty text). New `CornerHintLive()` (`menu.cpp`/`core.h`).
- `blips=<n> <handle>:<sprite> …` — the mod's live blips at that frame.
  New `BlipLiveCensus()` (`backup_pursuit.cpp`/`backup_pursuit.h`): the tree's
  live-blip set exactly as the blip graveyard (`BlipHandleIsLiveOther`)
  defines it — station blips, checkpoint blips, custody blips, transport
  blip, tools captures + flag + alert blips, scene blip, flee blip, backup
  unit blips, partner blip, pursuit suspect blips + strip/dep marks, service
  blip, duty-car blip. A stored handle whose GUID no longer resolves is not
  listed; a sprite of `0` means the read was unavailable.

Measurement only: the census reads state and native existence/sprite values.
No system's draws are disabled by it, and no blip is removed or turned off
anywhere in this build.

Honest limits, stated plainly:

- The census is a **per-stamp census, not a per-frame ring**: it fires at the
  accept, approach-band, arrive-latch and entity-loss stamps (at most a
  handful per callout). The phase file holds the last stamp before a crash,
  and the frame counter places it. A per-frame ring was not built — the
  phase file is the crash-surviving record, and the stamps are the moments
  that matter.
- The `hint=` leg reads posts from ticks earlier in the frame than
  `CalloutsTick`; hints posted by Pursuit/Backup ticks (which run after it)
  land on the next snapshot, not this one.
- `box=` now reads `0` at every stamp in this build — that is the probe
  proving it ran, not a missing field.

### 3. Box-off bisect probe (plan item 3)

The live dispatch box (the on-scene panel, `DrawDispatchBox` in
`CalloutsTick`) does **NOT draw in this build** — one session, no on-scene
panel. New `kCalloutLiveBoxOff = true` in `callouts.cpp`, gating the call
site; the snapshot's `box=` field is gated by the same flag.

**This is a probe for one session, not a permanent removal.** The box is the
strongest suspect (the only mod drawable drawn every frame for the whole
active callout, live in all four crashes at all phases), and this build is the
decisive test for it.

What still draws, deliberately:

- The **offer prompt box** (A/B accept/decline) still draws — it is the
  accept/decline control itself, not the live box.
- The **pursuit panel** still draws (only while a pursuit is active) — a
  different panel. If a crash happens during a pursuit in the probe session,
  the phase file will show `pbox=1` as the remaining suspect.
- The feed card, the blip + route, the radar/ALPR panels, the menu, the
  CornerHint bar — all untouched.

How to tell this build ran: every `stations.txt` from it carries the line
**`live box off (bisect probe)`** in the header block (after the MRPD lobby
doors line), written by `SaveStationLog` on every save. If that line is absent,
the session was not on this build and its verdict does not count.

### 4. Abandon snap-back fix (plan item 6)

Outcome 4 (abandoned) mislabelled a game-side entity loss as an officer
decision: the Stolen Cop Vehicle's car vanished at 446 m from the anchor, the
abandon rule fell back to measuring to the anchor, and the officer chasing the
car's last-known position read as >650 m away for 10 s.

- In the main abandon path (`CalloutSceneTick500`, the cruise/vehicle
  measurement): when the scene's vehicle is gone — cruise set, a vehicle
  handle stored, its GUID no longer resolving — the abandon clock **pauses**
  (`awayAt = 0` that tick) instead of measuring to the anchor.
- The 12-minute deadline above it still ends the scene; the arming rule
  (`abandonArmed`) is untouched.
- The choreo band's anchor measurement is untouched: its peds stand at the
  anchor, so the anchor is the scene there, not a fallback. A static scene's
  parked car vanishing likewise leaves its anchor rule standing.

### 5. Dead help-probe cleanup (item 7, helptext inventory)

Only what the inventory proves dead — the three game help-bar probes (D2),
whose flags were written and never read anywhere:

- `pullover.cpp` — the `BEGIN/END_TEXT_COMMAND_DISPLAY_HELP` probe lines,
  and the `helpBegin`/`helpEnd` fields in `pullover.h`.
- `traffic_manager.cpp` — the same two probe lines, and the fields in
  `traffic_manager.h`.
- `duty.cpp` — the same two probe lines, and the fields in `DutyNat`
  (`drawMarker` on the same line is kept — it is read at `duty.cpp:3508`).

The game's own help bar is dead (`DISPLAY_HELP_TEXT_THIS_FRAME`: zero call
sites; `BEGIN/END_TEXT_COMMAND_DISPLAY_HELP`: zero call sites). Verified by
grep after the removal: no `helpBegin`/`helpEnd` reference remains anywhere.

**Not touched:** the live CornerHint system (11 posts, 9 distinct texts) and
all Group A posts — the inventory's lean is to keep it as-is. The
already-killed vehicle-menu combo prompt (D1) had nothing left to remove: the
prompt was already gone and only its documenting comment stands in
`ped_menus.cpp:3594-3600`; the combo itself (Right + A arm) is live
functionality and is untouched.

## NOT built, and why

- **Item 4 — cruise leash (~300 m).** Changes PC's free-wander behaviour and
  is a partial fix only; the differentiator (what makes one cruising car
  vanish and another survive) is not convicted. Not built.
- **Item 5 — vehicle-gone re-acquire.** Masks the root cause with a visible
  respawn; premature before the remover is known. Not built.

## Verdict reading (the broadening, folded in)

StarkillerVv's broadening governs how the bisect result is read: the drawing
problem is game-wide, not one patch or one panel, and blips on the map may
also count as triggers.

- **No crash across a session that would otherwise crash → the box is
  convicted.** (The box was the only per-frame drawable live in all four
  crashes.)
- **A crash again → the box is acquitted, and the hunt does NOT close.** It
  points at the rest of the per-frame load the census now names — blips
  (count + handles/sprites in `blips=`), route (`rt=`), feed card
  (`cardLive=`/`cardAge=`), radar/ALPR (`tools=`), DLS state (`dls=`),
  pursuit panel (`pbox=`), CornerHint (`hint=`), menu (`menu=`). Send the new
  Atmosphere log + `callout-phase.txt` + `stations.txt` and the next suspect
  is read off the last stamp's `frame=` line.

## What did NOT change (stated)

- The locker cycle fix, the callout crash instrumentation (approach bands,
  arrive latch, entity watch, split census), the mission-entity calls, the
  manager-spawn logging (incl. the dedicated callout ring), the abandon
  arming, the A/B box lift, the red-dot blip, the 5-tone cycle, the L3 hold
  (contrast + 500 ms arm delay), the welcome screen, the heartbeat/watchdog
  instrumentation, the pullover en-route block, and the v0.9.5 badge — all
  untouched except as the five items above require.
- No blip was turned off, removed, or re-sprited. No other system's draws
  were disabled. No gameplay behaviour changed except the abandon clock
  pausing when a cruise scene's vehicle is gone, and the live box not
  drawing for this one probe session.

## Files changed (15)

- `src/callouts.cpp` — bisect flag + box gate; snapshot census extension
  (`frame=`/`tools=`/`dls=`/`pbox=`/`hint=`/`blips=`); entity-watch position
  recording + `ent=`/`op=`/`age=` fields; abandon snap-back pause.
- `src/callouts.h` — `CalloutScene::entPos[6][3]`.
- `src/dls.h`, `src/dls_mem.cpp` — `DlsCensusState()`.
- `src/tools.h`, `src/tools.cpp` — `ToolsDrawMask()`.
- `src/core.h`, `src/menu.cpp` — `CornerHintLive()`.
- `src/backup_pursuit.h`, `src/backup_pursuit.cpp` — `BlipLiveCensus()`.
- `src/duty.cpp` — stations header probe marker; `DutyNat` help-probe
  fields removed.
- `src/pullover.h`, `src/pullover.cpp` — help-probe fields/lines removed.
- `src/traffic_manager.h`, `src/traffic_manager.cpp` — help-probe
  fields/lines removed.

## How to read the new phase-file lines

A stamp now ends with (example values):

```
… peds=3/0/0/3 vehs=1/1 frame=12205 tools=0 dls=1/2 pbox=0 hint=0 blips=14 123456:58 123457:1 …
```

- `tools=0` — neither radar readout nor ALPR drew; `1` = radar only,
  `2` = ALPR only, `3` = both.
- `dls=1/2` — siren sounding, stage 2; `dls=0/-1` — siren off.
- `blips=14` — fourteen live blips, each `handle:sprite` after it.
- An entity loss reads `entity lost #4 veh alive->gone dist=446 ent=38
  op=1234,-567 age=184000 …` — `ent=` is the true officer-to-car distance
  (38 m), `dist=` the stale anchor distance (446 m).

## Hardware rows for StarkillerVv

1. Boot this build — check `stations.txt` carries **`live box off (bisect
   probe)`** near the top. If it does not, the session is not on this build.
2. Run callouts as usual for a session. **There is no on-scene panel by
   design** — the dispatch card still posts, the blip + route still show, the
   callout still runs; only the bottom-right live box is gone for this one
   session.
3. **If NO crash across the session → the box is convicted.** Say so and send
   `stations.txt` (the probe line proves the build ran).
4. **If it crashes again → the box is acquitted.** Send the new Atmosphere
   log + `callout-phase.txt` + `stations.txt`. The last stamp's `frame=` line
   names the full per-frame load at the crash — blips, route, card, radar,
   DLS stage, pursuit panel, hint, menu — and the next suspect is read off
   it. Do not re-run the box-on build to "confirm"; the census already names
   what was live.
5. Separately, on any callout where a scene vehicle vanishes: `stations.txt`
   should show `callout entity lost … ent=<small number>` (the true distance)
   and the call should **not** end as abandoned (outcome 4) while the
   12-minute deadline still stands.
