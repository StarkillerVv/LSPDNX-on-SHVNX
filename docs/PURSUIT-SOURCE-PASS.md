# Pursuit Source Pass — the game's wanted system and chase AI, as coded (2026-10-29)

**Desk pass ONLY.** No code was written, no candidate built, and no
file in the LSPDNX tree was edited: the 48-file `src/` manifest of
`~/workspace/LSPDNX-on-SHVNX` was hashed before and after this pass
and is byte-identical (§5). This report changes nothing about the
shipped pursuit; it establishes what the game itself does, so the
design can be judged against the game's own model rather than
against plausibility.

**Sources.** Game side: the build 2699 tree at
`~/workspace/gtav-source/GTAV Source/src/dev_ng/` — citations below
are paths relative to that root. LSPDNX side: the verified
9a992f69 tree at `~/workspace/LSPDNX-on-SHVNX` (`src/…` citations)
plus its design record `PURSUIT.md`. Method note: several of the
game's tuning numbers are **data**, not code — the wanted
thresholds, zone radii and hidden-evasion times load from
`data/dispatch.meta` (`game/game/Dispatch/DispatchData.cpp:214`,
`LoadWantedData`), and the chase task's weights/delays/distances
are parsable tunables (PAR_PARSABLE) loaded from tuning files.
Neither data file is in this source drop, so where a number lives
in data this report says so instead of inventing it; every
mechanism, threshold *structure*, and every constant that does
live in code is cited exactly.

---

## 1. The wanted system, as coded

### 1.1 Object model — one CWanted per *player* ped, score underneath, stars on top

`CWanted` (`game/game/Wanted.h`, `game/game/Wanted.cpp`) is owned
by a player ped: `CWanted::Update` asserts its ped
`IsAPlayerPed()` (Wanted.cpp:656–657) and the class is reached
through `CPlayerInfo` (`GetPlayerWanted`). **There is no CWanted
for an NPC.** Everything in this section is therefore the game's
model of *the player's* wanted level; §3.3 returns to what that
means for LSPDNX's NPC suspect.

Internally the level is a **score**, `m_nWantedLevel` (Wanted.h,
member of CWanted), and the displayed stars are a quantization of
that score against per-level thresholds:
`CWanted::UpdateWantedLevel` (Wanted.cpp:1115) compares the score
to `CDispatchData::GetWantedLevelThreshold(level)`
(DispatchData.cpp:393 — the thresholds themselves are
dispatch.meta data). The score is capped at
`nMaximumWantedLevel = GetWantedLevelThreshold(WANTED_LEVEL5) * 2`
(Wanted.cpp, `InitialiseStaticVariables`, :501–508). The same
function derives the response caps per star level — these *are*
in code (Wanted.cpp:1115, UpdateWantedLevel):

| Stars | Max cop cars in pursuit | Max cops in pursuit | Roadblock chance (per 127 per new road segment) |
|---|---|---|---|
| 1 | 1 | 1 | 0 |
| 2 | 2 | 3 | 0 |
| 3 | 2 | 4 | 12 |
| 4 | 2 | 6 | 18 |
| 5 | 3 | 10 | 30 |

