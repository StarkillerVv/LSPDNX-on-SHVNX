# PURSUIT — the chase subsystem (built 2026-10-19)

Build: **696,320 B, SHA256 `29d5d8cdf32a6fda35aabad88c5cdd4a4cdd7dac979043be9bd096a043524732`,
ModuleId `e1e2ec56461ced68608a81fa7853f45ec6d86677`** — the §2b build
(automatic roadblocks + pursuit levels), superseding the v1 build below
(675,840 B, `2aecb13a…`). Fingerprint 5/5, signature PASS, post-checks
PASS, byte-identical rebuilds. Self-test gains **PHASE11** (latch /
phases / t2=14) and, with §2b, two more counted lines (levels / deploy).
Built per `docs/PURSUIT-PREP.md` as amended by `docs/PR-OVERHAUL-PATCH.md` §P1–P2.

One pursuit at a time, ONE `PursuitState` struct, 500 ms supervision beats;
the panel is the only per-frame work (prep §7 contract).

## The panel — small + low form (2026-10-20; the deferred rework, DONE)

His 2026-10-19 report ("that inpursuit box is large and over minimap")
had its rework deferred at his word ("Well rework that later"). He
called it on 2026-10-20 with a photo of the live dispatch box and
the same spec for both: **smaller, and down the screen right next
to the minimap**. As built in `PursuitDrawPanel`:

- **Was:** w 0.340, h 0.062, centred band (x 0.330, top 0.740,
  bottom 0.802), rows at 0.30.
- **Now:** w **0.300**, h **0.056**, rows at **0.27** (title
  +0.002, status line +0.027) — the same proportional shrink as
  the dispatch panel (0.270 → 0.238 / 0.30 → 0.27) — with the
  **same left edge (x 0.016)** and the **same bottom anchor:
  bottom edge 0.790**, just above the minimap's top edge (~0.80
  at the default safezone, ~0.010 clearance), growing upward.
  Solo top = 0.734.
- **Stacking:** the two panels CAN be live together — a
  callout-born pursuit leaves its callout active (stage 20)
  until the pursuit resolves, and a stop-born flee can latch
  during an unrelated active callout. The old geometry never
  overlapped, so no code arbitrated; the new rule keeps them
  from colliding: when the dispatch panel is drawable, the
  pursuit panel stacks directly above it (bottom =
  0.790 − 0.081 − 0.006 = 0.703, top 0.647). Alone, it takes
  the anchor itself.
- **Fit** (host-checked with the tree's `MenuTextEm` metrics):
  the title's worst composition (`PURSUIT - ` + longest model
  name + plate) renders 0.162 at 0.27 against the 0.284 inner
  budget; the status line's maximal composition (2-digit
  minutes + PHASE 3 + LV 5 + UNITS 5 + PIT AUTH + ON FOOT =
  31.79 em) fits through `MenuFitScale` at 0.263 — a 2.7%
  shrink, inside the 10% floor. Both rows route through
  `MenuFitScale`; content, colours, the 500 ms rebuild cadence
  and the draw count (2 texts + 2 rects) are unchanged.
- **Dispatch-box unification (2026-10-21, his "same mod for
  pursuit"):** the panel above is now drawn through the shared
  `DrawDispatchBox` construction — one dispatch-box family
  serves the callout offer, the live callout and the pursuit.
  The pursuit box appears at latch (`PursuitStartFromStop` /
  `PursuitStartFromCallout`, via the standing `g_pu.active` +
  panel-title gates) and closes at every pursuit ending, with
  its content (title + status rows) and the stacking rule
  above unchanged; when the callout ends mid-pursuit, the box
  drops to the solo anchor. Per-frame count unchanged at
  18; stacked with the callout's box: 26 + 18 = 44, as the two
  panels were.
- **Placement move (2026-10-21 11:25, his order):** the family
  anchor moved with the callout's boxes — bottom of the screen,
  right of the minimap: left edge **0.218**, solo bottom edge
  **0.940** (solo span [0.884, 0.940]); stacked above the
  callout's box at bottom 0.853 (span [0.797, 0.853]). The
  pursuit box's right edge reaches 0.518, across the radar
  readout's worst-case span (x 0.419–0.581, 3-digit speed at
  audit metrics) — but the boxes end at 0.940, above the
  readout's 0.943 band, and `ToolsSuspended` carries
  `PursuitActive`, so the readout never shares a frame with
  the box. Full clearance math at `DrawDispatchBox` in
  src/main.cpp and in CALLOUTS.md's placement note.

