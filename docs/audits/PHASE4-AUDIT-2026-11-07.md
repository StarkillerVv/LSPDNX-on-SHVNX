# Phase 4 — Quick Audit (2026-11-07, evening)

Scope: the DLS config migration (prep `PHASE4-NEW-DLS-MIGRATION-PREP.md`),
from dispatch (14:06) through the boot-hang investigation. Status at
writing: **NOT ACCEPTED — blocked on a boot hang. The migration logic
itself is proven everywhere it can be proven off hardware; no Phase 4
build has yet reached gameplay.**

## Candidate chain (all on the `443095a7` tip)

| Build | What it is | State |
|---|---|---|
| `e9838608` | Phase 4 migration (census 181 → 204) | Hangs on boot |
| `6be8ac43` | Yield correction on top (census 211) — same size as e9838608 | Hangs on boot |
| `7d9dc034` | Diagnostic #1 (heartbeat only) | Booted, evidence gathered |
| `5913222d` | Diagnostic #2 (self-test markers) — same size as #1 | Booted, evidence gathered |
| `57fd04ce` | Bisect A (per-frame DLS runtime off) — same size as Phase 4 pair | Still hangs |
| Bisect B | Self-test `DlsAttach` probes removed | Built (premise corrected, see below) |
| `5ce3e2d9` | Bisect C (MP load first, heavy work deferred) — same size again | Delivered 18:01, **not yet booted** |

`443095a7` (the pre-Phase-4 tip) boots fine, confirmed by him today —
everything above Phase 4 is cleared by that split, including the DLS
switch, ID icon and agency rows at least at boot level.

## Conformance to the prep — delivered as ordered

- Declared 1-based stages from `<Stages>` (1..8, refuse-whole), stock
  only where declared; legacy files keep legacy behaviour bit-for-bit.
- Explicit OFF state; cars start off at boot / entry / duty.
- New keys exactly as specified: tap Left on + cycle with wrap, hold
  Left off, hold Down mute, tap Down inert (reserved).
- Per-stage `pullover=` replaces the stage-3 gate (defaults: Stage 3
  only). Tiers and the Config cycle removed; `dls-<model>.xml`
  override in; the 14 staged configs embedded word-for-word;
  ambulance/firetruk bare. DLS On/Off menu setting kept.
- Brightness parser widened to 0..1000 **and** the corona (+0x28)
  compose ported — `brightness="110"` in the defaults can now show.
- Breathe forcer ported (editor's veh+0x1230 approach); never engages
  on a stock stage.
- Direction × steady parity: the Stanier pin in the suite is the real
  setting-13 table (360/360 records transcribed from the editor
  harness); all six bar lamps compose bit-exact under the corrected
  effective-delta rule, light 2 = `3CF7EA04`; the old rule reproduces
  the diagnosis's broken words bit-for-bit, so the check discriminates.
- Cross-read: the editor's host-compiled parser, an independent model,
  and this tree's suite read all 14 files with **zero field
  disagreements**.
- Flagged, not improvised (correctly held): pin/boost retirement not
  done (not ordered); new-format `steadyf` follows the editor's recipe
  (legacy keeps the flat write).

## The yield correction — handled on the true basis

The first build wrote the act-as-if flag on declared configs; today's
finding (his editor hardware test + game source: the flag is
additive-only, both programs write the same native
`SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON`) killed the October claim.
`6be8ac43` removes the write on new-format configs; yield steers
LSPDNX's internal effective state only; one hygiene restore remains for
legacy episodes. The October record is corrected in the prep: what was
hardware-proven then was lights-while-muted, nothing about traffic.

## The boot hang — evidence ledger

Symptom: "Entering Online" forever (≥10× the healthy ~10 s), picture
rendering, on both Phase 4 builds. Loading method cleared (manual
MG-menu load on working and hanging builds alike); SirenEditor not on
the card.

- **The mod is not stuck.** Diagnostic #2's log: self-test `stage=done`,
  DLS memory scan complete (731/731 regions), MRPD IPL requested — and
  the main loop then free-spins (frame counter 4.1 M and climbing,
  game timer frozen at 0, no player in world). The game's own MP
  transition never lands.
- **Parser: innocent, proven.** Host-compiled actual parser over all
  14 files + fixtures: <0.1 ms per parse, 2,800 back-to-back clean.
- **Per-frame DLS runtime: cleared.** Bisect A (runtime fully off)
  still hangs.
- **Self-test: cleared, with a premise correction.** It never writes
  the game's siren table (scratch instance only) — the Bisect B
  suspicion was wrong in its premise and was corrected on the record
  before B shipped.
- **Standing theory (his suggestion):** boot sequencing. On frame 1
  the hanging builds fire the MP load AND start the boot self-test
  AND the 731-region scan inside the transition window; the working
  tip's boot load is far lighter (census 181 vs 211). Bisect C
  (`5ce3e2d9`) is that theory built: MP load first, heavy work parked
  until the world settles (IPL requested, MRPD interior active).
  **Its boot is the next evidence.**

Process findings (recorded, both corrected in the open): an early
log read claimed the `6be8ac43` self-test had completed during its
hang — the file was a stale card copy, byte-identical across uploads,
never rewritten by a Phase 4 boot; and the Bisect B premise above.

## Still open

1. **Bisect C boot** — decides the sequencing theory. If it hangs,
   the remaining suspects are the load-time one-shot writes that
   persist (the yield hygiene restore and any first-frame apply).
2. **Yield decisive test** — designed for `e9838608`, which hangs;
   it can only run once a Phase 4 build boots (or via the sheet's
   legacy-config route on a booting build). Not pass/fail until then.
3. **All 14 one-boot hardware rows** (keys/OFF, Breathe hold,
   brightness/corona, pullover-only stops, mute tri-state,
   direction×steady lamps, override, bare cars) — unrun; they ride
   the first Phase 4 build that boots.
4. The carried `443095a7` rows beyond boot level (DLS Off-mode stop
   rules, agency in gameplay) — partially closed by today's boot
   split; full rows still owed.

## Verdict

Implementation: conforms to the prep, cross-proven at host/source
level, one scope correction (yield) absorbed cleanly. Acceptance:
**HELD** — a build that never reaches the world proves nothing on
hardware, and the hang is a Phase 4 regression by clean bisection
against `443095a7`. Next event is the Bisect C boot.
