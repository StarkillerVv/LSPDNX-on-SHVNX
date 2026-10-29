# PHASE 3 — Pullover, slice 1 (acquire → Code 3 → stopped → let-go)

Build: `build/lspdnx.nro` — **163,840 B, SHA256
`3fa0fc93338e7774de0555f3673fbb8ad48b6bf2c4558dbb81d71f0d8ce176c3`,
ModuleId `d154cd082f1960edeeb38b0eb1df2bd0772a3117`**.
build.sh audits PASS (fingerprint 5/5, DLS signature audit, post-checks
incl. the no-DT_INIT_ARRAY rule); two consecutive builds byte-identical.
Boot self-test is **unchanged** — no rows added: the stop machine needs a
live traffic situation, and a boot row about it would be theatre.
Phase 1, garage, the DLS engine and the fleet test are untouched except
for the menu/run hooks listed below.

Sequencing (StarkillerVv, 2026-10-18): **the LSPDFR-faithful core
first, his specs layered on it, the other plugins' mechanics deferred —
not blended.** Priority where sources conflict: LSPDFR core wins; his
explicit specs win over everything.

---

## 1. What was mined from the original LSPDNX (the original, 2,428 lines)

### Initiation
The original has **no cone acquisition and no live D-pad initiation**.
What ships in the tree:

- **Live path 1 — the menu Traffic tab**: two-step. `LSPDNX_TRAFFIC_FIND_TARGET`
  (the original, lines 369) acquires "closest vehicle within 15m ahead"
  (`GET_CLOSEST_VEHICLE(playerPos, 15.0, …, 71)`) → stage 1 + "Target
  found - press again to pull over"; second press →
  `LSPDNX_TRAFFIC_START_PULLOVER`.
- **Live path 2 — `LSPDNX_TRAFFIC_AUTO_PULLOVER`** (the original, lines 435):
  ELS stage ≥ 2 + player in cruiser + `IS_VEHICLE_SIREN_ON(cruiser)` +
  a target at the 12 m-ahead point / 10 m radius → the DIRECT start.
  I.e. **the original's gesture initiation is the siren blip** — turn
  the siren on behind a car and the stop starts.