(`m_nChanceOnRoadBlock` is documented in the header as "/127 for
each new roadsegment", Wanted.h:536.) `PoliceBackOff()` zeroes
all three caps (Wanted.cpp:1115, end of UpdateWantedLevel).
Helicopter dispatch is likewise level-keyed in the header: first
heli at level 3, second heli / two helis at level 5
(Wanted.h:85–88, `WANTED_LEVEL_HELI_1_DISPATCHED` etc.), and helis
periodically break off to refuel and return
(`CWanted::CalculateHeliRefuel` / `AreHelisRefueling`,
Wanted.h declarations; tunables per level).

### 1.2 Escalation — crimes are queued, witnessed, reported, then scored

Nothing raises the level directly at the moment of the act. The
pipeline is:

1. **Queue.** `RegisterCrime` → `AddCrimeToQ` (Wanted.cpp:1272,
   :2143) places the crime in a fixed queue of **16** slots
   (`Initialise` allocates `maxCrimes = 16`, Wanted.cpp:411–415).
   Each queued crime carries its position, victim, witness list,
   a per-crime **lifetime** and **report delay** (from crime-info
   data via `GetCrimeLifetime` / `GetCrimeReportDelay`,
   Wanted.cpp:334–359), flags for *must be witnessed*, *must
   notify law enforcement*, and *only the victim can notify*
   (AddCrimeToQ, Wanted.cpp:2246–2249). Header defaults for the
   generic path: a crime stays queued 15 s and is reported after
   10 s (`CRIMES_STAY_QD_TIME 15000`, `CRIMES_GET_REPORTED_TIME
   10000`, Wanted.h:76–77).
2. **Witness gating.** `UpdateCrimesQ` (Wanted.cpp:2271) reports
   a crime when either (a) the witness system
   (`CCrimeWitnesses`) marks it witnessed by law
   (`eWitnessedByLaw`), or (b) its report delay elapses. A crime
   that is never witnessed and expires is dropped unreported
   (UpdateCrimesQ removal path). Crimes witnessed only by
   civilians depend on the witness/reporting machinery —
   `ReportWitnessSuccessful` / `ReportWitnessUnsuccessful`
   (Wanted.cpp:3071–3082) — not on a timer alone.
3. **Score.** `ReportCrimeNow` (Wanted.cpp:2801) evaluates the
   crime and adds its increment to the score:
   `m_nWantedLevel += Increment` (Wanted.cpp:2899), then
   re-quantizes via `UpdateWantedLevel` and refocuses the search
   (§1.3). `EvaluateCrime` (Wanted.cpp:2415) holds **hard-coded
   score points per crime** in code (the data penalty is only
   the starting value it overrides): firearm discharge 10, hit
   ped 5, hit cop 20, stab ped 35 (50 under the "punishing"
   localisation), stab cop 100, shoot ped 35/60, stealth kill
   20/40, kill ped 25/40 — all scaled by the wanted multiplier
   `m_fMultiplier`, and by **× 0.333** when the crime is flagged
   `bPoliceDontReallyCare` (EvaluateCrime, Wanted.cpp:2415).
4. **Delay.** A set level does not necessarily take effect
   immediately: `SetWantedLevel` (Wanted.cpp:1317) accepts a
   delay, applied in `Update` when
   `m_TimeWhenNewWantedLevelTakesEffect` passes (Wanted.cpp:
   662–667). The header names the standard delays: default
   **10 s** for a level to go up, **1 s** when the crime was
   spotted by police, **0** instant (`WANTED_CHANGE_DELAY_
   DEFAULT/QUICK/INSTANT`, Wanted.h:81–83).
5. **Escalation while fleeing.** Being *seen* also escalates: at
   wanted level 1, if the player has been spotted and keeps
   driving a vehicle faster than the jacking threshold past
   `m_MaxTimeTargetVehicleMoving`, the level is raised to 2 with
   source `WL_FROM_INTERNAL_EVADING`
   (ReportPoliceSpottingPlayer, Wanted.cpp:3047). Parole is the
   other upward ratchet: any above-minor crime committed on
   parole restores the pre-parole score (ReportCrimeNow,
   Wanted.cpp:2899 area; `PlayerBrokeParole`, :1616).

The score does **not** decay with time. There is no passive
cool-down of the score anywhere in `Update`/`UpdateEvasion`: a
level falls only by being cleared (§1.4) or set down externally.

### 1.3 The search model — a last-spotted point, a search centre, and an "eye" made of cop perception

The search state is three positions/timers (Wanted.h members):
`m_LastSpottedByPolice` (where the player was last seen — this
anchors the escape circle the HUD draws), `m_CurrentSearchArea
Centre` (where searching cops are focused), and
`m_iTimeSearchLastRefocused`.

- **Spotting.** Cop perception is the eye. When a cop's
  perception completes on the player, the game calls
  `ReportPoliceSpottingPlayer` (Wanted.cpp:2958). The report is
  sanity-checked against the spotter's seeing range (with an
  80 m floor when both parties are in vehicles,
  Wanted.cpp:2982–2995), then it **refocuses the search on the
  spot**: `m_LastSpottedByPolice = Coors`,
  `m_CurrentSearchAreaCentre =` the player's current position,
  `m_iTimeSearchLastRefocused = now` (Wanted.cpp:3038–3042),
  marks the player's current vehicle wanted/"hot" when the car
  is known (`bCarKnown` → `bWanted` vehicle flag), and resets
  hidden evasion (§1.4). A reported crime can also refocus the
  search (`ShouldRefocusSearchForCrime`, Wanted.cpp:1786).
- **Searching.** Cops are in the *searching* state when the
  player has left the initial search area and the search was
  last refocused more than **1 s** ago (`CopsAreSearching`,
  Wanted.cpp:985–999; `TIME_PASSED_TO_FLAG_AS_SEARCHING 1000`,
  Wanted.cpp:980). Searching units work the area around
  `m_CurrentSearchAreaCentre`; the wanted incident
  (`m_wantedLevelIncident`, maintained in Update) is what the
  dispatch system keeps resourcing while the level stands.
- **The initial search area.** When a level is first applied,
  the search position is recorded (`m_vInitialSearchPosition`).
  The player is considered still "in" it within **20 m**
  (`s_fSearchAreaDistSq = square(20.0f)`, Wanted.cpp:710) or
  until it times out (`m_iTimeInitialSearchAreaWillTimeOut`,
  set from the tunables `m_InitialAreaTimeoutWhenSeen` /
  `m_InitialAreaTimeoutWhenCrimeReported`,
  ResetTimeInitialSearchAreaWillTimeOut, Wanted.cpp:1830–1834).
  Hidden evasion cannot complete while the player is still in
  the initial area (§1.4) — leaving it is the trigger that
  starts the evasion clock (`m_HasLeftInitialSearchArea`,
  Wanted.cpp:708–736).

### 1.4 Giving up — hidden evasion is the shipped path; radius evasion exists but ships OFF

Two independent evasion mechanisms exist in `Update` /
`UpdateEvasion`:

**(a) Hidden evasion (enabled by default).**
`sm_bEnableHiddenEvasion = true`, `sm_bEnableRadiusEvasion =
false` (Wanted.cpp:507–508, InitialiseStaticVariables). The
sequence, all in `UpdateEvasion` (Wanted.cpp:3577):