## Latch points (the only two — no ambient pursuits)

1. **Traffic-stop flee-car outcome.** `StopScenarioRoll()` is untouched:
   the §15 roll (7%), `StopEnd(kStopFled)`, and the original
   `TASK_VEHICLE_DRIVE_WANDER(drv, veh, 30.0, 786469)` all run exactly as
   before. Immediately after the wander call, `PursuitStartFromStop(drv, veh,
   personaSlot)` adopts the pair (the persona slot is captured before
   `StopEnd` zeroes the stop). The pursuit re-issues the drive on its
   phase-1 profile (26 m/s, AVOIDCARS) — the handover is invisible until
   the phase climbs. The foot-flee branch is untouched (Custody work).
2. **Callout-born chases (Tier 2).** Chase skins hand their driver +
   vehicle to `PursuitStartFromCallout` at the flee (arrival, parked
   skins) or at the 150 m intercept (High Speed Pursuit, which spawns
   already rolling; scene stage 21 → 20 on latch). If a pursuit is
   already running the latch refuses and the driver flees unlatched —
   the scene resolves him on the stage-22 distance rule (>300 m, dead,
   or custody-claimed), mirroring the threat sweep.

   **Reconciliation:** prep §0.2 also names "A2/A7 scenes whose suspects
   flee by car" — in the shipped Callouts build, live T1 A2/A7 flees are
   ON FOOT (`TASK_SMART_FLEE_PED`); there is no vehicle flee in a live
   T1 scene to adopt. The callout-born vehicle latch therefore comes
   from the T2 skins, as the roster gates them. Nothing in T1 changed.

## Suspect AI — 3-phase escalation (prep §1, time-driven)

| Phase | Window | Wander speed | Style |
|---|---|---|---|
| 1 | 0–30 s | 26 m/s | 786469 AVOIDCARS (fast, road-legal-ish) |
| 2 | 30–90 s | 33 m/s | 786468 AVOIDCARS_RECKLESS |
| 3 | 90 s+ | 40 m/s | 786468 (desperate) |

The drive task is re-issued only on phase change (plus the roadblock
swerve resume and the surrender-break recovery) — never per beat. Phase
3 sets the Backup seam's `escalated` flag (the heli rule's input).
Passengers stay with the car; Custody handles them at the end as with
stop passengers.

**Bail-out** (→ foot mode; the Custody tackle/arrest flow owns the
catch; supervision watches for the custody claim):
- car not driveable (`IS_VEHICLE_DRIVEABLE`, probed) or engine health ≤ 0;
- post-strip crawl: crossed our strip and speed < 4 m/s for 5 s;
- pinned: stationary ≥ 8 s with the officer within 25 m and no box.
Foot mode endings: custody claim → Arrested; death → Wrecked; 30 s
no-visual → Lost.

**Surrender when boxed**: suspect speed < 0.5 m/s sustained 4 s with
≥ 2 officer vehicles within 12 m (the player's car + pursuit-flagged
Backup unit cars). Engine off, forward speed pinned, hands up, then
the custody claim is attempted every beat (custody full → he stays
surrendered and the claim retries — the pursuit never ends unclaimed).
If he breaks and drives (> 3 m/s) the chase resumes.
(2026-10-20, audit D-F02: "sustained" is now literal — any movement
at ≥ 0.5 m/s, boxed or not, resets the 4 s clock, and the trigger
beat re-checks the live boxed + speed conditions, so a suspect is
never surrendered while moving and stationary fragments no longer
accumulate across a moving interval.)

## The Backup seam goes live

`BackupSetPursuit(true, ped, veh, phase>=3)` at the latch and on phase
change; `(false, 0, 0, false)` first thing at every ending. Backup's
dormant machinery does the rest as built: 15–20 s interval joins
(≤ 3 ground, capability-flagged per P2 — services never join, SWAT
only under Hardcore), once-per-pursuit air join on escalation,
pursuit units hunt the seam vehicle and revert to normal units when
the seam clears. Pursuit units' on-scene count feeds the panel.

**AI PIT (prep §3) — not in v1:** Backup's supervisor owns unit
tasking (a 2 s re-issue to the suspect); making AI units attempt
PITs means redesigning that supervisor, which this build was
forbidden to touch. AI containment-follow is what Backup shipped;
the judged PIT is the player's.

## Tactics — Backup menu, Pursuit page (18), no new menu