- **Dead code**: `LSPDNX_TRAFFIC_DPAD_INITIATE` (the original, lines 329, "scan
  8m ahead of the cruiser (Traffic Policer pattern)") and
  `LSPDNX_FOCUS_TARGET` (~2106) have **no callers anywhere** in the
  shipped tree. DPAD_INITIATE's target rules are still the best
  statement of the original's intent: rejects the player's vehicle,
  driverless cars, and **emergency vehicles**
  (`IS_VEHICLE_SIREN_AUDIO_ON` → "Cannot pull over emergency vehicle");
  mission-entities both, **white blip, scale 0.45**, immediate DIRECT
  start (no stage-1 pause).
- The foundation spec (Phase 3 design) names the player gesture
  outright: **"horn tap behind the target while on duty starts it
  (LSPDFR's gesture)"** — which is also LSPDFR 0.4.9's own signal
  (PULLOVER-MINING §1: behind a blipped vehicle, sirens OR horn =
  pull over).

**Implemented**: on duty + driving a DLS-configured police vehicle +
menu closed + no fleet test → **horn tap** OR **siren blip** (rising
edge of `IS_VEHICLE_SIREN_ON` on the player's car) behind a cone
target starts the stop, single-step, DIRECT-start semantics.

### Targeting (his spec, the original's range)
- His spec: **closest vehicle inside a ±45° cone** of the player's
  forward. Implemented exactly: 2D forward/lateral decomposition of
  the candidate's offset, `fwd > 0.5 m`, `|lateral| ≤ forward`
  (tan 45° = 1), distance ≤ range, closest wins.
- Range: **15 m** — the original's defined acquisition range
  (FIND_TARGET, above).
- Mechanism: the plugin has no vehicle-pool walk, so the cone is
  probed with the original's own call — `GET_CLOSEST_VEHICLE(point,
  6.0, 0, 71)` on a 3×3 fan of points (6/10/14 m ahead × −4/0/+4 m
  lateral, in the car frame) on the initiation press only — then the
  exact cone test filters the candidates. Filters are the original's:
  not the player's car, a live driver in the driver's seat, no
  emergency vehicles (siren-audio test, verbatim).

### Code 3 + stop start (`LSPDNX_TRAFFIC_START_PULLOVER_DIRECT`, :301)
The original's start sequence, kept: hazards on, driver
`SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(TRUE)`, `SET_PED_KEEP_TASK(TRUE)`,
`CLEAR_PED_TASKS`, mission entities, white 0.45 blip. (The hidden 10%
flee roll at :301 is the scenario layer — excluded from this slice by
the brief; LSPDFR rolls scenarios at DriverStopped, same place ours
will land.) His spec adds what the original build never had: **Code 3
on initiation** — see §3.

### The marker (verbatim)
`LSPDNX_FOCUS_MARKER_TICK` (the original, lines 1666–1689), called every frame
from the original's main loop:

- Shows **while a stop lives** (`stop_stage >= 1`) and the stop ped
  exists — i.e. from initiation through pulled-over and stopped,
  until release. (Not for a merely-acquired candidate: the original's
  stage-1 "target found" state has no marker; neither does ours —
  acquisition and initiation are one step here.)
- Target entity: **the vehicle while the ped is in it, else the ped**.
- Position: `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target, <<0,0,2.2>>)`
  — 2.2 m above the target.
- `DRAW_MARKER(MARKER_ARROW_FLAT, pos, dir <<0,0,0>>, rot <<180,0,0>>,
  scale <<0.22,0.22,0.22>>, 255, 255, 255, alpha 90, bob FALSE,
  faceCamera TRUE, EULER_YXZ, rotate FALSE)` — a small white
  upside-down flat arrow, semi-transparent.

Reproduced argument-for-argument in `StopDrawMarker()` (enum values
from dev_ng: `MARKER_ARROW_FLAT = 3`, `EULER_YXZ = 2`), drawn every
tick while the stop is active, with the same vehicle/ped target rule.

### Let-go / end
- `LSPDNX_RELEASE_STOP` (the original, lines 120): remove blip, `CLEAR_PED_TASKS`
  + `SET_PED_AS_NO_LONGER_NEEDED` (driver), indicators off,
  `SET_VEHICLE_AS_NO_LONGER_NEEDED`, stage 0. Reached from **menu
  rows** (Traffic tab row 1; stop submenus' "Driver released with
  warning") — **the original's release is a menu action**, which is
  why the Pullover page (§5) hosts it.
- **Siren-off cancel** (the original, lines 500–507): the traffic tick cancels
  the stop when the player is in the cruiser and
  `IS_VEHICLE_SIREN_ON(cruiser)` is false.

**Implemented**: both — Pullover page **End Stop** row (A) and
**turning the siren off mid-stop**. Plus this slice's cleanup ends (§4).

## 2. Parking — LSPDFR's scheme, not the original's, not invented

`PULLOVER-MINING.md` + the foundation spec agree on LSPDFR 0.4.9's
flow: **the stop does not compute a stop point; the driver gets a park
task and finds his own spot; the stop supervises** — "Driver was not
parking, told to park" (re-task) → "Parking task ended, but not
successfully. Forcing suspect to stop" (hard-stop fallback).

Implemented (`StopBegin` / `StopTaskPark` / `PulloverTick`):

- **Delegation**: `TASK::TASK_VEHICLE_PARK(driver, veh, hint,
  heading, parkType 1 /*park forward*/, tolerance 20.0, keepLightsOn
  true)` — the game's own park task (CTaskVehiclePark), the native
  analog of LSPDFR's TaskParkVehicle. The position is a **hint** —
  18 m ahead of the target's own position, 3 m to its right, its own
  heading — the task chooses the actual parking placement and drives
  the maneuver. The original's `SHOULDER_FIND` road-probing
  (the original, lines 156–299) is **not** ported: the sequencing directive
  puts LSPDFR's delegation in the core; a computed point is a
  Custom-Pullover-layer behavior (see §6).
- **Driver prep** (the original's set, §1): mission entities, hazards,
  event-blocking, keep-task, clear-tasks, then the park task.
- **Supervision** (every 500 ms): progressing = distance to the hint
  point closed by > 0.75 m since the last sample, or speed ≥ 1.0 m/s.
  Not progressing for **6 s** with > 8 m still to go → **one re-task**
  with a fresh hint point (LSPDFR's "told to park"). A second failure,
  or **25 s** total (the original's pull-over timeout), → **hard
  stop**: `SET_VEHICLE_FORWARD_SPEED(veh, 0)` +
  `TASK_VEHICLE_TEMP_ACTION(driver, veh, TEMPACT_WAIT, 10000)` and
  the stop enters the stopped hold. Supervision uses speed/distance
  sampling over verified natives only — `GET_SCRIPT_TASK_STATUS`
  exists in the SDK but the park task's status hash is not verified
  for this build, so it is not guessed at.
- **Arrival**: speed < 0.5 m/s sustained across two samples (~1 s),
  never inside the first 2 s (a target caught at a red light must get
  its chance to actually park). No heading snap and no
  ground-properly forcing: the delegated task owns the final pose —
  the original needed its snap because its drive-to-point task
  stopped the car in-lane.
- **Stopped hold** (the original's stage 3/4 pattern, the original:
  579–633): forward speed pinned to 0 every tick, `TEMPACT_WAIT`
  refreshed every 2 s. Driver stays seated (a re-seat guard warps
  him back if a collision ejects him — the original's stage-2
  behavior), engine/occupants otherwise natural, hazards stay on,
  blip + marker stay up. The stop holds until let-go — there is no
  timer on the stopped state.
- **Hazards**: set with MG's verified two-call pattern
  (`(veh, TRUE, state)` then `(veh, FALSE, state)`). The original's
  single calls only ever drove one side (AGENTS.md's verified
  semantics) — its intent (both sides) is kept, its bug is not.

## 3. Code 3 — snapshot / force / restore

- **Snapshot first** (`StopBegin`, before anything is forced): the
  DLS instance's current stage and `IS_VEHICLE_SIREN_ON(officerVeh)`.
- **Force**: `g_dls.stage = 3` (the cycle's top stage — for the
  template and for Oliver Raw's police3 config, stage 3 is the
  apply-default slot: full stock pattern + wig-wags, i.e. true
  Code 3) + `SET_VEHICLE_SIREN(officerVeh, true)`. Both go through
  the normal machinery: the stage is applied by the next `DlsTick`'s
  `DlsMemSync`, the siren is the plain native. No DLS internals are
  touched.
- **Hold**: while the stop lives, the stage is re-asserted to 3 every
  tick if the player cycles D-pad Left mid-stop — Code 3 stands for
  the whole stop.
- **Restore** (`StopEnd`, every end reason): stage back to the
  snapshot if the DLS instance is still the one the stop borrowed
  (same vehicle, config present); siren back to its pre-stop state
  via `SET_VEHICLE_SIREN`. **Exception**: on the siren-off cancel the
  siren is left exactly as the player set it (off) — restoring it
  would relight the car he just darkened; the stage still restores.
- **Composition**: a stop started during a manual DLS stage restores
  that stage at the end (the snapshot is whatever the stage was).
  Initiation is refused while the fleet test runs (and the fleet
  test's duty guard already exists); if a fleet test is started
  mid-stop anyway, the stop ends through the normal entity-loss /
  abandonment cleanup rather than corrupting either machine. A stop
  whose officer vehicle has no DLS config cannot start — the
  initiation gate requires the instance bound to the player's car,
  which is also this plugin's definition of "in a police vehicle"
  (every emergency model in the fleet resolves a DLS config).

## 4. Cleanup paths (no state leaks)

`StopEnd(why)` is the single exit; it removes the blip, kills the
hazards, clears/releases the driver (tasks cleared, keep-task and
event-blocking off, no-longer-needed), releases the vehicle, restores
Code 3 (§3), and zeroes the Pullover object. It also settles the
stop's Backup units (2026-10-19): `BackupOnStopEnd` dismisses the
units that were requested during the stop — or, on a fled end,
defers to `PursuitStartFromStop`, which adopts them into the
pursuit (BACKUP.md, "Stop context"). Entries:

| End | Trigger | Feed | Siren restore |
|---|---|---|---|
| Let-go | Pullover page End Stop (A) | "Traffic stop ended - driver released" | yes |
| Siren cancel | player turns the cruiser's siren off | — (his own action) | no (left as set) |
| Target lost | target vehicle or driver no longer exists, or driver dead | — | yes |
| Duty dropped | `g_core.onDuty` goes false mid-stop | — | yes |
| Abandoned | player > 80 m away while pulling over, > 45 m once stopped (the original's failsafe distance) | "Traffic stop ended" | yes |

The marker needs no removal call — it is drawn per tick only while
the stop lives, so ending the stop is what makes it disappear, same
as the original's main-loop draw.

## 5. The Pullover menu page (page 3)

StarkillerVv's spec: **while a stop is initiated, LB + D-pad Up opens
the menu directly on the Pullover page** (the Custom Pullover
surface). Built on the Garage page's context-page precedent:

- The combo handler opens on page 3 when `StopActive()`, page 0
  (Duty) otherwise — unchanged behavior with no stop.
- Page 3 joins the Page-row/LB/RB cycle **only while a stop is
  active** (`MenuSetPage` skips it otherwise, exactly as Garage is
  skipped outside its zone); if a stop ends under the open menu, the
  page drops back to Duty on the next tick (the Garage walk-out
  rule).
- Rows (slice 1, core only): **Target** (model display name from the
  plugin's name table; "-" for unlisted models), **Status**
  ("Pulling over" / "Stopped" / "Stopped (held)" after a hard stop),
  **End Stop — Let go** (A = the let-go, §1). Footer narrates the
  state. This page is where the original's release lived (a menu
  action), and it is the seam for the addon layer: follow-me and the
  other Custom Pullover controls become rows here without rework.
- Opening/closing the menu never touches the stop; input capture is
  the existing 11-control set.

## 6. Best-of sources — DEFERRED list (not in this slice)

Per the sequencing rule, nothing below is blended into the core
above. Each item names its source and the layer it belongs to.

| Behavior | Source | Layer |
|---|---|---|
| Computed stop point / guided pull-over location (our own `SHOULDER_FIND` from the original is the ready-made version) | Custom Pullover (custom location) + original LSPDNX | Addon — Pullover page rows |
| Follow-me: signal from in front → suspect follows; park behind + hold horn to end | LSPDFR core (its second gesture mode) / Traffic Policer Follow Me | Phase 3.5 (foundation spec) — Pullover page |
| Hold-horn reposition: stopped driver finds a new spot | LSPDFR core / original LSPDNX (horn-hold in its stage 3/4) | Addon — needs the stopped-stage horn, deliberately left unbound in this slice |
| Megaphone: hold horn during slow compliance → officer speech (`STOP_VEHICLE_*_WARNING_MEGAPHONE`) | LSPDFR core | Phase 3.5 — **blocked on verifying the speech natives/lines for this build** (PULLOVER-MINING flags them unverified) |
| Scenario roll at DriverStopped (comply / flee / resist, `ScenarioMult`) | LSPDFR core | Next slice (excluded by this slice's brief) |
| Walk-up + interact prompt, ID/persona reveal | LSPDFR core + Stop The Ped | Interaction slice (Phase 4 design already agreed) |
| Driver-out loop, full STP request set (ID, breathalyzer, ticket, arrest) | Stop The Ped | Interaction / Custody slices |
| Ambient offence detection numbers, speed check | Traffic Policer | Traffic subsystem, later |
| `checkForYieldDisable` (traffic flows around the stop) | Traffic Policer | Later — no verified native equivalent on this port yet |
| Per-ped `CAN_BE_PULLED_OVER` opt-out, pullover API natives + journal events, persona TimesStopped | LSPDFR / foundation spec Phase 3 deliverables | Wider Phase 3 — the Pullover object is shaped for them; not in this slice's brief |
| Pullover behaviour configuration (timings/styles as settings) | Custom Pullover | Addon layer, with its page rows |

Adopted **now** because they are LSPDFR's own core flow or the
original's own mechanics: delegated parking, supervision + one
re-task + hard-stop fallback, cancel-anytime (siren-off), the
horn/siren gesture, mission-entity + blip + hazards target handling,
the marker, the stopped hold.

## 7. Flagged judgment calls

1. **Delegated parking over the computed shoulder point.** The
   foundation spec's Phase 3 text and PULLOVER-MINING's portable list
   both say "keep our computed shoulder point, adopt the supervision
   pattern." The 2026-10-18 sequencing directive overrides them
   explicitly ("LSPDFR-faithful FIRST — delegation to the driver …
   implemented as the core"; "LSPDFR core wins"). `SHOULDER_FIND`
   stays unported, ready for the Custom Pullover layer.
2. **The park hint point** (18 m ahead, 3 m right of the target, its
   heading): `TASK_VEHICLE_PARK` requires a position; a hint is the
   minimum input that preserves delegation (the task still picks the
   placement). Park type 1 (park forward) and tolerance 20.0 are the
   values the native's documentation blesses.
3. **No D-pad initiation.** The original's D-pad proc is dead code,
   its live inputs are the menu and the siren blip, and the
   foundation spec names the horn tap. D-pad Right stays DoorLock's
   on-foot toggle; binding it in-vehicle would invent an input the
   original never wired.
4. **Emergency exclusion semantics** are the original's exactly:
   `IS_VEHICLE_SIREN_AUDIO_ON` — a parked police car with its siren
   audio off is *not* excluded. The original's rule, kept knowingly.
5. **Supervision numbers**: 500 ms samples and the 6 s no-progress
   window are chosen (LSPDFR publishes the pattern, not the
   constants); the 25 s cap and 45 m distance are the original's own
   numbers; the 80 m pulling-over abandonment is set looser than
   45 m because a parking target legitimately travels forward.
6. **Arrival has no pose enforcement** (no heading snap, no
   on-ground-properly): delegation owns the pose (§2).
7. **Code 3 = stage 3**: the top of this engine's 0–3 cycle. For
   configs whose stage 3 is a lit stage rather than apply-default,
   stage 3 is still their fullest stage — "top stage" holds either
   way.
8. **Duty guard placement**: the stop ends itself the tick duty
   drops, rather than blocking the duty toggle — the duty machine
   stays the single authority, and the cleanup is identical.

## 8. Hardware test script

Setup: install `build/lspdnx.nro` as usual. Files to send back:
**`lspdnx-selftest.txt`** (boot check — should read exactly as the
last build's: unchanged rows, PASS) plus what you saw.

1. **Core stop.** Go on duty at a station, take a patrol car from
   the garage. Find traffic, get behind a car (within ~15 m, roughly
   behind it), and **tap the horn** (or flip the siren on).
   Expect: feed "Traffic stop - vehicle pulling over"; **Code 3
   without touching the DLS controls** (top stage + siren on your
   car); the **little white arrow marker** over the target; a white
   blip on the target; the target's hazards come on; it pulls over
   and stops with the **driver inside**; feed "Vehicle stopped".
2. **Pullover page.** With the stop active, **LB + D-pad Up**: the
   menu opens **directly on the Pullover page** (Target / Status /
   End Stop). Close it with B — the stop is undisturbed (marker
   still up, car still stopped).
3. **Let-go.** Reopen the menu (opens on Pullover again), highlight
   **End Stop**, press **A**. Expect: feed "Traffic stop ended -
   driver released"; the car drives off; marker and blip gone;
   **your DLS stage and siren are back to what they were before the
   stop** (set a distinctive stage first — e.g. cycle to stage 1
   before the horn — and check you land back on it). Alternative
   let-go: during a stop, just **turn your siren off** — the stop
   ends the same way, siren stays off.
4. **Drill — no car in the cone.** On an empty stretch (or facing a
   wall), tap the horn / blip the siren: **nothing happens** — no
   feed, no stage change, siren stays as you left it (if you blipped
   it on, it stays on — it's just your siren now).
5. **Drill — drive away mid-stop.** Start a stop, then drive off
   while it's pulling over (or after it stopped): past ~80 m
   (pulling over) / ~45 m (stopped) the stop ends by itself —
   marker gone, your stage/siren restored, feed "Traffic stop
   ended".
6. **Drill — wrong context.** Off duty, or on foot, or in a civilian
   car: horn/siren do nothing. During a fleet test: initiation is
   refused.

---

## 9. Addendum — hardware fixes (2026-10-18, second build)

New build: `build/lspdnx.nro` — **167,936 B, SHA256
`c1c169c621926f12a67c037101d27e19fe6d17994c67e809248ff5e27f5adbd9`,
ModuleId `54ef8600ece0eceeae17c345fbfc5672781a99ab`**. Audits PASS;
two consecutive builds byte-identical. Menu chrome from the
intervening build is kept. This addendum supersedes: §1's let-go
bullet (the siren-off cancel), §3's restore exception, §4's "Siren
cancel" table row, §8 step 3's siren-off alternative, and §1's
acquisition description (one-shot fan sampling).

### 9.1 The instant self-cancel — root cause, verified in the code

Hardware report: **"The moment the stop starts, the emergency
lights close and stop end."** Verified against the as-built code:
the siren-off cancel (mined from the original, lines 500–507) sat in
`PulloverTick` as a raw per-tick read — the first tick
`IS_VEHICLE_SIREN_ON(officerVeh)` read false, `StopEnd` ran, and
its stage restore snapped the DLS back to the pre-stop snapshot:
lights closed. Two mined behaviors collided: initiation is itself
a siren gesture (the blip's rising edge), so the blip's falling
edge — the player working the siren control, the port settling
the engaged state — read "siren off" in the stop's first moments,
while `StopBegin`'s single `SET_VEHICLE_SIREN` had no re-assertion
behind it (only the stage was re-asserted per tick).

### 9.2 The fix per his findings: the cancel is REMOVED, not debounced

His testing pinned it down: **"Stop ends when pressing L3,
turning siren off.. not when changing stage/code."** On his
controller the siren toggle is **L3**; the cancel fired whenever
he worked it — and killing the siren once the driver is stopping
is normal stop behavior, so the cancel was unusable even when it
didn't misfire. Changing DLS stage/code mid-stop never ended the
stop; the stage logic is innocent and untouched.

Per his standing rule (LSPDFR-faithful core first): **LSPDFR does
not end a stop when the player turns the siren off — so the
siren-off cancel is deleted entirely**, code, enum value, and its
stations.txt reason (`sirenoff`) alike. A stop now ends ONLY via:

- Pullover page **End Stop** (`letgo`)
- target/driver lost (`targetlost`)
- drove-off cleanup, > 80 m pulling over / > 45 m stopped
  (`droveoff`)
- duty dropped (`duty`)

The Code 3 siren is set **once** at `StopBegin` and never
re-asserted; after that, L3 is the player's — he can kill the
siren mid-stop and the stop persists. The restore exception that
existed only for the cancel goes with it: **every end restores
the same single contract — pre-stop stage + siren (+ muted, §9.3)
snapshot.**

### 9.3 Muted Code 3 (his directive)

Port input fact (his finding): **holding D-pad Left removes the
siren SOUND** — the game engages muted sirens while the siren
state stays on, and traffic still yields. Noted as port behavior;
nothing is built on it beyond §9.4's read discipline, and the DLS
stage machinery never touches the muted flag.

His directive for the stop: **"Mute siren + has siren on so cars
moves in front."** So when the pullover engages Code 3,
`StopBegin` now sets the siren **ON and MUTED**
(`SET_VEHICLE_HAS_MUTED_SIRENS` true — the pair the Route B
probes proved engages as siren=1, audio=0): traffic ahead reacts
to the siren-on state and moves aside, the stop runs silent.
**Code 3 sound is therefore OFF by his directive**; the reversal
is one constant (`kStopCode3Muted` in `src/main.cpp`) if he ever
wants the audible wail instead.

The pre-stop muted flag joins the snapshot: the SDK has **no
getter** for it, so it is derived at `StopBegin` from the probes'
proven signature — siren state on + siren audio off = muted.
`StopEnd` restores it with the stage/siren restore. Known limit:
a latent muted flag under a siren that is OFF cannot be observed
and restores as unmuted; the restore is exact in every state that
can actually be seen. Blip initiation is unaffected — it reads
siren STATE edges, and a muted siren still carries the state, so
a muted blip initiates exactly like an audible one.

### 9.4 Mute/unmute = HOLD D-pad Left (his control spec)

He named the control himself: **mute/unmute is holding D-pad
Left** (an interim menu-row reading of his two-word spec was
superseded before it was ever built — one control, no cached
flag, no drift). Implemented in `DlsTick`, in the stage cycle's
own context (driver in the DLS-bound vehicle, menu closed):

- **Tap** (press/release under **450 ms**) = stage cycle, exactly
  as today — except the cycle now fires on the RELEASE: a tap is
  only known to be a tap once it ends.
- **Hold** past 450 ms = toggle the muted-sirens state **ONCE**
  per hold, and the press is consumed — releasing after a hold
  never cycles the stage. Siren on/off and the stage are never
  written by the toggle; only the muted flag.
- The flip keys off the state read at the press's **rising
  edge**, not at the threshold: the game's own hold-left muting
  (§9.3) engages while the button is held, so a threshold-time
  read could already be the game's transient and would invert
  the toggle. The flip is written at the threshold; what is
  heard after release is the flipped persistent state.
- The toggle only fires while the siren state is **on** — the
  one condition under which the muted state is observable at
  all. A hold begun with the siren off is spent with no effect.
- During a stop the toggle is the player's: nothing re-asserts
  the mute after initiation (he can unmute for the wail and
  re-mute at will). The `StopEnd` snapshot restore still closes
  the stop as always — the toggle lives inside the stop; the
  restore is what ends it.

**Feed — strictly single-instance (his emphasis: "Unique
feedline, you cannot see both at the same time").** Confirmed as
built: both lines post ONLY through `NotifyMute()`, which owns
its own feed handle (`g_muteFeedHandle`) and retires the previous
line with `THEFEED_REMOVE_ITEM` before every post — "Siren muted"
and "Siren sound on" can never be in the feed together, and
repeats replace rather than stack (the NotifyDoor/NotifyStage
pattern).

### 9.5 Initiation reliability — sticky targeting + gesture window

His report: the pullover on Code 3 sometimes missed the vehicle
directly in front — "it's not every time the light is on it pulls
over." As built, initiation sampled the cone once, on the
gesture's own tick, through a 3×3 fan of `GET_CLOSEST_VEHICLE`
probes — a dead-ahead car could fall between probes or lose a
per-probe race on exactly that tick, and the gesture landed on
nothing. Fixed in three parts (cone ±45°, range 15 m, and the
original's filters unchanged):

1. **Continuous sticky targeting.** In the initiation context
   (on duty, police vehicle, menu closed, no stop), acquisition
   re-runs every **250 ms** and keeps the current valid target;
   the last valid target is held through brief probe gaps
   (grace **1.5 s**) before it drops.
2. **Denser fan.** Probe points now run down the centerline and
   both diagonals at **5/10/15 m** with **±6 m** laterals, radius
   6 m — the discs overlap, so every spot inside the cone and
   range is inside at least one probe's radius. Every returned
   candidate faces the exact cone test + filters via one shared
   validator (`StopCandidate`, also used by the latch); the
   closest valid one wins.
3. **Initiation window.** A horn tap or siren blip opens a
   **3 s** window; the first valid in-cone target inside it —
   the held sticky target, revalidated on the latch tick —
   starts the stop. Lights/siren being on alone never auto-starts
   anything: the gesture is still required, it just can't be
   lost to a one-tick probe miss anymore.

### 9.6 Diagnostics — stations.txt "Pullover events"

The event ring (DoorLock pattern) now records, alongside the
stop starts/ends:

- `target=<model>` — sticky target acquired (or swapped to)
- `lost target=<model>` — held target dropped after the grace
- `start target=<model> via=horn|blip|window` — how the stop
  latched (gesture-tick latch = the gesture; later latch inside
  the window = `window`)
- `end why=letgo|targetlost|droveoff|duty|other target=<model>`

`via=` + the target lines make a persistent miss diagnosable
from the file: no `target=` line means acquisition never saw the
car; `target=` with no `start` means the gesture/window never
met it.

### 9.7 Retest script (replaces §8 steps 1–3 where they differ)

Files back: **`lspdnx-stations.txt`** (the Pullover events lines)
+ **`lspdnx-selftest.txt`**.

1. **Dead-ahead latch (the miss).** On duty, patrol car, traffic
   ahead. Stop behind a car **dead ahead at ~8 m** and blip once
   (L3 tap): the stop must latch — **every time**. Repeat dead
   ahead at **~14 m**, and again with a **horn tap** instead of
   the blip. Expect each time: muted Code 3 (top stage + siren
   state, **no wail**), traffic ahead moving aside for the
   siren-on state, the white arrow marker, the target pulling
   over and stopping with the driver inside.
2. **L3 mid-stop (the old cancel).** During a stop, press L3 to
   kill the siren: **the stop must HOLD** — car stays stopped,
   marker stays, nothing restores. Press L3 again and the siren
   state returns **still muted** (the Code 3 mute is a flag, not
   part of the L3 toggle) — sound stays off until step 3.
3. **Hold-left mute/unmute.** With the siren state on (mid-stop
   or general driving), **hold D-pad Left ~1 s**: one feed line
   "Siren sound on" and the wail starts; hold again: "Siren
   muted", wail stops. The two lines never appear together.
   A **tap** of D-pad Left still cycles the stage (mid-stop it
   snaps back to 3 under the Code 3 hold, as before) and never
   touches the mute.
4. **End Stop restores everything.** Before a stop, set a
   distinctive pre-stop state (e.g. stage 1, siren on audible).
   Run the stop, then Pullover page → **End Stop**: the car is
   released and your **stage, siren and muted state are all back
   to the pre-stop snapshot** (audible again, if it was audible).
5. **Log check.** stations.txt's Pullover events should read as
   `target=…` / `start … via=horn|blip|window` / `end
   why=letgo …` lines matching what you did — no instant ends,
   and any end that surprises you carries its reason.

## 10. Addendum — the armed cancel, restored (2026-10-18, third build)

New build: `build/lspdnx.nro` — **167,936 B, SHA256
`970625d83242758699a0daa306ffb9f490d6be05920195154d108a97bd8183a4`,
ModuleId `3a48c50bbf7f2ed34802d573ad09dbbaed100d8e`**. Audits PASS;
two consecutive builds byte-identical. Everything from the §9
build (and the input-suppression / phone work stacked on it) is
kept. This addendum supersedes §9.2 (the cancel's deletion),
§9.4's "nothing re-asserts the mute after initiation" (true now
only after the grace window), and §9.7 steps 2–3 where they
describe L3 and stage behavior mid-stop.

### 10.1 His two reports — the deletion overshot, and the pin fought him

On the §9 build he reported: **"Traffic stop wont end when
lights/siren is off (pressing L3)"** and **"Cannot cycle the DLS
stage when in a trafic stop."**

Both were the §9 fix over-rotating on the LSPDFR reading:

1. **The over-deletion.** §9.2 deleted the siren-off cancel
   entirely because LSPDFR doesn't end a stop on siren-off. But
   his consistent spec across every report — the original's
   behavior, and what he reached for on hardware — is that a
   *deliberate* full lights/siren OFF ends the stop; the first
   build's bug was never the cancel's existence, it was the
   cancel being a raw per-tick read that the initiation blip's
   own tail could trip. Deleting it removed a control he uses.
2. **The stage pin.** The first build's "Code 3 hold"
   re-asserted `g_dls.stage = 3` every tick for the whole stop,
   and §9 left it in place (§9.7 even documented the snap-back
   as expected). Mid-stop, his D-pad Left taps cycled the stage
   and the pin snapped it straight back to 3 — the stage was
   never his during a stop. Stage and siren are separate axes in
   his reports (changing stage/code never ended anything), and
   the pin conflated them.

### 10.2 The reconciled semantics (as built)

Initiation is unchanged (horn tap / siren blip, sticky target,
3 s window). What changed is what the stop does with Code 3
after `StopBegin`:

- **At StopBegin:** the snapshot (stage, siren, muted) is taken
  exactly as before; Code 3 engages — stage set to 3 **once**,
  siren on, muted on (`kStopCode3Muted`).
- **Grace window, ~2 s (`kStopGraceMs`):** `PulloverTick`
  re-asserts the Code 3 siren + muted pair **every tick**, and
  the siren-off cancel is **fully disarmed**. The initiation
  blip is two L3 presses (on, then off) with the latch between
  them; the second press lands inside the window and is
  absorbed, so the gesture ends with the siren ON and stable.
  The blip can never cancel the stop it started — the first
  build's bug is closed by construction, not by debounce timing.
  The stop holding the siren on through the window also counts
  as the cancel's "observed on" (read back where the read
  native exists), so the cancel is armed the moment the window
  closes.
- **After the window: nothing is re-asserted.** The stage pin
  is deleted — the stage was set to 3 once, and D-pad Left
  cycling works freely mid-stop and **stays** where he puts it.
  The siren is his via L3. (One honest edge: a hold-left *mute*
  toggle inside the 2 s window is overridden by the grace
  re-assertion until the window closes; after that the toggle
  is fully his, as in §9.4.)
- **Siren-off cancel, restored and armed:** sampled at the
  supervision cadence (500 ms) once the window has passed. It
  fires only when the siren has been observed on under the stop
  AND `IS_VEHICLE_SIREN_ON` reads false on **two consecutive
  samples** (`kStopSirenOffChecks`) — a deliberate L3-off ends
  the stop after ~a beat, with the `sirenoff` reason back in
  the stations.txt pullover log and the "Traffic stop ended"
  feed line. A single-sample flicker never ends anything.
- **Stage ≠ siren:** the cancel reads the siren state only.
  Cycling the DLS stage — including to stage 0 — never ends a
  stop.
- **Restore:** unchanged single contract — **every** end
  (letgo, sirenoff, targetlost, droveoff, duty) restores the
  pre-stop stage + siren + muted snapshot. End Stop row,
  target-lost, drove-off and duty cleanup are untouched.

### 10.3 Retest script

Files back: **`lspdnx-stations.txt`** + **`lspdnx-selftest.txt`**.

1. **Blip-start (the self-cancel must stay dead).** Behind a car
   dead ahead, blip once (L3 on, L3 off — the full gesture): the
   stop latches and **holds**; through the first ~2 s the siren
   stays ON (muted — no wail) even though your second press
   turned it off, because the stop is holding it; the target
   pulls over and parks with the driver inside, marker up.
2. **L3-off ends it (the restored cancel).** Mid-stop — after
   the first couple of seconds — press L3 to turn the siren
   off: after ~a beat the stop ends — feed shows "Traffic stop
   ended", stations.txt logs `end why=sirenoff`, and your
   stage + siren + muted are all restored to the pre-stop
   snapshot. (An L3-off inside the first ~2 s is the blip's own
   tail and is absorbed — that's step 1, not a failure.)
3. **Stage cycling mid-stop (the pin is gone).** During a stop,
   tap D-pad Left through the stages: they change and **stay
   changed** — no snap back to 3 — and the stop persists at
   every stage, including stage 0 (stage is not the siren).
4. **Horn-start.** Start a stop with the horn tap instead: same
   hold, same grace, same armed cancel afterwards.
5. **End Stop row.** Pullover page → End Stop still ends the
   stop with the full snapshot restore (`end why=letgo` in the
   log).

## 11. Addendum — the re-initiation bug (2026-10-18, fourth build)

New build: `build/lspdnx.nro` — **167,936 B, SHA256
`3b104f938c12419e503a95c4c16bf50045540e94fb529823cd64ea83619a6270`,
ModuleId `e56bc5a0b0591065a1bd8ecb80494f3648b80540`**. Audits PASS;
two consecutive builds byte-identical. Everything from the §9/§10
builds (and the headlight-independence build stacked on them) is
kept. This addendum supersedes §10.2's restore bullet — "every end
restores the pre-stop stage + siren + muted snapshot" — for the
siren half, on sirenoff ends only.

### 11.1 His report — the stop resurrects itself

**"When ending a traffic stop with L3, sometimes it re-lights my
siren and resumes the traffic stop."** The "sometimes" is exact:
it happens precisely when the pre-stop snapshot had the siren on.
Mechanism, verified in code before changing anything:

1. **The restore undid his off.** §10's single restore contract
   ran in `StopEnd` for *every* end reason — stage, muted, and
   `SET_VEHICLE_SIREN(officerVeh, savedSiren)`. An L3 end
   (`sirenoff`) therefore finished with the plugin switching the
   siren straight back on whenever the snapshot had it on. His
   deliberate off — the very act that ended the stop — was
   overridden by the cleanup. With a siren-off snapshot there
   was nothing to re-light, which is why the bug only bit
   sometimes.
2. **The plugin's own edge then re-initiated.** The idle blip
   detector's baseline (`prevSiren`) is maintained only while
   no stop is active, and neither `StopEnd` nor `StopBegin`
   re-primed it: the first idle ticks after an end judged the
   siren against a stale pre-stop value, so the plugin-authored
   off→on from the restore could read as a fresh siren *blip*.
   A blip opens the 3 s gesture window; sticky targeting
   re-acquires the just-released car — still sitting stopped in
   the cone — within ~250 ms; the window latches, and a
   brand-new stop starts on the car he had just let go.

### 11.2 The fixes

1. **A sirenoff end does not restore the siren.** In `StopEnd`
   the siren restore is skipped when the end reason is
   `kStopSirenOff`: stage + muted restore exactly as usual,
   but the siren stays precisely as the player left it — off.
   His L3-off is the final word on the siren. This restores the
   exception the original slice-1 design had, which the §9/§10
   overwrites dropped. All other ends (letgo, targetlost,
   droveoff, duty) keep the full snapshot restore, siren
   included.
2. **Plugin-authored edges never initiate.** `StopEnd` reads
   back the siren state it is leaving behind (snapshot
   bookkeeping if the read native or the car is unavailable)
   and (a) re-primes the blip baseline `prevSiren` to exactly
   that state, and (b) sets an initiation lockout
   (`kStopLockoutMs` = 2500 ms): while it runs, the idle
   branch keeps tracking the baseline and re-acquiring
   targets, but no gesture — horn or blip — opens a window
   and nothing latches. `StopBegin` likewise re-primes the
   baseline to the Code 3 state it just engaged. Every
   plugin-authored transition — the letgo restore legitimately
   re-lighting the siren in front of a departing target, the
   Code 3 engagement — is thereby invisible to the edge
   detector, and any readback settling across the end
   boundary dies inside the lockout. A fresh deliberate blip
   after the lockout works normally.

§10 semantics are otherwise untouched: the grace window still
absorbs the initiation blip's own tail, the armed + debounced
cancel still ends a stop on a deliberate L3-off after the
window (now without resurrecting the siren afterwards), and
stage cycling mid-stop is still free.

### 11.3 Retest script

Files back: **`lspdnx-stations.txt`** + **`lspdnx-selftest.txt`**.
The log tells the story directly: an `end why=sirenoff` (or
`end why=letgo`) must no longer be followed by a `start` on the
same car unless you made a fresh gesture yourself.

1. **L3 end, siren-on snapshot (the bug).** Drive with the
   siren ON, start a stop (horn), let the driver park, then
   end the stop with L3 off: the stop ends
   (`end why=sirenoff`), the siren **stays OFF** — no
   re-light — and sitting behind the same car for as long as
   you like starts nothing.
2. **End Stop, siren-on snapshot (the other half).** Same
   setup, but end via the Pullover page's End Stop row: the
   siren may re-light (the letgo restore is deliberately
   untouched) — but **no new stop initiates** behind the
   released car. A deliberate blip ~3 s later starts a stop
   normally.
3. **§10 behaviour unchanged.** Blip-start still holds
   through the grace window; L3-off after the window still
   ends the stop; mid-stop stage cycling still sticks;
   horn-start, drove-off, target-lost and duty ends as
   before.

## 12. Addendum — the Custom Pullover layer (2026-10-18, fifth build)

> **Superseded in part (Mimic):** this section's original Mimic
> description (the beside-point seek, the officer-speed floor,
> Mimic Side read per tick) is **superseded by §13.7** (the
> 2026-10-19 retune: crawl-and-mirror formation keeping, 2.5 m/s
> cap, no floor). Read §12's Mimic text as history; §13.7 is the
> shipped behaviour. The rest of §12 stands.

New build: `build/lspdnx.nro` — **196,608 B, SHA256
`d6ecba1e0ba9f24581b3f54717a75941e2a20d06151f75746dcea64c9ce68d9f`,
ModuleId `2dd74d31f2cecfbddefb4946af6407aee7861a8b`**. Audits PASS
(fingerprint 5/5, signature PASS, post-checks PASS); two consecutive
builds byte-identical. Everything from the §§9–11 builds (and the
menu-chrome / headlight / DLS work stacked on them) is kept. The
§§9–11 core semantics are **untouched**: this layer is an addition
on the same stop, per the sequencing rule — a fresh stop always
starts in pure core behavior, and every layer feature below is a
per-stop opt-in or a persisted setting on top of it.

### 12.1 What the layer is, against the §6 deferred table

The layer's recipes are the **original LSPDNX's own
in-source Custom Pullover implementation** — the original's
`LSPDNX_CP_FOLLOW_TOGGLE`, `LSPDNX_CP_MIMIC_TOGGLE`,
`LSPDNX_CP_TICK` and `LSPDNX_CP_SET_LOCATION` — reconciled with
the commissioning briefs where they speak (the original's numbers
win where they exist):

| §6 row | Status in this build |
|---|---|
| Computed stop point / guided pull-over location | **Landed** — as follow-me's computed park endpoint (behind the officer) and the Mark Position destination. The original's own `SHOULDER_FIND` free-search is not ported; the delegation still picks the final placement in every case. |
| Follow-me | **Landed** (§12.3/§12.4). |
| Hold-horn reposition | **Landed** (§12.5), on the original's `SET_LOCATION` recipe. |
| Pullover behaviour configuration | **Landed** (§12.7) — four knobs, persisted. |
| Megaphone | **Still deferred.** It is hold-horn during *slow compliance* (the pulling-over phase) driving officer speech — a different phase and purpose from hold-horn reposition (Stopped phase). The boundary is explicit in the code: the horn hold is only even read in the Stopped phase, and only with no driving mode active. Still blocked on verifying the speech natives/lines for this build (PULLOVER-MINING flags them unverified). |
| Scenario roll at DriverStopped | Still deferred — later slice. |
| Walk-up + interact prompt, ID/persona reveal; driver-out loop / STP request set | Still deferred — Phase 4 (Interaction) / Custody slices; untouched here. |
| Ambient offence detection, speed check; `checkForYieldDisable` | Still deferred — Traffic subsystem; no verified native equivalent for the yield item on this port yet. |
| Per-ped `CAN_BE_PULLED_OVER` opt-out, pullover API natives + journal events, persona `TimesStopped` | Still deferred — wider Phase 3; the stop object gained the CP fields without changing its shape contract. |

### 12.2 Task verification evidence

Standing rule: every native verified in dev_ng AND against a
shipped call site before use. The CP tasks' call-site evidence is
the original's own `LSPDNX_CP_TICK` (same game, same tasks) plus
MG's chauffeur (`util/util_chauffeur.sch`) for the drive-to-coord
supervision family.

| Native | Hash | dev_ng signature | Call-site evidence |
|---|---|---|---|
| `TASK_VEHICLE_FOLLOW` | `0xbb97101b3b2dbef5` | commands_task.sch:2092 — `(PED_INDEX, VEHICLE_INDEX, ENTITY_INDEX FollowEntityIndex, FLOAT CruiseSpeed, DRIVINGMODE mode, INT FollowDistance = 20)` | the original `CP_TICK`: `(stop_ped, stop_vehicle, pveh, 18.0, DRIVINGMODE_AVOIDCARS, 12)` |
| `TASK_VEHICLE_DRIVE_TO_COORD` | `0x3b8f94419979a0b1` | commands_task.sch:1870 — `(PED_INDEX, VEHICLE_INDEX, VECTOR, FLOAT Speed, DRIVINGSTYLE Style, MODEL_NAMES CarModel, DRIVINGMODE Mode, FLOAT TargetRadius, FLOAT StraightLineDist)` | the original `CP_TICK` mimic + on-foot follow calls (argument shape identical); MG chauffeur drives the same task |
| `SET_ENTITY_HEADING` | `0xbbf86885619695ce` | commands_entity.sch; SDK `ENTITY::` wrapper | the original `CP_TICK` mimic: `SET_ENTITY_HEADING(stop_vehicle, head)` per tick |
| `GET_GROUND_Z_FOR_3D_COORD` | `0x9cd4cbf2bbe10f00` | commands_misc.sch; SDK `MISC::` wrapper `(Vector3, float*, bool, bool) -> bool` | placement cursor projection (§12.6) |
| `ADD_BLIP_FOR_COORD` | `0xc5b823372b67998a` | commands_hud.sch | the plugin's own station-blip keeper (same native, proven) |
| `DRAW_MARKER` type 23 | — | commands_graphics.sch MARKER_TYPE enum: `MARKER_RING_FLAT = 23` | the stop's own arrow marker (type 3, same enum) is hardware-proven |
| `GET_MODEL_DIMENSIONS` | `0xb38ef75835faf667` | SDK `MISC::` wrapper | the fleet test's `FleetModelRadius` (hardware-proven); reused for the follow-endpoint gap |
| `GET_SCRIPT_TASK_STATUS` | `0x174ced88b97c78d9` | commands_task.sch:1781 — returns `SCRIPTTASKSTATUS` (`WAITING_TO_START_TASK = 0`, `PERFORMING_TASK`) | MG chauffeur's `CHAUFFEUR_DRIVER_HAS_TASK` polls it — **but** dev_ng's `SCRIPT_TASK_NAME` enum contains **no enumerator for the follow task** (it has `SCRIPT_TASK_VEHICLE_PARK`, `SCRIPT_TASK_VEHICLE_DRIVE_TO_COORD`, `SCRIPT_TASK_VEHICLE_FOLLOW_WAYPOINT_RECORDING`, … — no plain FOLLOW), so follow loss cannot be polled by name. Recovery is the cadence re-issue (§12.4) instead. |

DRIVINGMODE values (dev_ng commands_vehicle.sch:250–271):
`DRIVINGMODE_STOPFORCARS = 786603`, `DRIVINGMODE_AVOIDCARS =
786469`, `DRIVINGMODE_AVOIDCARS_RECKLESS = 786468`.
`DRIVINGSTYLE_NORMAL = 0` (commands_vehicle.sch:316). DRIVING_FLAGS
(commands_vehicle.sch:214–219): `DF_StopForCars = 1`,
`DF_StopForPeds = 2`, `DF_SwerveAroundAllCars = 4`,
`DF_SteerAroundObjects = 32`.

### 12.3 The three destination modes

The Pullover page carries **Follow** (row 2), **Mimic** (row 3)
and **Mark Position** (row 4) beside Target / Status, the four
Behaviour rows (5–8) and End Stop (row 9 — it moved from row 2;
the page now has 10 rows). Follow and Mimic are On/Off rows
(A or Left/Right toggles); Mark Position is an action row that
opens placement (§12.6). The three modes are **mutually
exclusive** — the original's toggle discipline, extended:
toggling Follow or Mimic on clears the marker (log
`cp=marker clear`); confirming a marker supersedes Follow/Mimic.

| Mode | Trigger | What the driver does | Off path |
|---|---|---|---|
| **Follow** | Row toggle, Pulling-over or Stopped | Follows the officer's vehicle (`TASK_VEHICLE_FOLLOW`, Behaviour style + distance). Officer on foot → drives to 6 m behind him (the original's branch). Officer stops → parks **behind the officer** (computed endpoint), hold resumes. Officer pulls away again → back to follow (guidance loop). | Toggle off while Stopped → the original's settle where he sits (clear tasks, `TEMPACT_WAIT`, forward speed 0), then the stopped hold owns him. Toggle off while travelling → parks via the plain core delegation. |
| **Mimic** | Row toggle (drives from Stopped — the original's phase gate) | Per tick, drives to the point beside the officer — offset (±4.0, −2.0) from the officer (his vehicle when he's in one) — at the officer's speed floored at 4.0 (8.0 on foot), via `TASK_VEHICLE_DRIVE_TO_COORD` (flags 4\|32, radius 2.0, straight-line 4.0), then matches the officer's heading. Net: he continuously mirrors beside you; creep into the pose you want and he copies it. | Toggle off in Stopped → the same settle as Follow. Toggled during Pulling-over, the mode is armed and takes effect when the car reaches Stopped; if Follow was *driving* in that phase, the core delegation is restored first so the stop completes. |
| **Marker** | Mark Position row → placement (§12.6) → A confirm | Parks at the placed marker via the core delegation (hint = marker, heading = the suspect's heading at confirm). | Cleared by toggling Follow/Mimic on, by re-marking (replaced), and by stop end. While a marker stands, hold-horn re-parks **at the marker** (§12.5). |

Feed lines are the original-style one-liners via the shared
`Notify()`: "Suspect following you" / "Follow off" / "Suspect
mimicking your position" / "Mimic off" / "Position marked" /
"Relocating the stop". stations.txt's Pullover events gain:
`cp=follow`, `cp=mimic`, `cp=off why=toggle`, `cp=follow parked`,
`cp=reposition via=horn dest=newspot|behindme|marker`,
`cp=marker set` (confirm only — placement itself is silent),
`cp=marker clear`.

### 12.4 State machine

Two small additions to the stop object; the core phases (0 idle /
1 pulling over / 2 stopped) and every §9–§11 rule are unchanged.

- **`parkKind` + `parkAt`** — the parking delegation now carries a
  hint kind: `0` core (the target-relative hint, exactly as
  before), `1` behind-officer, `2` marker. All entries into the
  parking phase funnel through `StopEnterParking(kind)` — clear
  the driver's tasks, reset the supervision bookkeeping, issue a
  fresh delegation for the kind (`StopTaskParkAt`, the original
  `StopTaskPark` parameterized; the supervision re-task also
  re-issues per kind via `StopReissuePark`, so a re-task keeps
  its destination family). The arrival guard (never before 2 s)
  and the 25 s timeout now run from **`parkAt`** (the parking
  phase's entry) instead of `startedAt` — `StopBegin` sets
  `parkAt = startedAt`, so the core path is bit-for-bit the old
  discipline, while a mid-stop re-entry restarts its own arrival
  discipline **without** touching `startedAt`, the Code 3
  snapshot, or the siren-cancel grace (a reposition is a phase
  transition inside the same stop: no new snapshot, no Code 3
  re-engage — the §10 grace keys off `startedAt` and is never
  re-armed).
- **`followState`** (Follow mode only) — `0` driving, `1`
  endpoint parking, `2` parked at the endpoint. While
  `followState == 0`, phase-1 parking supervision is suspended
  and the phase-2 hold glue is skipped (the original's gate: its
  stopped glue ran only when neither CP mode was on); the rest
  of the stop's machinery (marker, hazards, persona, Code 3,
  siren-cancel incl. grace + lockout, abandonment failsafes)
  runs untouched. Officer-still sampling rides the CP 500 ms
  cadence: speed < 0.5 on **two consecutive samples** (the core's
  arrival-discipline family) with the officer in a vehicle →
  `StopEnterParking(behind)` and `followState = 1`; ordinary
  phase-1 supervision then lands the park, and arrival (or the
  hard-stop fallback) sets `followState = 2`. Officer speed
  ≥ 1.0 at a cadence sample while in state 1 or 2 → back to
  `followState = 0` (the guidance loop). The endpoint gap fits
  both cars: half the officer's length + half the target's
  length + 2 m, lengths from `GET_MODEL_DIMENSIONS` (4.6 m
  fallbacks); park heading = the officer's heading.
- **Follow loss recovery** — the follow task is re-issued every
  CP cadence (500 ms) while driving, and once immediately at
  every transition. The original re-issued per frame; the
  cadence version rides the stop's existing supervision as
  briefed, and a lost task is back within half a second. (Polling
  `GET_SCRIPT_TASK_STATUS` is impossible for this task — §12.2.)
- **Mimic** runs per tick in the stopped phase only (the
  original's per-frame re-issue, because its destination moves
  with the officer).

Failure/edge discipline mirrors the core's: target/driver loss,
duty drop and End Stop tear everything down through `StopEnd`,
which now also removes the marker blip, aborts placement, and
zeroes every CP field; `StopBegin` zeroes them too, so a fresh
stop can never inherit a mode. Follow requires follow machinery:
if neither follow native is registered the row reads
"Unavailable" and refuses; Mimic likewise on its drive task.

**One reconciliation to flag:** the main brief said that if the
officer steps out while following, the target should park where
it is and Follow should switch off. The second addendum directed
reconciliation with the original, whose numbers/behavior win
where they exist — and the original *has* a concrete on-foot
behavior (drive to 6 m behind the officer). The original's
branch is what shipped; the step-out-park rule does not apply.
(Stepping out and walking away still ends the stop through the
core's own 45 m stopped / 80 m moving failsafes, as always.)

### 12.5 Hold-horn reposition

The original's recipe, twice over: its stage 3/4 horn hold
(800 ms threshold — `g_lspdnx_stop_horn_at` against
`GET_GAME_TIMER()`) fired `LSPDNX_SHOULDER_FIND` + stage 2, and
its `LSPDNX_CP_SET_LOCATION` ("Relocating stop…") re-ran the
pull-over from the car's current position. As built:

- **Context:** Stopped phase, officer seated in the officer
  vehicle, menu closed, not placing, and no driving mode owning
  the car's position (with Follow driving or Mimic active the
  horn hold is a no-op — those modes are menu-toggled). During
  Pulling-over a horn hold does nothing, as before.
- **Gesture:** horn held across **800 ms** fires the order
  **once** (a latch, reset on release; holding longer never
  repeats). A horn tap during a stop still does nothing —
  initiation taps are idle-context only.
- **Effect:** `StopEnterParking` with the destination the
  Behaviour Reposition knob picks — **New Spot** (default): the
  core delegation re-issued from where the car sits, the
  `SET_LOCATION` recipe — the driver pulls forward and finds a
  new position; **Behind Me**: the follow endpoint behind the
  officer's current position. **A standing marker outranks the
  knob**: with a marker set, the driver re-parks at the marker.
  On arrival the normal Stopped hold resumes. One feed line
  ("Relocating the stop" — the horn recipe's own line) and the
  `cp=reposition` log event.
- Follow-Me's Stopped-toggle reposition and hold-horn land on
  the same `StopEnterParking` machinery with different hint
  geometry — one path, three triggers (endpoint, horn, marker
  confirm).

### 12.6 Marker placement mode (his flow)

Selecting **Mark Position** closes the menu and opens placement
— the stop's state does not change until confirm:

1. **Seed:** a red ground ring (`MARKER_RING_FLAT`, 255/30/30)
   appears **in front of the suspect vehicle** — 6 m ahead along
   its heading, ground-projected. Re-marking an existing marker
   seeds the cursor at that marker instead.
2. **Move:** the **left stick slides** the cursor over the
   ground plane, camera-relative (stick away = away from the
   camera; dev_ng's pad header documents the axis signs in the
   enum itself: −1 left/up .. +1 right/down), ground-projected
   every frame via `GET_GROUND_Z_FOR_3D_COORD`, clamped to
   **40 m around the suspect** — he has to be able to drive
   there, and the stopped failsafe drops the stop at 45 m, so
   the cursor stays inside the radius the stop can survive.
   Slide speed 14 m/s at full deflection, 0.12 dead zone.
   **A = confirm** (menu stays closed; the driver moves there);
   **B = cancel back into the menu** on the Pullover page — the
   cursor is discarded and a previously confirmed marker stands.
   Confirm/cancel arm only after the opening press has been seen
   released, so the menu's own A can never instantly confirm.
3. **Capture:** while placing, the driving-relevant inputs the
   stick/A/B would otherwise trigger are disabled in groups 0+2
   (placement capture, in the menu capture's family; reads via
   the disabled-aware path). Ids, all cross-checked against this
   build's hardware-proven constants and dev_ng's own enum order:
   the stick axes 30/31 (`INPUT_MOVE_LR/UD`) + 32–35
   (`MOVE_*_ONLY`), the in-vehicle stick axes **59/60**
   (`INPUT_VEH_MOVE_LR/UD` — dev_ng's enum places them at
   ordinals 59/60 in *this game's* table, confirmed by every other
   id in the enum landing one past its counted index, horn 86 /
   accept 201 / handbrake 76 / headlight 74 included; the "7/8"
   figures from PC community listings do **not** match this
   header), A/B themselves (201/202), and their gameplay aliases
   A = sprint 21 / handbrake 76, B = cinematic camera 80. The
   right stick/camera stays free.
4. **Confirm:** the marker locks (red ring keeps rendering while
   it stands, plus a red minimap blip, `BLIP_COLOUR_RED = 1`),
   feed "Position marked", log `cp=marker set`, and the driver
   is sent: released from the hold/mode, `StopEnterParking`
   with hint = marker. If he was still pulling over, the same
   call swaps his delegation's destination to the marker.
   **Park heading = the suspect's heading at confirm time** —
   he pulls forward into the spot. (The fourth addendum's
   officer-heading capture is superseded by the fifth addendum's
   own choice; a placement-heading control — e.g. heading from
   the cursor's last travel direction — is a possible later
   refinement, not built: an unmoved cursor has no direction,
   so the suspect's heading is the deterministic default.)
5. **Abort paths:** placement is a cursor, not stop state — if
   the stop ends mid-placement (target lost, L3 siren-off
   cancel, duty drop), placement aborts cleanly: cursor gone,
   nothing confirms, the standing marker (if any) is torn down
   with the stop. If the menu reopens (LB+Up) mid-placement,
   placement aborts silently the same way. Pre-arming a marker
   before a stop exists is **not** in this pass (the Pullover
   page is stop-scoped) — possible later refinement, noted, not
   built.

### 12.7 Behaviour configuration

Four rows on the Pullover page, editable live during a stop
(Left/Right), persisted in the CpStore journal — tag
`0x4C585034` ("LXP4"), files `settings/lspdnx-cp-a.bin` /
`lspdnx-cp-b.bin`, words: `w[0]` follow distance index, `w[1]`
follow style, `w[2]` mimic side, `w[3]` reposition. Defaults are
the original's values; the boot self-test file gains one
diagnostic line (`PHASE3 cpstore dist=… style=… mimic=…
repos=… saved=yes/no` — diagnostic only, the counted checks are
unchanged). Changes apply to the active stop on the next task
(re)issue where that's safe, otherwise from the next engagement.

| Knob | Values (default **bold**) | Mechanism it wires to |
|---|---|---|
| Follow Distance | 8 / **12** / 18 m | `TASK_VEHICLE_FOLLOW`'s `FollowDistance` argument, read at every (re)issue — a mid-follow edit lands within one cadence. 12 is the original's call. |
| Follow Style | Cautious / **Normal** / Assertive | The follow call's cruise speed + DRIVINGMODE: Cautious = 12.0 (the original's own pull-over drive speed) + `DRIVINGMODE_STOPFORCARS` 786603 (stops for cars/peds, obeys lights); Normal = 18.0 + `DRIVINGMODE_AVOIDCARS` 786469 (the original's call); Assertive = 30.0 (the original's flee speed) + `DRIVINGMODE_AVOIDCARS_RECKLESS` 786468 (the AVOIDCARS set without `DF_StopForCars`). No flag value is invented — all three modes are dev_ng's named constants. |
| Mimic Side | **Right** / Left | The sign of the mimic offset's X (±4.0) in `TASK_VEHICLE_DRIVE_TO_COORD`'s destination, read per tick — a mid-mimic edit flips sides on the next tick. |
| Reposition (hold-horn) | **New Spot** / Behind Me | The hint kind the next hold-horn fire enters parking with (`kParkCore` vs `kParkBehind`). Governs only the no-marker case — a standing marker outranks it (§12.5). |

### 12.8 Teardown summary

| Event | CP outcome |
|---|---|
| End Stop / siren-off / target lost / drove-off / duty | `StopEnd` funnel: marker blip removed, placement aborted, cpMode / followState / parkKind / horn state zeroed. Core restore (§§10–11) untouched. |
| Follow/Mimic toggled off (Stopped) | Original settle; stopped hold owns the car. |
| Follow toggled off (travelling) | Core delegation parks him where he is. |
| Follow/Mimic toggled on | The other mode (and any marker) is cleared first — one destination mode at a time. |
| Marker confirmed | Supersedes Follow/Mimic; driver sent to the marker. |
| Placement cancelled (B) | Cursor discarded; menu reopens on the Pullover page; a confirmed marker stands. |

### 12.9 Hardware test script

Files back: **`lspdnx-stations.txt`** (Pullover events — watch for
the `cp=` lines) + **`lspdnx-selftest.txt`** (boot line should now
include `PHASE3 cpstore dist=12 style=Normal mimic=Right
repos=NewSpot saved=no` on first run; `saved=yes` after any knob
edit + restart). Install as usual: stock v1.1, this NRO in
`switch/gtav-scripthook/plugins/`.

1. **Follow from Pulling-over.** Start a stop (horn/blip). While
   he's still pulling over: **LB + D-pad Up** → Pullover page →
   **Follow → On** (feed "Suspect following you"; Status reads
   "Following you"). Close the menu and **drive a block** — he
   trails you at ~12 m, normal traffic driving. **Stop and stay
   stopped ~2 s**: he transitions and **parks behind your car**,
   facing your way (Status → "Stopped - behind you"; log
   `cp=follow` then `cp=follow parked`). Walk-up state is the
   normal stopped hold from here.
2. **Guidance loop + reposition from Stopped.** With him parked
   behind you (Follow still On), **pull away**: he comes back
   into follow on his own. Creep forward a few metres and stop
   again: he re-parks behind you. That's the Custom Pullover
   reposition flow — no separate feature.
3. **Follow off, both ways.** (a) While he's following (moving),
   Pullover page → **Follow → Off**: he parks where he is via the
   normal delegation ("Follow off", log `cp=off why=toggle`).
   (b) In a fresh stop, toggle Follow on and straight off while
   stopped: he settles where he sits and the hold owns him.
4. **Mimic.** Fresh stop, driver Stopped. Pullover page →
   **Mimic → On**: he pulls up **beside you on the right** and
   mirrors — creep your car forward/turn, he copies the pose,
   heading included. Set **Mimic Side → Left** (Left/Right on the
   row): he crosses to your left. **Mimic → Off**: he settles.
   Mutual exclusion check: with Mimic on, toggle **Follow → On**
   — mimic drops (log order `cp=mimic` … `cp=follow`).
5. **Hold-horn reposition.** Fresh stop, driver Stopped, you
   seated in your car, menu closed. **Hold the horn ~1 s**: one
   feed line "Relocating the stop" (log `cp=reposition
   via=horn dest=newspot`), he pulls forward and finds a new
   position, hold resumes. Holding longer must NOT repeat it;
   a horn **tap** must do nothing. Then set **Reposition →
   Behind Me**, drive 20 m up the road, stop, hold the horn
   again: he comes and parks **behind you** (log
   `dest=behindme`).
6. **Mark Position (the full flow).** Fresh stop somewhere bad
   (middle of the road). Pullover page → **Mark Position**: the
   menu **closes** and a **red ring** sits in front of the
   suspect. **Left stick** slides it — slide it onto a shoulder
   (your car must not move while placing). **A**: menu stays
   closed, feed "Position marked" (log `cp=marker set`), he
   drives there and parks on the ring, facing the way he was
   facing when you confirmed. **B path:** reopen placement
   (Mark Position again — cursor starts at the standing
   marker), slide somewhere else, press **B**: the menu comes
   back on the Pullover page and he **stays at the first
   marker**. While the marker stands, **hold the horn**: he
   re-parks **at the marker** (`dest=marker`), whatever the
   Reposition knob says.
7. **Behaviour persistence.** Change any knob (e.g. Follow
   Distance → 18), end the stop, restart the game: the row
   still shows 18 and the self-test line reads `saved=yes`.
   Follow at 18 m visibly trails farther back.
8. **Core regression pass.** §§9–11 behavior unchanged: blip-start
   holds through the grace window; L3-off after the window ends
   the stop and the siren stays off; mid-stop stage cycling
   sticks; an L3/let-go end is never followed by a phantom
   re-start. With **no mode touched**, a stop behaves exactly as
   the fourth build's.

---

## 13. Addendum — fix round on the Custom Pullover build (2026-10-18)

Five hardware findings on the §12 build (`d6ecba1e`), fixed in one
cumulative build. §§9–12 semantics are unchanged except where a
section below says so.

### 13.1 Mimic feel rework — "Mimic should let the driver move, slowly"

As built, Mimic re-issued `TASK_VEHICLE_DRIVE_TO_COORD` every tick
and snapped `SET_ENTITY_HEADING` to the anchor's heading every
tick. A drive task re-issued at 60 Hz never gets to execute its own
steering, and the heading snap pinned the car's nose regardless —
the driver was a statue re-aimed every frame, and the original's
4.0 m/s speed floor made whatever motion did leak through a charge,
not a mirror.

Rework, in `StopCpTick`'s mimic block:

- **Cadence re-issue.** The drive task is re-issued on the CP
  supervision cadence (500 ms), sharing `s.cpAt` with Follow (the
  modes are mutually exclusive, and the Follow supervision block
  returns before its own cadence check for any non-follow mode).
  `StopCpSetFollow` / `StopCpSetMimic` reset `s.cpAt = 0` on
  toggle-on, so the first issue after a toggle is immediate.
  Between issues the task owns the car and drives.
- **Creep speed.** `kMimicCreepSpeed = 2.5` m/s (~9 km/h — a
  parking-lot creep). The issued speed is the anchor's own speed
  when it lies between 0.3 and the cap; the cap itself when the
  anchor is (nearly) still — so the suspect still rolls in to the
  beside spot instead of freezing where he sits — and the cap when
  the anchor moves faster. On foot the anchor is the officer ped
  and its speed is read the same way; the old flat 8.0 on-foot
  value is gone.
- **No heading snap while driving.** The per-tick
  `SET_ENTITY_HEADING` is deleted. What remains is a settle: at a
  cadence issue, if the car is within `kMimicArriveDist = 2.0` m
  of the beside point AND its speed is < 0.5 m/s, one
  `SET_ENTITY_HEADING` aligns it with the anchor and the drive
  task is NOT re-issued that cycle. Arrival is judged against the
  freshly computed beside point each cycle, so if the officer
  moves, the point moves and driving resumes.
- **Kept verbatim:** the (±4.0, −2.0) beside offset and the Mimic
  Side knob, the phase gate (Mimic drives only in Stopped; armed
  during Pulling-over it takes effect at Stopped), mutual
  exclusion with Follow/Marker, and settle-on-off (`StopCpSettle`).

### 13.2 Blip invariant — "Blip has to be erased with the stop"

Audit of every blip the stop owns. There are exactly two:

| Blip | Created | Handle |
|---|---|---|
| Target blip (white, colour 4, scale 0.45) | `ADD_BLIP_FOR_ENTITY` in `StopBegin` | `s.blip` |
| Marker blip (red, colour 1) | `ADD_BLIP_FOR_COORD` in `StopPlaceConfirm` | `s.markBlip` |

No other `ADD_BLIP_*` exists in the stop system (station blips are
a separate persistent keeper, not stop-owned). `REMOVE_BLIP`
(0xffd8eb5462b07b59) matches the SDK wrapper and is `registered`
in the native index — the `g_sn.blipRemove` probe is true on
hardware. And `StopEnd` DID call it on both handles, on every end
path: all ends funnel through `StopEnd` (End Stop row, siren-off
cancel, target lost, drove-off ×2, duty drop), and `s.phase = 0`
is assigned nowhere else.

So the leak mechanism is narrow and specific: **the removes were
taken on faith — their effect verified nowhere — and the handles
zeroed regardless.** One silently no-op'ing remove is invisible
for the target blip in most flows (the game auto-removes an entity
blip when its entity despawns), but a COORD blip has no such
cleanup: a failed remove of the standing marker's blip leaves a
red blip on the map forever. That asymmetry is the hardware
picture.

Fix: one helper, `StopRemoveBlip(Blip&)` — remove (probe-gated as
before), zero the field, then **verify** with `DOES_BLIP_EXIST`
(0x12dd4a0b247d9b4d — the station keeper's own hash, registered)
and re-issue the remove, bounded at 3 attempts, while the blip
still exists. Without the verify probe the remove stands exactly
as before. The helper is used in `StopEnd` for BOTH handles and
in `StopCpClearMarker` (mode switches, re-mark).

Per-path audit, with the helper in place:

| End / transition | Target blip | Marker blip |
|---|---|---|
| End Stop row (`kStopLetGo`) | `StopEnd` → removed + verified | same |
| Siren-off cancel (`kStopSirenOff`) | same funnel | same |
| Target/driver lost (`kStopLost`) | same funnel | same |
| Drove-off, phase 1 or 2 (`kStopAbandoned`) | same funnel | same |
| Duty dropped (`kStopDuty`) | same funnel | same |
| Stop ends mid-placement | placement creates no blip; `StopEnd` aborts `g_place` | standing marker's blip removed as above |
| Follow/Mimic toggled on over a marker | — | `StopCpClearMarker` → removed + verified |
| Re-mark (confirm over a standing marker) | — | old blip cleared via the helper before the new one is created |

**Invariant: when `StopEnd` returns, no stop-owned blip exists** —
both fields are zero AND the removals are verified, not assumed.

**Addendum (2026-10-18 evening):** the census was re-run in full
for tonight's surviving-blip report — see §23. The invariant
stands in code; `StopBegin` now sweeps a stored handle through
the remover before overwriting it, and a blip the game still
reports after the retries is now logged (`blip stuck after
remove`) instead of silently dropped.

### 13.3 DLS3 initiation gate — "Car should pullover only on dls3"

Rule (StarkillerVv, 2026-10-18 14:05): a traffic stop may only
START while the officer's DLS stage is **3**.

Implementation: `g_dls.stage == 3` joins the idle-branch context
`ctx` in `PulloverTick`, alongside the existing initiation
conditions (on duty, driving, bound DLS instance on the current
car, config resolved, menu closed, LB free, fleet test inactive,
natives probed). That is the ONLY place the gate is sampled:

- Below stage 3, `ctx` is false → the branch clears the gesture
  window and returns. No window, no latch, **no feed line**: a
  horn honk below stage 3 is an ordinary driving input, and
  silence matches the existing no-target discipline.
- The siren-edge tracking (`prevSiren`) runs BEFORE the `ctx`
  check, so a blip made below stage 3 is consumed as an edge and
  does NOT carry over — cycling up to 3 afterwards does not
  retroactively start anything. He gestures at stage 3 or not at
  all.
- Downstream unchanged: `StopBegin`'s `if (s.code3) g_dls.stage =
  3;` stays — under the gate it is a no-op write (the stage is
  already 3), kept because it is harmless and self-healing if the
  states ever desync. The snapshot/restore, the §10 grace window,
  the §11 lockout, and the fleet-test refusal all stand.

**Mid-stop invariant** (his companion confirmation, 14:06: "once
pulled over, cycling the dls wont stop the trafic stop") — audited
across every `g_dls.stage` reference in the file: the running
stop's supervision NEVER reads the stage. The only stop-side
touches are at the boundaries — `StopBegin` reads it into
`savedStage` and sets 3 (now a no-op), `StopEnd` restores
`savedStage`. The remaining references are DLS/fleet-test
internals outside the stop. The one stage-adjacent end, the
armed siren-off cancel, reads `IS_VEHICLE_SIREN_ON` — siren
STATE, never the stage (§10's stage ≠ siren rule). Cycling
3→2→1→0→3 mid-stop changes the lights and nothing else: the
stop, the marker, and the driver hold throughout.

### 13.4 Mark Position audit + prettier marker

Re-derived step by step. Broken vs sound, per step — no silent
fixes:

1. **Placement control ids — SOUND.** Re-derived from dev_ng
   `commands_pad.sch` by counting the `CONTROL_ACTION` enum
   ordinals: INPUT_MOVE_LR=30, INPUT_MOVE_UD=31,
   INPUT_VEH_MOVE_LR=**59**, INPUT_VEH_MOVE_UD=**60**,
   INPUT_FRONTEND_ACCEPT=201, INPUT_FRONTEND_CANCEL=202,
   INPUT_SPRINT=21, INPUT_VEH_HANDBRAKE=76, INPUT_VEH_CIN_CAM=80.
   The capture set's 59/60 — previously taken from the enum's
   order — are confirmed as the vehicle stick axes.
2. **Slide reads — BROKEN, fixed.** `StopPlaceTick` read the
   stick ONLY on ids 30/31 (groups 0+2, larger magnitude wins).
   It never read 59/60. In a vehicle the same physical stick
   drives the VEH_MOVE pair; if the MOVE pair does not report
   while seated, the slide is dead in exactly the normal case —
   the officer placing the marker from his car. Fix: the slide
   now reads through `StopPlaceAxis(a, b)`, which merges both
   ids in both groups by largest magnitude: `lr =
   StopPlaceAxis(30, 59)`, `ud = StopPlaceAxis(31, 60)`. The
   slide is live whichever pair the port feeds.
3. **Confirm/cancel arming — SOUND.** `CtrlJust`/`CtrlDown` OR
   the plain and DISABLED-aware queries (group 2), so A/B stay
   visible under the placement capture; `armA`/`armB` set only
   after the button is seen released, so the menu's opening A
   press can never leak into a confirm. B reopens the menu on
   page 3 (Pullover) with `MenuCaptureInput`; a previously
   confirmed marker stands.
4. **The send — SOUND.** For a STOPPED car specifically:
   `StopPlaceConfirm` → `StopEnterParking(kParkMarker)` clears
   the driver's tasks (killing the hold's TEMPACT_WAIT), sets
   phase=1 / parkKind=marker / parkAt=now, and
   `StopReissuePark` → `StopComputeParkPoint` returns the
   marker + `markHeading` (the suspect's heading at confirm) →
   `StopTaskParkAt`. `PulloverTick` runs `StopCpTick` BEFORE the
   phase branches in the same tick, so the phase-2 speed pin
   never fights the departure; arrival (speed <0.5 ×2 checks,
   >2 s guard), re-task, timeout, and the 80 m abandon guard are
   the core's, generic over parkKind.
5. **Seed / clamp / slide math — SOUND.** Seed 6.0 m ahead of the
   suspect (or at the standing marker when re-marking),
   ground-projected (+5 probe); slide 14.0 m/s camera-relative,
   deadzone 0.12, dt clamped to 100 ms; cursor clamped to
   40.0 m around the suspect's CURRENT position each frame.
6. **Teardown — SOUND.** `StopEnd` sets `g_place.active = false`;
   `StopPlaceTick` also self-aborts on phase 0 / menu open /
   player not ready. Its only blip interaction is the marker
   blip, covered by §13.2.

**Prettier marker.** dev_ng `commands_graphics.sch` MARKER_TYPE
re-verified: MARKER_CYLINDER = 1, MARKER_RING_FLAT = 23.
`StopDrawGroundRing` is replaced by `StopDrawGroundMarker(x, y,
z, cursor)`, drawing the pair in the same red family: the
**cylinder pillar** (type 1, 2.6 × 2.6 × 6.0 m, alpha 110) as the
primary, with the **flat ring at its base** (type 23, z+0.05,
3.0 × 3.0, alpha 170, as before). One function serves the
placement cursor and the standing marker. The pillar bobs on the
cursor only, via DRAW_MARKER's own `bobUpAndDown` flag — no
per-frame animation machinery; the ring never bobs, so the pair
stays planted at its base.

**Addendum (2026-10-18 evening):** the marker SEND was audited
again for tonight's "car stops way before the marker" report —
see §22: the delegated park task plus distance-blind arrival
were the defects; the send is now a drive-to-the-point, and
the standing visual retires on arrival.

### 13.5 Stop-start light freeze — diagnosis and fix

Symptom (hardware, 2026-10-18 14:13): "When traffic stop starts,
sometimes there's a weird freezing glitch with the lights" — the
emergency-light pattern stalls/freezes briefly at initiation.

Everything StopBegin and the grace window write, in order:

- **StopBegin (one tick):** snapshot reads (siren state, siren
  audio) → `g_dls.stage = 3` (a value write; the table apply
  lands on the NEXT tick's `DlsTick`, since `PulloverTick` runs
  after `DlsTick` in `Run()`) → `SET_VEHICLE_SIREN(true)` →
  `SET_VEHICLE_HAS_MUTED_SIRENS(true)` → mission-entity ×2 →
  target blip + colour + scale → hazard indicators ×2 →
  driver prep (event-block, keep-task, clear-tasks) →
  `TASK_VEHICLE_PARK` → feed post → stations-log append.
- **Grace window (per tick, ~2 s ≈ 120 ticks):**
  `SET_VEHICLE_SIREN(true)` + `SET_VEHICLE_HAS_MUTED_SIRENS(true)`
  — unconditional, every tick, whether or not the state had
  changed.
- **Everything else is change-gated or absent:** `DlsMemSync`
  early-returns when the applied id/stage/cfg/default already
  match the desire (the settings table is written ONLY on a
  stage/id/config change); `DlsRunInstance`'s indicator drives
  fire only on a state change; the memory scan is a boot-time
  process, finished long before any stop.

Candidates weighed against run 10's proven semantics (the
sequencer reads the settings table LIVE per beat; a zero sequence
mid-engagement FREEZES a light's entries under last-beat
semantics; a re-engagement initializes dark — i.e., the beat
state is engagement-sensitive):

- **A. The grace window's per-tick redundant writes — PRIME
  SUSPECT, fixed.** It is the only lights-affecting write loop
  that exists solely at stop start, and it runs for exactly the
  symptom's window (the first ~2 s). If the game treats a
  `SET_VEHICLE_SIREN(true)` call — even a redundant true→true —
  as any kind of re-engagement or beat disturbance, ~120
  consecutive calls across ~9 beats (220 BPM) is precisely a
  stop-start pattern stall. "Sometimes" fits: the disturbance
  depends on where in the beat cycle the writes land and on
  whether the blip's second press forces a real off→on inside
  the window.
- **B. StopBegin's one-tick burst — weighed, not shipped.** ~15
  native invokes + a feed post + a log append is one long frame:
  at worst a single delayed beat, not a ~2 s stall; and the
  plugin performs comparable one-shot bursts constantly (garage
  spawns, duty changes) with no light glitches reported. No
  deferral spreading is shipped. If a stall survives this build,
  B is the named next suspect and the deferral (driver dressing
  a tick later) is the queued move.
- **C. The mute-flag write at engage — ruled out as a pattern
  cause.** A single write on a single tick; Route B runs 3–5
  proved muted engages cleanly as siren=1, audio=0.
- **D. DLS scan-slice collision — ruled out.** The scan is
  boot-time; by any stop it has long finished
  (`DlsMemTick` phase 3 = done) and writes nothing per tick.

Fix: **the grace window is now read-then-repair.** Each tick in
the window it READS the siren state (and, for the muted half, the
audio state — muted's proven signature is siren on + audio off)
and WRITES only when a read shows the state actually dropped:
siren read off → one `SET_VEHICLE_SIREN(true)`; siren on + audio
on → one `SET_VEHICLE_HAS_MUTED_SIRENS(true)`. Reads are
side-effect-free, so an undisturbed stop start now writes
NOTHING during the window. Player-side §10/§11 semantics are
bit-for-bit: a dropped state is repaired on the same tick the
read sees it (the blip's second press is still absorbed), the
gesture still ends ON + muted + stable, the cancel stays
disarmed for the whole window, and `sirenSeenOn` arming is
unchanged (it keys off the same reads). Fallback: if the siren
READ native were unavailable, the window falls back to the
legacy unconditional assert — that path never runs on the
verified target (the read is registered), it exists so the
absorption guarantee survives a hypothetical probe failure.

Interaction with §13.3: initiation now happens at stage 3
already, so `StopBegin`'s stage set is a no-op write and
`DlsMemSync` sees desire == applied on the next tick and writes
nothing — the apply/restore half of the old stop-start burst
disappears by construction on this build.

### 13.6 Retest

Files back: **lspdnx-stations.txt** + **lspdnx-selftest.txt**, as
usual.

1. **DLS3 gate.** At stages 0, 1, and 2: horn tap AND siren blip
   in front of a car — nothing starts, no feed line, the horn is
   just a horn. Cycle to stage 3 and gesture again: both the
   horn and the blip latch exactly as before.
2. **Mid-stop stage invariant.** With a stop running, cycle
   3→2→1→0→3: the stop, the marker over the car, and the driver
   hold throughout; only the lights change. (L3-off still ends
   the stop — that's siren STATE, not stage.)
3. **Mimic creep.** Mimic on → creep your car: the suspect rolls
   slowly (~9 km/h) into the beside spot instead of staying
   frozen, and settles aligned with you once he arrives.
4. **Blip teardown.** With a marker standing, end the stop three
   ways — End Stop row / L3-off / drive away: the map shows no
   leftover red (marker) or white (target) blip, any of the
   three ways.
5. **Mark Position, seated.** Officer SEATED in his car: Mark
   Position → slide the pillar with the left stick (this is the
   fixed read path) → A confirms: the stopped car leaves the
   hold, drives, and parks on the pillar. The cursor and the
   standing marker are now the red pillar + base ring.
6. **Light freeze.** Start ten stops (stage-3 starts; mix horn /
   blip, siren previously on / off) and watch the first two
   seconds of the pattern each time: no stall, no freeze.

## 14. Addendum — initiation doctrine: the stop never touches the lights (2026-10-18, seventh build)

StarkillerVv's directive, verbatim (14:19): **"No grace window,
dont touche the lights when trafic initiate."** This section is
the doctrine that follows from it, and it supersedes: §9.3 (the
muted-Code-3 engage), §10.2's engage and grace-window bullets,
§11.1(a) (the sirenoff restore exception), and §13.5's
read-then-repair fix (the mechanism it repaired no longer
exists). The mid-stop semantics of §10 — the debounced,
observed-on siren-off cancel, and stage-freedom (cycling the DLS
stage mid-stop never ends a stop) — stand unchanged.

### 14.1 The doctrine

The stop NEVER touches the officer's lighting, at any point in
its life:

- **StopBegin engages nothing.** No `g_dls.stage = 3`, no
  `SET_VEHICLE_SIREN`, no `SET_VEHICLE_HAS_MUTED_SIRENS`. With
  the DLS3 initiation gate (§13.3) he is already on Code 3 when
  a stop can start; his stage, siren and mute states are
  entirely his from the first tick.
- **No lighting snapshot.** The `savedStage` / `savedSiren` /
  `savedMuted` / `code3` fields are deleted from the Pullover
  struct (as are `dlsVeh` and the `kStopCode3Muted` constant).
- **StopEnd restores nothing.** Nothing was engaged, so nothing
  is given back: on every end path — letgo, sirenoff, drove-off,
  target lost, duty — his lights are exactly as he left them.
  §11's re-light bug (a sirenoff end restoring the siren back
  ON) is dead by construction: there is no restore left to leak
  an edge.
- **No grace window as a mechanism.** The per-tick re-assert
  (build c1c169c6 era) and §13.5's read-then-repair are both
  deleted. The stop-start light freeze (§13.5's suspect A) dies
  with the writes that caused it: **initiation now writes
  NOTHING to the officer's lights, so there is nothing left to
  freeze.** Target-side writes are untouched — the target's
  hazards, blip and park task are the stop's own dressing, not
  "the lights" the directive names.

### 14.2 The one residue: the cancel's arming delay

The siren-off cancel (§10) needs exactly one piece of timing
bookkeeping to survive the removal of the window, and it is
flagged here as the one deliberate residue. For the first ~2 s
after StopBegin (`kStopCancelArmMs = 2000`, the old window's
value, renamed honestly) the cancel is simply NOT ARMED. The
plugin writes nothing and holds nothing during it — it is a
clock, not a window.

Why it cannot be zero: the initiation blip is two L3 presses —
on, then off — and the stop latches between them. If the cancel
were armed from the first tick, that second press (his siren
turning off, and STAYING off, since nothing re-lights it now)
would read as a deliberate stop-ending off within its first
debounce interval, and every blip-started stop would end itself
~1 s in. A blip's off is indistinguishable from a deliberate off
except by time; the delay is the whole of the distinction.

Sampling semantics (the cancel sampler runs at the 500 ms
supervision cadence from StopBegin onward — it previously ran
only after the window):

- An ON sample latches `sirenSeenOn` and clears the off count —
  the latch is what a later off is judged against. A mid-stop
  turn-on latches exactly like a siren that was already on at
  the start: observed-on is the rule, not on-at-start.
- An OFF sample INSIDE the arm delay CLEARS the latch: the
  blip's tail becomes the running baseline. The stop then holds
  with the siren off — indefinitely — until he turns the siren
  on and off again.
- An OFF sample AFTER the delay, against a latched on, counts:
  the SECOND consecutive off sample ends the stop
  (`end why=sirenoff`), §10's debounce unchanged. A deliberate
  L3-off lands after ~a beat; a single-sample flicker never
  fires.
- Accepted fuzz: an off first sampled exactly at the 2000 ms
  boundary counts as armed (the "~2 s" is the spec).

### 14.3 What is kept

- §11's other two defenses stay as cheap insurance, and are now
  only that: StopEnd still re-primes the idle blip baseline
  (`prevSiren`) to the siren state being left (read back, never
  written) and holds the 2.5 s initiation lockout
  (`kStopLockoutMs`). With no plugin-authored siren edge left
  anywhere in a stop's life they guard only against readback
  settling and the player's own changes across the boundary.
- Everything else from the earlier sections stands untouched:
  the DLS3 initiation gate (§13.3), mimic creep (§13.1), the
  blip invariant (§13.2), the marker audit + pillar marker
  (§13.4), the CP layer (§12), sticky targeting, the gesture
  window, the parking delegation and supervision.

### 14.4 Retest

Files back: **lspdnx-stations.txt** + **lspdnx-selftest.txt**, as
usual. The §13.6 items that are still open carry over (DLS3
gate, mid-stop stage invariant, mimic creep, blip teardown,
seated Mark Position) — plus the doctrine items:

1. **Blip-start now ends dark.** Start a stop with the siren
   blip: the gesture ends with his siren OFF (his second press
   is final — nothing re-lights it) and the stop HOLDS behind
   the target. Sitting behind the same car starts nothing new.
2. **Arm delay.** With a stop running and the siren on, L3-off
   inside the first ~2 s: the stop does NOT end (and the siren
   stays off). L3 on, then L3-off after the first ~2 s: the
   stop ends, `end why=sirenoff` in stations.txt.
3. **End Stop changes nothing.** End a stop via the Pullover
   page (and once by driving away): stage, siren and mute are
   exactly as he left them at the moment of the end — no stage
   snap-back, no siren change, no mute change.
4. **No light freeze.** Ten starts, mixed horn / blip: no
   stall or freeze in the pattern's first seconds — nothing is
   written at initiation, so there is nothing to freeze.

## 15. Addendum — the scenario roll (2026-10-18, eighth build)

StarkillerVv's sequencing, given when he ordered the CP layer
and the fix builds: **"When every changes are made you can add
scenario roll."** The changes are made (§§12–14), so the roll
lands here, on the no-grace doctrine build, as the first
gameplay layer that can END a stop on the driver's own
initiative. v1's outcome set is **Comply / Flee by car / Flee
on foot**. **Resist is explicitly OUT of v1** — it waits for
the Custody phase (§15.5).

### 15.1 Sources and weights

Two sources, mined before any code, with the brief's
precedence rule: the decomp's structure wins for the outcome
model, the original's number wins for the flee probability.

**The LSPDFR 0.4.9 decomp (structure).** PULLOVER-MINING.md
(lines 42–45) records the architecture: "Scenario roll lives
inside the stop, not the manager… That is where
ResistTrafficStop / fleeing get rolled, mid-stop." The
traffic-stop class reads INI `TrafficStop.ScenarioMult` (a
float multiplier, default 1.0) plus `TrafficStop.ForceScenario`
/ `TrafficStop.ForceFleeing` overrides, and performs its
per-ped chance roll at the SuspectStops (DriverStopped) stage,
with ForceFleeing ORing into a should-flee flag. The class is
9,153 lines of control-flow-flattened IL; its exact base
percentages are not extractable in reasonable time, and none
are invented here. What the decomp fixes for us: the roll
belongs INSIDE the stop, at the DriverStopped moment, and its
outcome family includes fleeing (and, in LSPDFR, resisting —
deferred, §15.5).

**The original LSPDNX (the number).** Its flee roll
is plain in the original:

- `LSPDNX_TRAFFIC_START_PULLOVER` (lines 411–423): `roll =
  GET_RANDOM_INT_IN_RANGE(0, 100)`; `roll < 10` → the stop
  jumps to its fleeing stage ("Suspect is fleeing!").
- `LSPDNX_TRAFFIC_START_PULLOVER_DIRECT` (lines 303–310): the
  same 10% roll taken hidden, up front, into
  `g_lspdnx_stop_flee_rolled`; the TICK reveals it 1.5 s after
  pullover start (lines 529–536) with the flee call itself:
  `TASK_VEHICLE_DRIVE_WANDER(stop_ped, stop_vehicle, 30.0,
  DRIVINGMODE_AVOIDCARS)`.

So the flee total is **10%** — the ancestor's own number, and
the brief says it wins. Neither source carries a flee-on-foot
probability (the original has no foot flee at all), so the
split is a documented v1 choice, not a mined value:

| Roll (`GET_RANDOM_INT_IN_RANGE(0, 100)`) | Outcome | Weight |
|---|---|---|
| 0–6 | **Flee by car** | 7% |
| 7–9 | **Flee on foot** | 3% |
| 10–99 | **Comply** | 90% |

(`GET_RANDOM_INT_IN_RANGE` is [min, max) — dev_ng
commands_misc.sch:806 — so (0, 100) yields 0–99, exactly the
original's distribution shape.)

**Modifiers: flat, deliberately.** The decomp's one weighting
knob, `ScenarioMult`, is a global user multiplier (default
1.0), not a per-driver factor; nothing in either source ties
the flee chance to anything the stop knows about the driver —
not a record, not a persona flag. So v1 applies NO modifiers:
a Wanted persona flees at the same 10% as anyone else, and the
persona store is not consulted. A `ScenarioMult`-style setting
can layer on later without moving the roll; until a source
supports a factor, flat is the honest model.

**One deliberate divergence from the original: timing.** The
original rolls at INITIATION (hidden, revealed 1.5 s in). The
brief — following the decomp's DriverStopped structure — puts
the roll at the Stopped arrival, and that is what is built
(§15.2). Same 10%, same flee call, different reveal point.

### 15.2 When it rolls: once per arrival at Stopped

The roll hooks the only two entries into the stopped hold:
`StopArrived()` (the parking phase completed — the car came to
rest under the park task and stayed there) and `StopHardStop()`
(the supervision fallback — a forced halt is still an arrival
at Stopped: the parking phase ended and the stopped hold took
over). Every Stopped arrival therefore rolls exactly once:

- the initial pull-over;
- every reposition arrival — hold-horn (New Spot / Behind Me /
  at the marker), a marker send, and the follow endpoint's
  park-behind arrival (all re-enter parking through
  `StopEnterParking` and arrive through the same supervision);
- a forced halt after a failed re-task or the parking timeout.

The re-roll-per-arrival is the original's own precedent: its
relocation proc `LSPDNX_CP_SET_LOCATION` (the original, lines 1577)
resets `g_lspdnx_stop_flee_rolled = FALSE` and re-runs the
direct start, which re-rolls — a driver who complied, then got
moved, rolls again at the new spot.

Nothing rolls while Follow or Mimic are DRIVING the car: no
parking arrival occurs under a driving mode, so no hook fires.
Nothing rolls during a fleet test: no stop can start during
one (the initiation context refuses), and the roll additionally
guards on `FleetTestActive()` so the rule is stated in code,
not just inherited. A driver who FLEES ends the stop — any CP
mode he was in dies with it in the funnel, like every other
stop state.

### 15.3 The outcomes

**Comply (90%).** Nothing changes. The stop proceeds exactly
as §§10–14 built it; stations.txt gains one line,
`scenario=comply`, so a hardware run can count rolls against
flees.

**Flee by car (7%).** In order: the handles are captured; the
feed posts **"Driver fled!"**; stations.txt gains
`scenario=fleeveh`; the stop ENDS through the normal funnel
with the new reason `kStopFled` (stations.txt: `end why=fled`),
which tears down all stop state and BOTH blips per the §13.2
verified invariant; and only then — on the released handles,
the original's own release ordering (its ticket release ends
the stop first, then tasks the saved driver) — the driver gets
the original's flee call, verbatim:
`TASK_VEHICLE_DRIVE_WANDER(driver, veh, 30.0,
DRIVINGMODE_AVOIDCARS)`.

**Flee on foot (3%).** The same funnel (`scenario=fleefoot`,
"Driver fled!", `end why=fled`), then on the released driver:
`TASK_LEAVE_VEHICLE(driver, veh, 0)` — the original's
driver-out order (the original's `LSPDNX_TRAFFIC_ORDER_OUT`,
default flags) — followed by
`TASK_SMART_FLEE_PED(driver, playerPed, 100.0, -1, FALSE,
FALSE)`, the original callouts' own foot-flee call, argument
for argument (the original, lines 505). Smart flee exits a vehicle it
finds the ped still seated in, so the pair lands him out and
running on either task-resolution order. The car stays where
it stopped and was already released with the stop's teardown;
the game despawns it on the normal path.

**Native evidence** (standing rule: dev_ng signature + a
shipped call site, every one):

| Native | Hash | dev_ng | Call-site evidence |
|---|---|---|---|
| `GET_RANDOM_INT_IN_RANGE` | `0x5853b15f78e1a265` | commands_misc.sch:807 — `FUNC INT (INT, INT)`, [min, max) | the original's roll itself (the original, both procs); MG util_chauffeur.sch:269, util_ped_catalog.sch |
| `TASK_VEHICLE_DRIVE_WANDER` | `0xad6cdbcda713560a` | commands_task.sch:1843 — `(PED_INDEX, VEHICLE_INDEX, FLOAT, DRIVINGMODE)` | the original, lines 534 (the flee); the original fleeing drivers at 20.0–45.0, AVOIDCARS; MG util_chauffeur.sch:99 |
| `TASK_LEAVE_VEHICLE` | `0x02f1caac7cb77e47` | commands_task.sch:1891 — `(PED_INDEX, VEHICLE_INDEX, ENTER_EXIT_VEHICLE_FLAGS = 0)` | the original, lines 1163 (driver-out); MG util_chauffeur.sch:232 |
| `TASK_SMART_FLEE_PED` | `0x7734082b0edb0be0` | commands_task.sch:1406 — `(PED_INDEX, PED_INDEX, FLOAT SafeDistance, INT FleeTime, BOOL, BOOL)` | the original, lines 505, exact argument shape |

All four sit behind the one-time `nativeIsAvailable` probe
like every stop native, and the roll FAILS CLOSED: if the RNG
or either flee task family is unregistered, every arrival is
a Comply and stations.txt says so (`scenario=comply
(unprobed)`) — a missing native can never strand or corrupt a
stop.

**Discipline.** The roll and both flee paths write NOTHING to
the officer's lighting — §14's doctrine covers them unchanged
(the only writes are the target-side flee tasks, issued after
teardown). CP state is not disturbed beyond the funnel's
teardown. And there is **no wanted-level write**: the
original's initiation-path flee sets the PLAYER wanted level
to 1 (the original, lines 421) — a quirk its own reveal path
deliberately skips ("no player wanted level", line 533) — and
the brief's funnel has no wanted write, so none is carried
over. Wanted state belongs to the Pursuit phase.

### 15.4 The seams left open

- **Pursuit.** The stop does not track the fleeing car or ped
  for one tick after the end line. Both were released by
  StopEnd's no-longer-needed calls exactly as on a let-go, so
  until the Pursuit phase exists they live on the game's
  normal despawn: the flee task keeps them relevant while it
  runs, and the game retires them with distance like any
  released traffic. Pursuit will take ownership at the
  `kStopFled` end (its natural latch point — reason, handles
  and timestamp are all in the funnel) rather than the stop
  growing a tracker it would immediately hand off.
- **Custody / Resist.** LSPDFR rolls Resist at this same
  point (PULLOVER-MINING.md:42–45 — ResistTrafficStop is part
  of its mid-stop roll), so the outcome slot exists in the
  model; the behavior does not exist yet, because a resisting
  driver needs the custody machinery (out-of-car states,
  hands-up, arrest) that has not landed. When Custody is
  built, Resist joins the table as a fourth band and the
  weights are re-cut then — v1 spends its whole 10% on flee,
  per the ancestor.

### 15.5 Retest (statistical — read before running)

The roll is probabilistic; no single run can prove it. Run
**~10 stops** (mix in two or three repositions — hold the horn
on a stopped driver — since each reposition arrival rolls
again):

1. **Mostly complies.** Expect roughly 9 of 10 arrivals to
   proceed exactly as before. Every arrival — comply or flee —
   leaves a `scenario=...` line in stations.txt, and the counts
   across the run are the check: flees should be the exception,
   not the pattern. (10 stops is a smoke check, not a
   measurement: 0 flees in 10 is unremarkable — p ≈ 0.35 — and
   so are 2.)
2. **A runner, when one comes.** Car: the feed shows "Driver
   fled!", the car drives off on its own, the stop is over
   (menu back to no-stop, no marker/blip left standing).
   Foot: the driver gets out and runs; his car stays where it
   stopped. In stations.txt the flee shows as
   `scenario=fleeveh` / `scenario=fleefoot` followed by
   `end why=fled`.
3. **The foot flee is the one new task pairing** — if a
   foot-flee driver ever just stands by his car instead of
   running, that is the bug to report, with the stations.txt
   lines attached.
4. **Doctrine still holds.** A flee changes nothing about the
   lights: stage, siren and mute are whatever they were when
   the driver ran.

Files back: **lspdnx-stations.txt** (the scenario/end lines
are the evidence) + **lspdnx-selftest.txt**, as usual.

## 16. Addendum — the persona hookup (2026-10-18, ninth build)

StarkillerVv's go, given when he ordered the scenario roll's
sequencing and confirmed after it landed: **"Add persona
hookup."** The foundation spec's Phase 3 persona deliverables,
wired into the stop that §§1–15 built: the stop now knows WHO
it stopped. Three pieces — a TimesStopped count, stop
lifecycle events in the internal journal, and the
CAN_BE_PULLED_OVER opt-out — and nothing else changes: the
§14 doctrine is untouched (the hookup writes nothing to the
officer's lighting; its three new functions make **zero
game-native calls** — persona store, journal and API are all
internal machinery), and §15's roll is only observed, never
influenced.

### 16.1 The link and the count

At `StopBegin`, the driver is linked to a persona record
through the persona store's one create path — factored out of
the `PERSONA_ENSURE` handler as `PersonaEnsureSlot()` (the
handler is now a thin wrapper; its behavior is byte-for-byte
the old logic). The record is only RESERVED at StopBegin; the
core tick generates it on a following tick and fires
`EV_PERSONA_CREATED`, exactly as for any other ensured ped.
The Pullover struct keeps the slot (`personaSlot`); a full
16-record pool leaves the stop unlinked (slot −1) and it runs
uncounted, otherwise identical — the degrade is silent by
design, because a full pool is a Records-layer condition, not
a stop failure.

**The count.** `StopCountStopped()` runs at the head of the
stopped-hold arrival, in BOTH entries (`StopArrived`,
`StopHardStop` — structurally the only two `phase = 2`
assignments in the stop), before the scenario roll:

- **Once per stop, not per arrival.** A per-stop flag
  (`countedStopped`, zeroed at StopBegin/StopEnd) gates the
  increment. Reposition arrivals re-roll the scenario (§15)
  but never re-count: one stop is one stop, however often the
  driver is moved within it — hold-horn, marker sends and the
  follow endpoint included.
- **Flee counts.** The increment runs BEFORE the roll, so a
  driver who flees was still counted — he was stopped; the
  roll's teardown inside `StopEnd` cannot lose the count.
- **No arrival, no count.** A stop that never reaches Stopped
  (target lost mid-pull-over, player drove off) never
  increments: `TimesStopped` means stopped, not targeted.
- The slot is re-validated against the driver handle before
  the write. Records are never recycled once used, so this is
  belt-and-braces, not a load-bearing path.

The persona pool stays session-only — no persistence was
added or changed; Records & Court will read `TimesStopped`
within the session, as the storage layout already decided.

### 16.2 Journal events

Three event types join the journal (api.h `EventType`,
additive — codes 1–5 keep their meanings), in the existing
(type, a, b) record shape:

| Event | Code | a | b | Pushed at |
|---|---|---|---|---|
| `EV_STOP_STARTED` | 6 | driver ped | persona slot (−1 unlinked) | StopBegin, after the stop latches |
| `EV_STOP_ENDED` | 7 | StopEndWhy value | driver ped | StopEnd's head — the funnel every end path passes exactly once |
| `EV_SCENARIO` | 8 | outcome (below) | driver ped | inside the roll, at the judged outcome |

`EV_SCENARIO`'s outcome encoding: **0 = comply, 1 = flee by
car, 2 = flee on foot** (constants `kScenarioComply` /
`kScenarioFleeVeh` / `kScenarioFleeFoot` beside the roll).
Every arrival leaves exactly one `EV_SCENARIO` — including
the roll's fail-closed path: an unprobed arrival is judged a
comply and journals 0, matching its `scenario=comply
(unprobed)` log line. (`StopEndWhy` values for
`EV_STOP_ENDED`: 0 letgo, 1 sirenoff, 2 targetlost, 3
droveoff, 4 duty, 5 fled — the enum in main.cpp.) A Records
consumer can now reconstruct a stop's whole life — started,
scenario, ended-with-reason — from the polled journal alone.

### 16.3 The pullable opt-out (CAN_BE_PULLED_OVER)

`PersonaRec` gains `pullable`, **default true** on every
record (fresh creates and reservations alike —
`GeneratePersona` never touches it, so a value set early
survives generation). `StopCandidate` — the one validator
shared by the acquisition fan and the initiation latch —
rejects a driver whose EXISTING record is flagged false.

**Lookup only, never create.** Targeting calls `FindPersona`
and nothing else: the fan probes many peds per refresh, and
creating records there would burn the 16-slot pool on cars
that merely drove past the cone. A driver with no record is
pullable by default. The rejection is the hookup's ONLY
change to stop behavior — a flagged driver is simply never
acquired, never latched, and a stop already running is
unaffected (the check lives in candidate validation, not
supervision).

**API surface (API v2).** The flag is a persona field like
any other — `PF_PULLABLE = 10`, readable via `PERSONA_GET`,
writable via `PERSONA_SET` — plus one dedicated native:

- **`PERSONA_SET_PULLABLE` = `0x4C5350444E583134`
  ("LSPDNX14")** — `(ped, pullable)` → the PREVIOUS value
  (0/1), or −1 when the ped has no record. Unlike
  `PERSONA_SET` it does not require the record to be
  generated yet: the flag is orthogonal to generation, and a
  consumer flagging a suspect must be able to do so in the
  same breath as `PERSONA_ENSURE`, before the tick generates
  the record.

**No gameplay system sets the flag false yet.** This is
infrastructure — the rail the Callouts phase will use so a
callout suspect can't be randomly pulled over mid-scenario,
and Records & Court will read the same record the stop
counted on. Until a consumer exists, every driver in the
world is pullable and targeting behaves exactly as §§1–15
built it.

### 16.4 Self-test

The counted checks are unchanged (passed=8 stands). The boot
test adds a DIAGNOSTIC round-trip in the cpstore style: in
stage 2, against the player's own ensured persona, the flag
is set false through LSPDNX14 (expect previous = 1), read
back through `PERSONA_GET`/`PF_PULLABLE` (expect 0), and
restored (expect previous = 0). The verdict lands on a new
report line, whose pool counters are LIVE at write time:

```
PHASE3 persona pull=OK used=<records> stops=<pool TimesStopped sum> unpullable=<flagged>
```

### 16.5 Hardware check

Short, and mostly read off the sent-back files:

1. **Boot.** selftest.txt: `passed=8 failed=0`, PHASE1 PASS,
   PHASE2 PASS, and the new line reads `PHASE3 persona
   pull=OK … unpullable=0`. (pull=FAIL with everything else
   green = the new native/field wiring is the bug to report.)
2. **A few stops.** Do 3–4 ordinary stops to arrival (a
   reposition inside one of them is a bonus — it must NOT
   add a count). Send selftest.txt back after: `stops=` on
   the persona line should equal the number of stops that
   REACHED the stopped hold — flees included, pull-overs
   that never arrived excluded. Note the file is overwritten
   when the DLS backend flags a diagnostics change and at
   boot; if `stops=` looks stale, cycle a DLS stage once to
   force a rework before sending.
3. **The opt-out cannot be exercised from the tester side.**
   Plainly: nothing in the shipped UI or gameplay sets a
   persona unpullable — the only writers are the internal
   API natives (LSPDNX14 / PERSONA_SET), which exist for
   future in-plugin consumers (Callouts), and the boot
   test's own round-trip on the player's persona (restored
   immediately). So there is no hardware step for "flag a
   driver and watch him get skipped" in this build; the
   targeting rejection is proven by the boot round-trip of
   the flag itself plus the code path (one shared validator).
   It gets its first real exercise when Callouts lands.

Files back: **lspdnx-selftest.txt** (the persona line is the
evidence) + **lspdnx-stations.txt**, as usual.

## 17. Addendum — the walk-up interaction (2026-10-18, tenth build)

StarkillerVv's spec: **"Walkup to driver, press dpad right to
open trafic stop menu and all that goes with it."** This
realizes the walk-up design agreed 2026-10-08 (proximity →
prompt → context menu: Request ID, Ticket, Let Go) with HIS
binding: **D-pad Right**, not Y — the 2026-10-08 design's Y is
superseded by this spec and is not used anywhere in the slice.
Let Go is not duplicated: it already exists as the page's End
Stop row (§5), and this slice adds nothing to it.

The stopped stop previously ended at "Vehicle stopped": the
driver sat in the hold and the only verbs were the CP layer's
and End Stop. The walk-up is the stop's second half — the
officer gets out, walks to the window, and works the driver
through the persona record §16 linked at StopBegin. Nothing
here moves the stop: the stopped hold already owns the driver
for the stop's whole Stopped life, and the walk-up only reads
stop/persona state and writes persona bookkeeping. The §14
doctrine is untouched (D-pad Right here is a UI input read,
never a light write), §15's roll and §16's count are untouched
— TimesStopped rose at the arrival, and Request ID never
counts anything.

### 17.1 The context and the prompt

**The walk-up context** (`StopWalkupContext`) holds when ALL
of these are true:

- a stop is active in the **Stopped** phase (phase 2 — the
  initial hold, a hard stop, a reposition's arrival, the
  follow endpoint; NOT while pulling over, and NOT while a CP
  driving mode owns the car in phase 1);
- the officer is **on foot** (`GET_VEHICLE_PED_IS_IN` returns
  0 — any seat in any vehicle breaks it);
- the officer is within **3.0 m** of the **driver ped** (the
  stop's own 2D measure, officer → driver).

It is the ONE gate shared by the prompt, the menu open, and
both actions, so what the prompt offers is exactly what the
press delivers and what the rows will accept.

**The prompt.** While the context holds (and the menu is
closed, no marker placement is running, and no fleet test is
active), every frame posts the game's own help text:

```
BEGIN_TEXT_COMMAND_DISPLAY_HELP("STRING")
ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME("~INPUT_FRONTEND_RIGHT~ Speak with driver")
END_TEXT_COMMAND_DISPLAY_HELP(HELP_TEXT_SLOT_STANDARD, FALSE, FALSE, 1)
```

That is the original LSPDNX's standing-prompt
pattern verbatim — its station prompts (the original, lines 1169-1171)
run the identical sequence per frame with duration 1, so the
prompt lives exactly as long as the context does and leaves
nothing behind when he steps away. No prompt in any other
state, and nothing about the stop changes while he stands at
the window.

**Native verification** (the standing rule — dev_ng signature
+ shipped call sites; this family is the slice's only new
one):

| Native | Hash | dev_ng | Shipped call sites |
|---|---|---|---|
| `BEGIN_TEXT_COMMAND_DISPLAY_HELP(STRING)` | `0xa83426f7ceded182` | commands_hud.sch:2459 | the original (lines 427, 1169) and the original callout/backup sites |
| `END_TEXT_COMMAND_DISPLAY_HELP(eHelpMessageId, BOOL, BOOL, INT=-1)` | `0x89b545a74f93b1dd` | commands_hud.sch:2462; `HELP_TEXT_SLOT_STANDARD = 0` at :1878 | same sites; dev_ng's own DISPLAY_HELP helper procs (commands_hud.sch:2939+) |
| `ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(STRING)` | `0x76db21247ae4e4e2` | commands_hud.sch:2509 | the middle line of every site above; already this plugin's `Notify()` component call |

SDK wrappers: `HUD::BEGIN_TEXT_COMMAND_DISPLAY_HELP` /
`HUD::END_TEXT_COMMAND_DISPLAY_HELP` (natives.h:5775/5778).
Both help natives are probed once into the stop's native
table (`g_sn.helpBegin/helpEnd`); if the pair were somehow
unregistered the prompt simply never appears — the D-pad
Right open below does not depend on it. (No feed fallback:
the feed has no standing form — a Notify line stacks and
scrolls, it cannot stand in for a prompt that must live and
die with a 3 m radius.)

### 17.2 The binding and its two precedences

A D-pad Right press while the context holds opens the menu
**directly on the Pullover page** (row 0), the LB + Up
direct-open rule on the walk-up binding, capture applied on
the open frame exactly as the LB + Up opener does. Closing
the menu never touches the stop (the standing rule — B, or
LB + Up, and the stop simply continues). D-pad Right has two
other owners in this plugin; both were checked in code:

- **The headlight control** owns D-pad Right (id 74,
  INPUT_VEH_HEADLIGHT) **while driving only** — its tick's
  gate is `driving && !g_menu.open`, and on foot it neither
  suppresses the id nor reads a press (a press whose car is
  gone or left dies with its context). The walk-up officer is
  on foot by definition, so the handler is inert in this
  context; it also reads a different control id than the
  walk-up's group-2 frontend read. No interaction, nothing
  changed there.
- **DoorLock** toggles its targeted door on
  `CtrlJust(kCtrlRight)` — the SAME group-2 id 190 the
  walk-up reads, and DoorLock is also on-foot-only, so the
  two genuinely overlap (officer at a stopped driver's
  window, a catalogued door inside his 1.5 m / same-floor
  targeting). Resolution: **while the walk-up context
  holds, the stop menu owns D-pad Right and DoorLock yields**
  — DoorLockTick's toggle condition gained
  `&& !StopWalkupHolds()` (DoorLockTick runs before
  PulloverTick in Run(), so the yield is what keeps the one
  press from doing both; `StopWalkupHolds()` is the same
  context computation against the live player). Outside the
  context DoorLock behaves exactly as before, targeting and
  the default-unlock policy included — only the toggle press
  is yielded, and only inside the context.

While the menu itself is open, none of this applies: the
menu capture owns the D-pad (id 190 is in the capture set)
and Right navigates/adjusts rows, as on every page.

### 17.3 The interaction block on the Pullover page

While the stop is Stopped, `PulloverMenuRowCount()` returns
**17** (the existing 10 + 7); in every other phase it returns
10, exactly as before. 17 is the panel's display capacity
(`kMenuMaxDisplayRows`, sized by the Garage roster), so the
block fits the existing draw machinery with no chrome change.
Rows 0–9 are untouched. The block:

| Row | Label | Value |
|---|---|---|
| 10 | Driver | "Not requested", else *Forename Surname* |
| 11 | License | "Not requested", else the state word |
| 12 | Wanted | "Not requested", else Yes / No |
| 13 | Citations | "Not requested", else the count |
| 14 | Times Stopped | "Not requested", else the count |
| 15 | Request ID | "Request" → "Requested" (action) |
| 16 | Ticket | "Issue" → "Issued" (action) |

The readout is sourced from the stop's linked persona (§16's
`personaSlot`, re-validated against the driver handle — the
`StopCountStopped` rule). Names resolve from the persona's
gender/name-table indices (`kFirstMale`/`kFirstFemale` +
`kLastNames`, indices clamped to the tables). The license
word spells `ELicenseState` out (api.h `PF_LICENSE`):
**Valid / Expired / Suspended / Unlicensed / None**. All five
readouts stay behind "Not requested" until Request ID is used
at THIS stop — the reveal is per-stop (the `idRequested`
flag, zeroed at StopBegin/StopEnd), because asking for ID is
something the officer does at each stop; the persona's own
`identified` field is set durably by the first successful
request.

The info rows are display-only (A on them does nothing, like
Target/Status). The two action rows activate on A only;
Left/Right on them is inert.

### 17.4 Request ID and Ticket — semantics and gates

Both actions gate on **the walk-up context holding at press
time** (Stopped + on foot + in range) — the rows are VISIBLE
whenever the page is open during a stopped stop, including
opened from the patrol car with LB + Up, but pressing them
from the car refuses with a feed line and changes nothing.

**Request ID** (`StopRequestId`):

- Context fails → feed "Request ID - step to the driver's
  window", nothing changes.
- Already requested this stop → silent no-op (he has it).
- Persona unlinked (pool was full at StopBegin) or not yet
  generated → feed "Driver ID unavailable", nothing changes.
- Success: `idRequested` set, the persona's `identified`
  set, and ONE feed line summarizing: `<Forename> <Surname> -
  licence <State>`, with ` - WANTED` appended when the
  persona is wanted. The page's five readouts populate.

**Ticket** (`StopTicket`): one citation per stop.

- Context fails → feed "Ticket - step to the driver's
  window".
- ID not requested yet → feed **"Request ID first"**.
- Already issued at this stop → feed "Citation already
  issued this stop"; the row's value reads "Issued" for the
  rest of the stop (the `ticketIssued` guard, zeroed at
  StopBegin/StopEnd like all stop state).
- No linked record → feed "No driver record to cite".
- Success, in order: persona **Citations += 1** → journal
  **`EV_TICKET = 9`** (api.h, additive; a = driver ped,
  b = persona slot — Records & Court reads citations from
  the same journal spine as §§15–16) → feed **"Citation
  issued"** → stations.txt line in the stop-log family
  style: `ticket target=<model> citations=<n>` (the count
  AFTER this citation).

No offence picker, no fine amount: Traffic Policer's offence
list is a deferred best-of item (§6), deliberately not
invented here.

### 17.5 The Custody seam (explicitly out)

**Order Out and Arrest are NOT in this slice.** They are the
Custody subsystem's first slice, on the arrest architecture
settled 2026-10-16 (hands-up + `SET_ENABLE_HANDCUFFS` + the
mod's own arrest state — never the shelved `TASK_ARREST_PED`
path). Consequences for this slice, stated plainly: a WANTED
readout **flags only** — there is no arrest action behind it
yet; the driver can be ticketed or let go like anyone else.
**Breathalyzer** likewise stays deferred with Traffic
Policer. The seams are where Custody will attach: the
walk-up context (the officer is already at the window), the
interaction block's row table, and the persona this stop
linked and counted.

### 17.6 Self-test

Counted checks unchanged (**passed=8** stands; no new
counted check — the walk-up has no boot-reachable assertion
the persona round-trip doesn't already cover). The PHASE3
persona diagnostic gains one truthful counter in the same
live-pool style: **`cites=<pool-wide Citations sum>`** — it
rises by exactly one per Ticket issued, so the sent-back
selftest.txt carries the ticket's trace next to `stops=`:

```
PHASE3 persona pull=OK used=<n> stops=<n> unpullable=<n> cites=<n>
```

### 17.7 Hardware check

One stopped stop exercises the whole slice:

1. **Boot.** selftest.txt: `passed=8 failed=0`, PHASE1 PASS,
   PHASE2 PASS, persona line ends `cites=0` on a fresh boot.
2. **Stop a car** (DLS3, blip/horn as usual) and let it reach
   Stopped. Get out and **walk to the driver's window**: the
   help prompt appears — "~INPUT_FRONTEND_RIGHT~ Speak with
   driver" top-left — and disappears when you step away.
   Nothing shows while you're still seated, or while the car
   is still pulling over.
3. **D-pad Right at the window**: the menu opens directly on
   the **Pullover** page, now 17 rows — the readout block
   under End Stop, all five readouts "Not requested".
4. **Request ID** (A on the row, still at the window): the
   feed posts the summary line (name + licence state;
   WANTED appended if he is), and the five readouts
   populate. Press it again: nothing happens.
5. **Ticket**: feed "Citation issued", the row reads
   "Issued", stations.txt gains `ticket target=…
   citations=1`. Press Ticket again: "Citation already
   issued this stop". (On a second stop, press Ticket BEFORE
   Request ID once: "Request ID first".)
6. **From the car**: end the stop, start another, and open
   the menu with LB + Up while still seated — the block is
   visible during Stopped, but Request ID / Ticket refuse
   with the "step to the driver's window" feed lines.
7. **DoorLock away from the stop**: walk up to any door (e.g.
   at MRPD) with no stop active — D-pad Right still toggles
   it exactly as before. (At the window mid-stop, a Right
   press opens the menu instead — that's the §17.2 yield,
   not a DoorLock regression.)
8. **End the stop** (End Stop / L3-off / drive off): the
   prompt never outlives the stop; the next stop's readout
   starts at "Not requested" again.

Files back: **lspdnx-stations.txt** (the ticket line) +
**lspdnx-selftest.txt** (persona line: `stops=` counts the
arrived stops, `cites=` counts the tickets).

## 18. Addendum — the Stop The Ped menu (2026-10-18, eleventh build)

StarkillerVv's picks, in order: asked which plugin addons can
integrate into the traffic stop, he chose the **Stop The Ped
kit** as the next traffic-stop addon layer, and defined its
binding himself: **"Right dpad when ped is outta the car."**
That completes a two-context picture for one input:

| Driver state | Officer stands | D-pad Right opens |
|---|---|---|
| IN the car | at the window | the **traffic stop menu** (Pullover page, §17) |
| OUT of the car | at the ped | the **Stop The Ped menu** (this section) |

The bridge between the two is **Order Out**, which §17
explicitly left to this layer. Everything else in v1 is the
kit's window-side work moved to the ped: questions, a
breathalyzer, a drug swab, a frisk, a vehicle search — all
flavor and record. A positive test or a contraband find
journals and logs its outcome; nothing mechanical rides on
it yet.

### 18.1 Order Out and the hold reconciliation

Order Out is a row in the §17 walk-up block (Pullover page
row 17 — the block is now 8 rows, the Stopped page is 18,
and the panel capacity `kMenuMaxDisplayRows` rose 17 → 18 to
hold exactly that). It gates on the walk-up context like its
neighbours (Stopped + on foot + at the window) and fires
the original's own recipe: `LSPDNX_TRAFFIC_ORDER_OUT`
(the original, lines 1156) is `TASK_LEAVE_VEHICLE(ped, veh)` with
default flags and nothing else — verified for §15's foot
flee (dev_ng commands_task.sch:1891, hash
`0x02f1caac7cb77e47`), reused here with flags 0. Feed:
"Driver ordered out"; pressing it again: "Driver already
out"; with the leave native somehow unregistered the row
reads "Unavailable" and refuses silently, the CP toggles'
pattern. A per-stop `orderedOut` flag (zeroed at
StopBegin/StopEnd) carries the state.

The stopped hold reconciles around it:

- **The re-seat guard suspends.** PulloverTick's warp-back
  (a collision ejection puts him back in) is gated
  `!orderedOut` — while he is ordered out, leaving the car
  is the point, and the guard must not fight the leave.
- **The hold runs in a ped form.** The car's forward speed
  stays pinned every tick as before, but the driver's
  `TEMPACT_WAIT` refresh is replaced, once he is physically
  out, by **`TASK_STAND_STILL(driver, 999999)`** on the same
  2 s hold cadence. That is the original's own ped hold —
  its STP arrest calls `TASK_STAND_STILL(target, 999999)`
  (the original, lines 2021). Native evidence: dev_ng
  commands_task.sch:1146, `TASK_STAND_STILL(PED_INDEX, INT)`
  = `0x83f5bcfffba26699`; SDK wrapper natives.h:21183;
  probed into `g_sn.standStill` like every stop native.
  (If the probe ever missed, neither hold task fires for
  him — keep-task and event-blocking, both set at StopBegin,
  still stand.) While he is still exiting, neither task
  fires: the leave owns him until he is out. Keep-task and
  block-events stay set for the whole stop, as before.
- **Driving modes supersede the order.** Follow/Mimic own
  the car's movement, which an on-foot driver ends:
  ordering out turns both off (a standing marker owns no
  task and stays). Symmetrically, engaging Follow or Mimic,
  and any re-task into the parking phase
  (`StopEnterParking` — a hold-horn reposition, a marker
  send), clears `orderedOut`: he is being directed to move
  the car again, so he gets back in and drives. Invariant:
  `orderedOut` implies no driving CP mode is on.
- **Nothing else moves.** Ordering out does NOT re-roll
  the scenario (§15's roll belongs to arrivals; a later
  reposition arrival re-rolls by §15's own rule, not by
  this), does not re-count TimesStopped (§16 counted at
  the arrival), and ends nothing. **There is no Order In
  in v1** — deliberately: the original has one
  (the original's `LSPDNX_TRAFFIC_ORDER_IN`), but no §18
  flow needs it; End Stop releases him on foot, which
  StopEnd already handles (it clears his tasks and
  releases both entities exactly as for a seated driver).

### 18.2 The ped context and the prompt

The ped context (`StopPedContext`) mirrors §17's shared
gate, on the other seat state — ALL of:

- stop active in the **Stopped** phase;
- the driver is **out**: `orderedOut` given AND physically
  out of the stop vehicle (`GET_VEHICLE_PED_IS_IN(driver)`
  == 0 — during the exit the leave still owns him and the
  context does not yet hold);
- the officer is **on foot** within **3.0 m** of the driver
  ped.

Mutual exclusivity is structural: `StopWalkupContext` now
refuses while `orderedOut`, and the ped context requires
it, so one press always has exactly one meaning. While
the ped context holds (menu closed, no placement, no
fleet test), the standing prompt posts in §17's exact
verified pattern with the same wording — "~INPUT_FRONTEND_
RIGHT~ Speak with driver" (he is still the driver; the
page the press opens is what differs) — and D-pad Right
opens the menu **directly on the Stop The Ped page**
(row 0, capture applied on the open frame, the §17
mechanics). DoorLock's yield (§17.2) extends to this
context: its toggle condition gained `&& !StopPedHolds()`,
so at the ped the press opens this page and never toggles
a door; away from both contexts DoorLock is byte-for-byte
its old behavior. The headlight handler never interacts
(driving-only, a different control id), as in §17.

The page joins the LB/RB cycle while its context family
applies (`MenuPageInCycle(4)` = Stopped + orderedOut — the
page appears the moment the order is given; the actions
gate on the stricter live context), and drops back to
Duty if that stops holding under the open menu, the
Pullover page's rule. It tabs as **"Ped"** (the strip's
cells are narrow and its text is not fit-scaled) under the
title "LSPDNX - STOP PED".

### 18.3 The page and its actions

Eleven rows. The first five are the §17 readout — rendered
through ONE shared implementation (`StopReadoutRow`) that
the Pullover block now also calls — and Request ID is the
same shared core (`StopRequestIdCore`) with this page's
context and refusal line: the ID state is stop-scoped, so
an ID requested at the window is already requested here,
and one taken here populates the window's rows too. Every
action gates on its context at press time and refuses with
a feed line otherwise, §17-style.

| Row | Label | Value / behavior |
|---|---|---|
| 0–4 | Driver / License / Wanted / Citations / Times Stopped | the shared readout ("Not requested" until ID) |
| 5 | Request ID | Request → Requested (shared with §17) |
| 6 | Question | Left/Right cycles Licence / Destination / Drinking; A asks |
| 7 | Breathalyzer | "Test" → the reading (e.g. `0.11`) |
| 8 | Drug Swab | "Test" → Negative / Positive |
| 9 | Frisk | "Frisk" → "Found item" once a find stands |
| 10 | Search Vehicle | "Search" → Clean / Found |

**Ask Questions.** One feed line per press — the driver's
answer, prefixed `Driver: `. The licence answer is the
persona's truth (valid / suspended / expired / unlicensed /
none each get their own line; an ungenerated record
deflects: "It's in my wallet, officer."). The drinking
answer is the impairment truth below, so it can never
contradict the tests. The destination is a five-line
flavor table picked with the verified RNG. Refusal:
"Questions - stand by the driver".

**The impairment truth.** Per-stop, rolled ONCE, lazily at
the first question or test that needs it (`StopRoll
Impairment`, stored in the Pullover struct): alcohol 70%
sober / 15% under the limit (0.03–0.07) / 15% over
(0.08–0.15); drugs an independent 20% positive. The
weights are a v1 choice — no source fixes them (Stop The
Ped's model isn't in the decomp corpus) — and the
fail-closed rule matches §15: without the RNG probe the
driver reads clean on everything.

**Breathalyzer.** Gate: the ped context (refusal:
"Breathalyzer - stand by the driver"). Posts the rolled
BAC verbatim — "Breathalyzer: 0.00", "Breathalyzer: 0.05",
"Breathalyzer: 0.11 - over the limit" — so repeat presses
agree by construction. Journal `EV_BREATHALYZER` (b: 0
sober / 1 under / 2 over) + stations.txt line
`breathalyzer target=<model> bac=0.11 result=over`, on
every executed test.

**Drug Swab.** Same gate and discipline: "Drug swab:
negative" / "positive"; journal `EV_DRUG_SWAB` (b: 0/1) +
`drugswab target=<model> result=positive`.

**Frisk.** Gate: the ped context (refusal: "Frisk - stand
by the driver"). Each press rolls fresh (25% — different
pockets) UNTIL a find lands; the find is then per-stop
state, and later presses report the same find. Items are
a six-entry flavor table (a folding knife, a bag of pills,
a bag of white powder, a lockpick set, a stolen phone, an
unregistered pistol). Feed: "Frisk: nothing found" /
"Frisk: found <item>"; journal `EV_FRISK` (b: 0/1) +
`frisk target=<model> result=clean|found item=<item>`.

**Search Vehicle.** The one action with its OWN gate: the
officer on foot within 3.0 m of the **stop car** (refusal:
"Search - stand by the vehicle") — he opens the page at
the ped, walks to the car with the menu up, and searches
there. One search per stop: the first press rolls (40%
find; six items × four spots — glovebox / trunk / under
the seat / footwell), records, journals `EV_VEHICLE_
SEARCH` (b: 0/1) and logs `vehsearch target=<model>
result=clean|found item=<item> spot=<spot>`; later
presses only post "Vehicle already searched", keeping
exactly one search outcome per stop in the record. Feed:
"Search: nothing of interest" / "Search: found a duffel
bag of cash in the trunk".

The four journal events are additive in api.h (codes
10–13, a = driver ped, b = result code, clean/negative
always 0) — the outcomes Records & Court will read,
beside §§16–17's spine. And the v1 honesty note, plainly:
**a positive test or a find has NO mechanical consequence
yet** — no wanted level, no pursuit trigger, no arrest
shortcut. They are flavor + record until Custody and
Pursuit give them teeth.

### 18.4 The seams (explicitly out)

- **Detain / Arrest rows do not exist on this page.**
  They are Custody's first slice (the hands-up
  architecture settled 2026-10-16; never the shelved
  `TASK_ARREST_PED`). Until then a wanted readout, a
  positive swab and a found pistol all flag only,
  exactly as §17 left the wanted readout.
- **Passengers.** v1 is driver-only: the context, the
  persona link (§16 linked the driver at StopBegin) and
  every action are driver-scoped, and passengers simply
  stay seated for the stop's life. Widening means
  per-passenger persona links and a target switcher —
  its own slice, when he asks for it.
- **Order In** (see §18.1) and **any consequence
  machinery** for tests/finds (see §18.3).

### 18.5 Self-test

Counted checks unchanged (**passed=8** stands) and no new
diagnostic line: nothing in this slice is boot-reachable
— its probes resolve on the first PulloverTick and every
assertion it could make needs a live stop — so there is
no truthful line to add, and none was invented.

### 18.6 Hardware check

One stop exercises the whole layer:

1. **Boot.** selftest.txt unchanged: `passed=8 failed=0`,
   PHASE1 PASS, PHASE2 PASS.
2. **Stop a car**, let it reach Stopped, walk to the
   window (prompt as in §17), open the menu (D-pad Right
   or LB + Up): the Pullover page now runs to **18 rows**;
   the last is **Order Out**.
3. **Order Out** (A, at the window): feed "Driver ordered
   out"; the driver climbs out and **stands by the car**
   — he does not wander, is not warped back in, and the
   car stays put. A "Ped" tab has joined the page cycle.
4. **Walk to him**: the prompt stands ("Speak with
   driver"); **D-pad Right opens directly on the STOP PED
   page** — not the Pullover page. (At the car before
   ordering out, the same press still opens Pullover —
   the two contexts by seat state.)
5. **Readout + ID**: if you requested ID at the window,
   it shows here already; if not, **Request ID** here
   works and also populates the Pullover page's rows.
   From a few metres away both refuse with "stand by the
   driver".
6. **Questions**: cycle the Question row (Licence /
   Destination / Drinking) and ask each — one answer line
   per press; the licence answer matches the readout's
   licence state.
7. **Tests agree**: run the **Breathalyzer** twice — the
   same reading both times; the **Drug Swab** twice —
   the same result; and if either is positive, the
   Drinking answer should have admitted to something.
   stations.txt gains one `breathalyzer …` / `drugswab …`
   line per executed test.
8. **Frisk** a few times: "nothing found" until a find
   lands, then the same find on every later press.
   Walk to the **car** with the menu still open and run
   **Search Vehicle**: a result posts; a second press
   says "Vehicle already searched". From beside the
   driver it refuses: "stand by the vehicle".
9. **End the stop** (Pullover page → End Stop): the
   driver is released **on foot** where he stands, both
   blips go with the stop (§13.2 invariant), and D-pad
   Right at any door away from stops toggles DoorLock
   exactly as before.

Files back: **lspdnx-stations.txt** (the `orderout`,
`breathalyzer`, `drugswab`, `frisk`, `vehsearch` lines) +
**lspdnx-selftest.txt**, as usual.

## 19. Addendum — Traffic Policer: offences, tests, vehicle record (2026-10-18, twelfth build)

StarkillerVv's pick (2026-10-18 15:41): "Traffic Policer
offences + tests" — the second addon layer, on the proven
core + walk-up (§17) + Stop The Ped (§18) stack. Three parts:
a real citation flow replacing §17's generic Ticket row, the
vehicle record (insurance / registration), and Traffic
Policer's test placement. §14's doctrine is untouched; §15's
roll and §16's counting are unchanged.

### 19.1 The offence table

Fifteen offences, a static table in code. The offence id IS
the table index: it is the `EV_OFFENCE` journal value and the
selection bitmask's bit.

| # | Offence | Fine | How known |
|---|---------|------|-----------|
| 0 | Speeding - Under 15 Over | $100 | asserted |
| 1 | Speeding - 15 to 30 Over | $200 | asserted |
| 2 | Speeding - 30+ Over | $350 | asserted |
| 3 | Running a Red Light | $150 | asserted |
| 4 | Careless Driving | $200 | asserted |
| 5 | Reckless Driving | $400 | asserted |
| 6 | No Seatbelt | $75 | asserted |
| 7 | Using a Mobile Phone | $150 | asserted |
| 8 | DUI - Alcohol | $750 | detected: breathalyzer over limit |
| 9 | DUI - Drugs | $750 | detected: drug swab positive |
| 10 | Driving Unlicensed | $300 | detected: licence state None/Unlicensed |
| 11 | Expired Licence | $150 | detected: licence state Expired |
| 12 | Driving While Suspended | $500 | detected: licence state Suspended |
| 13 | No Insurance | $400 | detected: vehicle record |
| 14 | Expired Registration | $150 | detected: vehicle record |

Sources, mined before invented:

- **LSPDFR 0.4.9 core (the decomp corpus): NO offence or
  citation table exists in it** — its Persona carries only a
  Citations count. Nothing to take.
- **The original LSPDNX:** a citation is a flat
  **$150** with no offences at all (its ticket proc takes a
  bare amount; radar lock and ped ticket both use 150). That
  $150 is the scale anchor for the fines above.
- **Traffic Policer (Albo1125):** the reference SHAPE for the
  set — speeding in tiers, red light, careless/reckless, DUI
  alcohol/drugs, the licence family, no insurance, expired
  registration, seatbelt, phone. Its own fines are
  user-configured in its .ini, so none are quoted; the fines
  here are set on the original's $150 scale by severity
  (minor ~$75–150, mid $200–400, serious $500–750).

Fines are citation data recorded against the driver — no
wallet or money mechanics exist for peds on this stack.

### 19.2 Picker and issue UX

- **Offence row** (both interaction pages): Left/Right cycles
  the table; the value renders `* ` prefix when the offence is
  on this stop's citation, the offence name + fine, and a
  trailing ` !` when this stop's evidence has detected it.
  A toggles the current offence in/out of the selection.
- **Issue Ticket row**: value is the running total (`$<total>`
  plus a count when more than one is picked), "Select
  offences" when the selection is empty, "Issued" once spent.
- Selection state is a per-stop bitmask (+ the picker index)
  in the Pullover struct, zeroed at StopBegin/StopEnd.
- **Issuing requires**: the page's context, ID requested
  (§17's rule stands), ≥1 offence selected, and the
  one-citation guard (`ticketIssued`, §17) unspent. Effect,
  in order: persona **Citations +1 (ONE citation however many
  offences)** → `EV_TICKET` as §17 fired it → **one
  `EV_OFFENCE` = 14 per offence** (a = offence id, b = driver
  ped) → feed "Citation issued - $<total>" → stations.txt
  `ticket target=<model> citations=<n> offences=<k> total=$<t>
  names=<short;...>` line. The selection then clears and the
  picker is spent for the stop; a second issue is refused.

One shared core serves both pages (`StopIssueTicketCore` /
`StopToggleOffenceCore`); each page's wrappers pass their own
context verdict and refusal line, the §17/§18 pattern — so a
citation is issuable at the window AND after Order Out, when
the window context is gone.

### 19.3 Detected vs asserted

Asserted offences (0–7) are the officer's own observation and
can always be added. Detected offences (8–14) need their
evidence in THIS stop; detection only MARKS the picker (`!`)
— nothing auto-issues. Adding a detected offence without its
evidence is refused with a feed line naming the gap:
"DUI - Alcohol - run a breathalyzer first" (or "- not over
the limit"), "DUI - Drugs - run a drug swab first", licence
family: "Request ID first" / "- not on his licence", record
family likewise. Evidence sources: the persona's licence
state (read at ID), this stop's breathalyzer (BAC ≥ 0.08 —
the stop-scoped impairment state, whichever page ran the
test) and drug swab, and the vehicle record below.

**Custody seam:** a DUI detection is ticket-only in v1. No
arrest path opens here — Custody owns arrests; the offences
only cite.

### 19.4 The vehicle record

A per-stop roll, made ONCE at the Request ID reveal (the
moment the stop learns it — same discipline as §18's
impairment roll at the first test), stop-scoped thereafter:
**insurance valid ~85%, registration valid ~90%**,
independent. Fail-safe matches §18: without the RNG probe the
record reads all-valid. Two readout rows (Insurance:
Valid/None; Registration: Valid/Expired) join the shared
readout implementation behind the same "Not requested" gate;
their invalid states feed offences 13/14's detection.

### 19.5 Page pressure — what the chrome math forced

The panel chrome honestly caps at **19 rows**: the bottom
lands at 0.185 + (n−1)·0.040 + 0.090, so n=19 → 0.995 and
n=20 puts the footer baseline at 1.011, off-screen.
`kMenuMaxDisplayRows` was raised 18 → 19 — as far as the math
supports, no further.

Priority order was offences > record readouts > window tests,
and the outcome is:

- **Stopped Pullover page: 19 rows** — 10 core + 9 walk-up
  (5 readouts, Request ID, Offence, Issue Ticket, Order Out).
  The offences fit in full at the window.
- **Window tests CUT, and the record readouts are ped-page
  only.** Traffic Policer runs its tests at the window; this
  panel has no honest room for two more rows at the window,
  so the Breathalyzer / Drug Swab rows stay where §18 put
  them — the ped page. The DUI offences read the same
  stop-scoped test state whichever page runs the test; in
  this build that page is the ped page. The detection
  markers (`!`) DO show in the picker on both pages.
- **Ped page: 14 rows** — all 7 readouts (incl. Insurance /
  Registration), Request ID, Question, Breathalyzer, Drug
  Swab, Frisk, Offence, Issue Ticket. (§18's Search Vehicle
  row left this page in §20, which is part of the room.)

**Superseded in part by §21 (2026-10-18, later build).** The
split of the two crowded pages into subpages restored BOTH
cuts on the window side: the Insurance / Registration
readouts and the window Breathalyzer / Drug Swab rows now
live on the traffic stop menu's Driver subpage, on the same
shared readout/test cores (stop-scoped state, as above). The
account above stands as the record of why they were cut;
§21 is the current layout. The ped side also changed: the
ped page's tests and citation pair moved to its Tests
subpage.

### 19.6 Journal and counting

- New additive event **EV_OFFENCE = 14** (api.h): one per
  offence on an issued citation, a = offence id, b = driver
  ped. `EV_TICKET` fires exactly as §17.
- Counting unchanged: TimesStopped stays the §15/§16 arrival
  count; Citations is +1 per issued citation, never per
  offence.
- **Zero new game natives in §19** — tables, the existing RNG
  probe, the journal and the menu only.

### 19.7 Hardware check

1. **Boot.** selftest.txt unchanged: `passed=8 failed=0`.
2. **Window flow.** Stop a car; at the window request ID:
   pick two asserted offences on the Offence row (Left/Right
   to cycle, A to add — each shows the `* ` marker), Issue
   Ticket shows the summed total → A: feed "Citation issued -
   $<total>", stations.txt gains the `ticket …` line with both
   names and the total, and the driver's Citations readout is
   +1 only. A second Issue is refused.
3. **Detected licence offence.** On a driver whose licence
   readout is Unlicensed/None (or Expired/Suspended), the
   matching offence shows `!` in the picker before any test;
   adding a licence offence that does NOT match is refused.
4. **Ped page.** Order Out, walk to the driver: the readout
   now shows **Insurance** and **Registration** rows (behind
   ID, as at the window — if ID was requested at the window
   they show here already). Run the **Breathalyzer**: on an
   over-limit driver, "DUI - Alcohol" shows `!` in the picker
   on BOTH pages; adding it before any test is refused with
   the "run a breathalyzer first" line. Same for a
   swab-positive driver and "DUI - Drugs". Issue the citation
   from the ped page — same feed, same stations.txt line.
5. An invalid-record driver shows No Insurance / Expired
   Registration detected in the picker after ID.

Files back: **lspdnx-stations.txt** (the `ticket …` lines) +
**lspdnx-selftest.txt**.

## 20. Addendum — the vehicle context menu (2026-10-18, twelfth build)

StarkillerVv's spec, sent mid-build and corrected twice by
him (15:48 → 15:51; the final form is what shipped): standing
by the stop car, **D-pad Right + A** opens **Stop The Ped's
actual vehicle context menu** (his STP v4.8.1.0 reference).
This section amends §18: the ped-page Search Vehicle row is
removed and the near-car gate moved here — the search itself,
its item table and its record-keeping family are §18's.

### 20.1 The Vehicle page and the combo

- New page 5 (tab "Vehicle", title "LSPDNX - VEHICLE"), cycle
  membership: stop active + phase Stopped. Rows, verbatim
  from his reference: **Search The Vehicle / Request Tow
  Service / Call Vehicle Insurance** (see 20.4 for the other
  two STP entries).
- **Context** (`StopSearchContext`): phase Stopped + officer
  ON FOOT + within 3.0 m of the stop vehicle + not placing +
  no fleet test. While it holds (menu closed), the standing
  prompt in §17's pattern reads "~INPUT_FRONTEND_RIGHT~ + A
  Vehicle menu".
- **The combo problem**: at the car, the §17/§18 plain-Right
  openers overlap the zone spatially — the window is part of
  the car, and they fire on Right's edge. **Resolution:**
  inside the zone, Right's edge ARMS a 250 ms combo window
  (`kStopComboWindowMs`, tunable) instead of opening. A
  (disabled-aware accept read) inside the window opens the
  Vehicle page and the plain opener never fires; if the
  window lapses, the deferred plain opener fires if its
  context still holds. Outside the zone the plain openers are
  instant, byte-for-byte as §17/§18 built them. DoorLock's
  yield extends over the arm window exactly as over the other
  stop contexts. **The ~250 ms defer on plain opens near the
  car is deliberate — it is the price of the combo, paid only
  inside the zone.**
- The DLS press machine is untouched: the binding is Right +
  A (an earlier Left + B draft was dropped at his correction
  before it shipped; no D-pad Left consumption exists).

### 20.2 Search The Vehicle — the compartment sub-page

Row 1 opens page 6 (tab "Search", title "LSPDNX - SEARCH"):
**Driver Seat / Front Passenger / Rear Seats / Glovebox /
Trunk**, one search each. Row value: "Not searched" → "Clean"
or the found item's name. Per-area state lives in the
Pullover struct (searched/found bitmasks + per-area item),
zeroed at StopBegin/StopEnd. Rolls are independent per area
at **20%** (§18's whole-car roll was 40% for its one search;
five areas at 20% keep a full search lively without making
every compartment dirty), finds drawn from §18's item table,
one find max per area. Actions gate on the officer being on
foot near the car at press time, §17-style refusal lines; a
re-press of a searched area answers "Already searched".

Journal/log: **EV_VEHICLE_SEARCH (13) per EXECUTED area
search** — the §18 result contract is extended to encode the
area: **b = area·2 + found** (api.h comment updated; §18's
doc is amended by this note) — and stations.txt gains one
line per area search: `vehsearch target=<model> area=<name>
result=clean|found item=<item>`.

### 20.3 Request Tow Service / Call Vehicle Insurance

One service machinery, two responders (tow = `towtruck`,
insurance = `flatbed`, one `s_m_m_trucker_01` driver each):

- **Gate**: the driver must be OUT of the car (orderedOut),
  else refused — "Tow - order the driver out first". One
  active call per stop.
- **Flow**: feed confirmation → staged model load (5 s
  deadline, the garage's discipline) → spawn ~70 m behind the
  stop car → drive to a point 9 m behind it (arrival
  watchdog — see the 2026-10-20 note below) →
  2.5 s pause → **handover** → responder departs (drive
  wander) and is released past 130 m or after 40 s.
- **Handover**: the TOW take is a real attach —
  `ATTACH_VEHICLE_TO_TOW_TRUCK` verifies in dev_ng
  (commands_vehicle.sch:3465, 0xad0c529621854370) AND MG ships
  a call site (its tow-hook feature, features_main.sch:
  `(truck, towed, -1, <<0.0, -1.5, 0.0>>)`), so the towtruck
  leaves with the car on its hook using MG's exact arguments.
  The INSURANCE take is a delete-in-place ("loaded") — the
  verified call site is a tow hook, not a flatbed load. A
  responder that is still stuck after the watchdog's
  relocates completes the handover in place (delete) as the
  last resort rather than soft-locking the stop; if
  the attach probe is missing the tow falls back to the same
  delete.
- The stop then ENDS through StopEnd with the service's own
  end reason — **`towed` (6)** / **`insurance` (7)**, spelled
  so in stations.txt — and the driver is released ON FOOT by
  the normal teardown (a taxi service is out of scope). If
  the player ends the stop manually mid-service, StopEnd
  tears the call down (responder released, nothing keeps
  ticking); a responder already departing survives its stop
  and finishes its despawn under the service tick — the
  service state lives OUTSIDE the Pullover struct for exactly
  that reason.
- Insurance flavor, cheap only: if this stop's §19 vehicle
  record says the policy is not in force, the confirmation
  feed and the log line say so ("policy not in force"). No
  gate.
- Models verified as JOAAT hashes against the SDK table:
  towtruck 0xB12314E0, flatbed 0x50B0215A, s_m_m_trucker_01
  0x59511A6C; driver ped type CIVMALE (dev_ng PEDTYPE 4).
  §20's only new native calls are ATTACH_VEHICLE_TO_TOW_TRUCK
  and CREATE_PED_INSIDE_VEHICLE (the latter with shipped
  call sites in the original's own the original — e.g.
  the original, lines 511, same seat and network/script flags); everything
  else reuses the garage/stop probe sets. (Citation corrected
  by the 2026-10-18 audit: an earlier draft of this paragraph
  said "callouts"; the call sites are in the original.)
- **Arrival reliability (2026-10-20, tow audit — register
  G-14)**: the enroute leg no longer runs on a flat 45 s
  clock (it fired on a truck closing slowly, and a wedged
  truck sat the whole 45 s before the handover faked the
  tow in place — the car deleted with no truck present).
  The leg is judged on distance progress, the transport
  machine's pattern and numbers: beating the best-so-far
  distance to the handover point by ≥ 5 m restarts an 18 s
  window. A stuck window RELOCATES the same truck (it
  carries nothing; its handles stay valid) to the vehicle
  node nearest the target car and re-drives — at most 2
  node relocates, then one fallback placement at the
  handover point itself; a further stuck window completes
  in place as the last resort, and a 120 s absolute
  backstop bounds the leg overall. Each relocate posts one
  feed line ("Tow truck re-routed" / "Insurance
  re-routed"). A target that vanishes mid-drive now ends
  the call at the enroute stage too (release + forget — the
  Load stage's existing case), instead of the truck
  reporting a tow that never happened. The machine also
  gained stage lines on the request's own stations.txt
  channel (`service=tow stage=enroute` / `reroute n=1|2` /
  `fallback` / `handover arrived=0|1` / `fail
  reason=responder|target` / `released`) — before this
  round the request line was the only line it ever wrote.

### 20.4 The traffic pair — parked

Slow Down Traffic / Stop Traffic are OUT at StarkillerVv's
word (2026-10-18 15:55: "forget traffic control for now") —
no rows, no mechanism. Parked, not killed: it is the same
open problem as traffic yielding (no verified local
traffic-control native on this port).

### 20.5 Hardware check

1. **Combo.** Stop a car, order the driver out, stand by the
   car: the prompt offers Right + A. Press Right then A
   quickly: the **Vehicle page** opens and the plain
   window/ped menu does NOT. Press Right alone by the car:
   the plain menu opens after a short beat (~250 ms — the
   deliberate defer). Away from the car, Right opens
   instantly as before, and DoorLock still owns Right at
   doors away from stops.
2. **Search.** Search The Vehicle → search two areas: the
   results stick on the rows, journal/log lines land
   (`vehsearch … area=…` in stations.txt); re-press a
   searched area: "Already searched". From beside the driver
   (away from the car) the combo does nothing.
3. **Tow.** With the driver out, Request Tow Service: feed
   confirmation; the towtruck drives in, pauses behind the
   car, and departs **with the car on its hook**; the stop
   ends — stations.txt end line reads `towed` — and the
   driver is left standing on foot. Before Order Out, the
   row refuses: "Tow - order the driver out first".
4. **Insurance.** Same flow with the flatbed: the car is
   loaded (gone after the pause), the end line reads
   `insurance`; on an invalid-record stop the confirmation
   names the policy as not in force.
5. **Cleanup.** Start a service, then End Stop manually
   mid-service: the responder is released and nothing keeps
   ticking (no orphan truck).

Files back: **lspdnx-stations.txt** (the `vehsearch`,
`service=…` and `towed`/`insurance` end lines) +
**lspdnx-selftest.txt**.

### 20.6 Addendum (2026-10-18, later build) — F1 resolved by removal

§20.1's "cycle membership: stop active + phase Stopped" is
superseded. The audit (AUDIT-2026-10-18, flag F1) asked
whether pages 5/6 should sit in the shared LB/RB cycle on
phase alone; StarkillerVv first chose restriction to
contexts (16:59), then escalated (17:13): the Vehicle menu
leaves the main menu entirely and stands as an independent
menu on its own opener. Vehicle availability is now the §20.1
context itself (`StopSearchContext` on the live player), the
Search sub-page rides inside the menu, and the open menu
closes when the context dies. The full structure is §21; the
combo, the prompt, the search and the services above are
unchanged.

## 21. The menu restructure (2026-10-18, thirteenth build)

StarkillerVv's directives, in the order they landed: audit
flag F1 decided — "Restrict Vehicle/Search tabs to their
contexts" (16:59); then "Do the same for stop the ped and add
subpages to fix the rows issue" (17:01); "Also for trafic
stop" (17:02); then the escalation (17:13): **"Vehicle tab,
stop the ped, trafic stop are independent now. No more in the
main menu."** The escalation supersedes the restriction
framing: there is no main-cycle membership left to restrict.
This section is the record of the whole restructure.

### 21.1 The final structure

| Menu | Opener(s) | Pages (LB/RB cycle within the menu only) | Context | Close / lapse |
|---|---|---|---|---|
| **Main** | LB+Up (no stop live) | 0 Duty · 1 DLS · 2 Garage (in-zone) | Garage: inside a garage zone | B or LB+Up closes; leaving the zone drops Garage → Duty |
| **Traffic stop** | LB+Up during a stop; D-pad Right at the window | 3 Pullover · 7 Driver (subpage, Stopped only) | live stop (Pullover membership verified: `StopActive()` = phase ≠ 0 — it never appeared without one) | B closes; **context death closes** — stop ends, or Stopped passes while on Driver |
| **Stop The Ped** | D-pad Right at the ped | 4 Ped · 8 Tests (subpage) | stop Stopped + driver ordered out | B closes; context death closes (stop ends / order-out state lost) |
| **Vehicle** | D-pad Right + A by the stop car | 5 Vehicle · 6 Search (subpage) | `StopSearchContext`: Stopped + on foot + ≤3 m of the stop car | B closes; context death closes (officer walks off, stop ends) |

Rules that follow from the table:

- The main menu's cycle and tab strip name Duty / DLS /
  Garage only. Off-stop, flipping can never surface a stop
  page; mid-stop, LB+Up opens the traffic stop menu, not the
  main menu.
- LB/RB inside an independent menu move only within that
  menu's own pages (`MenuFamilyOf` + `MenuPageInMenu` in
  src/main.cpp — one membership function for MenuSetPage and
  the tab strip, as before). The strip shows the open menu's
  pages only, and only when it has more than one (e.g. the
  traffic stop menu during Pulling-over shows no strip: the
  Driver subpage is not available yet).
- Subpages are reached by their entry rows (the §20
  Vehicle → Search precedent) or by LB/RB within the menu.
  No subpage is a standalone menu; none appears anywhere
  else.
- **Closing an independent menu returns to the game**, never
  to a main-menu page. The old lapse-to-Duty behavior for
  pages 3–6 is replaced by close-on-context-death (MenuTick).
  One consequence to know: pressing End Stop on the Pullover
  page now closes the menu behind the stop on the next tick,
  where the old build dropped to the Duty page.
- This pulls the first installment of his independent-menus
  direction (2026-10-18 16:24) forward: the three stop menus
  split now. Duty-at-the-station / Garage-at-the-garage as
  fully separate menus remain future work on his timing.

### 21.2 The subpage split (the rows fix)

- **Traffic stop menu.** Pullover main page: the 10 core/CP
  rows + (while Stopped) one **Driver** entry row = **11
  rows**. The Driver subpage holds the whole interaction
  block: **13 rows** — 7 readouts, Request ID, Breathalyzer,
  Drug Swab, Offence, Issue Ticket, Order Out.
- **Stop The Ped menu.** Ped main page: 7 readouts, Request
  ID, Question, Frisk + the **Tests & Citation** entry row =
  **11 rows**. The Tests subpage (one combined subpage — the
  DUI pickers belong with the tests that detect them):
  Breathalyzer, Drug Swab, Offence, Issue Ticket = **4
  rows**.
- **Restored (§19.5's cuts, superseded there):** on the
  window side, the Insurance / Registration readouts (the
  Driver subpage runs all 7 readouts through the one shared
  `StopReadoutRow`) and the window Breathalyzer / Drug Swab
  rows (new window forms of the same cores — `StopBreathalyzerCore` / `StopDrugSwabCore`, ped and window wrappers;
  the stop-scoped impairment state means the two forms can
  never disagree, and a test run at the window marks DUI
  detection for both pickers, as §19 designed).
- Every page now sits ≤ 13 rows against the 19-row chrome
  cap — headroom, not at the cap.

### 21.3 Gate invariants

The restructure changed layout and menu membership only. No
gate loosened:

- Every action keeps its §17/§18/§19 press-time context,
  refusing with its existing feed line, whichever page or
  subpage it is pressed from: window actions on the walk-up
  context, ped actions on the ped context, search on the
  near-car gate, services on their own rules.
- Request ID, the offence selection, the ticket guard and
  the impairment/record state are stop-scoped and shared
  across pages exactly as before (§§17–19 implementations
  are the same functions; the tests were factored into
  cores with per-page wrappers, the §19 offence pattern).
- The openers are untouched: the §20 combo arm and its
  ~250 ms deferred plain openers, the DoorLock yields, the
  placement flow (Mark Position still closes the menu into
  placement and cancels back onto the Pullover page).

### 21.4 Hardware check

1. **Main menu.** Off-stop, LB+Up: flipping cycles **Duty /
   DLS / Garage (in zone) only** — no Pullover/Ped/Vehicle
   tabs anywhere. Chrome verdict items from round 2 still
   apply.
2. **Traffic stop menu.** Start a stop; LB+Up (or Right at
   the window) opens it — strip shows Pullover (+ Driver
   once Stopped). Flip to **Driver**: all 7 readouts,
   Request ID works at the window, run the **Breathalyzer
   and Drug Swab at the window** (live again), pick offences,
   Issue Ticket, Order Out — all as §§17–19 describe. The
   Driver entry row on the main page opens the same subpage.
3. **Stop The Ped menu.** After Order Out, Right at the ped:
   strip shows Ped / Tests; main page = readouts, ID,
   Question, Frisk; **Tests & Citation** opens the subpage —
   tests + citation pair, DUI `!` markers present. The Ped
   menu never appears in any other menu's flipping.
4. **Vehicle menu.** Right+A by the car opens it (combo as
   §20); Search The Vehicle leads inside to the Search
   subpage and back; tow/insurance as §20.
5. **Context death closes.** With any stop menu open: end
   the stop underneath it (End Stop, siren-off cancel, walk
   away past the range) — the menu closes to the game, no
   Duty page appears. With the Vehicle menu open, walk away
   from the car — it closes. With the Driver subpage open,
   reposition (phase leaves Stopped) — it closes.
6. **DLS boot (stacked in this build).** Boot feel in the
   first seconds + stations.txt's new line:
   `DLS table: scan=found ms=<n> early=1 blocks=9 tbl=1
   rej=0` expected; one fleet test 16/16 on the new locate
   path.

Files back: **lspdnx-stations.txt** (now carrying the DLS
table line) + **lspdnx-selftest.txt** (+ fleettest if run).

### 21.5 Addendum (2026-10-18 evening) — the window opener read the wrong control group

Symptom (hardware, 19:58, build 15c22c1b): "When im at the
window of a pulled over car, traficstop menu wont open."

The §21 structure is NOT the break. The whole opener chain was
traced end to end — both the instant path (away from the car
zone) and the deferred path (near the car: Right arms the
250 ms §20 combo window, `StopVehicleTick` resolves the lapse
into the plain open) — and the lapse rules in `MenuTick` hold
page 3 while `StopActive()` and page 7 while
`DriverPageAvailable()`, neither of which contradicts
`StopWalkupContext`. The control case settles it: LB+Up during
a stop opened the Pullover menu the same evening (the marker
flows ran through it), so the shared open/close/draw machinery
is innocent.

The break is the PRESS READ. The walk-up and ped ticks read
the press through `CtrlJust` — `IS_CONTROL_JUST_PRESSED(2, ·)`
OR `IS_DISABLED_CONTROL_JUST_PRESSED(2, ·)`, **group 2 only**.
The original script — hardware-proven on this port — reads
its walk-up press as `IS_CONTROL_JUST_PRESSED(PLAYER_CONTROL,
INPUT_FRONTEND_RIGHT)` (the original, lines 622): **group 0** with the
frontend action id; its menu reads ALL navigation via
PLAYER_CONTROL normal + disabled variants, and the original
takes `SET_INPUT_EXCLUSIVE(FRONTEND_CONTROL,
INPUT_FRONTEND_RIGHT)`. On this port the on-foot gameplay
edge reports on group 0; group-2 normal just-pressed does not
deliver it. Everywhere else the gap is masked: menu navigation
runs while capture has the ids DISABLED (the disabled variant
is the operative read, and it works), the DLS press machine
runs in-vehicle, and the horn read (`StopHornJust`) covers
groups 0+2 in both variants. The §§17–20 on-foot reads were
the unmasked cases — and since the arm lives inside the
context-gated plain ticks, a dead press means no arm, no
open, no feedback: a silent no-op, exactly the symptom. The
Right+A vehicle combo was equally dead (nothing ever armed).

Fix: `StopPadJust(action)` — the horn read's proven
four-variant shape (groups 0+2, normal and disabled) — at
exactly three call sites: `StopWalkupTick`'s Right,
`StopPedTick`'s Right, and `StopVehicleTick`'s combo A.
Strictly additive (an OR over both groups), so the paths that
worked keep working. `CtrlJust` itself is unchanged — menu
navigation keeps its current reads.

**Flagged, not fixed:** DoorLock's toggle read is the same
group-2-only form (`CtrlJust(kCtrlRight)`), and DoorLock has
never logged a toggle on hardware ("DoorLock toggles: (none
yet)" in every stations.txt). Same latent exposure, different
feature — left alone in this defect build, named here for a
separate call.

### 21.6 Addendum (2026-10-18 late) — the action gates were evaluating the context with ped = 0

Retest verdict on the §21.5 build (71e2a390, hardware 20:36):
the window STILL fails, and the new symptom reframes it —
"if i request id with it at the drivers window, it says im
not at the window". The LB+Up-opened traffic menu works (it
opens, it draws, its rows activate); only its ACTIONS refuse.
The stations.txt captured mid-stop clears the rest of the
field: `start … via=horn` and two `scenario=comply` lines
(initial arrival, then the marker reposition's) prove the
stop reached phase 2 and held it, so phase reachability —
slope arrival and the §22 marker gate included — is
innocent. §21.5's press-read fix was real but it was never
the whole story; this addendum supersedes it as the
explanation for the action refusals.

**The root: unspecified argument evaluation order at the
inline context call sites.** Thirteen stop-action wrappers
were written in the inline form

    Ped ped = 0;
    ... StopWalkupContext(ped, PlayerReady(ped)) ...

`PlayerReady(Ped&)` both fills `ped` (its out-parameter) and
returns the ready flag, and the call passes `ped` and that
call as the context's two arguments. C++ leaves the order in
which the arguments are evaluated unspecified
(indeterminately sequenced): a compiler may read the plain
`ped` argument before — or after — the `PlayerReady(ped)`
call beside it. This compiler reads it FIRST. Verified in
the compiled 71e2a390 binary, not inferred: at every inline
site the sequence is `str wzr,[sp,#ped]` →
`bl PlayerReady` → `mov w1,w0` (the ready flag) →
**`mov w0,#0`** → `bl StopWalkupContext` — the context
receives entity 0 as the "officer". With ped = 0 the terms
degrade exactly as observed: `GET_VEHICLE_PED_IS_IN(0)`
returns 0, so the on-foot term spuriously passes, and
`GET_ENTITY_COORDS(0)` returns the world origin, so the
officer-to-driver distance is the distance from the origin
to wherever the stop is — thousands of metres, never within
3.0 m. The context is false at every window, however the
officer stands. The consumers that were written in the
sequenced form — `PulloverTick`'s locals feeding the plain
ticks, `StopWalkupHolds`/`StopPedHolds` — compile to a
reload of the ped slot after the `PlayerReady` call and were
never affected; the compiled `StopWalkupContext` itself is
faithful to the source term for term (phase, orderedOut,
driver existence, vehIn probe, on-foot, padded-Vector3
dx²+dy² ≤ 3.0 — all verified in the disassembly).

The census (source → binary, all `mov w0,#0` sites):
6 window actions — `StopRequestId`, `StopOrderOut`,
`StopBreathalyzerWindow`, `StopDrugSwabWindow`,
`StopToggleOffence`, `StopIssueTicket`; 7 ped actions —
the ped `StopRequestIdCore` call, `StopAskQuestion`,
`StopFrisk`, `StopBreathalyzer`, `StopDrugSwab`,
`StopToggleOffencePed`, `StopIssueTicketPed`. Two more
sites share the pattern outside the §17–19 wrappers and are
fixed with them: `VehiclePageAvailable` (its context was
always false, so the Vehicle/Search pages could never
satisfy MenuTick's lapse rule) and `StopSearchArea`'s
near-car gate. 15 sites in total, one pattern.

Why the menu itself opened for him: page 3's membership and
MenuTick's lapse never consult the walk-up context — only
the actions do. LB+Up → menu on the Pullover page → A on
Request ID → `StopRequestId` → context(0, ready) → refusal
line. The trace closes with no residue.

Scope honesty for the tick symptoms (no prompt, Right does
not open): the tick-side evaluations — the prompt gate in
`StopWalkupTick`/`StopPedTick`, the arm, the lapse
re-evaluation in `StopVehicleTick` — were re-verified in
the compiled binary and carry the real ped (register-held
`PulloverTick` locals); the §21.5 press read replicates the
original's proven (PLAYER_CONTROL = group 0, id 190) read
(dev_ng commands_pad.sch). The one extra gate on the prompt
alone is the `g_sn` help-probe pair, which suppresses it
silently by design (§17). This build therefore changes NO
tick code: if the retest still shows a dead opener with the
actions now working at the same window (which proves the
live context true in that exact spot), the residue stands
isolated in the press/arm path and is chased from there —
it is not the context, and it is not this defect.

**Fix.** All 15 sites sequenced — `const bool ready =
PlayerReady(ped);` computed before the context call, the
context receiving `(ped, ready)` — the form the ticks
already used. A caller-discipline comment at
`StopWalkupContext` names the trap for every future
wrapper. Post-build binary census: 19 context call sites
(9 walk-up + 10 ped), ZERO with a zeroed argument register;
every former inline site now reloads the ped slot after
`PlayerReady`, byte-pattern-identical to the always-correct
`*Holds` readers.

**Self-test anomaly from the same boot — flagged, not
fixed.** His selftest read `passed=7 failed=1` with every
printed line OK and both PHASE tails PASS. Mechanism: the
stages 0–2 checks (the API round-trips — API_VERSION,
SET_AGENCY/GET_AGENCY, the EV_AGENCY_CHANGED journal scan,
PERSONA_ENSURE, the license/citation round-trips) count
into the headline `passed`/`failed` ONLY; every printed
line is built from report fields fed by the `Check1`/
`Check2` phase counters, and the PASS tails key off
`p1Fail`/`p2Fail` — so a stage 0–2 failure contradicts
nothing on the page. By elimination the license check
cannot be the failure (the generator at PersonaGenerate
yields only {2,3,4}); the timing-sensitive remainder is
the agency pair (the queued SET_AGENCY landing vs the
stage-1 reads, and the 32-entry journal scan evicting
EV_AGENCY_CHANGED on a busy boot) — named as the prime
candidate, not proven from the file. A counted check that
can fail invisibly is a diagnostic defect: the boot file
must attribute every counted failure to a line. Fixing it
properly (per-check lines for stages 0–2) exceeds a
one-word change and is flagged here for its own build.

**Build:** 245,760 B, SHA256
`946b29491cd0b69f7270716591d08ee9b5ba9671be87a3c2a8af0d4bf4729c09`,
ModuleId `66db83d85156e2975bd456cd7131fb8ab6ce6be1` —
fingerprint audit 5/5, signature audit PASS, post-checks
PASS, two consecutive byte-identical rebuilds (supersedes
71e2a390).

**Retest.** One stop on flat ground and (because his
failing flow had one) one after a marker reposition:
stand at the driver's window — prompt or not, press A on
Request ID in the LB+Up menu: the ID must reveal, not
refuse. Then Order Out from the window, walk to the ped,
and Request ID / Question / a test on the ped menu (the
ped family carried the same defect). By the car:
Right+A must open the Vehicle menu and it must STAY open;
Search a compartment. D-pad Right at the window remains
the open question the build deliberately did not touch —
report whether it opens now; either answer discriminates
the residue (opens → the arm/lapse was starved by the
same broken availability web; still dead → press/arm path,
chased next with that isolation proven).

## 22. Mark Position — drive-to-the-point + visual retirement (2026-10-18 evening)

Symptom (hardware, 19:53, build 15c22c1b): "Mark position is
messy.. Car will not drive to it, vehicle stops way before..
and marker still there after vehicle stopped." Evidence
update (19:56): the failed test was on a **ramp** — "I think
the mark position failed because i was on a ramp..?"

### 22.1 Root cause — two layers, both in the send

1. **The send reused the core's delegated park.**
   `StopPlaceConfirm` → `StopEnterParking(kParkMarker)` →
   `StopReissuePark` → `StopTaskParkAt`, which issues
   `TASK_VEHICLE_PARK` with the marker as the hint point.
   That task is a parking-spot seeker: it picks its own
   placement near the hint and gives up early anywhere no
   valid spot exists — an incline above all. The 20.0f
   argument is **ToleranceDegrees** (heading tolerance, per
   dev_ng commands_task.sch) — NOT a distance radius, so
   tightening it was never an available fix. The original
   has no precise-point recipe to copy: its `CP_SET_LOCATION`
   just re-runs the delegated pull-over.
2. **Phase-1 arrival was distance-blind for every park
   kind.** Arrival = speed <0.5 m/s for 2 consecutive
   supervision samples AND >2 s since the park was tasked —
   with no comparison of the car's position to markX/Y/Z
   anywhere. The task's give-up was therefore sealed as a
   successful arrival, up to the full 40 m placement radius
   short of the point.

Honest scope note: on flat roads the delegation often lands
near the point, which is why the path LOOKED sound — but the
guarantee never existed on the flat either, and on the ramp
(the reported case) it failed outright. The fix below makes
the marker kind exact everywhere rather than patching only
the slope.

### 22.2 The fix (marker-kind-scoped; five edits)

- **`StopDriveToMarker()`**: `TASK_VEHICLE_DRIVE_TO_COORD`
  to the stored point, in the CP layer's own proven shape —
  follow-on-foot's speed (8.0 m/s), mimic's driving flags
  (36 = swerve-around-cars | steer-around-objects), stop
  range 2.0/4.0 — with `StopTaskParkAt`-identical bookkeeping
  (parkX/Y/Z = the marker, `lastDistToPark`, `taskedAt`,
  `stillChecks = 0`). If the drive-to-coord probe is missing
  it falls back to the old park call, so the send can never
  be lost outright.
- **`StopReissuePark()` marker branch** routes to
  `StopDriveToMarker`; the core and behind-officer paths are
  untouched (call graph re-verified by grep).
- **Arrival gate**: for the marker kind, stillness counts
  only within `kMarkerArriveDist = 3.0 m` of the stored
  point; outside it, `stillChecks` resets and the inherited
  machinery gets its say — the 6 s no-progress re-task
  re-issues the drive, and the 25 s timeout settles where
  the car sits (`StopHardStop`) as the slope fallback.
- **Slope settling** rides the existing Stopped hold
  (per-tick `SET_VEHICLE_FORWARD_SPEED 0` + TEMPACT_WAIT
  refresh — the brake hold that already keeps core stops
  parked on grades). A car that creeps on the grade fails
  stillness honestly and is re-driven; worst case it
  hard-stops into the same hold. Heading ends as the drive
  leaves it (facing travel direction) — no heading snap, a
  documented choice.
- Placement mode, the core delegation, and follow/mimic are
  untouched.

### 22.3 Symptom 2 — the standing visual never retired

`StopCpTick` drew the pillar/ring whenever `cpMode` was
Marker — phase 1 (en route) and phase 2 (arrived) alike, for
the stop's whole life. The stored point itself has real
consumers and stays: hold-horn re-park (`dest=marker`),
placement re-seed at `StopPlaceBegin`, and the `markBlip`
map blip (whose lifecycle is unchanged — a deliberate scope
call). Only the draw retires: the standing marker now draws
**only while phase == 1**; arrival or a hard-stop settle
retires the pillar/ring, and a horn re-park re-enters phase 1
so the visual returns for that drive and retires again.

### 22.4 Retest

Place the marker ~25 m ahead on a flat road, once on a
shoulder, and once on a ramp: the car should drive to the
point and settle on it in all three; the pillar/ring is gone
once stopped; hold-horn re-park still targets the stored
point (pillar returns for that drive, retires on arrival).

## 23. Blip census re-run, stop-log ring, latch verdict (2026-10-18 evening)

### 23.1 The census

Every `ADD_BLIP_*` in src/main.cpp:

| Creator | Kind | Owner field | Removal path |
|---|---|---|---|
| Station keeper (~2924) | coord | keeper table | persistent by design — not stop-orbit |
| `StopBegin` (~9258) | entity (target car) | `s.blip` | `StopEnd` → `StopRemoveBlip` |
| `StopPlaceConfirm` (~9853) | coord (marker) | `s.markBlip` | `StopEnd` / `StopCpClearMarker` → `StopRemoveBlip` |

Nothing else creates a blip: the §20 tow/insurance service
creates NO blip (the responders are unblipped), scenario/flee
create none, garage and fleet test create none. Exactly two
stop-owned blips exist.

Removal path re-verified: `s.phase = 0` is assigned at exactly
one site — inside `StopEnd`; every end (End Stop row,
siren-off, target lost, drove-off, duty, fled, towed,
insurance) funnels through it, and between its `phase == 0`
guard and the removals there is no early return.
`StopRemoveBlip` runs for `s.markBlip` then `s.blip`, with
remove → zero → `DOES_BLIP_EXIST` verify + bounded re-issue.
The probe hashes were re-verified character-for-character
against the SDK wrappers: REMOVE_BLIP `0xffd8eb5462b07b59` ✓,
DOES_BLIP_EXIST `0x12dd4a0b247d9b4d` ✓ — removal IS attempted,
with the right natives.

### 23.2 The gap found, and the hardening

The invariant held in code — but the verification's tail was
silent: if a blip still existed after the 3 retries,
`StopRemoveBlip` gave up without a trace, making a refused
removal indistinguishable from success in every log. Two
hardening edits close the discipline:

1. A blip still reported after the retries now logs
   **`blip stuck after remove`** into the stop log. Tonight's
   retest can therefore convict or clear the removal native
   itself: a survivor WITH that line = the game refused the
   removal (next step is a removal-mechanism probe); a
   survivor WITHOUT it = the blip is not one of the two the
   stop creates.
2. `StopBegin` sweeps a stored handle through
   `StopRemoveBlip` before overwriting it — the
   overwrite-orphan class (a second blip created while a
   stored handle was dropped un-removed) is closed by
   construction; after any proper `StopEnd` the sweep is a
   no-op.

The invariant, restated: **when `StopEnd` returns, no blip
the stop or its services created exists** — and as of this
build, any breach of it leaves a line in stations.txt.

### 23.3 The latch/logging audit (his fresh stations.txt)

His on-duty session file showed FOUR `target=`/`lost target=`
pairs, ZERO `start`/`end` lines, and persona `stops=0` — while
stops demonstrably happened. Verdicts:

- **(a) The pairs are by design, not a latch failure.** The
  pairs are §9's sticky-acquisition logging (acquire on cone
  entry, lost on grace expiry); cruising on duty at stage 3
  churns them past every car. The latch itself traces clean:
  gesture window (3 s) + held sticky target +
  `StopCandidate` revalidation → `StopBegin`, which has
  exactly one call site.
- **(b) `start`/`end` lines ARE written by this build**
  (`StopLogStart` at `StopBegin`'s tail, `StopLogEnd` inside
  `StopEnd`, flushed via `g_stationLogDirty` →
  `SaveStationLog`) — but the ring they share with ALL stop
  events was **8 lines**, so later acquire/lost churn evicted
  them before the file was read. That is the logging
  regression: not missing lines, an undersized ring. Fixed:
  `kStopLogEntries` 8 → **32**.
- **(c) Persona `stops=0` is a snapshot artifact.** The
  selftest file is written at self-test completion and on
  DLS-diag updates — early-session events; its persona line
  reflects that moment. Stops counted later never retro-appear
  in it. Not a counting failure.

No fourth defect. The one fix from this audit is the ring
size, above.


## 21.7 Addendum (2026-10-18 late) — the window branches, closed as far as static evidence reaches

Prompted by his 21:06 screenshot — officer at the driver's
window of a stopped Stanier, the traffic menu open on the
DRIVER subpage, Request ID highlighted, the feed showing
"Request ID - step to the driver's window", no prompt at the
window, "still the same". It was not established whether the
screenshot was taken on build 71e2a390 (which carries the
§21.6 evaluation-order defect — the refusal fully explained
there) or on the fixed 946b2949 delivered minutes before.
Both branches were prepared against the 946b2949 binary and
source; his installed-.nro hash check settles which branch
the screenshot belongs to, and the fix below is correct
under both.

### Branch A — the context, re-derived from the compiled binary

`StopWalkupContext` in plugin.elf (0xe080) is byte-faithful
to source, term by term:

1. `ready && g_stop.phase == 2`.
2. `s.orderedOut` clear.
3. `s.driver != 0` and `DOES_ENTITY_EXIST(s.driver)`
   (0xe5965cdf24f93a9f). The handle's provenance: StopBegin's
   `vd`, from `StopCandidate` =
   `VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1, false)` at the
   latch tick, existence- and death-checked there. The live
   seat occupant, not a snapshot.
4. `g_p2n.vehIn` (probe of GET_VEHICLE_PED_IS_IN,
   0xb3ff0049c1fd38ec) present.
5. On-foot: `GET_VEHICLE_PED_IS_IN(officer, false) == 0`.
6. Distance: `GET_ENTITY_COORDS(officer)` vs
   `GET_ENTITY_COORDS(s.driver)` — the driver PED, not the
   vehicle, not a stored point — padded-Vector3 offsets
   (.x@+0, .y@+8), DoorSqrt, `<= 3.0`.

Every native the context consults is `registered: true` in
the host's own native-index.json — the same registry
`nativeIsAvailable` consults. Every term is additionally
cleared by a parallel path or by the screenshot's own state:

- **phase**: the menu's lapse rule runs every tick before
  dispatch (`page == 7 && !DriverPageAvailable()` closes the
  menu; DriverPageAvailable is `phase == 2`). He sat on the
  Driver subpage across many ticks and his A press dispatched
  — phase 2 held at press time.
- **driver**: PulloverTick's active-stop guard re-checks
  `DOES_ENTITY_EXIST(s.driver) && !IS_ENTITY_DEAD` every
  tick and ends the stop as targetlost otherwise. The stop
  lived; the handle is good.
- **orderedOut**: set true at exactly one site (StopOrderOut,
  after its own context check passes); zeroed at StopBegin
  and StopEnd. It cannot be set in a stop whose context never
  passed.
- **vehIn**: the same probe gates the DLS bind path, which
  demonstrably binds and applies on his console.
- **The dispatch**: the Driver subpage's Request ID row
  (row 7) calls the same `StopRequestId()` →
  `StopRequestIdCore(context, ...)` as the Pullover page.
  The refusal string "Request ID - step to the driver's
  window" has exactly ONE source (src/main.cpp), inside
  `StopRequestIdCore`, fed by that bool.
- **The call sites**: all 9 `bl` sites to the context in
  946b2949 carry the sequenced form (ped reloaded after
  PlayerReady) — the §21.6 fix is genuinely in that binary.

Verdict: on 946b2949 no term is statically falsifiable, and
the screenshot is fully and solely explained by 71e2a390.
The one direction not independently hardware-proven is the
`== 0` reading of GET_VEHICLE_PED_IS_IN for an on-foot
officer (the headlight gesture check that would exercise it
is still unreported). Rather than guess at an unproven term,
the window actions now report themselves: the six window
actions (Request ID, Order Out, window Breathalyzer / Drug
Swab, Offence, Issue Ticket) route through
`StopWalkupGate`, which returns StopWalkupContext's verdict
unchanged and, on a refusal, logs the first failing term to
the stop log — `walkup refuse why=<ready|phase|orderedout|
driver|vehprobe|onfoot|dist> dist10=<n>` (distance in
tenths, when the range is the failing term). The ticks and
all other readers keep the plain context. Post-build census:
6/6 gate call sites sequenced in the new binary. If the
window still refuses on the new build, stations.txt names
the term; if it works, the screenshot was 71e2a390 and the
line never fires.

### Branch B — the prompt is not dead by design

The prompt's probe pair (helpBegin 0xa83426f7ceded182,
helpEnd 0x89b545a74f93b1dd) match the SDK wrappers exactly,
and all three natives — BEGIN_TEXT_COMMAND_DISPLAY_HELP,
ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME (0x76db21247ae4e4e2;
the same component native the feed's Notify uses, and feed
lines demonstrably post), END_TEXT_COMMAND_DISPLAY_HELP —
are `registered: true` in native-index.json. The call shape
is the original's hardware-proven standing prompt verbatim,
duration 1 included (the original, lines 1169-1171). The probe gate is
NOT the killer, and no probe fix is warranted. The prompt
posts only after the context returns true (StopWalkupTick
returns early otherwise), so its absence tracks the same
context failure as the actions: a symptom, not a separate
defect. On the fixed build, a true context shows the prompt.

## 24. Addendum (2026-10-18 late) — the release audit: one incomplete let-go, two symptoms

His synthesis (21:09): "Thats why he stays there and doesnt
move after the stop" — the surviving blip and the frozen
driver read as ONE defect: the stop never fully lets go.
The audit built the full attachment list — everything the
stop attaches to the target car and its driver across its
life — and checked StopEnd's teardown against it, line by
line, per end reason.

### The attachment list vs the teardown

| Attached during the stop | Set by | StopEnd unwinds |
|---|---|---|
| Entity blip on the car (`s.blip`) | StopBegin | REMOVE_BLIP + verified retry (§13/§23; graveyard below) |
| Marker coord blip (`s.markBlip`) | StopPlaceConfirm | same |
| Mission entity, vehicle | StopBegin | SET_VEHICLE_AS_NO_LONGER_NEEDED only — no explicit mission-flag clear exists in the codebase; the original's release does the same |
| Mission entity, driver | StopBegin | SET_PED_AS_NO_LONGER_NEEDED only (same note) |
| SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(driver, true) | StopBegin | set false ✓ |
| SET_PED_KEEP_TASK(driver, true) | StopBegin | set false ✓ |
| CLEAR_PED_TASKS at prep | StopBegin | CLEAR_PED_TASKS again at release ✓ |
| TASK_VEHICLE_PARK + TEMPACT_WAIT refresh | supervision | cleared by the release CLEAR_PED_TASKS — but see below |
| Speed pin (SET_VEHICLE_FORWARD_SPEED 0, per tick) | Stopped hold | stops being written; nothing restores speed — the car is at rest anyway |
| Hazards on | StopBegin | both sides off ✓ (two-call pattern) |
| Per-tick re-seat guard | PulloverTick | dies with the phase (StopEnd zeroes it) |
| Persona link | StopBegin | record kept by design (TimesStopped history) |

Every release native's probe constant matches its SDK
wrapper and is registered in native-index.json; the wrapper
forms check out (REMOVE_BLIP takes `Blip*` — the plugin
passes `&h`; SET_PED_AS_NO_LONGER_NEEDED takes `Ped*` —
called with `&d`). StopEnd is a SUPERSET of the original's
LSPDNX_RELEASE_STOP (the original): the original clears tasks
and marks both entities no-longer-needed and does NOT unset
keep-task or the event block; ours unwinds both. No
supervision tick can re-assert after teardown: every
re-assert path is phase-gated and StopEnd is the only writer
of phase 0.

So the teardown is complete on paper — and on hardware the
driver still sits in the released car, and (sometimes) the
blip still shows. The two symptoms do NOT share one missed
unwind: no single line, if fixed, explains both. What they
share is a shape — **the release leaves both systems in a
state only the game can transition out of, and on this port
that transition does not always come**: ambient AI does not
reliably re-adopt a released mission driver, and a blip
removal can be refused inside the tick that issues it. His
reading is right about the cause family (an incomplete
let-go) and the fix is the same shape in both places: the
plugin stops relying on the game's follow-through and
finishes the release itself.

### The per-end table — what each end left the driver with (before this build)

| End | Driver left | Car left |
|---|---|---|
| letgo (End Stop button) | seated, tasks cleared, keep-task off, events unblocked, no-longer-needed — and NO motion task: sits indefinitely (his report) | released, hazards off, blip removed |
| sirenoff | identical to letgo | identical |
| droveoff (>45 m / >80 m) | identical to letgo | identical |
| duty (duty dropped mid-stop) | identical to letgo | identical |
| targetlost | entities failing existence at teardown; release natives skipped by the existence guards | same |
| fled (car) | StopEnd release, THEN the roll's own DRIVE_WANDER on the captured handles — the one end that always drove away | released under the wander |
| fled (foot) | released on foot with TASK_SMART_FLEE_PED — untouched by this change | released |
| towed / insurance | released on foot by design (orderedOut path; the service takes the car) — untouched | taken by the service / deleted in place |

### The fix — the stop's last word is a drive-away

In StopEnd, after the release block, for the four
seated-driver ends (letgo, sirenoff, droveoff, duty), when
the driver exists, the car exists, he was never ordered
out, and he is still seated in the target car
(GET_VEHICLE_PED_IS_IN(driver) == s.veh), the stop issues
`TASK_VEHICLE_DRIVE_WANDER(driver, veh, 30.0, 786469)` —
the flee path's proven call, the original's values
(30.0 on DRIVINGMODE_AVOIDCARS), gated on the driveWander
probe. It is issued AFTER the release, so nothing runs
after it that could clear it, and it is harmless if ambient
AI would have resumed anyway. Excluded by construction:
fled (the roll issues its own wander on the same handles —
no double-issue), towed/insurance (driver out of the car),
targetlost (entities may be gone). Verified in the compiled
binary: TASK_VEHICLE_DRIVE_WANDER now has a call site inside
StopEnd where it had none.

Retest: end a stop with the End Stop button and with a
deliberate siren-off — in both, the driver should pull out
and drive away like ambient traffic.

## 23.1 Addendum (2026-10-18 late) — binary blip census + the graveyard

The §23 census was source-level. Re-run at the BINARY level
on the shipped plugin.elf (hash-chunk census resolved by
nearest symbol): ADD_BLIP_FOR_ENTITY has exactly two sites —
a probe constant in ProbeStopNatives and the ONE real call
in StopBegin. ADD_BLIP_FOR_COORD has four — a probe, the
station keeper's create/recreate pair, and StopPlaceConfirm
(the markBlip). ADD_BLIP_FOR_PICKUP / _FOR_FAKE_WANTED_RADIUS:
zero. **No blip is attached to the driver ped anywhere; no
hidden third stop blip exists** — not in the fleet test, the
garage, DLS, or placement. The wrapper question also closes:
natives.h's REMOVE_BLIP (0xffd8eb5462b07b59) takes `Blip*`
and StopRemoveBlip passes `&h` — the by-handle form is
correct, and DOES_BLIP_EXIST (0x12dd4a0b247d9b4d) verifies
the same handle space; instant handle recycling misleading
the verify would produce a false STUCK (the line without a
visible survivor), never a silent survivor.

What remains is the refused-removal case, and dev_ng offers
exactly one teardown path: REMOVE_BLIP is the only
documented removal (SET_BLIP_DISPLAY hides; it does not
remove, and was not used as a substitute). So the fallback
is retry across time instead of force: **the blip
graveyard**. When StopRemoveBlip's verified attempts still
leave the blip existing, the handle is parked in a fixed
8-slot graveyard (`g_blipGraveyard`); a janitor at the head
of PulloverTick re-walks the slots every 500 ms — a slot
whose blip no longer exists is freed, a slot whose blip
still exists gets REMOVE_BLIP again — for the rest of the
session. The `blip stuck after remove` log line still fires
at the moment of refusal, so his next stations.txt still
discriminates: line present = the game's refusal, now
self-healing; no line and a survivor visible = the survivor
is not one of the stop's two blips (the binary census leaves
nothing else of ours it could be).