1. The player is spotted (or a crime is reported) →
   `RestartPoliceSearch` / `ResetHiddenEvasion` (Wanted.cpp:
   1836, :1801) re-anchor the search and clear the evasion
   start; if the player was *seen*, all evasion credit is
   wiped; if the search merely refocused (crime reported, not
   seen), the time already spent hidden is **banked** minus a
   reduction (`m_DefaultHiddenEvasionTimeReduction`, tunable)
   and restored when evasion next starts (`SetHiddenEvasion
   Time`, Wanted.cpp:1770–1773; ResetHiddenEvasion :1813–1826).
2. The player leaves the initial search area (§1.3) and any
   scripted spawn-delay burns down (`m_fTimeUntilEvasion
   Starts`, from `CDispatchManager::DelayLawSpawn()` +
   `m_ExtraStartHiddenEvasionDelay`, Wanted.cpp:1239–1244) →
   the hidden-evasion clock starts.
3. If the clock exceeds the per-level hidden evasion time —
   `GetTimeSinceHiddenEvasionStarted() >
   CDispatchData::GetHiddenEvasionTime(m_WantedLevel)` →
   the wanted level is set to **CLEAN outright** (not stepped
   down): UpdateEvasion, Wanted.cpp:3609–3613. The per-level
   times are dispatch.meta data (DispatchData.cpp:406), not
   code constants; a script can also suppress the clear for a
   frame (`m_SuppressLosingWantedLevelIfHiddenThisFrame`) or
   force evasion to start (`ForceStartHiddenEvasion`,
   Wanted.cpp:1776).

"Evading" for the difficulty model is separately defined in the
same function: not spotted for 5 s (tunable), or in a vehicle
moving ≥ 5 m/s (tunable), or running on foot (UpdateEvasion,
Wanted.cpp:3620–3670).

**(b) Radius evasion (present, disabled by default).** If
enabled, `Update` measures XY distance from
`m_LastSpottedByPolice`; outside `GetWantedZoneRadius(level)`
(SP/MP radius arrays from dispatch.meta, × a heli multiplier
when the player is in a helicopter, DispatchData.cpp:231) it
accrues `m_TimeOutsideCircle`, and after `GetParoleDuration()`
continuously outside, the score is zeroed (Wanted.cpp:738–770).
Because the static defaults it **off**, the shipped game's
actual give-up rule is hidden evasion alone.

**Difficulty feedback.** While a chase runs, `Calculate
Difficulty` (Wanted.cpp:3274) mixes the level, the player's
distance into the escape radius, and a **uniform random**
component (`fwRandom::GetRandomNumberInRange(0,1)`) under
per-level weights, then **decays** the result the longer the
player has been evading (tunables `m_TimeEvadingForMaxValue` /
`m_MaxValue`). Difficulty drives spawn distance, spawn scoring,
despawn thresholds and cop attributes (shoot rate, accuracy,
vehicle speed modifiers) through the `Tunables::Difficulty`
ranges (Wanted.h) — i.e. a long chase measurably softens the
response's spawning/accuracy parameters, by design.

### 1.5 Who joins, who breaks off

- **Dispatch.** While a level stands, `CWanted` maintains a
  wanted incident with the incident manager (Wanted.cpp,
  Update) and `CDispatchManager` resources it subject to the
  §1.1 caps. `UpdateCopPeds` (called every Update) keeps cop
  relationship/target state pointed at the wanted ped.
- **Ambient cops** near a crime or a fleeing player are pulled
  in directly: `AlertNearbyPolice(Coors, Radius, pCriminal,
  bAttemptArrest)` (Wanted.cpp:1917) raises a threat-response
  on nearby law peds; `WorkOutPolicePresence` (Wanted.cpp:
  1858) counts nearby police for presence-driven logic.
- **Break-off.** Individual response units are retired by the
  dispatch despawn rules, whose limits are difficulty-scaled;
  the header defaults (Wanted.h:714–767, `DespawnLimits`):
  a unit lagging more than **250 m** behind is a despawn
  candidate, clumping is checked inside 250 m / 10 m. When the
  level clears to CLEAN, `UpdateWantedLevel` resets the
  reported-crimes queue and (in network games) anonymises the
  ped's damage record so ex-chasers drop the target
  (Wanted.cpp:1115, clean branch); on-duty response ends with
  the level, not with distance.
- **Amnesty/parole edges.** Script/cheat clears start an
  amnesty window (`m_DefaultAmnestyTime`, SetWantedLevel,
  Wanted.cpp:1317); the one-star parole path
  (`SetOneStarParoleNoDrop`, `ClearWantedLevelAndGoOnParole`,
  Wanted.cpp:1595–1643) is the pull-over outcome: level held at
  a flashing 1 (`m_MaintainFlashingStarAfterOffence`) until
  parole expires or a real crime restores the old score.

### 1.6 What is NOT in the code

The numeric thresholds per star, the per-level zone radii, the
per-level hidden-evasion times, the parole duration and the
crime-info table (penalties/lifetimes/report delays per crime)
are all parsed data (dispatch.meta + crime info + wanted
tunables). Any report quoting "the game's" exact star
thresholds or exact evasion seconds from this source drop alone
would be quoting data that is not here. The *shape* — score →
thresholds → caps; hidden-time-per-level → clean — is fully in
code, as cited.

