# Audit Phase 3 — Soak sheet for the CURRENT build

Prepared 2026-10-19 (proactive prep). This is the run sheet, not a
run report — no soak has happened on this build yet.

**Target build (verified on disk 2026-10-19 20:57 UTC):**
`build/lspdnx.nro` — 733,184 B, SHA256
`e97408cd81d4e46d73eb6f86430d512cdf102e9af971224f395b4a19b7097f9e`,
ModuleId `56ac6623…`
(the W-01 instrumentation build — supersedes the combined fix
build 733,184 B / `5e00b200…`, which superseded the welcome-gate
fix `d52dd013…` and the Welcome Screen build `ccf5757f…` this
sheet previously targeted; everything in `5e00b200…` is in it
unchanged, plus the enumeration instrumentation and the TM
"/48" denominator fix). Verify the SD copy hashes to this
before booting — a soak on any other build does not count
toward the audit baseline, because the P1/P2 audit ran on the
Pursuit build (`2aecb13a…`) and the builds since add roadblock
§2b, Callout Manager, auto-panic, Better EMS, duty-flow/locker,
DUI Checkpoint (with cones/blips/boot setups), the Welcome
Screen, the welcome-gate redesign, and the combined fix round
(CR-01/CR-02 null-name crashes, locker camera, selector rig
deletion, dead sliders, chrome). This sheet folds all of those
in; the DUI detail stays in DUI-CHECKPOINT-TEST-SHEET.md
(re-pinned to this build).

**Already proven on `5e00b200…` (do not re-litigate):**
selftest passed=8 failed=0 on hardware (the three old FAILs
were check bugs); welcome gate held (dismiss why=202, lift
dt=129; second boot timeout, lift dt=34); CR-01 fix live in
his screenshot ("Radar: unlisted clocked 41 KPH"). The
RenderThread crash in that session is register CR-03 —
convicted game-side, NOT OURS (see item 35).

Pass bar (unchanged, AUDIT-4PHASE-PREP.md): **≥60 min continuous,
zero crashes, entity counts back at baseline at minute 60, no
progressive slowdown.** Any crash: note the beat + last action.
Any hitch >1 s or stuck state: note what unfroze it.

## Scripted mix (one continuous session)

0. **Welcome (new, first boot only):** work watch items 27–29
   below on this first boot before anything else — the screen
   shows once per session, so a missed check costs a restart.
1. Boot → pull `lspdnx-selftest.txt` + `lspdnx-stations.txt`
   (baseline counts: custody list, scene registry, backup
   registry, TM props — all zero/empty). Self-test must include
   `PHASE0 welcome panel=30 rows=7 life=30000 census=59 OK`
   and the PHASE5 DUI lines from the DUI sheet.
2. **Locker first** (new since the audit): MRPD duty point
   (452.57, -992.75, 30.69) → Police Locker → Confirm → shift live.
3. **Vehicle Selector** at the MRPD garage → Select & Continue →
   warp out to the PD parking lot in the car.
4. Traffic stops: ≥3 comply + 1 flee-by-car → pursuit → custody →
   booking. Use the Callout Manager to force the flee if the roll
   won't give you one.
5. CompuLite: ped + vehicle records, file a charge, check court.
6. Callouts: ≥3, mixed archetypes (one T2 chase skin if offered).
7. Backup: Patrol C3, K9 (deploy + search), one Panic.
8. Traffic Manager: leave one scene running through the next beat.
9. Radar + ALPR patrol segment (Tools page toggles).
10. Duty off at the locker → duty on again (counts as cycle 2 of
    watch item 16; do a third cycle late in the hour).
11. **DUI Checkpoint beat** (new): run DUI sheet items 1–10 as
    one beat inside the hour — standing setups at both homes,
    one clean release, one DUI if the roll gives it, close
    mid-detain once. Counts must be back at baseline at the
    next checkpoint (watch items 30–33).