## 23.2 Addendum (2026-10-19 late) — the convicted firing + the orphan sweep

§23.1's "self-healing" verdict was too generous, and his
2026-10-19 stations.txt (`lspdnx-stations_35`) convicts it:
two checkpoint stops on the SAME car (`0xc703db5f`) back to
back — the second stop's ring lines read `start …` /
`blip stuck after remove` / `end why=letgo`. Emission order
inside StopEnd is the conviction: StopRemoveBlip runs at
the head of the end (before StopLogEnd), so the stuck line
is the SECOND stop's own end removal being refused inside
its tick — the first stop ended clean. The orphan then
stood on the map next to the NEXT stop's live blip (a third
car, detained right after): **two stop blips at once**, his
report verbatim. An older file (`lspdnx-stations_10`) holds
two more firings of the same diagnostic, each directly
before its `end why=droveoff` line — a recurring StopEnd
refusal, not a one-off. The checkpoint blips are exonerated
(PHASE5 dui homes/cleanup OK in the same session).

Why the §23 machinery could not bound it: the verified
removal is a **single-tick burst** — REMOVE_BLIP plus three
verified retries, all in one frame, all subject to the same
refusal — and after the end, the only retry was the
janitor's one unverified REMOVE_BLIP per 500 ms pass, with
no escalation (dev_ng documents no stronger teardown) and
no bound: a handle whose existence kept reading true was
retried forever, and the stop blip's lifetime was NOT
bounded by its stop. One more hazard the burst era never
guarded: the graveyard keys on raw handle values, and blip
handles are recycled pool values — a fresh ADD_BLIP_* is
never reconciled against the parked set, so a recycled
handle (the same car re-stopped is the prime case) would
leave the janitor removing a LIVE blip every pass. (§23.1
considered recycling only as verify confusion — a false
STUCK — never as a live blip condemned.)