---

## 2. The chase AI, as coded

### 2.1 Where a chase comes from

`CTaskVehicleChase` (`game/task/Combat/Subtasks/TaskVehicle
Chase.h/.cpp`) is a **combat subtask**: it is what a ped in a
vehicle runs against a target in a vehicle while in combat. The
game creates it in exactly two places:

- the combat layer itself — `CTaskVehiclePersuit::ChaseInCar_
  OnEnter` (TaskVehicleCombat.cpp:613–631) creates it for the
  combat target, and, telling detail, if the target is **not
  the player** it sets the aggressive-move delay to a random
  **15–20 s** band (TaskVehicleCombat.cpp:625–628) — the game
  deliberately makes AI-vs-AI chases less aggressive than
  AI-vs-player chases;
- the script command `TASK_VEHICLE_CHASE`
  (commands_task.cpp:4489–4521), which requires both peds to be
  in vehicles and hands the ped a scripted CTaskVehicleChase.

A per-target `CVehicleChaseDirector` (VehicleChaseDirector.cpp)
coordinates every chase task aimed at the same target (§2.3).

The task quits immediately if its ped is not driving or its
dominant target is gone (`ProcessPreFSM`,
TaskVehicleChase.cpp:254–266). Everything else — how long the
chase lasts, whether it is reinforced — belongs to the combat/
wanted layers above it, not to the chase task.

### 2.2 Closing distance — a state machine over vehicle-AI driving tasks

The FSM (TaskVehicleChase.h:29–44): `Start → Analyze →
{CloseDistance, Block, Pursue, Ram, SpinOut, PullAlongside,
PullAlongsideInfront, Fallback} → Finish`. On Start the ped is
put in racing mode (`SetDriverRacingModifier(0.5)`, vehicle
flags `bIsRacing`, `bAllowBoundsToBeRaised`,
`bIsRacingConservatively`; TaskVehicleChase.cpp:380–406).

- **CloseDistance** is a plain automobile goto: it builds a
  `CTaskVehicleGoToAutomobile` via `CVehicleIntelligence::
  CreateAutomobileGotoTask` (CloseDistance_OnEnter,
  TaskVehicleChase.cpp:421–441) and runs it until the situation
  (distance/dot/speeds, recomputed every frame in
  `ProcessSituation`) says the chase proper is appropriate.
- **Pursue** runs `CTaskVehiclePursue`
  (`game/vehicleAi/task/TaskVehiclePursue.cpp`), whose speed
  model is the heart of "closing": with an *ideal distance*
  (chase tunable, script-overridable, §3.3) plus a per-unit
  *desired offset* assigned by the Director,
  `CalculateCruiseSpeedForPursue` (TaskVehiclePursue.cpp:
  335–422) sets cruise speed by Manhattan distance to the
  target: **outside** the ideal distance, speed lerps from the
  target's own speed (at the ideal) up to the vehicle's full
  cruise speed as the gap grows (the matching-speed band itself
  widens with the speed difference); **inside** it, speed is
  the target's speed scaled down by a back-off multiplier —
  the unit holds station behind the target instead of
  overrunning it. A second clamp limits speed when the unit is
  badly angled to the target (`ClampCruiseSpeedForPursue`,
  :429–481).
- All driving underneath is the standard vehicle-AI goto stack
  with the mission parameters the chase loads per state
  (`LoadVehicleMissionParameters`) — pathfinding, avoidance and
  traffic behaviour are the game's, not chase-specific code.

### 2.3 Aggression — deliberate manoeuvres, gated by geometry, chosen by weighted dice, coordinated centrally

Contact in a game chase is **not** emergent. There are four
dedicated aggressive manoeuvres, each a real vehicle-AI task:

- **Ram** — `CTaskVehicleRam` (vehicleAi/task/TaskVehicle
  Ram.cpp): drives at the target vehicle itself with
  `DF_DontAvoidTarget` and arrive-distance 0 (Ram_OnEnter,
  :146–159) at full cruise speed. Contact is detected from the
  frame collision history (`IsMakingContact`, :196–204). A
  normal ram **backs off after contact** (a back-off timer
  scales cruise speed by distance to the target, Update
  CruiseSpeed, :229–318); a **continuous** ram keeps pushing
  at a speed capped to the target's velocity — the "pinch"
  mode, used when another unit is cruising in front to block
  (Director, §below).
- **SpinOut** — `CTaskVehicleSpinOut` (created in
  SpinOut_OnEnter, TaskVehicleChase.cpp:627–645): the PIT
  analogue — a dedicated task that strikes to rotate the
  target. Its success is measured from contact + the target's
  resulting state (`HasSpinOutMadeContact` /
  `IsSpinOutSuccessful`, TaskVehicleChase.cpp).
- **Block** — `CTaskVehicleBlock` family
  (vehicleAi/task/TaskVehicleBlock.h): get in front of the
  target and control its speed — with sub-behaviours
  `BlockCruiseInFront`, `BlockBrakeInFront` and
  `BlockBackAndForth` (TaskVehicleBlock.h:198, :329, :410).