- **Spike strip ahead** (row 1): a TM spike strip (`p_stinger_03`,
  catalog entry found by model) placed ~30 m ahead of the suspect on
  its heading, oriented across its line of travel, registered in the
  TM placed set with the callout owner flag (scene saves skip it).
  Staged model load on the beats (no blocking waits), 4 s deadline.
  `TmStripTick` bursts whatever crosses — **suspect, pursuit units
  and the player alike** (stock TM behaviour; the strip has no
  friend/foe). One live at a time; deleted by handle at the ending.
  **Cap guard (2026-10-20, register J-04):** placement now does
  the before/after `placedCount` check every other TM creator
  performs — if registration does not take (placed set at the
  250 cap), the strip is deleted on the spot, nothing is
  flagged, and no strip stands; previously the unregistered
  strip stranded in the world and the last pre-existing prop
  was wrongly pursuit-flagged.
- **Roadblock ahead** (row 2): the MANUAL trigger of the §2b
  deployment engine (next section) — a Backup-pipeline unit drives
  to a node ~250 m ahead of the suspect and sets up a level-scaled
  block. Row text reads the deployment state (Deploy / Deploying /
  Set / Hit / Passed). The v1 pursuit-crewed block that originally
  shipped here (two spawned cruisers at ~100 m + a scripted swerve)
  is **superseded by §2b and deleted** — see the §2b section for the
  engine, and the flaw register for what that does to L-01/G-06.
- **PIT authorisation** (row 4): readout — "Not yet (phase 1)" →
  "Authorized - N clean, M fx".
- **Air support / Hardcore** rows: unchanged Backup behaviour, now
  with a live seam behind them.

## PIT (prep §2 + patch P1 — judged, not counted)

Authorized by dispatch at phase 2 (feed: "Dispatch: PIT authorized";
phase-1 contact is vanilla physics). While authorized, contact
between the player's vehicle and the suspect's is sampled on the
500 ms beats (distance < 4.5 m). At contact end (3 s judgement
cooldown): **clean** = suspect yaw swing > 35° across the contact
AND speed scrub > 40% of contact-start speed. A clean PIT rolls the
phase's escalating chance — **phase 2: 25%, phase 3: 40%** — for an
effect, alternating: tyre pop (`SET_VEHICLE_TYRE_BURST` wheel 0) /
engine kill (engine health 0 + engine off). V1 numbers; the 500 ms
sampling means a spin that fully reverses between beats can be
missed — the yaw is measured across the contact window, which is
the P1 model's "at contact" judgement within the beat contract.

## Endings (all write stats/records; EV_PURSUIT = 21 journalled)

| Ending | Trigger | Record writes |
|---|---|---|
| **Arrested** (1) | custody claim (surrender, bail+catch, tackle, menu arrest) | evading charge filed via `RecFileCharge` by name — stop origin: "(F)Fleeing Traffic Stop"; callout origin: "(F)Evading Arrest" (skipped + logged if the persona seed never resolved); stats won+1 |
| **Lost** (2) | 30 s no-visual (officer 150 m; the air unit overhead at 250 m holds visual) | wanted=1 on the live persona + the durable record (`RecEnsure` + save); stats lost+1 |
| **Given up** (4) | off duty, officer down, or the owning callout scene ends externally | same lost bookkeeping minus the timer |
| **Wrecked** (3) | suspect dead (not in custody) | stats only — the scene work (coroner/EMS via Backup) is the player's |

Every ending: seam cleared first, strip deleted, roadblock released,
suspect blip removed through the verified remover, panel retired,
`g_puOutcome` mailbox set (callout scenes consume it: arrested →
EndScene(1), lost → (2), wrecked → (0)). Stats persist in the new
**LXP12** store (pursuits / won / lost / clean PITs); session
counters publish to stations.txt's new `pursuit:` line. Prep §6's
per-persona counters would need a PersonaRec layout change — the
per-person record of a pursuit is the filed evading charge; noted
as a gap, not silently dropped.

**Ownership:** the pursuit adopts handles and never deletes
origin-owned entities. Stop-born pairs are ambient (the stop ended
before the latch). Callout-born pairs stay in the scene registry —
`CalloutEndScene`'s walk disposes of them under Callouts doctrine
(custody-claimed peds and prisoner-carrying vehicles skipped, as
always). Its own props (the strips, the §2b composition) are
deleted by handle, its own blip is removed, and its §2b
deploying units are dismissed through the Backup registry.

## Automatic roadblocks (§2b) — as built (2026-10-19, his order)

