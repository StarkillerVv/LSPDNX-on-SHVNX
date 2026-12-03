# Hostage crash + abandon — report

**Candidate:** `8aecd0ba` — SHA-256
`8aecd0ba683a8308df97e49e9b1b81ae375a9fbb0cfebd314d1db92f7c989aca`,
1,236,992 B (new unique size — no collision), ModuleId
`94ca733d0f82a0a5cff2d4a5331a80113943d37c`.
**Base:** `a9bba676` (manager-spawn logging). **Files changed:** 2 —
`src/callouts.cpp`, `src/callouts.h`.

## Summary

Two issues from StarkillerVv's Hostage runs (2026-11-15 12:34), plus a
crash report + photo he sent later the same day
(`01794763811_0100b00b51230000_33_y8l2.log`,
`01794763811_0100b00b51230000_34_3pgi.jpg`).

- **Issue A (attempt 1, the abandon) — CONVICTED and FIXED.** The
  callout cleared while he was legitimately driving to it.
- **Issue B (attempt 2, the crash) — the mechanism is CONVICTED from
  the crash log, but it is NOT a mod defect and the triggering item
  is NOT identified.** The crash is a NULL-page dereference in the
  game's own render thread, at 42 m — *before* the arrival latch.
  The arrival latch / beat-0 / choreo path is exonerated for this
  crash. The instrumentation built for the latch has been extended
  to cover the approach, so the next crash's evidence names the
  approach leg instead of arriving empty.

## Issue A — outcome 4 (abandoned)

**What outcome 4 is.** The callout outcome table
(`callouts.cpp`, `CalloutEndScene`): 0 resolved, 1 arrested, 2
fled/escaped, 3 ended by officer, **4 abandoned**, 5 timeout,
6 officer down, 7 false alarm, 8 silent. Outcome 4 is the
"abandon" end: *"Dispatch: call abandoned - cleared"*.

**What triggers it.** The abandon rule, in `CalloutSceneTick500`
(normal path and the choreo band): the officer more than **650 m**
from the scene anchor for **10 continuous seconds** ends the call
with outcome 4. There is a separate 12-minute deadline (outcome 5,
timeout) — that is not what fired here.

