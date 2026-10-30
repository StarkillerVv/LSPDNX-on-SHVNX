# DUI Checkpoint — hardware test sheet (2026-10-19)

Target build on disk (re-pinned 2026-10-19 20:57 UTC — the DUI
content below is unchanged since `40b69f75…`; later builds only
stack on top):
`build/lspdnx.nro` — 733,184 B, SHA256
`e97408cd81d4e46d73eb6f86430d512cdf102e9af971224f395b4a19b7097f9e`,
ModuleId `56ac6623…`.
This is the follow-up pass, NOT the first checkpoint build
(720,896 B / d0e3bc14…) and NOT the locker build on the P3 soak
sheet (700,416 B / 0d521e1e…). Verify the SD copy hashes to
40b69f75… before booting, or the results below are meaningless.

Self-test first: expect `PHASE5 traffic catalog=48`,
`PHASE5 dui templates props=62 dropped=19 OK`, and
`PHASE5 dui anchor OK incidence OK cleanup OK homes OK`
(62 standing props across both homes, blip positions ==
template anchors, adoption resolution). Report any failed=
count verbatim.

## Standing setups (new in this build — test before opening anything)

1. At boot, both homes carry a "DUI Checkpoint" blip: badge
   sprite 60, yellow, visible on the FULL map (short-range
   FALSE — deliberate opposite of the station blips).
   Anchors: Great Ocean −1723.91, 36.29 · Route 68
   1173.20, 1817.09.
2. Drive within 300 m of each home: props materialize —
   Great Ocean 25 × prop_roadcone02a; Route 68 the full 37
   (3 barricades + the 34 × prop_mp_cone_04 field — the cone
   field is the regression check for the follow-up pass;
   the first build deployed only the 3 barricades).
3. Clear Scene near a home: standing props must SURVIVE
   (home-marked fixtures are the one class Clear never eats).
4. Adoption: stand within 60 m of a home, open that preset
   from the Scene row — no second copy deploys, the home blip
   flashes while the operation runs, closing returns the
   fixtures to dormant (props stay standing).

## The operation (any layout)

5. Scene row 13 "DUI Checkpoint": Left/Right picks Great
   Ocean Hwy / Route 68 / Free placement; A opens (on duty,
   on foot only — refused during a stop / callout / pursuit),
   A again closes with total cleanup (temporary/Free props
   deleted by handle, funnel zone removed, live flashing
   blip removed on EVERY close path incl. going off duty).
6. Traffic: cars slow to a creep (funnel zone r 14 m, speed
   2.0), queue and thread the lane. First-use watch: the 2.0
   zone vs TASK_VEHICLE cruise traffic, and the candidate
   scan's ±65° heading filter on curved approaches.
7. Detain: with a candidate within 16 m and you within 6 m
   of the inspection point, D-pad Right prompt detains; the
   car marker-drives to the point (25 s hard-stop settle is
   the fallback if it can't arrive cleanly in a live lane).
   A checkpoint stop must NEVER end from your cruiser's
   siren state (officer-vehicle slot rule).
8. The check is the shipped walk-up: Request ID, Breathalyzer,
   Drug Swab. Incidence is seeded at arrival — 15% day /
   25% night (20:00–06:00) — so ~10 detained cars is a sane
   sample; zero DUI in 3 cars proves nothing either way.
9. Outcomes, one of each if the rolls allow:
   - Clean → Release prompt (or Let Go) → driver drives away.
   - DUI (BAC ≥ 8 or positive swab) → Order Out → Ped →
     Custody claim → the checkpoint itself calls the tow
     the moment the claim lands; stop ends as towed.
   - Flee at arrival (7% car / 3% foot) → pursuit latches
     via the stop's own PursuitStartFromStop; count as fled.
10. Scene row value/footer shows the running counts
    (detained / released / DUI / fled); the same counts land
    in the TM section of stations.txt.

## Files back

`lspdnx-selftest.txt` (PHASE5 dui lines) + `lspdnx-stations.txt`
(TM section counts) + pass/fail per numbered item above.