**The remedy (this build):**
- **Orphan sweep at every StopEnd** (`StopBlipOrphanSweep`,
  called at StopEnd's tail on handles captured at its
  entry): pass 1 re-attempts verified removal
  (`StopBlipSweepRemove` — remove, DOES_BLIP_EXIST
  re-check, bounded re-issue) on the finished stop's own
  two handles; pass 2 walks the whole parked set the same
  way. An orphan from any earlier stop therefore gets a
  fresh verified attempt at EVERY later StopEnd, each in a
  new tick, outside the refusal window that defeated the
  burst. A handle the sweep actually rescues logs
  `blip orphan swept stop=<model> h=<handle>` (the ended
  stop's own) or `blip orphan swept h=<handle>` (an older
  parked orphan); a clean end stays quiet.
- **Recycling guard**: `BlipGraveyardForget` un-parks a
  handle at creation (StopBegin's target blip,
  StopPlaceConfirm's marker blip, the custody route blip —
  every creation whose predecessor leaves through the
  verified remover), and `BlipHandleIsLive` makes the
  janitor and the sweep FREE a parked slot whose handle
  now names the live stop's blips or the live custody
  route blip instead of removing under it.
- The janitor keeps its role for non-stop ends (a parked
  handle whose family never funnels through StopEnd still
  gets its 500 ms retries); StopRemoveBlip, the `blip
  stuck after remove` diagnostic and live-stop blip
  behaviour are unchanged.

