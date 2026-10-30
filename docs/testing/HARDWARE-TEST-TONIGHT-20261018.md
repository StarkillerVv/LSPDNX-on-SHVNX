# Hardware test — tonight (2026-10-18) — optimization build 8e8dd357

**Install target:** `build/lspdnx.nro` — 245,760 B, SHA256 `8e8dd357…`, ModuleId `80e9bf56…`
(supersedes audited c15ac059; stacks the DLS boot-scan optimization + the F1
tab-context restriction on the audited tree).
**Source of this sheet:** AUDIT-2026-10-18.md (defects D1–D3 fixed, T1–T6 hardware-only items)
+ the §14–§20 build messages. Nothing here is new spec — it's their checks, sequenced
so the fewest stops cover the most verdicts.
**Files back after the session:** `lspdnx-stations.txt` + `lspdnx-selftest.txt`
(they carry the ticket / scenario / persona / service lines for every item below).

**Boot note — this is a verdict on this build, not a known cost:** the DLS
boot-scan optimization is IN (8e8dd357). Time the boot hitch: on the audited build
it ran ~1 minute (full ~2.8 GB re-scan for the siren table); it should end much
sooner now. Once `scan=found`, DLS stages must still apply/restore exactly as
before — the fleet behavior is unchanged, only the search got faster.

---

## Tier 1 — one full stop exercises most of the stack (~15 min)

Do these in order on a single stop, then close it with the tow (step 9 ends the stop).

1. **Boot / self-test.** Self-test `passed=8 failed=0`; persona line present:
   `PHASE3 persona pull=OK … stops=<n> cites=<n> unpullable=0`.
2. **In the car, before the stop (bundled retests):**
   - D-pad Left **tap** cycles DLS stage; **hold ~600 ms** toggles mute — and a hold
     with the siren OFF writes the latent mute ("Siren muted (latent)"), not nothing.
     Every press = exactly one action; release after a hold must not cycle.
   - Headlights: tap D-pad Right = on/off; hold = high/low flip. Low beam must exist
     (the settings 2/12 lights 10/11 regression — check on a police3/fbi if handy).
   - Menu chrome screenshot call: panel size / text size / title font — round-2 verdict
     is still open. One screenshot if it still looks wrong.
3. **Initiation (doctrine, §14):** pull over ONLY at DLS stage 3 — try once at stage 2
   first: nothing should happen (silent). At stage 3: **zero light freeze** at start,
   and your stage/siren/mute are never written by the stop.
   Mid-stop, cycle stages freely (even to 0) — the stop must NOT end.
4. **Custom Pullover (§§12–13 fixes):** Mimic — driver creeps slowly, not frozen.
   Mark Position — open it **while seated**: left stick must slide the red pillar
   marker (seated stick ids were the bug); A confirms, driver re-parks there.
   That reposition arrival re-rolls the scenario and must NOT re-count TimesStopped.
5. **Walk-up (§17):** prompt "Speak with driver" stands within ~3 m of the driver,
   dies when you step away. D-pad Right opens the Pullover page (17→19 rows while
   Stopped). DoorLock must NOT toggle while this context holds.
   **Audit T2:** near the car, plain Right now opens ~250 ms late (Right+A combo
   window). Judge the feel: a beat is OK, a hang is not (`kStopComboWindowMs`).
6. **Request ID + Traffic Policer (§§17/19):** readouts populate (Driver / License /
   Wanted / Citations / Times Stopped). Ticket before ID = "Request ID first".
   Pick 2 asserted offences, Issue: feed + stations.txt carry names + total $,
   Citations +1 only, second Issue refused.
   If the driver is unlicensed/expired/suspended, that offence shows `!` (detected).
7. **Order Out + Stop The Ped (§18):** driver gets out and stays out (no re-seat).
   Walk to him, D-pad Right → Ped page. Questions: licence answer matches the
   readout; drinking answer matches his roll. Breathalyzer + Drug Swab: repeat each
   once — results must agree (one impairment roll per stop).
   If BAC over: **DUI-Alcohol shows `!` in BOTH pickers** (window + ped) — and it
   must be impossible before the test ran.
   Frisk twice: once a find lands, repeats report the same find.
   **Audit T1:** with the driver out, flip LB/RB through all pages — the tab strip
   must now DRAW and highlight all seven tabs, incl. Vehicle/Search (D1 fix).
   **Audit T6 / F1 (DECIDED + implemented in this build):** Vehicle/Search tabs
   are now restricted to their contexts. Flipping pages mid-stop *before*
   Order Out must NOT land on a dead Vehicle page of refusing rows — those
   tabs only appear where their opener context holds.
8. **Vehicle menu (§20):** by the car, **D-pad Right + A** → Search / Tow / Insurance.
   **Audit T5:** where zones overlap, the vehicle prompt stands last
   ("Right + A Vehicle menu") — confirm it reads clearly.
   Search: run 2–3 compartments; each searches once, result sticks on the row,
   stations.txt logs the area per search.
9. **Tow (closes the stop):** driver out → Request Tow. Watch for the **real hook
   attach** — truck hooks the car and drives off with it; stop ends as `towed`
   in stations.txt. (Insurance alternative on a later stop: flatbed loads in place,
   ends as `insurance`.)

## Tier 2 — stop-count items (background, while Tier 1 runs)

10. **Scenario roll (§15):** ~10 stops total incl. 2–3 repositions. Expect ~90%
    comply / 7% flee-car / 3% flee-foot. 0 flees in 10 is normal (p≈0.35).
    On a foot-flee: driver must actually get out and run; car stays, released.
    Both flee types end `why=fled` + "Driver fled!" + a `scenario=` line.
11. **Persona count (§16):** after the session, selftest `stops=` must equal the
    number of stops that *reached* Stopped (flees included, repositions excluded,
    stops that never arrived excluded).
12. **Siren-off cancel (§14):** on one stop, after the ~2 s arming delay, L3-off
    ends the stop as `sirenoff` — and your siren STAYS off (no restore re-light).
    A blip (on→off fast) must NOT end the stop and must NOT re-light anything.

## Tier 3 — only if time remains (older pending verdicts, unchanged by this build)

13. **DLS config cycling:** on one model, cycle Embedded → SD → Extra 1–6; a bad
    file is skipped and named in the feed; pick survives a reboot.
14. **DoorLock v3:** paired doors ≤2.4 m, same floor only; first acquisition unlocks
    and records it; your later toggle wins.
15. **Sandy + Paleto sheriff stations:** interiors still unvisited — walk in once
    each if passing; stations.txt blip lines should read sprite 60 for all 11.

---

## Report format (same as always)

Per item: PASS / FAIL + the two files. Screenshots only on chrome (item 2) or
anything that *looks* wrong. Everything on this sheet is a pass/fail — F1 was
decided (restrict to contexts) and is implemented in this build; item 7 verifies it.