- **PullAlongside** (and PullAlongsideInfront) —
  `CTaskVehiclePullAlongside`, primarily to enable drive-bys:
  it is only available when someone in the unit can do
  drive-bys (`CanPullAlongside`, TaskVehicleChase.cpp:
  961–987).

**When a manoeuvre may start** is deterministic geometry +
state, evaluated from Pursue (and some from Analyze): each
manoeuvre has situation windows in the chase tunables —
straight-line distance, min target speed to start/continue,
dot-product (alignment) windows, target steer-angle caps, max
time in state (TaskVehicleChase.h:146–203, the Ram / SpinOut /
PullAlongside / AggressiveMove tunable structs) — plus hard
capability rules in code: no ramming or spinning from a
non-car, no ramming a `FLAG_BIG` or flying target
(`CanRam`/`CanSpinOut`, TaskVehicleChase.cpp:1000–1056), no
aggressive move at all unless the unit is roughly facing the
target (facing dot ≥ 0.707, `CanMakeAggressiveMove`,
:919–954), the vehicle AI must be in real (not dummy) LOD,
and the per-ped combat attribute `TimeBetweenAggressiveMoves
DuringVehicleChase` can lengthen the delay or, at exactly 0,
**disable aggressive moves entirely** (`ProcessAggressive
Move`, :2393; `CalculateAggressiveMoveDelay`, :750–782).

**Which manoeuvre, and when,** is the randomized part. From
Pursue, once the aggressive-move delay has expired
(`ShouldMakeAggressiveMove`, TaskVehicleChase.cpp:2707), the
choice among the *currently appropriate* manoeuvres is a
**weighted random draw** (`fwRandom`) over the tunable weights
`m_WeightToRamFromPursue / …Block… / …SpinOut… /
…PullAlongside…` (`ChooseAggressiveMoveFromPursue`,
:1142–1236). In a low-speed chase the weights are skewed in
code: Block ×2.0, Ram ×0.5 (:1162–1168). The delay between
moves is a fresh uniform random draw in the task's
[min, max] band each time a move starts (:750–782). One
escalation is deterministic: a **frustration timer** accrues
whenever the unit *could* make an aggressive move; past
**10 s** of frustration the next choice is forced to Ram if
ramming is appropriate (`IsFrustrated`, :1867–1871;
ChooseAggressiveMoveFromPursue :1170–1173), and a successful
move resets the timer while a failed one zeroes the delay —
the unit retries sooner (ProcessAggressiveMove, :2437–2450).

**Coordination is central, not per-unit.** The Director
(VehicleChaseDirector.cpp, `UpdateBehaviorFlags`, :246–435)
runs over all chase tasks on one target and enforces, via
Director-source behavior flags on each task:

- **at most one unit making an aggressive move at a time**,
  and **only the closest pursuer** may make one at all
  (`bTaskCantMakeAggressiveMove = … || !bIsClosestPursuer`,
  :374);
- at most one unit pulling alongside, and at most one unit
  cruising in front to block (a unit in Pursue may not start a
  block while another is cruising in front, :352–374);
- when a unit *is* cruising in front to block, the closest
  pursuer's ram becomes **continuous** — the pinch (§2.3 Ram);
- pursuers are assigned **staggered desired offsets** every
  0.5 s so they form a convoy instead of a pile: each
  successive unit is placed one target-length + 5.0 m further
  back, assigned by a deterministic position score
  (`UpdateDesiredOffsets`, :437–581; stagger increment
  :520).

**Rubber-banding is real and coded.** `ProcessCheatPower
Increase` (TaskVehicleChase.cpp:2486) scales the unit's engine
power by how far its speed falls short of its desired speed
(`CalculateCheatPowerIncrease`, :784, tunable Cheat struct),
gated to near-straight steering; and `ProcessCheatFlags`
(:2460) sets grip / traction-control / stability-control cheat
flags on the chase vehicle outside handbrake turns. The
chase is also helped by the driver racing modifier set at
Start (§2.2). None of this is exposed to the target side; it
is why game pursuers recover from mistakes faster than the raw
vehicle model would allow.

### 2.4 Blocking and roadblocks — two different systems

- **In-chase blocking** is the Block state / `CTaskVehicle
  Block` above: a chase unit gets ahead and brake-controls the
  target. The wanted system adds the static cordon notion —
  at `WANTED_CIRCLE_POLICE_CORDON` (100 m) "the police will
  try to block the player" (Wanted.h:90) — which is the
  dispatch-side positioning of responding units around the
  search centre, not a chase-task behaviour.