Retest: the convicted repro — checkpoint stop → let go →
second stop (same car) → let go → a third stop: at no
point do two stop blips coexist, the map is clean after
each end, and any `blip stuck after remove` in stations.txt
is followed by a `blip orphan swept` line.

## 21.8 Addendum (2026-10-18 late) — the on-foot root, convicted by the gate's own log

The §21.7 insurance paid out on the first window attempt of
the next session: his stations.txt (2026-10-18 21:44) carries
`walkup refuse why=onfoot` after a horn-started stop that
arrived and rolled comply. Every other context term passed.
The same log HARDWARE-CONFIRMS §24's release wander and
§23.1's graveyard (clean letgo/sirenoff ends, drivers drive
off, no stuck lines — his verdict: "Blip&end trafic stop
seems fine"); those paths are untouched by this build.

**The root — the third and final layer of the window
saga** (§21.5 the press read, §21.6 the evaluation order,
now the primitive itself). The context's on-foot test was
`GET_VEHICLE_PED_IS_IN(officer, false) == 0`. On this port
that native keeps returning the officer's LAST vehicle after
he steps out — and every window attempt is drive in → step
out → walk up, so the officer never reads as on foot at the
window, ever. The native answers "which vehicle is he
associated with", not "is he in one now"; the `false`
argument does not change that on this port (dev_ng names
the parameter ConsiderEnteringAsInVehicle; the original's
own the original already treats the plain call as a last-
vehicle read, falling back to the `true` form).

