# L3 Horn: Hold Sounds at the Current Tone, Release Resets to Wail

Order (StarkillerVv, 2026-11-14 23:44): "Holding L3 for horn works at any
siren tone and release resets tone to wail." Implemented literally.

**Candidate: `21a5425d`** — SHA-256
`21a5425d7b42adff623cb4298f6adb5f238cea933f906bebd0b7159082517112`,
1,216,512 B, ModuleId `4ffbac6c…`
⚠ **Same size as its base `e8c56d0e` (1,216,512 B) — verify by hash before booting.**
Source ZIP: `lspdnx-src-21a5425d.zip`,
SHA-256 `f4a708751ecb3ea5ab1920b40726fe90724ad4c420ededfd274572d482f05156`
(76 files; all five changed files verified byte-identical to the tree).

## Base verification

The tree reproduced `e8c56d0e` byte-for-byte (`e8c56d0edd33e07a…`) before
any edit. Clean build after the edit: fingerprint audit 5/5, signature audit
PASS, post-checks PASS. Incremental build byte-identical to clean. Self-test
census **128 held** (Check 9 / Check1 10 / Check2 109). Host suite **163/0**
(was 162 — the new pin added one check; no check removed or weakened).

## What was actually blocking the hold (found in the code, not assumed)

The tone section never read L3 at all (the section comment said so: "L3
itself is never read, disabled or sampled by this section"). The game owned
the horn, the mod owned the tone, and the two never met. Three concrete
breaks, each read from `src/dls_mem.cpp` + the build 2699 game source
(`CVehicle::ProcessSirenAndHorn`, `Vehicle.cpp:16186+`;
`audVehicleAudioEntity::UpdateSiren`, `vehicleaudioentity.cpp:9971+`):

1. **The stale sequential-press counter decided the horn's tone — at every
   tone, worst at Wail.** The FAST loop's child is picked at creation from
   the counter (`veh+0x1356`), and the counter is the game's own field: its
   release handler writes it (1 on the first release, ++ after) and the
   creation pass consumes it. The mod never wrote it while L3 was held, so
   a FAST loop created by a hold was born on whatever the last release left
   behind — yelp or priority by press history, never the current tone. At
   Wail the mod asserted nothing at all, so the hold was a pure
   press-history lottery. During a burst the same stale value decided any
   re-creation.
2. **The burst deadline fired mid-hold — tone state and audible tone
   diverged.** The burst expiry released the bit and reset the selection
   to Wail, but the game (L3 still held ≥ 200 ms) re-asserted the bit the
   same frame via `PlayVehicleHorn`, so the old FAST loop kept sounding
   after the mod's state had moved on — until L3 was released. A hold
   longer than the burst sounded the wrong tone for the rest of the hold,
   and the next Down-tap stepped from a Wail selection while the machine
   was still FAST on the old child.
3. **The vanilla release arms the siren toggle — but only for short holds.**
   The game's release handler fires on `HistoryPressed(500)` (the press
   within its 500 ms window, `dev_ng/rage/base/src/input/mapper.h:349`)
   and, 200 ms after release, calls `TurnSirenOn(!on)`. A hold shorter
   than ~500 ms is a tap to the game and still toggles the siren OFF.
   This is vanilla, not a mod defect, and this build does not suppress it
   (see "What did NOT change"). The tone reset the order wants still
   fires first, on the release edge — so the tone is Wail either way;
   only the siren flag follows the vanilla toggle for short holds.

## Mechanism built

All in the tone section of `src/dls_mem.cpp` (one declaration each in
`src/dls.h` and `src/pullover.h`); no new native.

- **Pure helper `DlsToneCounterForTone(tone)`** (`dls.h` / `dls_mem.cpp`):
  the press-counter value a FAST loop created during the hold is born on.
  Yelp → 1, Priority → 0 — the `DlsToneStep` entry counters, by
  construction; the host battery now pins the two tables agree, so the
  hold can never drift from the cycle. **Wail → 1**: Wail has no FAST
  child of its own; the hold writes the stock FAST pick — the vanilla
  first-press horn, the tone the pending 5-tone ladder names Wail B.
- **`DlsToneRt.l3Held`** — the physical L3 state on the last tone tick.
  It is NOT reset by vehicle changes (the hand does not move with the
  car), only by the next read.
- **`DlsToneTick`, edge read every tick** — `StopHornDown()` (the
  pullover's existing four-variant control-86 read: groups 0 + 2, normal
  + disabled — reused, newly declared in `pullover.h`; the game still
  owns the control, the mod only reads its level). The read sits before
  the early returns, so the edge can never go stale; the action lives
  past validation, because only a live context owns a reset.
