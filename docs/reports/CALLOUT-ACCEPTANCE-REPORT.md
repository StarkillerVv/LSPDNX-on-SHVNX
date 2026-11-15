# CALLOUT BUILD — acceptance, pursuit seams, menu arm, spikes (2026-11-14)

Eight parts, all from StarkillerVv's 2026-11-14 reports on the
`22867db0` line (Parts 1–3 the confirmed reading; Parts 4–8 the
amendments, Parts 4–7 from the Money Truck Theft session whose
stations log — `stations_33_mbaj.txt`, selftest passed=8 — the
parent chat supplied as evidence).

**Candidate:** `lspdnx-019a2242.nro`
SHA-256 `019a2242676a04fb79205d6dff628e08d8d1cf48dd408bf92643b03ada4e1798`
1,122,304 bytes · ModuleId `a9fa70d7dbdab4f6c1983af91b49034868e38665`
Badge stays v0.9.4.

**Base discipline:** the untouched tree was clean-built first
and reproduced
`22867db0d73832440b9f52c533208707da7d44d9fae839658f1e6b2856aacb3e`
byte-for-byte (fingerprint 5/5, signature PASS, post-checks
PASS, ModuleId `c4aeae5b…`) before any edit. Before editing,
the six source files this build touches were re-verified
byte-identical against the base source ZIP; the final manifest
diff below is a full-tree extraction diff, not a list from
memory.

**Size-collision note:** 1,122,304 bytes is not shared with any
of the 110 previously delivered candidate NROs in the
workspace (checked) — but identity is the SHA-256, as always:
verify the hash before copying to SD.

## Gates

- Fingerprint audit: **5/5** sites equal in source, profile
  and game binary.
- Signature audit: **PASS** (9 settings × 20 colours unmask
  exactly to kDlsFleet).
- Clean build == incremental build: **byte-identical** (both
  `019a2242…`, both post-checks PASS).
- Host suite: **162 passed, 0 failed** — identical to the
  standing count; no suite-covered logic changed.
- Boot self-test battery: **unchanged** — no test added or
  removed in any part; the hardware headline stands to be
  confirmed at passed=8.
- Native-probe inventory: **+2**, both verified before use
  (below): `g_sn.blipArm` and `g_pun.tyreCheck`.
- Manifest diff vs `lspdnx-src-22867db0.zip` (76 entries, set
  identical; 7 files changed, nothing else):
  `src/tools.cpp` (Part 1), `src/callouts.cpp` (Parts 3, 4),
  `src/backup_pursuit.cpp` (Parts 5, 8), `src/pullover.cpp` +
  `src/pullover.h` (Part 6), `src/ped_menus.cpp` (Part 7),
  `src/btnicons.h` (Part 3 — one comment line registering the
  new icon surface range). Part 2 changed no file (see its
  section).

---

## Part 1 — Accepting a callout turned ALPR and radar off

**Conviction: case (b) from the brief — the tools CONTEXT,
not the settings.** `ToolsSuspended()` (tools.cpp) carried a
`CalloutBusy()` term, and `CalloutBusy()` is
`g_co.state != kCoIdle` — so from the accept frame until the
callout closed, the suspension predicate read true and the
ALPR/radar poll and draw gates stood down for the callout's
whole duration. The persisted settings are innocent:
`alprOn`/`radarOn` are written only by the Tools menu toggles
(and read by the poll/draw gates); nothing in callouts.cpp
touches them. Hardware row (e) below is the confirmation.

**Fix (src/tools.cpp):** exactly the `CalloutBusy()` term is
removed from `ToolsSuspended()`. The terms that remain, as
designed: `StopActive()`, `g_menu.open`, `CompShellOpen()`,
`g_tm.placing`, `g_scene.active`, `g_place.active`,
`FleetTestActive()`, `PursuitActive()` — the pursuit term
stays deliberately (the pursuit box and the radar readout
never share a frame; see the DrawDispatchBox comment).
`CalloutBusy()` itself survives: its only other reader is
the DUI checkpoint's named, feed-announced refusal
(traffic_manager.cpp), which is by design and untouched.

