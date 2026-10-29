# Retest sheet — build ddcc9c8c (consolidated, one boot)

Current FEATURES-pinned build, verified on disk 2026-10-22:
831,488 B, SHA256 `ddcc9c8c834c7e87ededc096c364475e4e9fc989a94b567c690b35c7da8e7345`,
ModuleId `60652091b65c3ea502f318f887edbf6304cb50fc`, stock SHVNX v1.1 host.

This sheet consolidates every still-unproven item that can share ONE
LSPDNX boot, in an order that respects the constraints:
- DoorLock toggles live in a 6-entry in-memory ring printed to
  stations.txt — doors are LAST, stations.txt is pulled ONCE at the
  end, before rebooting.
- The callout offer test needs a NATURAL offer (Manager force-starts
  never show the offer card), so it runs while travelling to MRPD.

Supersedes: RETEST-b3223625.md (DoorLock v5 sheet, build pin stale),
the 12a4ceb5 offer one-liner, the b1e50aaf ped-menu one-liner, and the
Extra/Livelights cycle one-liners. Their tests are all below, unchanged
in substance.

## Before the boot (SD card, PC side)

1. Install build ddcc9c8c; verify the SD copy hashes to ddcc9c8c…
2. DLS files in `switch/gtav-scripthook/settings/`:
   - `lspdnx-dls-extra.xml` (Extra 1 = mpower), `-2` (umk), `-3`
     (scouts), `-4` (sahpicv) — the corrected set from 2026-10-22
     04:45; delete any stray `lspdnx-dls-extra-1.xml` (never read).
   - `lspdnx-dls-police3.xml` stays (the separate SD slot).
   - For the Livelights slots: copy one Livelights export in as
     `lspdnx-Livelights-police3.xml` (note the `lspdnx-` prefix —
     the settings host prefixes reads with the plugin name; the
     original `Livelights-police3.xml` from the tool is NOT read
     by LSPDNX). A second one as `lspdnx-Livelights-police3-2.xml`
     if you want Livelights 2 proven too.

## The session

### 1. Boot / self-test
- Boot, confirm the welcome/self-test: headline passed=8.
- Files at the end will carry the rest.

### 2. DLS Config cycle (police3)
- On duty, take a police3. DLS page, Config row, cycle through:
  Embedded → SD file → Extra 1 → Extra 2 → Extra 3 → Extra 4 →
  Livelights 1 (→ Livelights 2 if filed) → back to Embedded.
- Verdicts: every slot named appears exactly once; a slot whose file
  is missing is skipped silently; Extra 1 shows mpower's show (not
  the old October file).

### 3. Natural callout offer + live box + blip (en route)
- Dispatch page → Available ON. Do NOT force-start.
- Offer 1: check the game card — DISPATCH title, 911 badge, dept
  line, `Call:` blue, zone + Code yellow, RP detail line, and the
  response line showing the game's own A / B glyphs (not text).
  Press A to accept.
  - Live box stays at bottom-right for the whole callout.
  - Scene blip: present en route; if the game takes it, the log
    re-asserts it; at the ending it is gone (burial grind).
- Offer 2 (next natural offer): press B — card clears, no live box.
- Offer 3: let it expire — card clears, 60 s cooldown.

### 4. Ped menu in transport (any ped, any state)
- From the accepted callout or a stop: arrest a ped, request
  transport. Stand beside the transport / the ped and press
  D-pad Right.
- Verdict: Stop The Ped opens against the custody entry — Custody
  page rows (Release, Cuff/Uncuff, Cancel Transport) live. No dead
  press, no "stand by the subject" on a custody ped.

### 5. DoorLock v5 — MRPD, LAST, ≤6 presses total
- MRPD lobby pair GENDOOR004/005 ~(450.1, -985.7, 30.8):
  1. Lock from leaf A — feed plural ("Doors locked"), BOTH leaves
     locked, white sphere at each leaf's centre ONLY within 1.5 m.
  2. Unlock from leaf B — both open, spheres gone.
- Control: lone GENDOOR005 ~(446.0, -989.4, 30.8) — singular feed,
  log line `fan L miss R miss`.
- Keep total door presses ≤ 6 (the ring holds the last 6).

### 6. Pull files ONCE, before rebooting
- `lspdnx-stations.txt` + `lspdnx-selftest.txt`, sent with the
  verdicts above (one line per numbered check is enough).

## Not in this boot
- Steadybar / Livelights tests (those tools run with LSPDNX
  unloaded — separate boots, their own sheets already delivered).
- CR-03 (acceptance passed 2026-10-21), EUP locker / police DLC
  (parked at his order).