- **Release edge** — `if (l3Released) DlsToneReset("l3 release");` The
  reset goes through the existing tone-state path: the pure step's reset
  row (`DlsToneStep(rt.tone, kDlsToneEvReset)` → Wail), never a counter
  write. A standing Wail resets silently; a live burst or a pending
  entry is cancelled the same way a Down-tap to Wail cancels it. The
  fall-through is safe: the reset clears asserting, pending, the counter
  hold and the re-entry wait, so every block below is inert on that tick.
  Stations line on a live reset: `tone reset (l3 release)`.
- **Expiry deferred while held** — the burst deadline condition gained
  `&& !l3Now`. The deadline is a duration, not a cut: while the physical
  horn is held the burst sustains (the hold block keeps asserting the
  same tone), and the release edge resets it. This is the fix for
  blocker 2. The 8000 / 4000 ms durations are unchanged.
- **Hold block** (after the burst assert, same `sounding` gate) — while
  L3 is held and the machine is sounding: the horn bit every tick
  (against the game's per-frame `StopHorn` clear) and the counter pick
  for `rt.tone` every tick (against the game's release-time press-count
  writes and the creation pass consuming the counter). This is the fix
  for blocker 1.

Known seam, stated: tapping Down mid-hold (burst-to-burst) arms the
re-entry wait for observed SLOW, but the game's own hold re-asserts the
bit, so the wait runs to its 1000 ms cap before the entry lands — the new
tone lands at most one wait late. And a Down-tap mid-hold followed by
release: the release reset cancels the just-tapped burst — literal per
the order ("regardless of which tone was active when held").

## What did NOT change (stated)

- Down-tap cycle (Wail → Yelp → Priority → Wail), burst durations
  8000 / 4000 ms, Down-hold mute, muted-tap-unmutes-at-Wail.
- DLS stages, the stage walk, the megaphone, anything outside the
  tone/horn path.
- **The vanilla L3 tap-toggle**: a hold shorter than ~500 ms still
  toggles the siren off (blocker 3 above). The tone reset fires first.
- No new native. L3 is read (level only), never disabled.

## Multi-state siren work (subsdk6 chat, module v8.6 / pack v3.4)

- **The release reset keeps meaning "home tone" when the ladder lands.**
  It names the state (`kDlsToneWail` through the pure step's reset row),
  never a counter. The ladder (Wail → Wail B → Yelp → Yelp B →
  Priority) keeps Wail as the home tone, so the reset needs no change.
- **The hold's pick is the one place that moves.** Per the subsdk6
  interface (horn released = Wail; held + counter 1 = Wail B; +2 = Yelp;
  +3 = Yelp B; +0 = Priority), `DlsToneCounterForTone` gains the new
  rows (Wail B 1, Yelp 2, Yelp B 3, Priority 0) together with
  `DlsToneStep` — the host-suite pin asserting the two tables agree is
  the guard that they move together.
- **Rename to flag when that wiring lands:** in the future ladder,
  counter 1 is Wail B, NOT Yelp. The current Yelp hold (counter 1)
  becomes the Wail B hold and Yelp moves to counter 2. The current Wail
  hold pick (1) will mean Wail B then — which is exactly the horn's
  voice at the home tone per the interface, so the Wail hold needs no
  re-think, only the table rows.

## Files changed (5)

| File | Change |
|---|---|
| `src/dls_mem.cpp` | `DlsToneCounterForTone` helper; `DlsToneRt.l3Held`; edge read in `DlsToneTick`; release action; expiry deferral; hold block; section comment updated (L3 is now read) |
| `src/dls.h` | `DlsToneCounterForTone` declaration + comment |
| `src/pullover.h` | `StopHornDown()` declaration (definition already existed) |
| `tools/host-suite/batteries.cpp.inc` | New pin: hold pick agrees with the step's entry counters |
| `tools/host-suite/extract.py` | `DlsToneCounterForTone` in the extractor's WANTED list |

## Hardware rows

Siren on, in a police car, DLS stage on. Bring `stations.txt` — look for
`tone reset (l3 release)` (only when a burst was live; a standing Wail
resets silently).

1. **Hold in Wail** — siren on at Wail: hold L3. The horn sounds (stock
   FAST voice) through the whole hold. Release — tone stays Wail, siren
   still on.
2. **Hold in Yelp** — tap Down once (Yelp): hold L3. Yelp sounds through
   the whole hold, including past the 8 s burst (the hold sustains it).
   Release — yelp stops, tone is Wail, stations shows the reset line.
3. **Hold in Priority** — tap Down twice (Priority): hold L3. Priority
   sounds through the hold, including past the 4 s burst. Release —
   tone is Wail, stations shows the reset line.
4. **Muted hold** — mute on (Down hold), tap to Yelp, hold L3: silent
   while muted (mute wins — the hold asserts the same way a burst does,
   the audio stays off). Release — tone shows Wail. Unmute — wail.
5. **Short-hold boundary** — hold L3 for under ~half a second and
   release: the siren toggles OFF (vanilla tap), tone is Wail. Hold
   ≥ ~half a second: no toggle, siren stays on, tone Wail.
