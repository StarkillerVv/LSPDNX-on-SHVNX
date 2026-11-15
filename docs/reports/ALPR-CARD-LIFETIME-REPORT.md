# ALPR CARD LIFETIME — plate cards now live 10 seconds, hard-capped

StarkillerVv's report (2026-11-14): "ALPR plates take too long to
disappear." His correction to the first brief, verbatim: "Leave it
10s.. now its like never going." — the target is a 10-second total
on-screen life from a card's first read, and his words convict the
standing behaviour as effectively unbounded. He was right, in the
literal sense, for one of the two card classes (source pass below).

Base discipline: the untouched tree was clean-built first and
reproduced `4c4f0d28…` byte-for-byte before any edit. Badge stays
v0.9.4. Diff vs the base = exactly one file, `src/tools.cpp`.

## What stands on screen today (source pass, citations)

Two card classes draw in `ToolsDrawAlpr` (tools.cpp:1230), right-edge
stack, cruiser context only:

1. **The ticker** — plate-style cards from the 6-deep read ring
   (`ToolsTickerPush`, tools.cpp:1044; pushed at :1145). Since the
   2026-11-08 order only **flagged** reads are pushed; clear reads
   (the old green chip) never reach the screen. The push stamps
   `r.at = now` — and **nothing ever reads that stamp again**. The
   ticker has NO lifetime term at all: a card is retired only when
   six newer flagged reads evict it from the ring. In light traffic,
   or parked, a flagged card stands **forever**. This is the "never
   going" he reported.
2. **The pinned alert card** ("ALPR HIT" + plate + reason, one at a
   time) — armed on a hit past the 30 s alert silence at
   `alertUntil = now + 60000`: **60 s** (old tools.cpp:1176). The tick
   housekeeping retires it at expiry, when its vehicle stops
   existing, or when a newer hit replaces it.

Refresh/queue terms: a plate cannot be re-read inside the 60 s
dedupe window (`kToolsAlprDedupeMs`, tools.cpp:539; the stamp is on
every read, hit or clear). But beside a flagged car that stays in
range, the 60 s lapse re-reads it: a fresh ticker push (another
unbounded card) and — the 30 s silence having lapsed — a fresh 60 s
alert pin. So in practice both classes could stand indefinitely.
The one mercy: a same-plate refresh can never land *inside* 60 s of
the previous card, so a per-card cap of 10 s from its own read is
automatically a hard cap from first display — no refresh path can
stretch a standing card.

Not cards, untouched: the blip the hit puts on the flagged car and
the radar's per-vehicle capture blips (60 s each) are engine state,
not display; the flag/pullover-preference state behind them is
unchanged.

## The fix (src/tools.cpp only, three edits)

- New constant `kToolsAlprCardMs = 10000` (tools.cpp:546), beside the
  other ALPR cadence constants.
- **Pinned alert card: 60 s → 10 s.** The arm is now
  `alertUntil = now + kToolsAlprCardMs` (tools.cpp:1176). The
  existing housekeeping retirement is unchanged.
- **Ticker cards: no lifetime → 10 s.** The draw
  (tools.cpp:1274) now skips any read at or past
  `kToolsAlprCardMs` of age: it draws nothing and takes no stack
  slot, so the stack closes up over it. A read is drawn only inside
  the 10 s from the read that pushed it — a queued read can never
  surface stale, because its clock starts at its read, not at some
  later display turn.

In simple words: every ALPR plate card — the pinned ALPR HIT card
and each ticker card under it — is now gone 10 seconds after the
read that produced it, and nothing can keep it up longer.

## Preserved

- Detection and flag logic, the flag rolls, the 60 s per-plate
  dedupe, the 30 s alert silence, the beep/feed on a hit, the alert
  blip, the shared Tools Radius (radar + ALPR envelope), the
  speedgun/radar readout and its interplay with the ALPR context,
  and the persisted LXP9 settings format — all byte-identical code
  paths; only the two display lifetimes above moved.
- The pinned card at 10 s stays readable: plate + reason at the
  shipped scales, unchanged.

## Gates

- Fingerprint audit 5/5 · signature audit PASS · post-checks PASS
  (both builds).
- Clean build == incremental build, byte-identical:
  `22867db0d73832440b9f52c533208707da7d44d9fae839658f1e6b2856aacb3e`.
- Self-test census **115, delta 0** — no self-test call sites
  touched; the change is display-path only.
- Host suite **162 passed / 0 failed**, unchanged. Stated plainly:
  the suite assembles DLS extractions only, by construction;
  tools.cpp is outside its scope, so the ALPR lifetime rests on
  this source pass + the hardware rows below.

## Candidate

- NRO: `lspdnx-22867db0.nro`, SHA-256
  `22867db0d73832440b9f52c533208707da7d44d9fae839658f1e6b2856aacb3e`,
  1,118,208 B, ModuleId `c4aeae5bce0cb13ba0637206f62d29ba57f97c2a`.
  ⚠ **Size collision:** 1,118,208 B is an eight-way collision class
  among delivered NROs (incl. the base `4c4f0d28`) — the hash is the
  only identity. Verify by SHA-256 before copying to SD.
- Source ZIP: `lspdnx-src-22867db0.zip`, SHA-256
  `0ab333e3947e9dd7e1d19f7ddfaa95bafdeead8b2a94a6bcfffc961288d8d1c2`,
  914,483 B, manifest identical to the `4c4f0d28` ZIP (76 entries),
  contents differ in exactly `src/tools.cpp`, every member
  byte-identical to the built tree.

## Hardware rows

- (a) Drive past traffic with ALPR on: a flagged plate's cards
  appear, and both the pinned ALPR HIT card and the ticker card
  are gone ~10 s after the read.
- (b) Sit in traffic with the same flagged car in range: no card
  lives forever — each display dies at its own 10 s; the car can
  only be re-read after the standing 60 s dedupe, as before.
- (c) Radar and speedgun readouts behave exactly as before.