**Checkpoints at 10 / 20 / 30 / 40 / 50 / 60 min:** pull the
self-test + stations files, record the four entity counts.
A count that climbs between checkpoints is a leak — log it in
AUDIT-FLAW-REGISTER.md with the checkpoint number.

## Watch list — P2 §6, items 1–18 (still open, verbatim targets)

1. DoorLock toggle on foot, first try (G-01 / W-09).
2. On-foot menu navigation + Right prompts.
3. Booking confirm — headlights must NOT flip (G-02).
4. TM dense-traffic braking, no crash/hitch (W-01, the one
   unverified ABI shape).
5. K9 SIT indication on ped + vehicle search (W-02).
6. Dispatch card render: icon, DISPATCH title, agency subtitle,
   blue call name, yellow zone name (W-03).
7. Y accepts two callout offers (W-04).
8. Zone names match the map in three areas (C-04).
9. Roadblock cleanup — counts at baseline next checkpoint
   (L-01 retest; resolved in source in §2b, soak counts convict
   or clear it).
10. Headlight discriminators (W-05): if lights self-move, note
    stage 0? civilian car? Send the session's dlsmem line.
11. PIT: two judged contacts, feed verdicts sane (W-06).
12. Wrecked suspect bails instead of driving a corpse (W-07).
13. Radar/ALPR beeps: read vs hit tone distinguishable (W-08).
14. Dismiss-all during a felony stop — no orphan box units.
15. Max overlap: full backup + pursuit + TM scene — counts
    return to baseline after.
16. Repeated duty cycles ≥3 — snapshot restore exact each time.
17. AI DLS pattern on a shared setting id (G-07, documented
    physics — confirm and accept, or flag).
18. Coroner autopsy report arrives ~40 s after the unit clears.

## Watch list — new since the audit (locker / selector build)

