# L3 hold arm delay — report

**Candidate `64af0c00`** — 1,220,608 B, SHA-256
`64af0c009c3128bacd7de104250ee82eb66edf55fe7f737bfe8ae70d61f7707d`,
ModuleId `0f7da65d…`. ⚠ **Same size as base `3eda9139` — verify by hash
before booting.**

**Base:** `3eda9139` reproduced byte-for-byte before editing (clean build
fingerprint 5/5, signature PASS, post-checks PASS). **Gates:** clean build
fingerprint 5/5, signature PASS, post-checks PASS; incremental build
byte-identical (same SHA-256); self-test census **129 held**; host suite
**182/0** (was 180/0; +2 new arm-delay checks). Exactly 4 files changed:
`src/dls.h`, `src/dls_mem.cpp`, `tools/host-suite/extract.py`,
`tools/host-suite/batteries.cpp.inc`.

## The defect (his report, convicted in his log)

A short L3 hold did both things at once: the hold tone started (Yelp),
then the siren turned off. Convicted in `stations_3_3kif.txt` (on
`3eda9139`): two holds, both `tone hold tone=Yelp from=Wail / reentry
sawSlow ms=0 / enter counter=1 / active cntNow=1 / tone reset (l3
release)` followed immediately by `siren rt: sirenOn=0` — the game's
vanilla toggle firing on each short release.

Cause: the game fires the siren toggle on any L3 press released within
500 ms (`HistoryPressed(500)` — the press edge inside the window,
`dev_ng/rage/base/src/input/mapper.h:349`, verified in source, not
assumed: the release handler checks whether the press edge happened
within the last 500 ms, and 200 ms after release calls
`TurnSirenOn(!on)`). The mod armed the hold on the press edge, so a
short hold armed the hold tone AND the toggle fired on release.

## Mechanism built (his order, 2026-11-15: "Arm the hold after 500 ms")

The hold arms only once the press has lasted 500 ms — the game's own
tap window, so the boundary is the game's, not an arbitrary number:

- **Press edge opens the window, nothing more.** `DlsToneTick` records
  the press timestamp (`rt.l3PressAt = now`, game-clock ms) and sets
  `rt.l3PressLive = true`, `rt.l3Armed = false`. The record happens in
  the live path only — a press that began while the context was dead
  (out of the seat, siren off) never opens a window for this press.
- **The arm is the pure gate `DlsToneHoldArmStep(heldMs, armed)`**
  (`!armed && heldMs >= kDlsToneHoldArmMs`, `kDlsToneHoldArmMs = 500`,
  host-covered, boundary pinned: 499 never arms, 500 arms). One shot
  per press: once armed, the check never fires again for this hold.
  The arm body itself is byte-for-byte the `3eda9139` arm (hold-contrast
  tone, FAST-slot value written first, tap re-entry machinery,
  step-release, pending + holdWait), plus `armMs=` on the `tone hold`
  stations line so the log shows the measured hold time at arming.
- **A press released before 500 ms is a pure vanilla tap.** The hold
  never arms: no hold tone, no re-entry, no pending entry left behind.
  The press state is cleared on the release edge at the top of the tick
  (live path and early-return paths alike, so it can never go stale),
  and again by any final release (`DlsToneRelease`) and on a vehicle
  change.
- **The sustain block is arm-gated too.** The bottom hold block
  (`l3Now && sounding`) now requires `rt.l3Armed`. This is the part
  that would otherwise defeat the delay: without the gate, a short
  press would still write the hold tone's FAST-slot value + counter
  through the sustain block and blip the hold tone while the arm was
  still pending. Before arming the mod writes nothing on the hold path
  — the game owns the horn outright (the vanilla horn, on whatever
  child the counter + slot currently name).
- **A release after an armed hold cannot toggle.** The release is past
  the 500 ms window by construction, so `HistoryPressed(500)` reads
  the press edge outside the window and the toggle does not fire.
  Verified against the mapper semantics above, not assumed.
- The release edge still resets the selection to Wail through the
  existing path, as today — the reset is not part of the hold, and a
  quick L3 tap during a burst still resets to Wail exactly as before.

## The accepted trade-off (stated explicitly)

The hold tone starts ~500 ms after the press instead of immediately.
A quick L3 tap is now toggle-only with no hold tone at all; a deliberate
hold is hold-only with the siren staying on. There is no way to have
both an instant hold tone and a toggle-free short press — the 500 ms
window is the game's, and the mod cannot unsay a press the game already
saw.

## What did NOT change

The 5-tone cycle, burst durations/reverts, mute behaviour,
muted-tap-unmutes-at-Wail, the hold-contrast table (Wail/Wail 2/Priority
→ Yelp, Yelp/Yelp 2 → Priority), the release-to-Wail reset, the burst
deadline deferral while held, welcome rows, locker default cop, the
v0.9.5 badge. No new native, no new write mechanism. The mute-dip was
not built (closed as not needed by the hold-contrast build).

## Hardware rows

1. **Quick L3 tap (< 500 ms), siren on:** siren toggles off, and NO
   `tone hold` line appears in stations at all — no hold tone, no
   Yelp blip.
2. **Hold L3 past 500 ms:** the hold tone starts ~half a second late
   (the stations `tone hold … armMs=` line shows the measured delay,
   ≥ 500); release → Wail, and the siren STAYS ON (no `sirenOn=0`
   after the reset).
3. **Hold at each of the five tones:** the contrast table still holds
   (Wail → Yelp, Wail 2 → Yelp, Yelp → Priority, Yelp 2 → Priority,
   Priority → Yelp), release → Wail each time.
4. **Down-tap cycle and mute unchanged:** tap Down through all five;
   Down hold still mutes; muted tap still unmutes at Wail.