Governing spec: `docs/PURSUIT-PREP.md` §2b (Automatic Roadblocks
0.8.1, mined from its INI + data XMLs). Where §2b and shipped v1
conflicted, §2b won — the v1 pursuit-crewed roadblock and its
scripted swerve are **deleted**, not layered over.

### Levels 1–5 vs the shipped phases — the reconciliation

The two axes coexist and drive different things:

| Axis | Driver | Drives |
|---|---|---|
| **Phase 1–3** (v1, unchanged) | pursuit time (30 s / 90 s) | the suspect's drive profile (26/33/40 m/s, style), PIT authorization at phase 2 |
| **Level 1–5** (§2b, new) | +1 per **90 s** on the clock; **+1 instantly** on officer down / shots fired / block bypassed; cap 5; never falls | the roadblock **composition**; at level 5 it also raises the Backup seam's `escalated` flag (the air-join rule — the patch's "shots fired" trigger in level clothing) |

The seam's escalated input is now `phase >= 3 || level >= 5`.
The panel line gains `LV n` beside PHASE. Every level rise posts
"Dispatch: pursuit upgraded to level N". Honest consequence of
AR's own numbers: the first *automatic* deployment is allowed at
90 s, which is exactly when the clock lifts the level to 2 — so
an automatic first block is always a level-2 composition, and
the level-1 composition exists only for a manual deployment
inside the first 90 s.

**Event detection.** *Shots fired*: `IS_PED_SHOOTING` on the
suspect (dev_ng commands_ped.sch:3799, hash 0xe323e6755636a70e,
registered; probed, fail-closed), 10 s refractory — one burst is
one event. *Officer down*: a watch list of live Backup-registry
crew handles (+ the partner), refreshed per beat; a watched
officer found dead posts "Officer down!", counts in stations.txt,
and raises the level — the watch list (not the registry) is
checked, so the event survives Backup's supervision freeing the
slot first. *Bypass*: the outcome watch below.

### ONE deployment engine, two triggers

