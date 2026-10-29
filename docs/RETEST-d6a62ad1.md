# Retest sheet — build d6a62ad1 (one session, three verdicts)

**File identity.** This is a NEW file, not the one that just passed the
callouts drive. Last passed build: `9de1bd5a…` (815,104 B, CR-03 diet,
callouts arrived clean on all three Manager starts). This build:
`build/lspdnx.nro`, 819,200 B, SHA256
`d6a62ad1c53d52013aa684af26a2dbfe79837161df2a98c92857e181bafb1d83`,
FEATURES.md pinned to it, verified on disk 2026-10-21 15:39 UTC.
Install it the normal way, in your daily setup — nothing else changes.

**What changed in this file, in simple words:**
1. Callout scene blip: one owner now — created at accept, re-created
   on the 500 ms scene tick if the game takes it en route (logs
   `callout blip re-asserted`), and buried at every ending by a
   half-second retry grind instead of a one-tick burst remove.
2. Boxes: offer is now TWO boxes (dispatch box on top, shorter
   response box under it — A green / B red). Accept closes only the
   response box; the dispatch box stays for the whole callout.
   Pursuit gets the same dispatch box for the whole pursuit,
   stacked above the callout box when both are live.
3. Placement: the whole box family moved to the bottom of the
   screen, right of the minimap — left edge x 0.218, bottom 0.940,
   per his annotated photo (tall dispatch box over short response
   box). Content, colours and per-frame draw counts unchanged
   (live callout 26, pursuit 18 — CR-03 diet limits kept).

**What did NOT change:** the door code. It is the same v4 pairing
logic that already failed on hardware. Part 3 below is NOT a fix
retest — it is an evidence capture. No v5 can be written until the
toggle lines from a real double-door test exist; every stations.txt
so far (including the crash bundle) shows zero door toggles.

## Part 1 — Blip lifecycle (Parking Dispute, Manager start)

1. Manager-start **Parking Dispute**, drive to the scene.
   - PASS en route: the blip is still on the map when you arrive.
   - If it vanished and came back, that is the keeper working —
     stations.txt will carry `callout blip re-asserted`.
2. Speak to the person, issue a **warning**, let the call end.
   - PASS at ending: the scene blip is gone from the map.
   - FAIL: blip still standing after the call ends (the exact
     report from 15:09 UTC today).
Evidence back: stations.txt (the `re-asserted` count + the ending),
plus one word — blip gone at end: yes/no.

## Part 2 — Boxes and placement (any offered call + one pursuit)

1. Take an **offered** (not Manager) callout.
   - Offer on screen: dispatch box tall on top, response box short
     under it, pair sitting right of the minimap with bottoms at
     the screen bottom; the helptext band over the minimap is clear.
   - Press **A**: response box closes, dispatch box settles to the
     bottom spot and STAYS for the whole call.
   - Press **B** on a second offer: both boxes close, nothing stays.
2. Let a pursuit grow out of a callout (or start one from a stop).
   - Pursuit box stands above the callout box in the same band for
     the whole pursuit; when the callout ends first, the pursuit
     box drops to the solo spot and stays until the pursuit ends.
Evidence back: one screenshot of the offer pair (placement verdict)
+ one word on the pursuit stacking.

## Part 3 — Double-door evidence capture (MRPD, 2 minutes)

Same v4 code that failed — expect the leaves to still lock
separately. The point of this run is the log, not a pass.

1. MRPD lobby double doors, GENDOOR004/005 pair at
   ≈ (450.1, -985.7, 30.8): aim at ONE leaf, press Right D-pad.
2. Try to push the OTHER leaf — note whether it opens.
3. Aim at the other leaf, press Right D-pad again.
4. Control: the lone GENDOOR005 at ≈ (446.0, -989.4, 30.8) —
   toggle it once; it should act alone.
Evidence back: **stations.txt from THIS session.** The verdict
lives in the toggle lines — one line per press naming both leaves,
marked `src link` or `src scan`, with `dist`/`dz`. Whatever those
lines say (paired-but-not-applied, or partner never found) is
what v5 gets built from. No lines = no v5, same as before.

## Verdict summary to send back

- Part 1: blip at arrival (kept / re-asserted / lost) + blip gone
  at warning ending (yes/no)
- Part 2: screenshot + pursuit stack (right / wrong, one line)
- Part 3: stations.txt file itself
- Any crash: the crash log, as usual — CR-03 stays probabilistic;
  a firing on this build reopens the DISPATCH-header drop decision
  (26 → 18 draws), it does not invalidate Parts 1–3.