- **Roadblocks proper** (parked cars across a road ahead) are
  owned by the **dispatch** layer, not the chase layer:
  `CDispatchManager` rolls `m_nChanceOnRoadBlock` (per-star
  values in §1.1) per new road segment ahead of a *wanted
  player's* route and builds them via `game/game/Dispatch/
  RoadBlock.cpp`. There is no path by which a chase task, or a
  script, asks for a roadblock against an arbitrary NPC
  target; the roll is keyed to the player's wanted incident.

### 2.5 Helicopter and boat chases

- **Heli:** `CTaskHeliChase` (TaskHeliChase.cpp) is a minimal
  3-state task (Start/Pursue/Finish, :56–61) that follows the
  target via `CTaskVehicleGoToHelicopter` holding a tunable
  minimum height above terrain (:231). It is created by the
  heli combat layer (`CTaskHeliCombat`, TaskHeliCombat.cpp:
  340) and by the script command `TASK_HELI_CHASE`
  (commands_task.cpp:4637). Shooting, when it happens, belongs
  to the paired combat task, not the chase task. Dispatch of
  helis against the player is the wanted system's (§1.1),
  including the refuel cycle.
- **Boat:** `CTaskBoatChase` (TaskBoatChase.h) is likewise
  Start/Pursue/Finish, reusing `CTaskVehiclePursue` for the
  follow at a tunable ideal distance, coordinated by
  `CBoatChaseDirector` (per-target offsets, the same pattern
  as §2.3's Director), created from `CTaskBoatCombat`
  (TaskBoatCombat.cpp:379). There is no boat ram/block
  repertoire — pursuit only. `CTaskPlaneChase` /
  `CTaskSubmarineChase` exist in the same Subtasks folder with
  the same follow-only shape.

### 2.6 What makes a game unit abandon the chase

At the chase-task level: only loss of the preconditions — the
ped leaves the driving seat or the dominant target becomes
invalid (ProcessPreFSM, TaskVehicleChase.cpp:254–266), plus
the combat task above it ending (target dead, target lost to
perception, combat resolved). Fallback is a tactical state,
not abandonment: bikes that end up alongside fall back instead
of forcing an aggressive move (`ShouldFallBack`,
:3253). At the system level, a *player* chase ends when the
wanted level clears (§1.4/§1.5): dispatch stops resourcing the
incident and despawn rules (250 m lagging default, §1.5)
retire units that fall behind. The chase task itself contains
**no timer, no distance give-up, and no "escape" concept** —
escape is entirely the wanted layer's hidden-evasion verdict,
after which there is nothing left to chase.

### 2.7 Deterministic vs randomized vs data

- **Deterministic:** all state-entry/continue geometry
  windows; the Director's caps (one aggressor, closest only,
  one alongside, one in-front block) and convoy offsets; the
  Pursue speed-shaping formulas; ram back-off behaviour;
  frustration ≥ 10 s forcing Ram; hidden-evasion and search
  mechanics in §1 (subject to their data timers).
- **Randomized:** aggressive-move *selection* (weighted draw
  among appropriate moves) and *delay* (uniform in [min,max]
  per move); wanted difficulty's random weight; dispatch spawn
  scoring's randomness weight.
- **Data (not in this source drop):** the actual weights,
  delays, distances and speed windows of the chase tunables;
  wanted thresholds/radii/hidden-evasion times (dispatch.meta);
  crime-info penalties/lifetimes. The 15–20 s non-player-target
  delay band and the 10 s frustration threshold above are in
  code, as cited.

---

## 3. Parallels, inventions, and riding the game

LSPDNX's shipped design, as verified in the tree: a pursuit
opens **only** from a traffic-stop flee-car — the stop's arrival
scenario roll with `kScenarioFleeVehPct = 7`
(src/pullover.cpp:1201, roll at :1210, flee ends the stop at
:1243–1245 and `PursuitStartFromStop` latches at :1256) — or
from a callout (`PursuitStartFromCallout`,
src/backup_pursuit.cpp:5420, called from src/callouts.cpp:3974
and :4004); `PursuitStart` (src/backup_pursuit.cpp:5324)
refuses a second concurrent pursuit. The suspect is driven by
`TASK_VEHICLE_DRIVE_WANDER` re-issued **only on phase change**
(PursuitDriveIssue, :5282–5292) from the phase table
(:5064–5073): phase 1 = 26 m/s / style 786469, phase 2 at
30 s = 33 m/s / 786468, phase 3 at 90 s = 40 m/s / 786468 —
**purely time-driven**. The PIT is the player's, judged by
LSPDNX: contact under 4.5 m is sampled on the 500 ms beats and
at contact end a swing of yaw > 35° with speed scrub > 40%
counts "clean", which rolls the phase chance — 0% / 25% /
40% for phases 1/2/3 (`PursuitPitChancePct`, :5078–5080) —
for an alternating scripted effect, tyre burst or engine kill
(`PursuitPitTick500`, :6390–6450); AI units never PIT — in the
Backup hunt branch they containment-follow
(`TASK_VEHICLE_FOLLOW` inside 32 m, `TASK_VEHICLE_DRIVE_TO_
COORD` re-issued every 2 s beyond it, :1461–1480).
`TASK_VEHICLE_CHASE` appears nowhere in `src/` (grep-verified
for this pass). A separate **levels** axis (1–5) drives
roadblocks: +1 per 90 s, capped at 5, +1 instantly on officer
down / shots fired / block bypassed, never falling
(`PursuitLevelAt`, :5096–5100), with a composition table —
cars 1/2/2/2/2 and spike-strip chance 0/0/40/40/40%
(`kPuBlockComps`, :5119–5125) — deployed automatically from
90 s into the pursuit at ≥ 60 s intervals (:5107–5108) or
manually from the Pursuit page. Escape is distance-based:
an officer within 150 m (air unit within 250 m) counts as
visual, and **30 s without visual ends the pursuit Lost**
(:6565, :6571, :6575).

### 3.1 Where LSPDNX already parallels the game

- **Escalation gates contact.** Both systems begin a chase as
  pure following and unlock contact tactics only after
  escalation. The game gates aggressive moves behind a delay,
  geometry windows and the Director (§2.3); LSPDNX gates the
  judged PIT behind phase 2 — the menu text is literally "Not
  yet (phase 1)" (PursuitPitText, :6380). Same doctrine,
  different trigger (situation vs clock).
- **The follow itself.** The game's Pursue holds station
  behind the target at an ideal distance, backing off inside
  it (§2.2, TaskVehiclePursue.cpp:335–422). LSPDNX's Backup
  hunt does the same job by hand: FOLLOW with min-distance 12
  inside 32 m (:1470–1472). The *intent* — hold behind, don't
  overrun — is the game's; the machinery is re-implemented.
- **Roadblocks scale with the level, strips come late.** The
  game rolls roadblocks per segment at 0/0/12/18/30 per 127
  from level 3 (§1.1) and its cordon concept sits at 100 m
  (Wanted.h:90). LSPDNX's levels put spike chance at 0 until
  level 3, then 40% (:5119–5125). Divergence at the low end:
  LSPDNX can place a plain-car block from level 1 (manual) /
  level 2 (auto at 90 s), where the game's chance is 0 until
  level 3 — LSPDNX is *more* willing to block early than the
  game is.
- **Air joins on escalation.** Game: heli dispatched at
  wanted level 3, second at 5 (Wanted.h:85–88). LSPDNX: one
  air join per pursuit when the seam escalates (phase ≥ 3 or
  level ≥ 5, `PursuitSeamEscalated`, :5310 area). Same shape.
- **Escape is a sustained unseen window.** Game: leave the
  20 m initial area, then stay hidden for the per-level
  hidden-evasion time → clean (§1.4). LSPDNX: 30 s without
  "visual" → Lost (:6575). Same shape; §3.2 notes the
  mechanism difference.
- **The fleeing driver is a wander task.** The game's own
  fleeing NPC drivers are script-issued wander/flee drivers;
  there is no inverse "flee" chase FSM in the examined task
  set. LSPDNX's wander-driven suspect on script driving styles
  (:5282–5292) is the game's own idiom.

### 3.2 Where LSPDNX invents (no game counterpart)

Listed plainly, as tasked:

1. **The phase model itself** — boundaries at 30 s / 90 s and
   the 26/33/40 m/s wander-speed ladder. The game chase has no
   time phases at all. Worse, the slopes run opposite: the
   game's chase *softens* over time (difficulty decays while
   the target evades, §1.4), while LSPDNX's suspect gets
   faster and its PIT vulnerability grows. Neither is "wrong"
   — but the phase ladder is LSPDNX's invention, and it is
   not how the game escalates anything.
2. **The PIT probabilities (25% / 40%) and the "clean"
   definition.** The game has no probability-of-effect roll
   and no judgement pass: its Ram/SpinOut are manoeuvre tasks
   whose outcome is physics, measured by collision history
   (§2.3). The probability machinery that *does* exist in the
   game's pursuit is (a) the weighted choice of *which*
   manoeuvre to attempt, (b) the roadblock chance per
   segment, (c) crime score increments. LSPDNX's roll —
   deciding whether a geometrically clean player PIT *takes
   effect*, and then applying a scripted impairment (tyre /
   engine, alternating) instead of a physical outcome — has
   no counterpart anywhere in the game's chase or wanted code.
3. **The levels clock and composition table** (+1 per 90 s,
   event bumps, 1/2/2/2/2 cars, 40% strips, ~250 m-ahead
   placement, 90 s/60 s deployment cadence). The game's
   roadblocks are a dispatch probability against the player's
   route with game-chosen placement (§2.4); nothing in the
   game composes a block from a per-level table on a timer.
4. **The Lost rule as specified** — "visual" = an officer
   within 150 m (250 m air), flat 30 s. The game's evasion is
   stateful in a way the flat timer is not: spotting resets
   the clock but *banks* partial hidden credit minus a
   reduction, the clock cannot start inside the 20 m initial
   area, and the required hidden time varies per level (§1.4).
   LSPDNX's version is a deliberate simplification, not a
   reproduction.
5. **Surrender-when-boxed, the bail-out trigger set, the
   one-pursuit singleton, and the 7% flee roll** — LSPDNX /
   Traffic-Manager constructions. The game has no traffic-stop
   layer, no surrender concept in the chase layer (its busted
   flow is player-side), and runs a chase Director per target
   with no global one-chase limit.

### 3.3 Where LSPDNX could ride the game's systems

**(a) `TASK_VEHICLE_CHASE` for Backup pursuit units — real,
script-supported, the one substantial opportunity.**
The command exists for scripted callers and is registered
SECURE (commands_task.cpp:4489; registration :9160), together
with its two tuning commands — behavior flags
(`SET_TASK_VEHICLE_CHASE_BEHAVIOR_FLAG`, :4524, registration
:9165) whose flag set is kept in sync with the task's
(TaskVehicleChase.h:47–59), and ideal pursuit distance
(`SET_TASK_VEHICLE_CHASE_IDEAL_PURSUIT_DISTANCE`, :4544,
registration :9166), both applying as Script-source overrides
on the task.
*What it replaces:* the hand-issued hunt branch (:1461–1480) —
FOLLOW inside 32 m, DRIVE_TO_COORD re-issued every 2 s beyond
— with the game's own FSM: CloseDistance approach, Pursue with
the §2.2 speed-shaping and station-keeping, Director convoy
offsets and caps for multiple units.
*Control cost, honestly:* LSPDNX's "AI never PITs" doctrine
survives only by setting the disabling flags
(`BF_CantMakeAggressiveMove`, or individually CantRam /
CantSpinOut / CantBlock) — with them set, units pursue (and,
if allowed, block) but never strike; the flags are per-task
and script-settable, so the phase model could even map onto
them (phase 1–2: no aggression; phase 3: allow Block) — but
that mapping is binary per manoeuvre class, and once a class
is allowed, *which* unit attempts it and *when* belongs to
the Director and the weighted dice, not to LSPDNX. The task
also quits silently when its preconditions lapse (§2.6), so
the existing supervision beats must watch and re-issue —
LSPDNX already runs that shape of supervisor for everything
else. And per the mod's standing native rule (the custody
pass precedent), SECURE registration in this source proves
the game side only: the three hashes still need the SDK index
check and an on-port probe before any build relies on them.
Whether the game's chase *feels* right on the port is
hardware speculation until tried.

**(b) `TASK_HELI_CHASE` for the Backup air unit — real, small.**
Script command exists (commands_task.cpp:4637) creating the
§2.5 follow task. It would replace hand-tasking the heli's
follow; LSPDNX's 250 m visual-hold bookkeeping (:6571) is its
own and would stay. Small gain, small cost, same native-
verification caveat as (a).

**(c) The wanted/search system for the suspect — nothing to
ride.** `CWanted` exists only for player peds (§1.1;
Wanted.cpp:656–657). No script command, and no other caller in
the examined code, attaches a wanted level, a search centre,
or an evasion timer to an NPC. LSPDNX's levels, phases and
Lost rule therefore **cannot** be replaced by the game's
wanted system; at most they could borrow its shape (a
last-seen anchor, banked hidden credit, per-level hidden
times) as design input to LSPDNX's own implementation. The
point is sharpened by shipped behaviour: on duty LSPDNX holds
the *player's* wanted at zero (src/duty.cpp:102–103, restored
to 5 off duty at :156/:188; src/core.cpp:2019–2020), so in
shipped play the game's entire wanted apparatus is idle by
design — the mod's pursuit and the game's pursuit never meet.

**(d) Roadblocks — nothing to ride for an NPC chase.** The
dispatch roadblock roll is keyed to the player's wanted
incident (§2.4); there is no script surface that requests a
roadblock against an arbitrary target. LSPDNX's deployment
engine (§3, levels) stands as the only route.

**(e) The suspect's driving — nothing better to ride.** No
flee counterpart to the chase FSM exists in the examined task
set; the game's fleeing drivers are wander/flee tasks issued
by scripts, which is what LSPDNX already does (§3.1). The
phase ladder above the wander is LSPDNX's to keep, change or
drop on its own merits — the game offers no escalation model
for a fleeing NPC driver to adopt.

---

## 4. Assumption check

**No shipped LSPDNX pursuit assumption about the game's
behaviour was found that this source proves wrong.** The
design record presents its numbers as the mod's own starting
values ("V1 numbers… unproven on hardware", PURSUIT.md), and
the tree matches the record exactly — phase table, PIT
chances, level clock, latch, Lost rule — including the
self-test that pins the same values (src/backup_pursuit.cpp:
6767–6783). LSPDNX also never assumes the game's ambient
systems will react to its NPC suspect (correct, per §1.1/§3.3c)
and never leaves the player's wanted to the game during a
pursuit (§3.3c). Two clarifications the source does support,
stated for the record rather than as errors:

1. The design record's reason for keeping AI units out of
   contact tactics — that AI PIT would mean redesigning the
   pursuit supervisor — is an **LSPDNX architecture cost, not
   a game limitation**: the game ships a script-assignable
   chase task whose ram/spinout/block can each be disabled by
   script flag (§3.3a). The supervisor-redesign cost is real
   either way; the game's capability is not the blocker.
2. PURSUIT.md's statement that the phase model re-issues the
   suspect's drive "only on phase change" and that the initial
   handover from the stop's own wander call is seamless was
   verified against the tree (src/pullover.cpp:1248–1249 →
   src/backup_pursuit.cpp:5282–5292): accurate as written.

---

## 5. Scope and integrity statement

Desk pass only: no LSPDNX code was written or edited, no
candidate was built, and the only files created are this
report and its root copy. The 48-file `src/` sha256 manifest of
`~/workspace/LSPDNX-on-SHVNX` taken before this pass and
re-taken after it are **byte-identical**. The frozen candidate
**9a992f69**, the separate **dc2eb6f0** build, and the v2 line
are unaffected by this pass. **LSPDNX's shipped pursuit design
remains in force in full** — phases, PIT chances, levels,
latch and Lost rule as documented in PURSUIT.md and verified
above — until StarkillerVv rules on these findings.