## Part 2 — Pullover lockout during a callout

**Census verdict: no such gate exists in the code.** The
initiation path was censused exhaustively, twice:

- The phase-0 context in PulloverTick: driving, on duty, no
  fleet test, no menu, LB free, the DLS instance bound to the
  officer's current vehicle with a config, the siren
  SOUNDING under the universal 2026-11-13 gate
  (`DlsSirenGateState`), and a live acquire target. No
  callout term.
- `StopCandidate`: not the officer's car, exists, a live
  seated driver who is not the player, the persona
  `pullable` flag read lookup-only (no record = pullable;
  nothing in the tree writes it outside the external API
  handler), the target's own siren audio off, ±45° cone,
  15 m. No callout term.
- `StopAcquire` (GET_CLOSEST_VEHICLE fan), `StopBegin` (no
  refusal gate at all), the post-stop lockout (written only
  by StopEnd). No callout term.
- Tree-wide, `CalloutBusy()` has exactly two behavioural
  readers: tools.cpp (Part 1 — the defect, fixed) and the
  DUI checkpoint's named refusal (by design). Nothing in
  callouts.cpp or backup_pursuit.cpp calls StopEnd; the
  callout couplings that do exist are inverse — the offer
  gate requires no live stop, and callout scene actors are
  excluded from walk-up CONTACT binding (the scene owns
  them), which is the target-agnostic doctrine working as
  designed, not a stop gate.

So the guarantee the brief asks for — normal initiation
rules during a live callout, the callout car's own handling
unchanged — already holds in the stop path, and this build
changes no byte of it; inventing a gate removal would have
been fabrication. The one callout-keyed suppression of his
driving toolset that DID exist was Part 1's, and it is
fixed. If hardware row (b) still fails on this build, the
named next step is a refusal-logging diagnostic on the
context gate (the StopWalkupGate precedent — a press-time
line naming the failing term), because a refused initiation
today logs nothing and a report like his cannot be convicted
from the log alone. That diagnostic was not built: the brief
scoped this part to the lockout fix, and there is no lockout
term to remove.

## Part 3 — A/B prompt box under the dispatch offer card

**Built (src/callouts.cpp, src/btnicons.h).** A one-row
drawn box, `CalloutDrawOfferPrompt()`, drawn per frame from
CalloutsTick beside the live dispatch box, gated on
`g_co.state == kCoOffer && !g_menu.open`:

- The real button glyphs through the tree's SHVNX texture
  route (btnicons / Zacksly set, surface base **40** — the
  range is now registered in btnicons.h beside welcome 0 /
  corner hint 24 / menu 32), with the tree's text fallback —
  the letter as coloured text — when textures are
  unavailable.
- Segments: A glyph + "Accept" in green (90, 220, 90),
  then B glyph + "Decline" in red (235, 70, 60). First-use
  colour values; a photo verdict may tune them.
- The tree's drawn-box idiom: `ToolsPanelRect` +
  `DrawText` + the menu text metrics (`MenuTextEm` /
  `kMenuK`), at the dispatch family's row metrics (text
  0.27, band 0.006 + 0.025) and width (0.238).