19. **Locker preview (transform replaced in `5e00b200…`):**
    posed ped at the duty point, pose heading = duty heading
    + 180 (MRPD faces 0°); camera set ONCE at open — FOV 40,
    offset (−0.5, 3.0, 0.2) in the ped's heading frame, fixed
    rotation (−5°, 0, heading+200°), faint hand shake, NO aim
    call, camera never moves again. Agency / Character /
    Inventory changes re-dress him live; **R3 turns the PED to
    face the camera** (the old 1.15 m moving-camera Face Camera
    is deleted — if the camera moves on R3, that's a FAIL).
20. **Locker abort:** B out of the locker — civilian restored
    exactly (clothes/weapons), no duty started. Then re-open and
    Confirm — the previewed pick (incl. a Random inventory roll)
    is the shift you actually get.
21. **Outfit absence:** locker has exactly 4 rows — Agency ·
    Character · Inventory · Confirm. No Outfit / Variation /
    Advanced rows, and Character page 9 does not exist in any menu.
22. **Duty-point gate:** duty changes ONLY within 2.0 m of a duty
    point, on foot, same floor. **RB+Y no longer toggles duty**
    (deleted in this build — flagged for his veto in
    PHASE4-DUTYFLOW.md; a soak note either way settles it).
23. **Vehicle Selector indoors:** MRPD preview car sits in the
    underground parking garage bay (435.76, -1017.744, 28.48,
    h90) among the ambient fleet — NOT outdoors, NOT under the
    map (his 07:00 screenshot bug is the regression to watch).
    Since `5e00b200…` there is NO scripted camera: the sweep
    rig is deleted, the view is the game's own camera over the
    basic Phase 2 presentation. The old "garage doesn't appear"
    was the brace-init camera delivered at z=0 into a tree
    canopy, not a missing interior.
24. **Selector chrome:** rows are Vehicle · Siren · Extra 1 ·
    Extra 2 · Select & Continue; the car's display name sits
    large at bottom-right with the agency line under it.
25. **Siren row audition:** dialling Siren 1–3 runs that DLS
    stage muted on the preview; Off / car swap / leaving releases
    it, and the white-lamp (10/11) rule holds — headlights untouched.
26. **Warp-out + Level 4 spawn:** Select & Continue puts you in
    the PD parking lot in the chosen car, shift live, with
    **engine, transmission and brakes at level 4** (those three
    only) and the livery/extras you dialled in carried over.

## Watch list — welcome gate, DUI, and the fix round (items 27–39)

27. **Welcome gate:** dismiss the panel with any button — every
    bind (D-pad Left DLS, LB+Up menu, D-pad Right) is live
    immediately after; worst case the gate force-lifts 2 s
    after the dismiss. stations.txt must show `welcome dismiss
    why=<id>` + `welcome gate lift dt=<ms>`; a `welcome gate
    failsafe hold=<id>` line names a stuck read — send it
    verbatim if it ever appears.
28. **Welcome type scale (`5e00b200…`):** "Welcome to LSPDNX"
    is the hero line (0.72), rows 0.36, duty line 0.34, skip
    line 0.40, wordmark unchanged. Panel reads big on the
    console screen; nothing crowds or clips.
29. **Dismiss consumption:** LB+D-pad Up as the dismiss press
    kills the screen and the menu stays SHUT; triggers and
    stick movement do not dismiss.
30. **DUI standing setups:** both homes (Great Ocean Hwy,
    Route 68) carry full-map yellow "DUI Checkpoint" blips
    from boot; props (62 total) materialize within 300 m and
    a keeper restores losses; Clear Scene skips home props.
31. **DUI loop:** Detain → real stop at the inspection point →
    walk-up check (Request ID / breathalyzer / swab); clean =
    Release and drive-away; DUI = Order Out → Custody, and the
    checkpoint calls the tow itself.
32. **DUI flee:** a fleeing driver latches Pursuit via the
    stop's own roll, exactly like a normal stop flee.
33. **DUI close paths:** close mid-detain (row / off-duty /
    Clear Scene) — car released, funnel lifted, temporary
    blip gone, counts back at baseline at the next checkpoint.
34. **W-01 verdict (the point of the instrumentation build):**
    after the radar segment, read the stations.txt tools line:
    `enum calls/maxraw/maxbuf0/over/canary`. PASS = over 0,
    canary 0, maxraw well under the 256 cap. Any canary hit or
    over-cap raw convicts W-01 — note the checkpoint number.
35. **CR-03 recurrence protocol:** if the game dies on the
    [RAGE] RenderThread with PC game +0x22e9be4 / fault 0x11D,
    that is the convicted game-side signature (unset 4th
    argument in `rage::sga::CommandBufferNVN`) — note the
    time, keep the log, and record it separately from mod
    crashes; the register's verdict is NOT OURS, and whether
    it voids the run is his call. Any OTHER crash signature
    is a soak failure outright.
36. **Dead sliders, family-wide (G-11 fix):** selector Vehicle
    row cycles the FULL roster left AND right, preview + name
    block updating each step; locker Agency / Character /
    Inventory sliders all move; one menu slider spot-check.
37. **Selection band:** light band (233,237,241) + dark text on
    selector, locker and menus (his reference-photo spec,
    shipped family-wide in the shared renderer). If the
    round-3 blue band is preferred after all, one revert point
    — say so once and it flips back everywhere at once.
38. **Mute hold + headlights:** HOLD D-pad Left ~600 ms toggles
    muted sirens exactly once (with the siren off it writes the
    latent flag — feed reads "Siren muted (latent)"); a tap
    still cycles the DLS stage and a hold's release does not.
    No DLS stage or config ever moves the headlights; low beam
    works (settings 2/12 lamps 10/11 are never written).
39. **Unvisited stations (optional beat):** Sandy Shores and
    Paleto Bay have never appeared in a stations.txt — one
    locker duty cycle at either closes the last two of the 11
    duty points (selftest shape: duty points=11, warps=9).

## Files to send back

`lspdnx-selftest.txt` and `lspdnx-stations.txt` at each checkpoint
(or at minimum boot + 60 min), plus a one-line verdict per watch
item (PASS / FAIL + checkpoint number). Phase 4 then works the
register in triage order — crash > leak > logic > cosmetic — and
the full soak repeats on the fixed build.