**The replacement**: `!PED::IS_PED_IN_ANY_VEHICLE(ped,
false)`. Verification, per the standing rule — dev_ng
`commands_ped.sch:3253`: `IS_PED_IN_ANY_VEHICLE(PED_INDEX,
BOOL ConsiderEnteringAsInVehicle = FALSE)`, hash
0xd5c6b5e3b93a5edc (the ScriptHookV-NX wrapper passes
(PedIndex, bool) exactly); the host's native index lists it
`registered: true`. Shipped/original usage is unanimous:
the original gates its per-frame in-vehicle boolean on it
(the original, lines 67/768), as does the original (939/1060/1261) and
the original itself (1284/1418 — `IF NOT
IS_PED_IN_ANY_VEHICLE(pp, FALSE)`); shipped MG never calls
GET_VEHICLE_PED_IS_IN for an on-foot question — it is
always the positive fetch BEHIND this gate (util_ped_catalog
.sch, util_teleport.sch, util_vehicle_catalog.sch). And
the tree already carried the precedent: DoorLockTick's
on-foot gate has used this exact call, unprobed, all along.
The contexts now probe it (`g_p2n.inAnyVeh`) and keep
failing closed on the probe — the gate's `vehprobe` why is
unchanged in meaning. For positive fetches (where the
officer's vehicle is the question and stickiness corrupts
the answer the same way) the MG gate pattern is factored
into one helper, `OfficerVehicle(ped)`: the fetch only runs
when IS_PED_IN_ANY_VEHICLE says he is in one.