**The defect.** The rule had **no arming**: `awayAt` is zeroed at
accept (`CalloutScene{}`), and the first tick after the build lands
starts the 10 s clock whenever the officer is >650 m from the
anchor. The named-store spot band is 80–1200 m and the MVA-table
band 150–1200 m, so a store/MVA pick 650–1200 m away is nearly
guaranteed to abandon while he is legitimately driving to it
(closing 550 m at urban speeds takes ~35 s; even at 30 m/s ~18 s).
The road-node band (230–560 m) is safely under 650 m. The failed
ped step in attempt 1 (#1 handle 0, built 2/3) did **not**
contribute: G-11 tolerates partial failure; only a total failure
aborts (`buildfail`, outcome 8).

**The fix.** New `bool abandonArmed` on `CalloutScene`
(value-initialized false by `CalloutScene{}` at accept; no NSDMI).
Both abandon sites (choreo band and normal path) now set it on
first in-range (dist ≤ 650 m) and only run the `awayAt` clock when
armed. The 12-minute deadline (outcome 5) is untouched — ignored
calls still time out.

## Issue B — the crash (crash-log forensics)

**The log, read directly.** Atmosphere Crash Report v1.7:
Result `0x4A8` (2168-0002), Program ID `0100b00b51230000`,
Exception Type **Data Abort**, Fault Address `0x0000000000000000`,
Address `0x11d`, User Exception Address `0x7e5e414000`, crashed
thread **[RAGE] RenderThread**. No `stall.txt` was uploaded — no
5-second stall, so this is sudden death, not a stall. The photo
shows the moment just before: at the Textile City Binco Clothes
store, **42 m from the marked location**, DISPATCH card visible
("Hostage Situation - Textile City Binco Clothes / Respond to the
marked location"), one ped on the sidewalk by the store, his police
car with lights on, no LSPDNX menu open.

**The faulting instruction (convicted).** PC = game
`game_nx_master.nss + 0x22e9be4`, LR = game `+ 0x2316e74`.
Disassembly of the game binary (`elf_main.elf`, VA =
`0x7100000000` + NSO offset) at the PC:

```
0x71022e9be4: ldr w8, [x3, #284]
```

Register dump at the crash: **X[03] = 0x0000000000000001**.
`[1 + 284] = 0x11d` — exactly the reported Address. The fault is
a load from a pointer argument holding the value **1**, not NULL:
the code guards `x3 == 0` (`cbz x3` one instruction earlier) but
not a small integer, so `x3 = 1` passes the NULL check and the
`[x3, #284]` read faults on the NULL page.

**The faulting function.** `0x71022e9bd0–0x71022e9cf0`, a virtual
method (vtable slot 19, `+0x98`) that updates one slot of a
5-class × 64-slot container on the object `x0`: it reads a byte
flag at `[x0, #177]`, then — if `x3 != 0` — validates `x3` by
reading a magic at `[x3, #284]` and comparing to `0x4E564E54`;
a mismatch increments a global counter and NULLs `x3` (safe).
It then maps `w1` (a bitmask: 2/4/8/16/32 → classes 1/5/2/3/4;
here `w1 = 2` → class 1) via a jump table, reads the cached
handle (`u16` at `[x0 + class*128 + w2 + 1308]`) and pointer
(`[x0 + class*512 + w2*8 + 4832]`), and writes the new handle /
pointer / kind byte, setting the dirty flag `[x0, #3228]`.
The magic check exists precisely to catch a wrong-type pointer —
but the check itself faults when the pointer is a small integer,
because the read precedes the comparison.

**The caller.** `FUN_7102316040` (game `+ 0x2316040`, 9,800 B, ~170
direct `bl` callers) — a render-state / draw-list function in the
RenderThread: it sets GPU states from a byte descriptor, then
iterates a draw list. At the faulting call site
(`0x7102316e70`, `blr x8` through vtable `+0x98` on object
`x28`, args `(x28, 2, w26, x3)`), `x3` is the **return value of
the virtual method at vtable `+0xb0` on the same object**
(`mov x3, x0` after the `blr` at `0x7102316d78`) — and that
getter returned **1**. The enclosing function
`FUN_7100b7a1ec` (which calls `FUN_7102316040` with a descriptor
+ 6 array bases) has two direct callers (`0x7100b80324`,
`0x7100b8677c`), both in undetected-function gaps. The faulting
function and its sibling (`0x71022e9cf4`) have **no** direct `bl`
callers and appear in **no** static vtable in any module ELF
(main, rtld, sdk, subsdk0–3) — they are reached only through a
runtime-built function-pointer table. The magic `0x4E564E54`
appears nowhere in the build-2699 source tree as a literal.

**What this convicts.** The crash is in the game's own
render-thread draw-list processing: a getter returned the small
integer 1 where a pointer-or-NULL was expected, and the
slot-update dereferenced it without a validity check — a latent
game hole. The faulting code is game code, not mod code, and the
mod cannot patch the game's render thread.

**What it exonerates.** The arrival latch (`dist < 25 m`), the
beat-0 tableau, and the choreography did **not** run: the photo
puts him at 42 m, and the latch fires only under 25 m. The
`CalloutPhaseStamp` milestones built for the latch/beat path
would have been empty for this crash — the crash is earlier, on
the approach. The heartbeat's `section=station` is a 1-second
sampled stamp, not a conviction of the crashing section; the
crash log's own thread name ([RAGE] RenderThread) is the
conviction.

**What the mod was drawing at the crash moment — acquitted.**
No LSPDNX menu was open (photo). The A/B offer box draws only
while `g_co.state == kCoOffer`; the offer was already accepted,
so no box was drawn. The welcome screen was long done. The
mod's live contributions at 42 m are game objects, not mod
draws: the callout blip (sprite 58, wanted star), the route, the
dispatch feed card, the 3 scene peds, the 1 scene vehicle.

**The blip — acquitted as a stale-handle write.**
`CalloutMakeBlip()` creates a fresh handle (`ADD_BLIP_FOR_COORD`
→ `BlipSetSprite` → `SET_BLIP_COLOUR` → short-range false →
route) and returns early on a zero handle. `CalloutBlipKeep()`
never touches a stale handle: if `s.blip != 0` it checks
`DOES_BLIP_EXIST(s.blip)` first (or the `g_sn.blipExists`
faith flag) and returns alive; only when the game took the blip
does it zero the handle and recreate. No blip native is ever
called on a handle the game has freed.

**NOT convicted — what the log leaves open.** The triggering
drawable item is **not identified**: the class/object behind the
getter is unknown (no static vtable, no direct callers, no heap
dump in the crash log), so it cannot be said whether the "1"
came from a mod-created drawable (blip/route/card/ped/vehicle)
or from a stock object the scene merely brought into view (the
Binco storefront, an ambient ped, the police car's own lightbar).
Whether the crash reproduces is unproven — it happened once, on
the second Hostage attempt, at 42 m. No guessed fix is shipped:
the mod cannot fix the game's render thread, and removing the
callout blip (the only mod-created HUD drawable) on a
suspicion would be a blind amputation of a shipped feature.

**Instrumentation built (this candidate).** The phase file now
covers the approach, not just the arrival — because this crash
proved the latch stamps arrive too late:

- `CalloutPhaseStamp("accept …")` in `CalloutFinishAccept()`,
  right after the `callout accepted` log: blip handle, intended
  sprite, blip alive (0/1), route (0/1), the four scene-ped
  handles, the two scene-vehicle handles, and the distance at
  accept. (Forward declaration added; `phaseBand` field added
  to `CalloutScene`, reset by `CalloutScene{}`.)
- Band stamps in `CalloutSceneTick500()` (normal path, after
  the abandon block, while the scene is live and unarrived):
  one immediate write per band entry — 220 m, 120 m, 50 m —
  carrying the band, the distance, the blip handle and its
  alive state. Three writes per callout at most. The 50 m band
  is the last milestone before the 25 m latch, so a crash on
  final approach leaves a stamp within 25 m of the scene.
- The latch / beat / sync stamps from the first instrument
  are unchanged.

The next crash's `callout-phase.txt` will therefore name the
last approach milestone reached (accept → band 1 → band 2 →
band 3 → arrive latch) and the live drawables at that moment,
even when `stations.txt` was never saved after it. Combined
with the next Atmosphere crash log (same PC or a different one)
that names whether the render thread died on the approach with
the blip live — or somewhere else entirely.

## Files changed (vs base `a9bba676`)

- `src/callouts.cpp` — abandon arming (`abandonArmed`, both
  sites); arrival-phase stamps (latch / beat / sync); approach
  stamps (accept + bands); `CalloutPhaseStamp` forward
  declaration and widened comment.
- `src/callouts.h` — `abandonArmed` + `phaseBand` on
  `CalloutScene` (plain members, reset by `CalloutScene{}`).

## What did NOT change

The manager-spawn logging, the A/B box lift, the red-dot blip
(sprite 1 on both car sites), the 5-tone cycle, the L3 hold
(500 ms arm), the locker (default-cop preview), the welcome
screen, the heartbeat/watchdog instrumentation, and the v0.9.5
badge are all untouched except as the defect required — which
is nowhere. No blip, route, ped, vehicle, choreo, or DLS
behaviour was changed. The 12-minute deadline (outcome 5) is
untouched. No guessed fix for the render-thread crash is
shipped.

## Gates

- Fingerprint audit: **5/5**; signature audit: **PASS**;
  post-checks: **PASS**.
- Clean build == incremental build, byte-identical
  (SHA-256 `8aecd0ba…`, 1,236,992 B).
- Self-test census: **129** (Check 9 + Check1 10 + Check2 110).
- Host suite: **182 passed, 0 failed** (nothing removed or
  weakened).

## Hardware rows (StarkillerVv)

1. **Manager-start Hostage Situation, drive to it.** The
   callout must NOT abandon before arrival (the arming fix):
   drive the full distance from the accept — even from
   800+ m — and arrive. Send `stations.txt` +
   `callout-phase.txt`: the phase file should read
   `accept …` → `approach band=1` → `band=2` → `band=3` →
   `arrive latch`, with the blip alive at every band.
2. **Arrive at the store.** No crash; scene alive with all
   peds (3/3 built, 3/3 alive on the `callout arrive` line).
   Send the full `stations.txt` + `heartbeat.txt` +
   `watchdog.txt` + `stall.txt` (if any) + `callout-phase.txt`.
3. **If it crashes again on approach:** send the Atmosphere
   crash report (`.log`) + a photo of the moment +
   `callout-phase.txt`. The phase file names the last
   approach milestone and the live drawables; the crash
   log's PC names whether the render thread died in the
   same draw-list function (`game + 0x22e9be4`) or somewhere
   else. Do not re-run the old `3ca348b9` build — this
   candidate supersedes it (same size class, verify by hash).
