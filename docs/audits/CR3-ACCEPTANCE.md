# CR-03 acceptance — Speed Radar build 04b64ee9 (two-leg protocol)

> **ADDENDUM 2026-10-21 — the operative acceptance test has changed.** CR-03 fired three more times (firings 6–8) on drives to Manager force-started callouts with the radar OFF — the standing surface was the live dispatch panel alone (27/frame; census + diet in docs/AUDIT-FLAW-REGISTER.md's CR-03 chapter). The acceptance drive is now: on the diet build (`9de1bd5a…`, panel 26/frame), Manager-start 'Taxi Driver Dispute', 'Trespassing - Property' and 'Parking Dispute' back-to-back and drive to each scene; clean arrivals on all three pass. The two-leg protocol below stays on file as the radar/ALPR-at-load record; its Leg A/B sweeps targets are no longer the gating test.

Prepared 2026-10-19 (proactive research run) after the Speed Radar
FULL REPLACE build landed. Read-only preparation: no source edited,
no build run. This file sharpens the acceptance drive stated in
RADAR-ALPR.md's Retest section; it does not replace it.

## Build identity (verified on disk, 2026-10-20 00:57 UTC)

- `build/lspdnx.nro` — 765,952 B, SHA256
  `04b64ee9d379e68d985067de34f186974337eb0f3095a855743ec75be1287bf9`
  — matches the delivered claim exactly (no stale-file risk).
- `build/tests/lspdnx-drawsoff-cr03.nro` — 761,856 B, still on disk.

## Why one leg is not enough

Draw accounting (RADAR-ALPR.md, census method of
docs/CR3-DRAW-CENSUS.md; a text element = 8 HUD natives):

- Before: worst 205/frame, typical cruise 99/frame.
- Now: radar surface 62 → 8/frame; combined worst 205 → **143**,
  typical cruise 99 → **45**. The remaining worst case is almost
  entirely ALPR: **135 of the 143** (alert pinned 26 + 6 ticker
  cards × 18), untouched by the rework.

What the logged evidence actually covers:

- The 5 CR-03 firings ran draws ON with the radar panel drawing.
  Crash #5's session (stations log): sweeps 80, **ALPR reads 0** —
  its ALPR surface was the 1-call idle check, not the ticker.
- The draws-off discriminator run (his stations.txt,
  `lspdnx-stations_10_5izj.txt`): `tools: alpr reads 0 hits 0
  radar overspeeds 0 sweeps 622 … draws=OFF (CR-03 test)` — clean,
  but again **reads 0**: the ALPR ticker/alert surface has never
  been present in a logged firing NOR in a logged heavy clean run.

Conclusion, stated honestly: the radar panel's sustained load is
the convicted class; ALPR at full ticker + pinned alert
(135/frame — above the radar panel's 62–70) is **untested at
load**, neither convicted nor cleared. The delivered acceptance
criterion (stage 3, downtown, 622+ sweeps) measures radar sweeps
only and can pass at the 45/frame cruise load without the
143/frame state ever occurring.

## Leg A — radar leg (as already ordered)

Draws-on production build `04b64ee9`, on duty, radar on, DLS
stage 3, sustained downtown drive until stations.txt shows
**sweeps ≥ 622** (heavier than every firing session and equal to
the draws-off run). Overspeed captures standing are fine — the
capture card is a feed post, not a per-frame draw.

## Leg B — ALPR worst-case leg (new)

Same build, same drive conditions, **ALPR on**:

1. Drive downtown traffic until the ticker is **full — 6 read
   cards visible** — and keep driving so it stays full (new reads
   replace old; the surface is drawn every frame regardless).
2. Strong form: continue until an **ALPR hit pins the alert card**
   (red card on top of the stack) and drive several minutes with
   alert + full ticker standing — that is the true 135/frame
   ALPR surface, 143 combined.
3. Sustain ~10 minutes total in that state, stage 3, downtown.
4. Proof: send stations.txt + one mid-leg screenshot showing the
   full ticker (and the alert, if pinned). The screenshot is the
   direct proof of simultaneity — the log's `alpr reads` counter
   is cumulative and cannot prove the ticker was full *while*
   driving. Log fields to read on return: `alpr reads`, `hits`
   (≥ 1 proves an alert pinned at some point), `sweeps`,
   `over`/`canary` (W-01 stays 0).

## Verdict logic

- Crash on Leg B with the ticker full → the ALPR draw surface is
  convicted at load; the diet options are already counted
  (docs/CR3-DRAW-CENSUS.md §1): merging/dropping the per-card
  quadrant text saves 8/card (−48 at 6 cards → ALPR max 87,
  combined 95); a ticker cap 6 → 4 saves a further 36. No build
  until StarkillerVv picks.
- Both legs clean → the CR-03 fix is accepted at the true worst
  case (143/frame), not just at cruise load, and the CR-03 file
  can close.

## Explicitly not in scope

- The pursuit panel rework — deferred by StarkillerVv
  2026-10-19 ("Well rework that later"); not part of this test.
- The two veto flags in the Speed Radar delivery (ALPR envelope
  45 m → 70 m convergence; the newest-capture pullover mirror) —
  his call, already in front of him; this protocol works under
  either outcome (at Radius < 70 the ALPR leg just needs denser
  traffic to fill the ticker).