### The census — every GET_VEHICLE_PED_IS_IN state test

FIX (the officer's on-foot state was the question):

- StopWalkupContext — THE convicted site; primitive swap.
- StopWalkupGate — the why=onfoot term; same swap, or the
  log would keep naming the old primitive's answer.
- StopPedContext — same officer test; same swap.
- StopNearStopCar — the §20 zone's officer test; same swap
  (Search context, Vehicle page availability, the search
  gate and the Right+A combo arm all ride on it).

FIX — the driver leg of the same question (the ped context
is a conjunction; it can only pass if BOTH legs read
reality):

- StopDriverOut — `GET_VEHICLE_PED_IS_IN(driver) == 0` →
  `!IS_PED_IN_ANY_VEHICLE(driver, false)`. Also the tow /
  insurance service gate's "driver is out" test.
- The §18 hold's stand-still gate — same driver-out test,
  same swap.
- StopDrawMarker's target pick — driver counted as "out"
  when not in the stop car; under stickiness the arrow
  stayed over the car after Order Out. Now: not in ANY
  vehicle → over the ped. (The divergence — driver in a
  DIFFERENT vehicle — cannot occur inside a live stop.)

FIX — officer fetches the stickiness silently corrupted
(all now read through OfficerVehicle):

- StopCpIssueFollow — the original's on-foot fallback
  (follow on foot: drive-to 6 m behind the officer) could
  never engage; the follower chased his parked car instead.
- Mimic's anchor pick — on foot the anchor stayed his
  parked car instead of the ped himself.
- Follow supervision — the stillness samples and the
  return-to-follow test read his parked car's speed after
  he stepped out; it could park the follower behind a car
  he wasn't in.
- StopBehindPoint — the behind-me park hint's fetch
  (already fell back safely; gated for consistency).
- FleetTestTick's pause fetch + FleetTestStart's fetch —
  stickiness defeated the step-out pause and the 10 s
  out-abort (the walk's own spec).
- FleetStepOut — an officer already out passed the
  "still in the test car" test and got warped back beside
  it; now OfficerVehicle equality.

STAND — justified, unchanged:

- DlsTick / HeadlightTick / PulloverTick initiation — the
  positive "am I driving" fetch, revalidated in the same
  expression by `GET_PED_IN_VEHICLE_SEAT(cur, -1) == ped`:
  a sticky `cur` names his last car, the seat term then
  fails, so on foot these all read not-driving. Stickiness
  cannot fake a seat.
- Hold-horn reposition — same shape, plus equality against
  the stop's own officerVeh.
- StopEnd's release-wander gate
  (`GET_VEHICLE_PED_IS_IN(driver) == s.veh`) — NOT an
  on-foot test but an equality test against the stop car,
  on the hardware-confirmed release path. Untouched.
- DoorLockTick — already IS_PED_IN_ANY_VEHICLE; its on-foot
  gate was never broken. (Its separate flagged exposure —
  the group-2-only toggle READ — still awaits his call.)
- Placement mode — tests no officer vehicle state at all
  (works seated or on foot by design, §13.4). Clean.
- Garage / duty — contain no GET_VEHICLE_PED_IS_IN officer
  test (the census grep is authoritative); nothing to fix.

### The self-test's invisible failure — convicted, and it was the test

His last three selftests read passed=7 failed=1 with every
printed line OK (§21.6's flag: stage 0–2 checks counted but
printed nothing). The failing check is stage 1's journal
scan, and it is a wrong expectation in the TEST, not a
behaviour bug: EVENT_COUNT returns `evTotal`, an absolute
LIFETIME counter — restored from the persisted state at
boot — while EVENT_GET reads absolute indices and only the
last 32 sit in the ring's readable window. The scan read
indices 0..31 — the FIRST 32 events ever. Once the lifetime
total passed 32 (guaranteed after the first sessions of
stops), those indices read empty forever and the boot's
EV_AGENCY_CHANGED, pushed at a high absolute index, could
never be seen: deterministic failure every boot, invisible
because the check printed no line. Early fresh-journal
sessions passed 8/8 for the same reason in reverse. Fix:
the scan walks the readable window (last min(n,32)
indices). The agency apply and the event push were always
correct.

Diagnostic debt closed in the same build: stages 0–2 now
capture every check and the report prints one line per
check, in the established style — `PHASE0 api version`,
`PHASE0 api setagency`, `PHASE0 agency get=<n>`, `PHASE0
agency event=seen|missing|na`, `PHASE0 persona
ensure=<slot>`, `PHASE0 persona license=<n>`, `PHASE0
persona setcites`, `PHASE0 persona getcites`. Every counted
check in the file now has a line; the next selftest should
read passed=8 failed=0 — and if any check ever fails again,
its line names it.

Build: 249,856 B, SHA256 cfdf8938…, ModuleId fec587c6…
(baseline 5474503a verified before the first edit;
fingerprint audit 5/5, signature audit PASS, post-checks
PASS, byte-identical across rebuilds; the compiled context
materializes 0xd5c6b5e3… and no longer references the old
native). Retest: at the window the prompt shows and D-pad
Right opens the traffic menu; Request ID reveals; Order
Out → the ped menu at the ped; Right+A by the car → the
Vehicle menu; selftest 8/0 with the eight PHASE0 lines all
OK.

## 25. Addendum (2026-10-18 late) — the Traffic Stop menu, the silent combo, the punch

StarkillerVv's traffic-stop UI round (22:30, sequenced by him
to start the moment the Traffic Manager build landed):
"Should not show veh search combo on top of the screen /
Right dpad+ a veh search combo should not throw a punch /
Driver tab renamed traffic stop. The page should be its own
menu and add let go at the bottom of the page also regroup
driver infos under info sub page." Three changes, one build,
layout and input hygiene only — no action core, gate, or
context moved.

### 25.1 Topology: before → after

Before: family 1 (the traffic-stop menu) = page 3 Pullover
(stop management, 10 core/CP rows + a Stopped-only Driver
entry row = 11 rows while Stopped) + page 7 Driver subpage
(13 rows: 7 readouts, Request ID, Breathalyzer, Drug Swab,
Offence, Issue Ticket, Order Out).

After: page 7 is RETIRED (the page-2 treatment: excluded in
MenuPageInMenu, the number never reassigned). The Pullover
page is stop-management only — flat 10 rows in every phase,
its End Stop row unchanged at row 9. The driver interaction
is its OWN menu, **family 5**:

- **Page 11 "Traffic Stop"** (title LSPDNX - TRAFFIC STOP),
  8 rows: 0 Request ID, 1 Breathalyzer, 2 Drug Swab,
  3 Offence (the page's one slider — chevron census moved
  with it), 4 Issue Ticket, 5 Order Out, 6 Info (entry; value
  names the driver once ID is in), 7 **Let Go** — at the
  bottom of the page, his words. Let Go runs the same
  StopEnd(kStopLetGo) as the Pullover page's End Stop row:
  two doors, one action.
- **Page 12 "Info"** (title LSPDNX - INFO), 7 rows: the
  readouts regrouped — Driver / License / Wanted / Citations
  / Times Stopped / Insurance / Registration through the one
  shared StopReadoutRow, read-only (no MenuTick dispatch).

Openers: **D-pad Right at the window opens the Traffic Stop
menu** — both forms retargeted (the instant open in
StopWalkupTick, and the §20 combo lapse in StopVehicleTick,
which now lands on page 11; the ped form of the lapse still
lands on page 4). LB+Up during a stop still opens the
Pullover management page (page 3). The family machinery
extended consistently: MenuFamilyOf (11/12 → 5),
MenuPageInMenu (pages 11/12 ⇔ TrafficStopPageAvailable —
the old DriverPageAvailable test, phase == 2, renamed),
MenuTick's lapse rule (pages 11/12 close outright when the
Stopped state passes — so Let Go closes the menu behind the
stop on the next tick, as End Stop always did), MenuCurRows,
DrawMenu (titles + row blocks), the tab strip ("Traffic
Stop" / "Info" tabs; the Pullover menu is single-page now,
so its strip no longer draws), and the page-space bound
(11 → kMenuPageCount = 13 in MenuMenuCount / MenuSetPage /
the strip loop). The ped menu (pages 4 + 8) is untouched.
Self-test: the Phase 1 menu check now also asserts the new
family map (3 → 1, 11/12 → 5, page 7 in no menu) and the
three row counts (8 / 7 / 10).

Every action keeps its section 17/18/19 core and press-time
gate (the StopWalkupGate path incl. its `walkup refuse why=`
logging) — the extraction moved functions and renumbered
rows; it changed no behaviour. Binary census of the shipped
ELF: "LSPDNX - TRAFFIC STOP" and "LSPDNX - INFO" present,
"LSPDNX - DRIVER" gone, "Let Go" present.

### 25.2 The combo prompt is gone

StopVehicleTick no longer posts the standing
"~INPUT_FRONTEND_RIGHT~ + A Vehicle menu" help text — the
post is deleted, not gated (binary census: the string is
absent from the shipped ELF). The Right+A combo itself is
unchanged: Right arms the 250 ms window by the car, A inside
it opens the Vehicle page, the lapse opens the deferred
plain opener. The walk-up and ped "Speak with driver"
prompts are different prompts and still stand (one shared
string in the binary, as before).

### 25.3 The punch suppression

The leak: during the 250 ms arm the A press was live to the
game, and on this pad the accept button is the melee button
positionally — the officer punched the air (or worse) on his
way into the Vehicle menu.

The ids, settled from dev_ng (commands_pad.sch, the
CONTROL_ACTION enum counted from its base and cross-checked
against ids the codebase already trusts — FRONTEND_RIGHT
190, FRONTEND_ACCEPT 201, SPRINT 21 all land exact):
INPUT_MELEE_ATTACK_LIGHT = 140, INPUT_MELEE_ATTACK_HEAVY =
141, INPUT_MELEE_ATTACK_ALTERNATE = 142 — AND the same two
attacks under their legacy names, INPUT_MELEE_ATTACK1 = 263
/ INPUT_MELEE_ATTACK2 = 264, which dev_ng's own header
carries with the note "This has been renamed to
INPUT_MELEE_ATTACK_LIGHT / _HEAVY" (lines 498–499). Those
legacy ids are what the §19-era menu-capture census set
aside as unverifiable; dev_ng settles what they ARE, but
not which alias the port's pad map binds at runtime.

The fix therefore disables BOTH sets: while g_stopRightArmAt
is pending, StopVehicleTick disables 140/141/142 and 263/264
in groups 0 and 2 on every frame of the arm (disabling an
unbound id is a no-op, so the alias question does not need
an answer). Scope is exactly the arm: no arm, no
suppression; StopVehicleTick runs after the openers' ticks
in the same PulloverTick frame, so suppression lands the
frame the arm is created, before an A edge can be polled;
the frame the combo resolves into the Vehicle menu, the
menu capture takes over (it already carries the canonical
140/141/142 set). The plain openers, every other A use, and
INPUT_ATTACK (the trigger — not the combo button) are
untouched.

Build: 348,160 B, SHA256 11309826…, ModuleId befe87f6…
(baseline a144b195 (the TM build) verified before the first
edit; fingerprint audit 5/5, signature audit PASS,
post-checks PASS, byte-identical across rebuilds). Retest:
at the window of a stopped car — no combo prompt anywhere
near the car; Right+A by the car opens the Vehicle menu
with NO punch; Right at the window opens Traffic Stop;
LB/RB to Info shows the seven readouts; Let Go at the
bottom ends the stop and the driver drives away.

### 25.4 The opener swap (2026-10-19) — LB + D-pad Left

StarkillerVv (2026-10-19 19:18): "Swap pullover menu for
lb+ left dpad." The Traffic Stop menu's opener moved from
D-pad Right to **LB + D-pad Left**, under the same §17
window gate (Stopped, officer on foot, within 3.0 m of the
driver). Mechanics, all in `StopWalkupTick` +
`StopVehicleTick`:

- The chord is read the main-menu combo's way —
  `CtrlDown(kCtrlLb) && CtrlJust(kCtrlLeft)` — edge-triggered,
  and `CtrlJust`'s G-11 group-0 term is the edge this port's
  on-foot D-pad reports on. It joins the bumper-chord family:
  LB+Up = main menu, LB+Right = Backup, LB+Left = Traffic
  Stop; each direction has exactly one owner.
- The window prompt now names the chord:
  "~INPUT_FRONTEND_LB~ + ~INPUT_FRONTEND_LEFT~ Speak with
  driver" (the ped context's prompt still names D-pad Right
  — that menu did not move).
- D-pad Right no longer opens page 11 in any form: the
  instant open is deleted, and the §20 combo's window-form
  lapse now retires the arm without opening anything. The
  arm itself survives at the window for its other job —
  Right+A by the car still opens the Vehicle page, punch
  suppression and all. Right's remaining jobs are untouched:
  driver out → Stop The Ped page; Right+A → Vehicle.
- Chord hygiene: the DLS stage-cycle / mute-hold classifier
  never samples D-pad Left outside driving (the window is on
  foot), and `DlsTick`'s press sample gained the LB term
  (`CtrlDown(kCtrlLeft) && !CtrlDown(kCtrlLb)`) — the same LB
  term `StopPadJust` carries for the LB+Right backup chord —
  so a bumper-held Left is never a stage tap or a mute hold
  anywhere.

**Superseded the same day by §28** — the Traffic Stop menu is
back on D-pad Right and LB + D-pad Left opens the Pullover
page instead. The chord-hygiene term above survives (§28
keeps it verbatim); everything else in this section is
history.

## 26. Addendum (2026-10-19) — Ask Questions: the Traffic Stop Questions subpage

StarkillerVv (2026-10-19 19:06): "Should be able to ask
questions also in the traficstop menu." One build with
§25.4's swap and §27's order-out switch.

**Entry.** Page 11 gains row 6 **Ask Questions** (the active
rows stay together; Info moves to 7 and Let Go stays LAST
at 8 — the page is 9 rows now). A opens **page 23**
("LSPDNX - QUESTIONS", tab "Questions"), a new page in
family 5 — the next free id past 22; retired 1/2/7/9 were
not touched. Family machinery extended exactly as §25 did
for page 12: MenuFamilyOf / MenuPageInMenu (⇔
TrafficStopPageAvailable, phase == 2), MenuCurRows,
DrawMenu, MenuTick's dispatch (A fires the row's ask) and
its lapse rule (family-5 pages close when the Stopped state
passes). One topology exception, deliberate: **B on page 23
walks back to page 11** (landing on the Ask Questions row)
instead of closing the menu — MenuTick intercepts it ahead
of the generic cancel, the Callout Manager's exit-rule
precedent one family over. LB+Up still closes outright, as
from Info.

**The set** — one question per row, A asks:

0. Where are you coming from?
1. Where are you headed?
2. Do you know why I stopped you?
3. Anything illegal in the vehicle?
4. Have you been drinking?
5. Have you taken anything?
6. Whose vehicle is this?

Source: Stop The Ped's traffic-stop question topics.
LSPDFR 0.4.9's own pullover has NO questioning layer to
mine (request-ID and citation only — the decompilation's
only "question" hits are gang-area flavor), so the set is
STP's, and the §18 ped page's three-question cycling row is
untouched beside it.