- Placement: the card's bottom-left family — left edge
  0.068 (the feed/minimap left on his captures), bottom
  edge 0.789 (the minimap's top), so the box spans
  y 0.758–0.789 directly under the feed card and adds no
  coverage over the minimap. Placement is a
  first-hardware-photo verdict item, like every placement
  in this family.
- Lifetime by construction: the draw is keyed on the offer
  state alone. It appears the frame the offer stages and
  is simply not drawn the frame the state leaves kCoOffer
  — accept (→ active), decline, expiry, off-duty. No
  residue, no second box. Manager force-starts never stand
  as offers, so they never draw it. The offer's lifetime
  needed no new wiring: `g_co.state` and its per-frame
  handling already live where the draw reads them.
- The card itself is **untouched** — `CalloutPostCard`
  mode 0, CHAR_CALL911, the token A/B line, his settled
  2026-10-21 form. One honest note: the box stands for the
  offer's whole window; the game's own card fades on the
  feed's schedule, which is the settled design's known
  shape and was not changed.

## Part 4 — Callout → pursuit: the blip stayed on the scene

**Mechanism.** The callout's scene blip is a static routed
coord blip at the scene anchor (`CalloutMakeBlip`), kept
alive by `CalloutBlipKeep()` on the 500 ms scene cadence —
it re-creates the blip at the anchor whenever the game
takes it, ahead of every stage fork, chase stages included.
The pursuit owns its own marker: a red entity blip on each
suspect's vehicle, created at `PursuitStart`, removed at
his resolution. So during a callout chase two markers
stood, and the one he follows — the routed scene blip —
stayed parked at the anchor. Nothing re-anchored anything
at the transition; the keeper actively held the stale
marker in place.

**Fix (src/callouts.cpp).** At the pursuit latch — both
sites: `CalloutChaseFlee()`'s success branch and the
stage-21 → 20 intercept latch — `CalloutBlipYieldToPursuit()`
retires the callout's blip through the same burial the
ending uses (the handle is recorded in `buryBlip` and
removed with the verified burst; CalloutsTick's grind
keeps sweeping it until the game agrees it is gone), and
`CalloutBlipKeep()` stands down while the scene is at
stage 20. One marker remains: the pursuit's suspect blip,
riding the fleeing car. It follows the D3 primary by
construction — each suspect's blip stands on his own car,
so a primary change moves the marker with the role; the
backup seam's re-pointing is untouched. When the pursuit
ends, the stage-20 consumption ends the scene exactly as
designed today, and the ending's burial meets a zero
handle and no-ops. Pullover-origin and ambient pursuits
are unchanged: they carry the same per-suspect red entity
blips and have no scene blip. Stage 21 (intercept pending)
and stage 22 (fled unlatched) keep the anchor blip exactly
as shipped — the pursuit has not started there.

## Part 5 — "Some backup never showed up in the pursuit"

**Conviction: pursuit joins die in the loading state, and
the join ladder counts a registration as a join.** The
chain, from code:

- `BackupRequestUnitImpl` issues each model request ONCE
  (`REQUEST_MODEL` for vehicle + ped at request time) and
  sets a 6 000 ms loading deadline.
- The kBkLoading supervision only ever CHECKS
  `HAS_MODEL_LOADED` — it never re-issues the request. A
  request the streaming system drops under a chase's load
  (the spawn sits at the pursuit's progressive distance,
  far outside the streaming focus) never lands: the unit
  sits out its deadline and is stood down.
- `BackupPursuitJoinTick` sets its next attempt 15–20 s out
  when a request merely REGISTERS. A unit that then dies in
  loading is not replaced until that cadence expires — in
  a ~60 s chase, the ladder can spend the whole pursuit
  waiting on units that will never spawn.

The session log corroborates: `backup request 0 3` lines
(Local Patrol, Code 3) interleaved with `backup free 0 1` —
a requested unit freed before it ever deployed — and
dismissals at the end, with his report that some never
showed up. (The ring's eviction by the duty-car lock lines
is noted; the conviction stands on the code.)

**Fix (src/backup_pursuit.cpp, the loading seam only):**

1. While a unit waits in kBkLoading, the supervision
   re-issues `REQUEST_MODEL` for its vehicle, ped (and
   the K9 model) on every 250 ms beat. Idempotent; a unit
   whose models land in the normal window is unaffected.
2. A pursuit-flagged unit that still dies at the deadline
   is named in the stations log — `backup loadfail <type>
   <slot>`, ahead of the existing free line — and the join
   ladder's `nextJoinAt` is pulled to now, so a replacement
   is dispatched on the next beat under the ladder's own
   composition rules (cap 3 joined, type ladder unchanged).

Acquitted seams, checked and left byte-stable:
`BackupSetPursuit` — the only writer of the pursuit seam —
is re-pointed at start, at the D3 primary handover, at
phase advances and at a bail; the enroute pursuit branch
re-issues its hunt drive every 2 s and carries no deadline;
the roadblock "short of cars" line in his log is the
block composition's own answered outcome, not a join
failure. Backup mechanics #1–#12 are untouched except at
this seam.

## Part 6 — "When suspect is dead, blip from the scene still on the map"

**Conviction — from the game's own source.** His log
carries the tree's own detector line, `blip stuck after
remove`, **four times** in the one session (three of them
immediately after `backup free` lines — backup unit blips —
and one in the code4 window). `CommandRemoveBlip`
(build-2699 source, commands_hud.cpp) searches **only the
current script handler's own resource list** for the blip,
unless the calling thread's
`bThisScriptCanRemoveBlipsCreatedByAnyScript` flag is set —
in which case it searches every handler's list. A blip
registered under another handler context (the binding
shifts across the MP transition and script restarts on
this port) is invisible to the remove: the call still
zeroes the caller's variable, `DOES_BLIP_EXIST` keeps
reporting the blip, and every retry the tree owns — the
verified burst, the orphan sweep, the burial grind, the
graveyard janitor — repeats the same no-op forever. That
is why the callout in his session DID close
(`callout code4 'Money Truck Theft' outcome 0` is in the
log) while its blip stayed on the map: every ending path's
cleanup ran; the removal itself never landed. The endings
census found no ending that skips the cleanup — stage-20
outcomes 1/3/other all end the scene and bury the blip;
stage 21/22, officer-down, off-duty likewise — the skip
was underneath all of them, in the native.

**Fix (src/pullover.cpp, src/pullover.h).** The game's own
remedy: `SET_THIS_SCRIPT_CAN_REMOVE_BLIPS_CREATED_BY_ANY_SCRIPT(true)`
— verified three ways before use: dev_ng
commands_misc.sch:1257 (hash `0xe2b3315f89fb203d`), the
game source's `CommandSetThisScriptCanRemoveBlipsCreatedByAnyScript`
+ SCR_REGISTER_SECURE (commands_misc.cpp), and the SDK's
MISC wrapper. The flag is per-thread state, so a new
helper, `StopBlipRemoveArm()`, re-asserts it at every
removal site on the removing context itself, gated on the
new `g_sn.blipArm` probe. Every `HUD::REMOVE_BLIP` call in
the tree lives in pullover.cpp's funnel — `StopRemoveBlip`,
`StopBlipSweepRemove`, `BlipGraveyardTick` — so the arm
covers every blip the mod removes: stop, custody route,
backup unit, pursuit suspect, and the callout scene blip
through its burial. The detector line is kept, verbatim;
with the arm, a removal the game still refuses is a new
fact, not this one. The arm widens nothing the tree
*chooses* to remove — every caller still names its own
handle under the graveyard's live-guard discipline; it
only makes the chosen removes land. With Part 4's change,
the vehicle-riding marker funnels through the same
remover at the suspect's resolution, so it cannot strand
either. Endings that legitimately keep a scene alive:
none at stage 20 (every outcome closes the parent
callout); stages 21/22 keep the scene — and its blip —
alive by design until their own endings, as shipped.

## Part 7 — After the pursuit, no Vehicle menu at the truck

His report: the Stockade stayed; at the truck, D-pad
Right + A opened no menu, so no tow could be ordered.

**Conviction: the candidate verify measures to the
vehicle's CENTRE.** The solo arm (and the driver-contact
probe, which shares it) resolves its target through
`StopVehicleCandidate()` (ped_menus.cpp): GET_CLOSEST_VEHICLE
within 4.0 m, then a 2D verify — officer to the vehicle's
coords, i.e. its centre — at `kPedRange` = 3.0 m. A
Stockade is ~6.9 m long: its centre sits ~3.4 m from its
rear bumper, outside the zone no matter how close to the
truck's body he stands along its rear half — exactly
where an officer ends up after a chase. The probe finds
the truck; the verify refuses it; no arm forms; no menu.
Sedans (half-length ~2.3 m) pass from every standing spot,
which is why the menu works on patrol and failed on the
truck.

Acquitted, with their clearing reads: scene/pursuit
ownership residue — `CalloutVehOwned` reads the scene
(zeroed at EndScene) and `PursuitVehOwned` reads
`g_pu.active` (zeroed at close), and the solo path consults
neither; the driver-persona theory — the solo path has no
persona filter, and the contact path refuses to bind a
dead driver at all (`IS_ENTITY_DEAD` in
`ContactDriverCandidate`), so no contact could squat on
the truck; the custody claim — `CustodyHolds()` beside a
live custody subject owns the press by design (below).

**Fix (src/ped_menus.cpp, `StopVehicleCandidate` only).**
The centre test stands untouched. After it, a long-vehicle
band: if the officer is within **1.0 m of the vehicle's own
box** — `GET_MODEL_DIMENSIONS` extents (the backup
park-point idiom; probe `g_p2n.modelDims`, already in the
tree), model x = right / y = forward about the box centre —
the vehicle also counts as beside him. Every car the zone
already serves behaves exactly as shipped; the band adds
the body of a long vehicle (and a hand's breadth at a
short car's caps). The driver-contact probe shares the
candidate, so a live driver in a long vehicle gains the
same reach — the target-agnostic doctrine, restored for
trucks and vans.

Left in place, by design, and named: the service
responder's own truck is never a candidate while a service
runs; a phase-1 stop's target is not bound early as
standalone; during a LIVE callout scene, `CalloutHolds()`
owns D-pad Right within 6 m of the arrived scene anchor
(the callout page's press); beside a live custody subject,
`CustodyHolds()` owns it (the custody press family); the
DoorLock yield family is unchanged.

## Part 8 — "I requested spikes in the chase, but dont know what it did"

**The path as shipped.** The Pursuit page's spike row →
`PursuitRequestSpike()`: stage 1 (model load, 4 s
deadline), feed "Spike strip deploying ahead of the
suspect" → `PursuitStripTick500()` places ONE TM spike
strip segment (`p_stinger_03`, a ~3.7 m segment) 30 m
ahead of the suspect's position on his heading, read fresh
at placement, across his line → feed "Spike strip out".
The TM strip layer bursts all four road wheels of any
vehicle whose centre crosses the segment's footprint
(±2.4 m along it, **±1.2 m across its centreline**), once
per vehicle; the pursuit's own watch marks a suspect
within 7 m as hit and posts "Suspect is on the spike
strip!", starting the crawl-to-bail clock. The Traffic
Manager strip layer is untouched by this build.

**Why it was invisible.** Three stacked reasons:

1. **A silent miss is indistinguishable from nothing.**
   One 3.7 m segment on the suspect's projected straight
   line: any turn, lane change or curve inside the last
   30 m — or a pass more than ~1.2 m off the segment's
   centre — is a total miss, and nothing ever said so. The
   strip stood until the pursuit ended; mid-chase he never
   sees the menu row's "Out" state. "Dont know what it
   did" is the designed outcome of a miss.
2. **Deployment could hang or fail silently.** The 4 s
   deadline bounded only the model wait; a stage-1 parked
   on the TM scene-load hold (`g_tm.loading`) waited
   forever. The create-object failure tail and the
   placed-set-cap tail both retired the strip with no feed
   line at all.
3. **No log lines anywhere** in the manual path — the
   session log could not have answered him either.

**Fix (src/backup_pursuit.cpp, the pursuit spike path
only):**

- The deadline now governs the **whole** stage 1: any
  overstay answers "Spike strip unavailable" (feed + log
  `pursuit: spike unavailable`) instead of hanging.
- The create and cap tails answer "Spike strip failed"
  (feed + log `pursuit: spike failed`); the suspect-gone
  tail logs `pursuit: spike stood down - no suspect
  vehicle`.
- The accepted request logs `pursuit: spike requested`;
  placement logs `pursuit: spike deployed` (the feed line
  stays his shipped "Spike strip out").
- **Hit confirmation by tyre-burst state read**, as the
  brief names: once a suspect is stripHit (the shipped
  7 m watch), the tick reads `IS_VEHICLE_TYRE_BURST` on
  his road wheels (0/1/4/5 — dev_ng
  commands_vehicle.sch:1321, hash `0xb4c63f21d1dc6c23`,
  the TM layer's own already-burst read; new probe
  `g_pun.tyreCheck`). The first burst read posts "Spike
  hit - suspect's tyres are out" (feed) + `pursuit: spike
  hit` (log), once per suspect. A crossing the footprint
  never engaged now reads as a crossing without a burst —
  visibly different from a hit.
- At cleanup, the log closes the loop: `pursuit: spike
  retired - was hit` / `pursuit: spike retired - no hit`.
- Placement itself is unchanged — one segment, 30 m ahead
  on the suspect's heading, read fresh at placement —
  which is the brief's "ahead of the suspect along his
  heading, at a sane lead distance"; what was missing was
  never the lead, it was any answer about the outcome.
  Honest limit, stated plainly: the segment is ~3.7 m
  wide, so a suspect who turns inside the last 30 m can
  still miss it — now the log and the missing confirmation
  say that is what happened.

---

## Hardware rows

Boot: self-test headline passed=8 expected, badge v0.9.4.
Verify the NRO's SHA-256 before copying to SD (above).

- **(a)** ALPR + radar ON. Accept a dispatch callout. PASS:
  both keep working for the callout's whole duration —
  plates read, radar readouts continue, exactly as on
  patrol.
- **(b)** During a live callout, pull over an unrelated
  car. PASS: the stop initiates normally (siren sounding,
  cone/range as shipped). Source says this already held —
  if it fails, say so plainly; the refusal-logging
  diagnostic is the named next step (Part 2).
- **(c)** The callout's own car handles as before:
  callout-bound stops, PUR-14's origin gate, completion /
  arrest seams unchanged.
- **(d)** A fresh offer: the dispatch card stands AND the
  prompt box stands directly under it — A glyph + "Accept"
  green, B glyph + "Decline" red. A accepts: box gone the
  same frame. B declines: box gone. Let an offer expire:
  both card and box clear. No second box, no residue.
  Placement/colour are first-photo verdicts.
- **(e)** After the callout ends, open the Tools menu.
  PASS: the ALPR and radar settings are still ON — nothing
  was ever written off.
- **(f)** A vehicle callout (Money Truck Theft) escalates
  to a pursuit. PASS: the map marker rides the fleeing car
  for the whole chase (the pursuit's red suspect blip);
  no stale marker stands at the scene point; pursuit-end
  cleanup as before.
- **(g)** A callout pursuit ends with the suspect dead.
  PASS: no scene blip remains on the map — and, session
  wide, the stations log carries no `blip stuck after
  remove` for any ending (scene, suspect, unit or stop
  blips). Any stuck line that does appear is a new fact —
  send the log.
- **(h)** During a callout pursuit, request backup / let
  the auto-join ladder run. PASS: units visibly arrive and
  join. If one cannot, the log names it: `backup loadfail
  <type> <slot>` for a loading death, and a replacement is
  dispatched on the next ladder beat instead of 15–20 s
  later.
- **(i)** After a callout pursuit ends, walk to the
  suspect vehicle — including standing at its REAR — and
  press D-pad Right + A. PASS: the Vehicle menu opens;
  order the tow from it; the truck is towed away. Repeat
  at a sedan to confirm patrol behaviour is unchanged.
- **(j)** In a pursuit, request spikes. PASS: the feed
  answers "deploying", then "Spike strip out" (log:
  `pursuit: spike requested` → `pursuit: spike deployed`).
  If the suspect runs them: "Suspect is on the spike
  strip!", then "Spike hit - suspect's tyres are out"
  when the burst lands (log: `pursuit: spike hit`). A
  request that cannot deploy answers with its reason —
  "Spike strip unavailable" / "Spike strip failed" —
  never silence; the log closes with the strip's retired
  line at the pursuit's end.