- **Automatic**: on the 500 ms beats — pursuit ≥ 90 s old, no
  deployment standing, and ≥ 60 s since the last deployment
  start (AR's timing verbatim). Never on foot (bailed).
- **Manual**: the Pursuit page's Roadblock row — the player's
  call, exempt from the 90 s allowance, but it stamps the same
  cadence, so an automatic block never stacks behind a manual
  one. One deployment at a time across both triggers.

**The deployment pipeline**:
1. **Spot**: closest vehicle node to a point ~250 m ahead of the
   suspect along his heading (re-probed at ~350 m if the first
   node lands < 120 m out — too close to set up). No node → the
   manual caller hears "no roadblock position available"; the
   automatic trigger stays silent and retries on cadence.
2. **Units**: the composition's car count is requested through
   the Backup pipeline with the new **roadblock capability flag
   (mask 8)** — set on LocalPatrol / StatePatrol / K9 only
   (patrol-family cars; a bike can't block a road, services/air
   never deploy; `tools/gen_backup_tables.py` regenerated,
   flags {15, 15, 3, 3, 15, 7, 1, 1, 0, 0, 0}, rest of the table
   byte-identical). Requests run in that preference order via
   `BackupRequestRoadblockUnit`: a registry unit in every
   respect (staged load, spawn node at the matrix distance from
   the **block anchor**, Code 3 drive-in) whose anchor is the
   block spot and whose park point is custom — lateral ∓2.1 m in
   the block frame, heading across the road. It is **not**
   pursuit-flagged (the enroute supervisor's hunt branch owns
   those; this unit's job is its park point). On arrival
   (`BackupDeployUnit`, roadblock branch) the crew squares the
   car to the across-road heading and kills the engine before
   stepping out to guard posts by the car — the setup act; the
   car itself **drove** there. No teleporting scenery anywhere
   in the path: the pursuit section now contains zero
   CREATE_VEHICLE / CREATE_PED calls.
3. **Composition** (placed when the FIRST unit reports on
   scene, through the TM placed set with the pursuit owner
   flag; models stream from the deployment's start, in parallel
   with the drive-in):

   | Level | Cars | Cones | Strip | Funnel | Line barriers |
   |---|---|---|---|---|---|
   | 1 | 1 | 4 @ −6 m | — | — | — |
   | 2 | 2 | 4 | — | — | — |
   | 3 | 2 | 4 | 0.4 chance @ −3 m | — | — |
   | 4 | 2 | 6 (2 more @ −12 m) | 0.4 | 2 @ −25 m shoulders, angled | — |
   | 5 | 2 | 6 | 0.4 | 2 | 4 filling the span |

   At night (20:00–06:00) two catalog work lights join at any
   level. Every prop carries its own TM speed zone via
   `TmRegisterPlaced` (barriers 5 m / cones 2 m, speed 0) — the
   prep's "traffic slows at the block (TM speed-zone tech)";
   zones ride the TM Zones toggle like all placed props. A
   second car still rolling when the first sets simply joins
   the line at its park slot on arrival.
4. **Deny paths** (AR's request-denied, three forms): no capable
   unit can be fielded (cap / no vehicle / no officer) →
   "Dispatch: roadblock denied - no unit available", nothing
   appears, the cadence is consumed. Units fielded but the
   suspect arrives first (he crosses the block plane before any
   car sets) → "roadblock couldn't get set in time". Units stood
   down en route, or 90 s without a set car → "roadblock unit
   couldn't make it - denied" / "deployment timed out". A
   two-car composition that fields only one car deploys short
   (logged in stations.txt) — one real car beats a denied block.

**Outcomes are events** (feed lines; watched on the beats while
the block stands): **deployed** (first car set + composition
down) · **spiked** (suspect within 7 m of the composition strip
— `TmStripTick` bursts him; the watch posts the line and starts
the same post-strip crawl-to-bail clock as the manual strip) ·
**hit** (committed approach + inside the block's face + the
collision record — `SET_ENTITY_RECORDS_COLLISIONS` is enabled on
the suspect at the latch, dev_ng's stated prerequisite for
`HAS_ENTITY_COLLIDED_WITH_ANYTHING`, both registered + probed —
or a dead stop sustained 2 beats) · **bypassed** (crossed the
block plane still moving > 5 m/s → level +1) · **officer down**
(the level watch above). After a bypass (or a hit he drives
away from), the block **despawns as the pursuit leaves it**
(> 150 m). A block he never approaches stands down quietly when
the chase is > 250 m away. **Every ending** runs the same
cleanup through `PursuitFinish`.

### L-01 disposition — RESOLVED by construction (soak retest pending)

The audit's L-01: v1's roadblock cruisers were pursuit-owned
spawns outside any registry, and no ending cleanup for them
could be verified in source. The §2b engine removes the class:
a deployment creates exactly two kinds of entity — (a) TM
placed props, recorded by handle in the pursuit struct's
`depProps[]` and deleted via `TmDeletePlacedAt`; (b) Backup-
registry units, recorded by slot in `depSlot[]` and dismissed
via `BackupDismissUnit` (the registry's own exit). 
`PursuitDeployCleanup()` walks both lists and is called from
the endings funnel (all four endings), the bypass despawn, the
routed-away stand-down, and every deployment failure path. The
deployment path contains no direct vehicle/ped spawns at all
(grep-verified: zero CREATE_VEHICLE / CREATE_PED in the pursuit
section). Per the register's own rule it closes only on the
soak's entity counts — the retest is the Phase 3 checkpoint
counts after roadblock use. **G-06** (the crewing deviation) is
superseded by the same build: the block is now crewed by
Backup-pipeline units, as the prep originally wrote.

**Cleanup pack (2026-10-20, register B-05 + D-F06).** Two
holes in the funnel above are closed. (B-05) `PursuitBail`
now calls `PursuitDeployCleanup()` as its first act: a bail
with a deployment rolling or set cleans its props and
roadblock units at the bail instead of leaving them standing
for the whole foot pursuit until `PursuitFinish` (the
deployment tick's suspect-vehicle-gone early return is
unchanged). (D-F06) The prop models `PursuitDeployStart`
requests (cone / barrier / strip, + work light at night) are
tracked in the pursuit state's `depReqModels` bitmask, set
at request time; `PursuitDeployReleaseModels()` releases
exactly the flagged models and clears the flags. It runs
from `PursuitDeployPlaceProps` on the success path (replacing
its four unconditional releases) and from
`PursuitDeployCleanup` on every other exit — stage-1
failures and pursuit endings while still rolling included —
so every request is paired exactly once and no model is
released twice.

### Deviations from §2b, with reasons

- **The suspect's reaction is detected, not scripted.** §2b's
  outcome list (deployed/bypassed/hit/spiked/officer down) is
  the contract; v1's one-shot swerve re-target is deleted with
  the crewed block. Whether he threads, brakes or rams is the
  engine's driving against a physical block — the outcomes are
  what the system reports.
- **Manual trigger vs the 90 s allowance**: §2b's timing bullet
  sits under the automatic system; the manual row stays the
  player's call (exempt from the 90 s, bound by one-at-a-time +
  the shared 60 s cadence stamp). Noted here, his call to
  overturn.
- **Funnel blocks** are angled barriers on the approach
  shoulders of the block's own road. §2b says "intersection
  blocks on the side roads at L4+" — placing on side roads
  needs the intersection's other nodes identified, which the
  node probe doesn't give us; the funnel geometry (narrowing
  the approach toward the block) is what ships.
- **The block zone** rides the composition props' own per-prop
  TM zones; there is no separate block-wide zone record (the
  TM machinery attaches zones to props, and inventing a second
  zone owner would break its bookkeeping).
- Close Road (§2b's TM port) shipped on the Scene page — see
  TRAFFICMANAGER.md.

## Tier 2 unlock (14 descriptors, all on existing builders)

A6 variants 9–17: Stolen Emergency Vehicle (ambulance), Stolen Cop
Vehicle (police), Stolen Bus Incident + Stolen Bus (bus), Stolen
Commercial Vehicle (truck table), Stolen Dumptruck (tipper), Stolen
Tanker (tanker), Money Truck Theft (stockade) — the stolen family
flags its plate at spawn (`stolen` + ALPR flag 5 in the vehicle
store, so ALPR and the computer agree); Manhunt (v16 — wanted
guaranteed into persona + record, warrant-skin pattern); High Speed
Pursuit (v17 — spawns rolling, 150 m intercept latch).
A4 variants 9–11: Hit and Run (offender vehs[0] + wrecked victim car
+ victim ped; offender flees at arrival), Aggressive Driver Reported
(drives off at arrival), Tractor Pursuit (tractor, county).
A2 variant 7: Heavily Armored Gunman — carbine + 100 armour,
combat-plus (engages on arrival, no compliance roll; A2 threat sweep
resolves him — a combat skin, not a chase).

Chase scenes run scene stages 20 (pursuit-linked) / 21 (HSP
intercept) / 22 (fled unlatched) ahead of the deadline/abandon
rules; `CalloutEndScene` gained one hook line — a chase-linked
scene ending while its pursuit is live closes the pursuit as
given up. PHASE9's table test now counts tier 3 (t2=14) and the
extended arch shape {22, 9, 4, 12, 6, 24, 4, 2}; the printed PHASE9
verdicts stay truthful. No T2 skin needed a new builder — no gaps.

**T3 readiness (report only):** Backup exists (the T3 gate) and the
chase/archetype machinery T3 skins would ride is now live; nothing
T3 was built.

## First-use / hardware-unknown

- `IS_VEHICLE_DRIVEABLE` + `GET_VEHICLE_ENGINE_HEALTH` — first use
  in the mod (dev_ng-verified, probed; both fail open: unprobed =
  never "wrecked").
- The PIT contact sampler (4.5 m / beat sampling) and its v1
  thresholds/chances are unproven on hardware.
- (§2b) The deployment race: a unit spawns at the matrix
  distance (150–250 m) from the block anchor and drives in
  Code 3 against the suspect closing on a spot ~250 m ahead —
  whether the first automatic block (90 s, highway speeds)
  reliably sets before he arrives is the build's biggest
  hardware unknown; the deny lines are the honest failure mode.
- (§2b) `IS_PED_SHOOTING` and the collision pair
  (`SET_ENTITY_RECORDS_COLLISIONS` +
  `HAS_ENTITY_COLLIDED_WITH_ANYTHING`) — first use in the mod
  (dev_ng-verified, registered, probed; the hit test also
  carries the sustained-stop fallback if the collision record
  never reports).
- (§2b) The officer-down watch keys on Backup crew handles;
  a crew ped the game deletes outright (rather than killing)
  leaves the watch silently — by design (no death, no event).
- (§2b) Prop orientation: cones/barriers/lights take the block
  frame's headings (barriers across, +90°) — whether
  prop_barrier_work05's long axis reads correctly at +90° is a
  first-sight check, same class as the strip's.
- The suspect blip is a plain red entity blip (the stop blip's
  add/colour probes; removal via the verified remover).
- Strip placement orients the stinger across the suspect's heading
  (+90°) — TM's own placements use the player's heading; the burst
  itself is TM's proven tick.
- `ToolsSuspended()` gained `PursuitActive()` — radar/ALPR now
  suspend during pursuits, as RADAR-ALPR.md named the seam.