**Answers — read off the stop, never rolled.** Each ask
posts two feed lines ("You: <question>" then "Driver:
<answer>") through the shared `Notify`. Derivation map:

- *Coming from / Headed*: flavor tables (Headed reuses §18's
  destination set verbatim), picked by a hash of the two
  model hashes (car + driver) — fixed at StopBegin, so a
  re-ask answers word-for-word the same with no stored roll.
- *Why stopped*: an offence already on the citation
  (offenceMask) → he knows; else any §19 detected offence
  whose evidence stands → a vague guess; else a plain "No
  idea" (a wanted persona dodges instead).
- *Illegal items*: a vehicle-search find (vehFoundMask) or
  a frisk find (friskFound) → "you already found it"; the
  persona record's contraband categories (PF_CONTRABAND)
  with nothing found yet → the over-denial; a wanted persona
  → a dare; otherwise a plain denial.
- *Drinking*: the §18 impairment truth verbatim — the same
  three answers the ped page gives (BAC ≥ 0.08 "I only had
  a couple...", under-limit "Just one beer, earlier.",
  sober "No, officer. Nothing."). Asking rolls the truth
  first if no test has, exactly like §18's first question.
- *Drugs*: the rolled drug truth — positive answers
  evasively, or concedes once the swab has already run;
  negative is a plain never.
- *Whose vehicle*: the plate cache record for the stop car
  (resolved the cache's own deterministic way, so the
  answer matches the computer's vehicle card): stolen flag
  → "borrowed it from a friend"; owner name equal to the
  driver's persona name → "It's mine"; otherwise he names
  the owner ("It belongs to <owner>").

Overlays: BAC at/over the limit slurs the two flavor
answers; wanted makes origin/headed/why-stopped evasive.
The press-time gate is the walk-up gate itself
(`StopWalkupGate`, refusal "Questions - step to the
driver's window"), so the page's asks hold the §17 context
like every other row. State: one `askMask` in the stop
struct (bit per question; the page-11 row counts the asks,
each question row reads Ask/Asked), zeroed by StopBegin and
StopEnd like the §18 fields — no persistent state, and
§15/§18/§19 logic is only ever READ. No new natives: the
asks ride the existing feed/text machinery plus reads the
tree already makes (the answer composer adds
GET_ENTITY_MODEL on the driver, a native the stop already
uses throughout).

Self-test: the PHASE3 report lines carry no static menu
term, so they are untouched; the PHASE1 topology assert
(the check that pins menu shape) moved with the page —
TrafficStopMenuRowCount == 9 and a MenuFamilyOf(23) == 5
term.

**Amendment (2026-10-19, later)** — StarkillerVv (21:11):
"Questions text should be way bigger and should have the
same page/choices on Ped stop." Two changes, one build:

- **The page renders enlarged.** In the standard panel the
  longest question (14.67 em) fitted to 0.164 — half the
  nominal row scale. Page 23 now renders through
  DrawMenu's page-conditional terms (the page-22 / filing-
  pages precedent): panel width 0.320 (from 0.265), value
  column at w − 0.075, rows at **0.42** on a 0.052 pitch in
  a 0.050 selection band, footer and hint at **0.32**.
  Fit proof at the shipped terms (the tree's em metrics,
  kMenuK 0.034): the label budget 0.227 fits the worst
  question at raw 0.455, the title at 0.820 against its
  0.64 base, the footer at 0.448 and the hint at 0.437
  against 0.32, the "Asked" value at 0.695 against 0.42 —
  every raw fit clears its base, so MenuFitScale shrinks
  nothing on the page; every string draws at full base
  scale. Every other page's geometry is term-for-term
  unchanged. The Q&A answers are feed posts (game-sized)
  and are untouched, as he was told.
- **The Ped page opens it too.** Page 4 gains row 9 **Ask
  Questions** (Frisk, Tests & Citation and Custody shift to
  10/11/12; the page is 13 rows), value in the same
  asked-count form as page 11's entry. A opens the SAME
  page 23 — one set, one derivation, no fork. The B return
  is generalized: both entry rows record the opener
  (`g_menu.qReturnPage/qReturnRow`) at open time and
  MenuTick's page-23 intercept lands there, on its Ask
  Questions row (11/6 from Traffic Stop, 4/9 from Ped);
  LB+Up still closes outright. Only pages 11 and 4 can
  open 23. The ask's press-time gate gains its ped form:
  with the driver ordered out, the ask checks
  `StopPedContext` (refusal "Questions - stand by the
  driver", §18's line); seated, it stays the walk-up gate
  above. The derivation itself is untouched.
  Self-test: the PHASE1 topology assert's
  `PedMenuRowCount() == 12` term moved to == 13 (the new
  truth, stated here — the ToolsMenuRowCount precedent).

**Amendment (2026-10-19, late) — the Q&A feed keeps its
history.** StarkillerVv (23:02): "If multiple
questions/answers, the last one is removed when asking a
new one." Convicted in source: the ask path (MenuTick's
page-23 dispatch → `TrafficStopQuestionsActivateRow` →
`StopAskWindowQuestion`) was the tree's only back-to-back
double ticker post — the "You:" line and the "Driver:"
line posted through the shared `Notify()` in the same
call, same frame. Nothing in the tree removes a Q&A item:
`THEFEED_REMOVE_ITEM` exists only inside the four
single-instance helpers (NotifyDoor / NotifyStage /
NotifyMute / FleetNotify), none reachable from the ask
path. And every stacking-proven feed sequence in the tree
posts its lines at DISTINCT times — the door toggles
stacked one ticker entry per toggle on hardware until the
single-instance helpers were built to stop exactly that
(PHASE1-DOORFEED.md). So the pair no longer posts at press
time: both lines are still composed at the press (the
derivation reads the stop's truths at the ask, texts
byte-identical, ask gate and askMask untouched) and are
queued in a small ring (`StopAskFeedPush`, cap 8 lines);
`StopAskFeedTick`, called at PulloverTick's head beside
the blip janitor, posts ONE line per frame through the
unchanged shared `Notify`. Every conversation line is now
its own standing ticker entry posted in its own frame,
like every ordinary notification — a later ask can only
append. `StopEnd` clears the queue, so an unposted tail
never leaks into the next stop; the §18 ped page's
single-line Question row keeps the plain `Notify` (one
post per press, distinct times — the proven stacking
configuration already). The shared `Notify()` contract is
unchanged for its other 350+ callers.

## 27. Addendum (2026-10-19) — order out switches the open menu to Stop The Ped

StarkillerVv (2026-10-19 19:19): "When driver ordered out,
switch to stop ped menu." If the Traffic Stop menu is OPEN
when an Order Out completes, it becomes the Stop The Ped
page (page 4) in place — same menu session, a direct
`g_menu.page` set of the kind the tree's subpage entries
use; no close-and-reopen through the game.

- **Latch**: the rising edge of `StopDriverOut()` — the
  stop machine's own test (order given AND the driver
  physically out of the car, `!IS_PED_IN_ANY_VEHICLE`),
  sampled at the tail of PulloverTick, after every StopEnd
  path of that tick. Not the Order Out press, not a timer:
  a refused order-out never sets orderedOut, and a flee
  ends the stop (or never raises the latch), so neither
  can switch.
- **Scope**: any family-5 page (11, the Info page, the
  Questions page) switches to page 4, row 0. A CLOSED menu
  stays closed — the switch never auto-opens; D-pad Right
  at the ped still opens page 4 manually. The ped page's
  own lapse rule (StopPedPageAvailable) holds it from
  there, and the §18 → Custody claim flow off it is
  untouched.

Build (this section + §25.4 + §26 together, on the pad-probe
test build's tree with the probe stripped back out — probe
strings census 0 in source and binary): 753,664 B, SHA256
dc9f5176…, ModuleId 0ea25434… (baseline f93ec070 production
behaviour restored by the strip, verified by the probe
census; fingerprint audit 5/5, signature audit PASS,
post-checks PASS, byte-identical across rebuilds,
TASK_ARREST_PED census 0 in source and binary). Retest:
pull a stop; at the window, LB + D-pad Left opens Traffic
Stop (D-pad Right no longer does; the prompt names the new
combo); Ask Questions → ask each question twice — answers
agree with the stop (breathalyze a drunk and his drinking
answer matches; ask about illegal items before and after a
search find; B returns to the stop page); Order Out from
the menu → when the driver steps out, the menu is the Stop
The Ped page; repeat with the menu closed → it stays
closed, D-pad Right at the ped opens it.


## 28. Addendum (2026-10-19) — the binding split: Traffic Stop back on D-pad Right, Pullover on LB + D-pad Left

StarkillerVv (2026-10-19 21:09): "Return traficstop menu to
dpad right. Lb+dpad left is for pullover menu." The §25.4
swap is reversed the same day it shipped, and the freed
chord is reassigned in the same build — the binding split:

| Press | Context | Before (§25.4) | After (§28) |
|---|---|---|---|
| D-pad Right | at the window (§17 gate) | arms the §20 combo only; lapse opens nothing | opens **page 11** (instant outside the car zone; by the car it arms the §20 combo and the lapse opens page 11) |
| LB + D-pad Left | a stop is active | opens page 11 (at the window only) | opens **page 3, the Pullover menu** — any stop phase, driving included |
| LB + D-pad Up | main-menu combo | lands on page 3 during a stop, Tools otherwise | **unchanged** — page 3 keeps both entrances; LB+Left is its dedicated opener |
| D-pad Right | driver out (ped context) | page 4 (combo/arm shape as at the window) | unchanged |
| Right + A | by the stop car | Vehicle page (page 5) | unchanged |

Mechanics:

- **Page 11's opener is the §25 form again, restored in
  `StopWalkupTick`**: the window prompt reverts to
  "~INPUT_FRONTEND_RIGHT~ Speak with driver" (one shared
  string with the ped prompt, as before the swap), a plain
  Right press opens page 11 at once outside the vehicle
  zone, and inside the zone it arms the §20 combo —
  `StopVehicleTick`'s window-form lapse lands on page 11
  again when the walk-up context still holds (the ped-form
  lapse is untouched and still lands on page 4). The two
  Right contexts stay mutually exclusive by the driver's
  seat state, exactly as §18 documents. Punch suppression
  during the arm is unchanged, and `StopPadJust`'s LB term
  keeps any bumper chord from firing the plain press.
- **Page 3's dedicated opener lives in Run's opener chain**,
  between the LB+Up and LB+Right branches:
  `StopActive() && CtrlDown(kCtrlLb) && CtrlJust(kCtrlLeft)`
  — the same read shape §25.4 used. The gate is the page's
  own context (`MenuPageInMenu(3)` reads `StopActive()`),
  so the menu can never open into a state it would lapse
  out of; Follow / Mimic / Mark Position are driving tools,
  so the opener holds in every stop phase, not just at the
  window. The bumper family is now LB+Up = main menu,
  LB+Left = Pullover, LB+Right = Backup — each direction
  one owner, and LB+Left has exactly one consumer
  tree-wide.
- **No interference**: `DlsTick`'s press sample keeps the
  LB term §25.4 added (`CtrlDown(kCtrlLeft) &&
  !CtrlDown(kCtrlLb)`) — a bumper-held Left is never a DLS
  stage tap or a mute hold, driving or not; plain Left's
  DLS behaviour is untouched. Every other D-pad Right
  consumer (ped page, Vehicle combo, DoorLock's yield,
  duty point, garage scene, callout page, custody booking
  / tackle, DUI checkpoint Detain/Release) is unchanged,
  as are the Questions page (23) with its B-back-to-11
  intercept and §27's order-out family-5 → ped page
  switch.
- **Self-test**: no term pins an opener binding (the PHASE1
  topology assert pins rows and families only — page 11 =
  9 rows, family 5; page 3 = 10 rows, family 1), and §28
  changes no row or family, so no assert moved and none was
  weakened.

Retest: pull a stop; while driving behind the target,
LB + D-pad Left opens the Pullover menu (Follow / Mimic /
Mark Position) and plain D-pad Left still cycles DLS;
at the window the prompt names D-pad Right — Right opens
Traffic Stop (by the car it lands on the combo lapse;
Right + A still opens the Vehicle page);
LB + D-pad Left at the window opens the Pullover menu,
not Traffic Stop; Order Out → ped menu on Right as
before.

### 28.1 Addendum (2026-10-19) — LB + Up no longer lands on the Pullover page

StarkillerVv (2026-10-19 23:00): "Pullover page should
not open anymore with lb+dpad up." The §28 table's third
row is superseded: the LB + D-pad Up branch in Run's
opener chain carried `g_menu.page = StopActive() ? 3 : 13`
— the stop landing that dated to 2026-10-18 — and now
assigns page 13 (Tools) unconditionally. With a stop
active, LB + Up opens and cycles the main menu (Scene ·
Tools · Dispatch) exactly as it does with no stop; it
never lands on page 3.

Page 3's reachability after the change (census):

- **LB + D-pad Left is the sole opener** — the §28 branch
  in Run's opener chain is the only closed-menu path that
  opens the menu on page 3, and `CtrlJust(kCtrlLeft)`
  has exactly one consumer tree-wide.
- **Menu cycling cannot reach it**: page 3 is family 1,
  a family of one, and `MenuSetPage` wraps within the
  open menu's family — no cycle enters or leaves it.
- **One menu-internal return remains**: cancelling Mark
  Position placement with B reopens the menu on page 3
  (`StopPlaceTick`) — a return to the page the placement
  was entered from, not an opener; placement itself is
  reachable only from page 3.
- Everything else is untouched: page 3's own behaviour
  once open, `MenuTick`'s context-lapse close when the
  stop ends under it, §27's order-out switch, and the
  LB + Up close in `MenuTick` (the same single toggle
  owner).

Self-test: as §28 records, no term pins an opener
binding — the PHASE1 topology assert pins rows and
families only — and this change moves no row or family,
so no assert moved.

Retest: during a stop, LB + D-pad Up opens the main
menu on Tools and cycles Scene / Tools / Dispatch —
never the Pullover page; LB + D-pad Left opens the
Pullover page as before, in any stop phase.

## 13.7 Addendum (2026-10-19 late) — Mimic retune: crawl-and-mirror formation keeping

StarkillerVv, on the §13 build: "Mimic option is not very good
atm.. should crawl forward and mimic my movement." §13.1's
beside-point seek is superseded as Mimic's driving model; its
cadence discipline (500 ms re-issue on `s.cpAt`, toggles reset
`cpAt` so the first cycle is immediate) is kept.

### What §13.1 did (the convicted shape)

- **Point**: a fixed beside point, offset (±4.0, −2.0) from the
  anchor (officer vehicle, else the officer ped), the side from
  the Mimic Side knob — recomputed every cycle.
- **Speed**: the anchor's own when between 0.3 and the 2.5 m/s
  cap, but **the cap itself whenever the anchor was (nearly)
  still** — a floor substitution, so the car charged the beside
  spot at full creep while he sat parked.
- **Issue**: every cadence cycle the car was not "arrived",
  regardless of whether he had moved at all.

From a normal stop (suspect ahead of the cruiser) the car first
had to fall back alongside him before it could mirror anything,
and it kept rolling in on him after he stopped. Motion existed,
but it was a point-seeker's motion, not a mirror.

### The retune (`StopCpTick`'s mimic block + `StopCpSetMimic`)

- **Formation capture.** At the engagement's first Stopped
  cycle with the officer in his vehicle, the target's offset in
  the officer vehicle's frame is captured once into
  `s.mimicOffX/Y` (pure arithmetic on `GET_ENTITY_COORDS` +
  `GET_ENTITY_FORWARD_VECTOR`, the beside point's own frame
  convention — right = (fw.y, −fw.x); no new native). The
  capture is logged (`cp=mimic form`). `s.mimicForm` is cleared
  by StopBegin, StopEnd, the Mimic toggle (both ways) and the
  Order Out mode-clear, so every engagement captures fresh.
- **Point.** Each cycle re-applies the captured offset to the
  officer vehicle's CURRENT pose (`GET_OFFSET_FROM_ENTITY_IN_
  WORLD_COORDS` on the probed path, the same manual math as
  fallback). The point displaces exactly as he displaces, and
  the captured gap is the gap the car holds — the point is
  never his position, so the car cannot close on his bumper.
- **Speed — strict mirror, no floor.** The issued speed is his
  own, capped at `kMimicCreepSpeed = 2.5` m/s (kept: ≈9 km/h,
  a parking-lot creep — just above the DUI checkpoint's
  2.0 m/s funnel speed, far below Follow's road pace; the cap
  is what keeps Mimic and Follow distinct). Above the cap the
  car trails at the cap — it never cruises at traffic speed.
- **Issue gate.** A drive task is issued only while he is
  actually moving (`GET_ENTITY_SPEED(anchor) >=
  kMimicMoveThreshold = 0.3` m/s — §13's own "nearly still"
  bound, kept, its role changed from floor trigger to gate)
  AND the car sits outside `kMimicArriveDist = 2.0` m of the
  point (2.0 m is also the task's stop range, so "arrived"
  agrees with where the task itself stops the car). He stops:
  nothing new is issued, and the outstanding task brakes into
  its stop range at the last point — the car stops where his
  movement stopped. Inside the arrive radius no task is
  re-issued, so it never orbits the point.
- **Officer on foot: inert.** Section 13's ped-anchor fallback
  could set the car rolling beside him while he stood at its
  window; the retune anchors on the officer vehicle only. The
  mode still arms on foot (toggle, feed line, log) — capture
  and drive wait for his next seated cycle.
- **Settle, tightened.** Within `kMimicArriveDist` of the
  point and nearly stopped, one `SET_ENTITY_HEADING` aligns
  the car with the officer vehicle — now only when the officer
  is also still, so it never snaps mid-creep.
- **Kept verbatim:** the phase gate (drives only from
  Stopped; armed during Pulling-over it takes effect at
  Stopped), mutual exclusion with Follow / Mark Position, the
  toggle-off settle (`StopCpSettle`), the task call itself
  (`TASK_VEHICLE_DRIVE_TO_COORD`, flags 36, stop range 2.0,
  straight-line 4.0 — dev_ng commands_task.sch:1870, the
  shipped shape), and every CpStore knob's persistence.
- **The Mimic Side knob** selected the beside point this
  retune retires. Its row, its persisted LXP4 value and its
  adjust handler are untouched — the row still cycles and
  persists — but the drive no longer reads it. (Flagged for
  StarkillerVv: his call whether the knob returns in some
  form or the row eventually goes.)

Retest: stop a car, engage Mimic, then creep forward slowly in
the cruiser — the target crawls forward with you at your pace,
holding the gap it had when Mimic engaged; stop, and it stops
with you; it never accelerates past a crawl (2.5 m/s) however
fast you pull away, and it does not roll at all while you stand
at its window on foot.

## 18.7 Addendum (2026-10-19 late) — the ped page's Info split: page 24

StarkillerVv (2026-10-19 23:15, with a photo of the STOP PED
menu): "Stop the ped should have its info page (like traffic
stop) so the ped page is less crowded." A presentation split
only — same data, same derivations, same shared readout
implementation (`StopReadoutRow`).

### The split

The seven readout rows move off the Ped page (4) onto a new
dedicated **Info subpage, page 24**, mirroring the Traffic
Stop menu's Info page (12) one family over. Row maps:

**Page 4 — before (13 rows):** 0–6 readouts (Driver · License
· Wanted · Citations · Times Stopped · Insurance ·
Registration) · 7 Request ID · 8 Question · 9 Ask Questions
· 10 Frisk · 11 Tests & Citation · 12 Custody.

**Page 4 — after (7 rows, actions only):** 0 Request ID ·
1 Question · 2 Ask Questions · 3 Frisk · 4 Tests & Citation
· 5 Custody · 6 Info. The Info entry sits LAST: page 11's
pattern is actions → Info → the terminal row (Let Go); the
ped page has no terminal row, so Info closes the page — the
closest mirror. Its value names the driver once his ID is in
at this stop, page 11's Info entry's habit verbatim.

**Page 24 — the ped Info page (7 rows):** 0 Driver · 1 License
· 2 Wanted · 3 Citations · 4 Times Stopped · 5 Insurance ·
6 Registration — `PedInfoRow` is a passthrough to
`StopReadoutRow`, so every label, value and derivation (the
stop's driver persona + the per-stop vehicle-record roll,
behind the same "Not requested" reveal) is the ped page's old
block, byte for byte. Read-only: no activate, no adjust.
Footer: "Driver info - request ID to reveal the record"
(page 12's, verbatim). Title "LSPDNX - INFO"; tab name
"Info".

### Family + navigation — page 12 mirrored verbatim

Page 12's actual behaviour, read from source before mirroring:
page 12 has **no B intercept** — B on it hits the generic
cancel and **closes the menu to the game** (MenuTick's page-23
comment says so in passing: LB + Up "still closes outright
from it, as from Info"). It is a full member of family 5: the
Info entry row on page 11 opens it, **LB/RB cycle to it**, the
tab strip names it, and the family's context-lapse rule closes
it. Page 24 copies every term:

- **Family 2** (`MenuFamilyOf(24) == 2`), with pages 4/8/14;
  `kMenuPageCount` 24 → 25.
- Availability = `StopPedPageAvailable()` — the ped page's own
  gate; the tab strip (Ped · Tests · Custody · Info, in page
  order) shows it whenever the ped context holds.
- Reached via page 4's Info row **and** via LB/RB cycling.
- **B closes the menu** (no intercept added); LB + Up closes
  too; the context-lapse close rule for pages 4/8 now names 24
  as well — the menu closes when the ped context dies under it.
- MenuTick gives it no dispatch (a comment branch, like
  page 12's).

### Ripples

- `PedMenuRowCount()` 13 → **7**; PHASE1 topology assert
  updated and extended: `MenuFamilyOf(24) == 2 &&
  PedInfoRowCount() == 7`.
- **Questions return**: page 4's Ask Questions row moved
  9 → 2, so `PedMenuActivateRow` records `qReturnRow = 2`
  (page 11's term is untouched at 6). B on page 23 lands back
  on the new row 2.
- **ACT dispatch remapped**: Request ID 7→0, Question 8→1
  (same `StopAskQuestion`), Ask Questions 9→2, Frisk 10→3,
  Tests & Citation 11→4 (still page 8), Custody 12→5 (still
  page 14), Info 6→ page 24 — every action fires the identical
  core as before.
- **Slider census**: the Question row is page 4's only slider;
  `PedMenuAdjustRow`'s term and `MenuRowIsSlider`'s case 4
  both move 8 → 1 (the chevrons follow the row), and the
  round-3 census comment names "Ped 1". No slider term named
  the old readout rows.
- The §27 order-out switch still lands on page 4 row 0
  (unchanged — row 0 is now Request ID); both ped-page openers
  (D-pad Right direct + the combo lapse) still open on row 0.
- Untouched: the derivations, page 23, pages 11/12, the Tests
  and Custody targets, the ped page footer.

### Retest

Order a driver out → the Ped page shows **actions only**
(Request ID · Question · Ask Questions · Frisk · Tests &
Citation · Custody · Info). Press **Info** → the seven
readouts, same values as the Traffic Stop Info page shows for
the same stop. **B** closes the menu (page 12's behaviour);
reopen and **RB** cycles Ped → Tests → Custody → Info. Ask
Questions from page 4 → ask one → **B returns to the Ask
Questions row (row 2)** on the ped page.

## 20.1 Addendum (2026-10-19 late) — the Vehicle menu decoupled from the stop

StarkillerVv (main chat, 2026-10-19 23:19): "It doesn't work
when the suspect is arrested and placed in my car.. when I go
back to the car the menu doesnt work.. it should work on any
car at anytime." — the first installment of the target-agnostic
doctrine he stated a minute later (23:20): interaction menus
bind to whatever the officer approaches, never to stop
lineage; a record for an arbitrary target is created on first
contact, rolled once, then remembered — the plates pattern.

### Before

The Vehicle page (5) + Search subpage (6) read the stop's car
implicitly everywhere (search state in the Pullover struct,
the service target `g_stop.veh`, availability =
`StopSearchContext`). The Right + A arm existed only inside
the stop's two plain contexts (the window and ped ticks arm it
when `StopNearStopCar` holds). When the stop ended — his case:
driver arrested, placed in the cruiser — the suspect's car was
unreachable: no context, no arm, no page.

### The binding

The page now binds to ONE vehicle at open (`VehPageBindTo`,
called by both combo resolutions — the only entrances; pages
5/6 are family 3, a family of their own, so no LB/RB cycle can
enter them unbound). Every page-5/6 read goes through the
binding:

- **Coupled is derived, never stored** (`VehBindCoupled()`):
  the bound vehicle is the live stop's car. Then everything is
  section 20 as shipped — the stop's search fields (a coupled
  search still feeds `vehFoundMask`, the Questions contraband
  truth), the shipped driver-out service gate, handover ends
  the stop `towed`/`insured`, `StopEnd`'s teardown owns an
  in-flight call.
- **Standalone**: search state is the car's own — the binding's
  working copy, written through on every mark to a session
  memory of 8 cars keyed by plate (`VehSearchMem`, recycled
  oldest-first), so re-binding the same car later in the
  session shows its searched/found compartments. (The plate
  record itself carries no contraband field and the LXP
  journals are frozen, so the memory is officer-side session
  state, like MarkerPlace — stated, not hidden.) The tow /
  insurance gate becomes "no driver seated" (`VehDriverSeated`:
  `GET_PED_IN_VEHICLE_SEAT(veh, -1)` + `IS_PED_IN_ANY_VEHICLE`
  on the occupant — the port-correct class, never the sticky
  `GET_VEHICLE_PED_IS_IN`). The insurance record resolves
  through the plate cache (`VehRecInsRegFor`: adopt an existing
  record, else first-contact deterministic fill via
  `VehRecSlotFor`) — the page, a later stop's Request ID and
  the computer read one truth. The service machinery itself is
  unchanged except its target: `g_svc.target` captured at
  request replaces every `g_stop.veh` read in the tick and the
  handover, and a standalone handover takes the car without
  ending any stop (and `StopServiceTeardown` never tears a
  standalone call down). The DUI checkpoint's direct tow call
  still enters through `StopServiceRequest` = coupled on the
  stop car, byte-identical.

### The standalone arm + the Right precedence census

`StopVehicleSoloTick` runs at PulloverTick's head, every phase.
On a D-pad Right edge it arms the same 250 ms window
(`g_stopRightArmSolo`, the arm naming its vehicle in
`g_stopRightArmVeh`), A inside the window binds + opens page
5, the lapse retires silently (no plain opener was deferred).
It is the LAST claimant on the press: it stands down while the
walk-up or ped context holds (their ticks, later in the frame,
arm/open the coupled forms untouched), and while DutyPoint /
GaragePrompt / Custody / Callout / ChkPrompt Holds read true —
the same Holds family DoorLock yields over. The remaining
Right readers, censused: DoorLock runs earlier in Run and
keeps its press (the arm is inert unless A follows — the
coupled arm's longstanding coexistence); the custody booking
prompts and the tackle read a plain Right under their own
contexts, unchanged (the arm pending beside them only adds the
shipped punch suppression); the duty point and garage consume
their press by opening a menu, which clears any arm. Punch
suppression is shared (`StopComboSuppressMelee`, extracted
verbatim from section 25's block). Candidate: the original's
own probe call, `GET_CLOSEST_VEHICLE` flags 71 at the officer,
verified 2D within the zone's range — the arm's working range
is `kPedRange` (3.0 m), the same officer-to-vehicle measure
`StopNearStopCar` uses; the service's own responder is never a
candidate. One deliberate refusal: during phase 1 the stop's
target is not a standalone candidate — its own combo arms when
it settles, and an early standalone bind would split the car's
search state from the stop's before the stop starts.

### Availability + lifecycle

`VehiclePageAvailable` is re-based on the binding: coupled =
`StopSearchContext` verbatim; standalone = on duty + on foot +
beside the bound car (`VehBindNear`, the zone's measure on the
bound car). MenuTick's lapse rule closes pages 5/6 when it
dies (walk-away, car deleted/towed, duty dropped, stop
context gone) exactly as before. The binding itself is
released by `StopVehicleSoloTick` whenever pages 5/6 are not
up, so the next combo always binds fresh; `StopEnd` clears any
pending arm (coupled or standalone) with the stop's other
input state.

### Retest

His case end-to-end: stop a driver, order him out, arrest him,
place him in the cruiser (the stop ends) → walk back to HIS
car → **D-pad Right + A** → the Vehicle page opens on that car →
search it compartment by compartment, call the tow (driverless,
so the gate passes) and watch the truck take it. Any random
parked car on duty: Right + A → Insurance — the dispatched line
names a not-in-force policy when the plate's record says so,
and the computer's card for that plate agrees. Coupled
regression: during a live stop the same flows behave as
shipped — search feeds the stop (ask him about illegal items
after a find), tow ends the stop as `towed`, the checkpoint's
DUI tow still fires on its own.

## 29. Addendum (2026-10-19 late) — the target-agnostic doctrine: Stop The Ped on any ped, Traffic Stop on any vehicle

StarkillerVv's doctrine, stated the same evening as §20.1 and
generalizing it: "(1) STOP THE PED works on ANY ped — walk up
to any pedestrian and the ped interaction menu opens on THAT
ped. (2) TRAFFIC STOP works on ANY vehicle — the stop
interaction set binds to any vehicle the officer approaches.
Mechanism: a persona/record for an arbitrary ped or car is
created on first contact — rolled once, then remembered in
the stores — exactly as plates already work. The formal
pullover system (stage-3 initiation, flee rolls, endings) is
unchanged for initiated stops; what dies is the menus'
dependency on that lineage."

### The contact binding

The architecture is §20.1's, one level up: where the Vehicle
page binds to a car, the interaction menus now bind to a
**contact subject** — a `ContactBind` record holding the
subject ped, his vehicle (0 for a pure ped contact), the
contact's own ordered-out flag, the persona slot, and the
§17–§19 interaction state mirrored one-for-one from the
Pullover struct (idRequested, ticketIssued, the impairment
roll, question index, test flags, frisk state, askMask, the
vehicle-record roll, the offence picker). Every §17–§19 core
and row reads its subject through accessors that resolve to
the contact's record while a contact stands and to the stop's
fields otherwise — coupled is derived from the mode, never
stored, exactly as the Vehicle page derives it.

**The invariant:** a contact binds only while
`g_stop.phase == 0`. A live formal stop owns the interaction
space outright; `StopBegin` clears any binding as the stop
begins. That single rule is what makes the conversion safe:
whenever a stop is live, no contact exists, and every
converted core lands on the stop's own fields — the coupled
behaviour is the shipped behaviour.

**Binding.** On duty, on foot, menu closed, no stop: D-pad
Right at hand of a pedestrian binds him as a ped contact and
opens page 4 on the same press (no car, no combo arm). D-pad
Right beside an occupied car binds the driver WITH his car
and arms the §20 combo exactly as the coupled zone does —
A inside the window opens the Vehicle page on the contact's
car, the lapse opens the Traffic Stop page (11). A bound
subject shows the shipped prompt ("~INPUT_FRONTEND_RIGHT~
Speak with driver") in either form; beside his car the press
re-arms, clear of it the press opens at once. ONE contact at
a time (the Vehicle page's single-binding discipline); the
binding lapses — and its pages close through the availability
rules — when the subject dies or is deleted, the officer
walks 30 m away, duty drops, custody claims him, or a formal
stop begins. A new interact rebinds.

**First contact creates the records, rolled once.** The
persona is reserved through the store's one create path
(`PersonaEnsureSlot`, the StopBegin call) — generated by the
core tick, overlaid from the durable persons store (LXP7)
when the ped is already known, remembered exactly as a stop
driver's is. The impairment truth rolls lazily once at the
first question or test, on §18's weights, into the contact
record — re-asks and reopens read the same truth. The vehicle
record resolves at Request ID through the plate cache
(`RecVehicleAdoptFor`/`RecVehiclePublishFor`, the
`RecVehicleAdopt`/`Publish` pair generalized to take the
vehicle): a car the computer already knows keeps its computer
truth; a fresh car's roll publishes into the cache, so the
contact, the Vehicle page, a later formal stop and the
computer can never disagree about the same car. A contact
driver and his car share the plate-cache record with the
standalone Vehicle page, and his car's search state is the
Vehicle page's own binding/session memory — the illegal-items
question reads the bound car's finds, or the plate-keyed
memory's for the same car.

**What a contact is not.** There is NO §15 flee roll and NO
scenario on a contact — the roll belongs to formal stops, so
a contact driver never flees from a menu; Order Out is the
shipped `TASK_LEAVE_VEHICLE` and nothing else (a contact
driver was never tasked or held, so nothing holds him: Let Go
on page 11 simply releases the binding, and MenuTick's lapse
closes the menu behind it — no stop state ever existed).
TimesStopped is NOT incremented for contacts (§16 counts
initiated stops only). Order Out on a contact mirrors §27:
the rising edge of the driver standing clear switches an open
family-5 page to page 4 in place; a closed menu stays closed.
Custody claims a contact ped: `CustodySubjectPed` returns him
beside the officer, Detain/Arrest claim him through
`CustodyClaim` as shipped, and the claim retires the binding
(custody owns him; page 14 stays available on the entry).

**Exclusions** (a candidate yields to every other system's
actors): custody-claimed peds, backup crews + the partner,
callout scene actors and their vehicles (+ the scene service
pair), EMS patients (the medics are Backup units), the
pursuit's suspect and his car, and — on the vehicle side —
backup and callout vehicles. Checkpoint-detained drivers
never appear: the checkpoint runs a formal `StopBegin`, and
contacts bind only at phase 0. The §20 responder truck is
already excluded inside the vehicle candidate probe.

**Storage.** Contact state is session-only, in the one
bounded `ContactBind` record — the VehSearchMem precedent;
no new LXP journal. What already persists, persists through
its existing stores: the persona (pool + persons store LXP7),
the vehicle record (plate cache), citations (docket LXP8 via
`RecFileCitation`, filed by Issue Ticket exactly as at a
stop). A pure ped contact's Info page reads the persona; its
Insurance/Registration rows read "No vehicle".

**Not widened:** the Pullover page (3), DLS stage-3
initiation, checkpoint stops (formal), and the §15/§16
machinery are untouched.

### Retest

Random pedestrian: walk up, D-pad Right → Ped page on HIM →
Request ID (his name/record appears; check him in CompuTeLink
afterwards — same person), ask questions twice (same answers),
frisk, Tests & Citation (breathalyzer agrees with his drinking
answer), Custody → Detain → he is claimed; the contact clears
and custody runs as shipped. Random occupied car: D-pad Right
at the window → (beside the car, Right + A opens the Vehicle
page instead) → Traffic Stop on it → Request ID (record by
plate; the computer's card for that plate agrees), pick an
offence, Issue Ticket (a case lands on his record), Order Out
→ the open page becomes the Ped page on the driver → Let Go
from page 11 before ordering out closes the contact cleanly.
Formal regression: a stage-3 stop behaves exactly as before in
every menu (walk-up, ped, tests, questions, Info, Let Go, §27
switch, §20 combo at the stop car).

---

**2026-10-20 (AUDIT-I F2, campaign item 15):** Mark Position placement
now stands down the lighting classifiers. While `g_place.active` is
active — reachable seated, "exactly the normal case" — the DLS D-pad
Left classifier and the headlight D-pad Right handler carry a
placement term in their gates (via `PlacementActive()` =
`g_place.active || g_tm.placing`): no stage cycle, mute hold or
headlight tap/hold fires under the editor. The gate term is the
load-bearing half because both classifiers sample disabled-aware;
`StopPlaceCapture` additionally disables 189/190/74 (groups 0+2) so
the presses never reach the game either. Placement's own controls
(A/B + stick axes) are unchanged — it reads none of the three ids.

---

**2026-10-21 (ped-menu access supersedes the §29 exclusion for
PED-MENU ACCESS only):** his order — "make sure any ped at any
state can be controlled with the ped menu" — after an arrested
ped in transport would not open Stop The Ped. The §29-era
exclusion list (custody / backup / callout / EMS / pursuit)
barred those peds from the contact candidate entirely; for
ped-menu ACCESS that exclusion is superseded (the vehicle-side
exclusions are untouched). Binding resolution order in
ContactTick now: **live custody entry → live contact → fresh
contact → system-owned read-only bind**. Custody states all
bind with full verbs (CUSTODY.md, "Ped-menu access in every
custody state"); system-owned peds (backup crew + partner,
callout actors, EMS patients, pursuit suspect, tow responder —
the last newly added to the exclusion predicates as
`SvcResponderOwned`) bind read-only: Ped page + Info open,
read/text verbs live, the Custody entry row is inert with the
owner named in the feed (`Custody - <owner> owns this ped`)
and the log, and CustodySubjectPed's contact leg skips an
owned subject so no claim can steal him; custody claiming him
through the owner's own flow promotes the binding to full.
No press on an approached ped is silent any more: a bound
press that lands on no context answers "Stop The Ped - stand
by the subject" in the feed.
