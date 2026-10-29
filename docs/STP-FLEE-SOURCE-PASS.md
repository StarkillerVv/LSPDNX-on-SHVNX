# STP Flee/Compliance Source Pass — the game's flee/surrender decision vs LSPDNX's scenario roll (2026-10-29)

**Desk pass ONLY.** No code was written, no candidate produced, and no
file in the LSPDNX tree was edited. The 48-file `src/` manifest of
`~/workspace/lspdnx-rewrite` was hashed before and after this pass and
is **byte-identical** to the accepted **9a992f69** source ZIP (§5).
The frozen candidate 9a992f69, `dc2eb6f0`, and the v2 line are
unaffected; the shipped scenario roll remains in force until
StarkillerVv rules on the design note in §3.

**Sources.** Game side: the build 2699 tree at
`~/workspace/gtav-source/GTAV Source/src/dev_ng/` (all game citations
below are relative to that `src/dev_ng/` root). LSPDNX side: the
verified 9a992f69 tree at `~/workspace/lspdnx-rewrite/src/`.

---

## 0. The shipped roll, as it stands (LSPDNX side)

The scenario roll is `StopScenarioRoll()` in `pullover.cpp:1210–1284`,
with its design record in the block comment at `pullover.cpp:1167–1200`.

- **Numbers and mechanism.** Two constants, `pullover.cpp:1201–1202`:
  `kScenarioFleeVehPct = 7`, `kScenarioFleeTotalPct = 10`. The roll is
  one draw, `MISC::GET_RANDOM_INT_IN_RANGE(0, 100)` at
  `pullover.cpp:1226` (the native is the game's script RNG,
  `game/script/commands_misc.cpp:5762`): roll < 7 → **flee by car**
  (7%), 7 ≤ roll < 10 → **flee on foot** (3%), roll ≥ 10 → **comply**
  (90%).
- **When.** Once per arrival at Stopped: the roll hooks both entries
  into the stopped hold, `StopArrived` (`pullover.cpp:1314–1321`) and
  `StopHardStop` (`pullover.cpp:1296–1307`), after the persona stop
  count. Every arrival re-rolls — initial pull-over, hold-horn/marker
  repositions, the follow endpoint. Nothing rolls while Follow or
  Mimic is driving the car (no parking arrival occurs), and nothing
  rolls during a fleet test (`pullover.cpp:1212`).
- **Inputs that modify it: none.** The roll is flat by documented
  design ("no source concretely supports a driver-factor modifier…
  so none is applied", `pullover.cpp:1177–1179`). The driver's
  persona, record, wanted state, impairment, the officer's weapon
  state, distance and backup presence are all unread by the roll;
  the persona slot is captured only to hand to the pursuit. The only
  gates are availability gates: fleet test active → no roll; any of
  the RNG / wander / smart-flee / leave-vehicle natives unprobed →
  the roll fails closed to comply and still posts its one
  `EV_SCENARIO` journal event (`pullover.cpp:1213–1225`).
- **Provenance (per the in-tree record).** The 10% total is inherited
  from the original SanScript LSPDNX's own flee chance; the 7/3 split
  is a documented v1 choice — "the sources carry no foot probability"
  (`pullover.cpp:1174–1176`). LSPDFR's `ScenarioMult` INI multiplier
  (default 1.0) is deliberately not applied.
- **Flee by car, executed** (`pullover.cpp:1238–1257`): handles are
  captured, "Driver fled!" posts, the stop ends through the normal
  funnel (`StopEnd(kStopFled)`, all stop state and blips torn down),
  and only then is the flee issued on the captured handles:
  `TASK_VEHICLE_DRIVE_WANDER(drv, veh, 30.0f, 786469)` (AVOIDCARS).
  `PursuitStartFromStop(drv, veh, fleeSlot)` (`pullover.cpp:1256` →
  `backup_pursuit.cpp:5409–5419`) immediately adopts the pair into
  the pursuit, which owns the chase, the evading charge and the
  wanted writes from there.
- **Flee on foot, executed** (`pullover.cpp:1258–1282`): same funnel,
  then `TASK_LEAVE_VEHICLE(drv, veh, 0)` followed by
  `TASK_SMART_FLEE_PED(drv, player, 100.0f, -1, false, false)` — the
  game's own smart-flee task (§2), fleeing the officer, stop
  distance 100 m, no time limit. No pursuit object adopts a foot
  flee; the car stays where it stopped. Recapture is the generic
  custody route: the **tackle** — `CustodyTackleContext`
  (`custody.cpp:695–727`) fires when the on-duty officer is on foot,
  sprinting at ≥ 5.3 m/s, with a ped inside 2 m who is fleeing
  (`IS_PED_FLEEING` where the probe lands, `custody.cpp:721–723`;
  fallback: ped speed > 2.5 m/s). The tackle-complete leg
  (`custody.cpp:3091–3104`) lands the entry arrested:
  `SET_ENABLE_HANDCUFFS` plus `TASK_HANDS_UP(ped, 3000, officer, -1, 0)`.
- **No second roll exists.** The contact/menu system states it
  outright: "There is NO flee roll… a contact driver never flees
  from a menu" (`ped_menus.cpp:45–47`).
- **Every TASK_HANDS_UP call site** (whole tree; durations in ms,
  all with face-target = the officer, face duration −1, flags 0):
  - `custody.cpp:992` — Detain verb: duration **−1** (infinite),
    the detained hold itself; fallback is a stand-still if the
    native is unprobed.
  - `custody.cpp:1019` — the arrest tail (`CustodyApplyArrest`):
    **3000**, the arrest presentation beat, with
    `SET_ENABLE_HANDCUFFS` set just above it.
  - `custody.cpp:2921` — detained-state watchdog: re-issues
    `TASK_HANDS_UP(ped, -1, …)` only when `GET_IS_TASK_ACTIVE`
    says the task actually died (re-issuing a live one restarts
    its raise phase — the "arm pump" the comment records).
  - `custody.cpp:2931–2936` — watchdog fallback when the
    task-state probe missed: one 4000 ms issue, then
    `UPDATE_TASK_HANDS_UP_DURATION(ped, 4000)` extensions on a
    2 s beat (extends without restarting); `custody.cpp:2941` is
    the both-probes-missed cadence (re-issue −1 every 2 s).
  - `custody.cpp:3097` — tackle completion: **3000**.
  - Outside the stop/custody core: `callouts.cpp:1043` (callout
    Arrest verb, 3000), `callouts.cpp:1361` (scene effect, 60000),
    `callouts.cpp:3183` and `:3919` (8000), `backup_pursuit.cpp:2235`
    (3000), `backup_pursuit.cpp:5507` (pursuit custody claim, 3000),
    `backup_pursuit.cpp:6676` (8000).

---

## 1. The game's decision inputs, as coded

The first structural fact: **the game has no "traffic stop" decision
for an AI driver, and no "comply" outcome in its threat model at
all.** What exists is (a) a general threat-response system that
decides **fight or flee** when a ped perceives a threat event,
(b) a dedicated aimed-at surrender reaction (a timed hands-up pose,
not a disposition), (c) police pursuit machinery in which a pursued
criminal's fleeing is assigned, not decided, and (d) the paired
arrest tasks, in which the crook's compliance is choreographed by
the task pair rather than chosen by the crook. A driver who is
merely stopped — no threat event perceived, no crime/pursuit
attached — is never asked any question by this code, and does
nothing. Each input below is marked **[deterministic]** (a
condition) or **[randomized]** (a dice roll, with its RNG call).

### 1.1 The trigger: a perceived threat event, perception-gated

Nothing decides anything until an event reaches the ped's
intelligence and a response task is created:

- **Being aimed at (player only).** `EVENT_GUN_AIMED_AT` is
  generated by the player's targeting code
  (`game/Peds/PedWeapons/PlayerPedTargeting.cpp:1805–1831`) only
  when `CEventGunAimedAt::IsAimingInTargetSeeingRange` passes
  (`game/event/EventWeapon.cpp:323–368`): the target must
  *perceive* the aimer — target seeing range/angle, with the
  event's own caps `MAX_PERCEPTION_DIST = 25.0f` and angle cosine
  `0.707f` (`EventWeapon.cpp:55–56`). The weapon must be a real
  threat: unarmed/melee weapons route to a melee-action event
  instead (dangerous-looking melee only inside 2 m), non-violent
  weapons to a different event. **[deterministic]** — distance,
  facing/line-of-sight (perception), and weapon class are all
  conditions; there is no "did he notice the gun" dice.
- **Gunshots / whizz-bys / impacts, damage, shocking events.**
  These feed the same response path (handlers at
  `game/task/Combat/TaskThreatResponse.cpp:533–571`: perceived
  gun, directly-threatened flags). Damage creates a threat
  response against the inflictor directly
  (`game/event/EventDamage.cpp:4143`, `:4188`); enemy-ped and
  investigate-threat reactions likewise
  (`game/event/EventReactions.cpp:39`, `:83`).
- **Event → task mapping is data, factory-built in code.** The
  ped's decision maker (data) picks a response task type; the
  factory (`game/event/EventResponseFactory.cpp`) builds it. For
  the aimed-at family the factory holds both surrender and
  threat-response outcomes: `TASK_HANDS_UP` →
  `CTaskReactToGunAimedAt` gated on a `CanPutHandsUp` test
  (`EventResponseFactory.cpp:175–181`), and
  `TASK_REACT_TO_GUN_AIMED_AT` → a full `CTaskThreatResponse`
  (`EventResponseFactory.cpp:183–198`). A generic flee response
  is a threat response with a `TR_Flee` override forced
  (`EventResponseFactory.cpp`, `TASK_SMART_FLEE` case). Which
  type a given ambient ped's decision maker assigns to a given
  event is decision-maker **data**, not code in this tree — the
  code-side fact is that both outcomes exist and neither is a
  probability.

### 1.2 The fight-or-flee decision: `CTaskThreatResponse`

Class at `game/task/Combat/TaskThreatResponse.h:31`; the decision
is `DetermineThreatResponseState`
(`TaskThreatResponse.cpp:647–728`), a six-layer cascade in strict
priority — rules → task override → combat behaviour → attributes
→ personality → fallbacks. The first layer that answers wins;
only layer 5 rolls dice.

1. **Rules [deterministic]** — `ChooseThreatResponseFromRules`
   (`:1959`) → `ShouldAlwaysFleeDueToRules` (`:2296`) /
   `ShouldAlwaysFightDueToRules` (`:2257`):
   - No target → flee.
   - **The ped's best weapon is not a gun-class armament and the
     threat's is** (`PA_Armed`) → always flee, unless the ped is
     flagged able to fight armed peds while unarmed. This is the
     single most stop-relevant rule in the file: an unarmed
     civilian facing an armed threat never reaches the dice.
   - Ambient (random-population) ped vs a mission-population
     target, not carrying a gun → flee.
   - Friendly with the target → flee (will not fight).
   - **Wanted target** → flee (`ShouldFleeFromWantedTarget`,
     called `:2348`, defined `:2503`): bystanders flee a wanted
     man; wanted state is an input to *other* peds' decisions.
   - Vehicle rules: ped's vehicle is flagged flee-from-combat →
     flee; target in a tank → fight (`:2257`); ≥ 4 vehicles
     already in combat with the target → a vehicle ped flees.
2. **Combat behaviour flags [deterministic]** — the ped's
   `CCombatBehaviour` `BF_AlwaysFight` / `BF_AlwaysFlee`
   (`:1835–1858`).
3. **Attributes [deterministic]** — mission-population ped →
   always fight; ped whose "hurt" reaction has started → always
   fight (`ShouldAlwaysFightDueToAttributes`, `:2236`); in a
   vehicle whose seat animation disables abnormal exits → always
   flee (`ShouldAlwaysFleeDueToAttributes`, `:2270`).
4. **Personality [randomized — the game's only decision dice].**
   `ChooseThreatResponseFromPersonality` (`:1891–1958`): the
   ped's model personality supplies **fight/flee weights** from
   one of three tables selected by the **threat's armament
   class** — unarmed / melee / armed
   (`GetThreatResponse`, `:1103–1128`; tables on the ped's
   bravery personality, `game/modelinfo/PedModelInfo.h:380–445`,
   looked up by bravery name at `PedModelInfo.h:664–666`). Two
   multipliers apply: fight weight × `(nearby friends within
   10 m + 1)` if the ped has the boost-bravery-in-group flag
   (`GetFightModifier`, `:2030–2046`); flee weight × the
   *target's* `PopulationFleeMod` when the target is the player
   (`GetTargetFleeModifier`, `:2048–2072`). The draw itself is a
   single uniform roll over the total weight:
   `fwRandom::GetRandomNumberInRange(0.0f, fTotalWeight)` at
   `:1936`, fight taking the first `fightWeight` of the range.
   **The weight values themselves are `pedpersonality.meta`
   data** (the structs are `PAR_SIMPLE_PARSABLE`,
   `PedModelInfo.h:378`); that file is not in this source tree,
   so this pass can ground the mechanism and the table selection
   but not quote a shipped civilian's numeric weights.
5. **Fallbacks [deterministic]** — `ChooseThreatResponseFromFallbacks`
   (`:1860–1889`): carrying a gun → fight; not carrying a gun →
   flee.

Fight leads to a combat task; flee leads to `ChooseFleeState`
(`:1592–1688`): in a vehicle → plain flee state; on foot, a
**react-and-flee** (a shocked reaction clip, then flee) for
shocking events and for aimed-at / shot-fired / melee / agitated
events, plain flee otherwise. The flee state builds a
`CTaskSmartFlee` (`Flee_OnEnter`, `:1334–1377`).

**Surrender is not in this cascade.** Hands-up enters only two
ways: the aimed-at reaction task (§1.3), or as an interrupt
inside an already-running flee (§2.4). A ped who "complies" at
gunpoint in ambient play is running one of those two timed
poses; when the pose ends, control returns to the intelligence
and the threat cascade runs again.

### 1.3 The surrender reaction: `CTaskReactToGunAimedAt`

`game/task/Combat/TaskThreatResponse.h:588`, implemented at the
tail of `TaskThreatResponse.cpp`. FSM: Pause → (in vehicle:
ExitVehicle) → HandsUp → Finish.

- The ped pauses, gets **out of the car** if in one
  (`Pause_OnUpdate`/`ExitVehicle_*`, `:3751–3782`), then raises
  his hands: `CTaskHandsUp(6000)` under its own shorter timer —
  **uniform random 1500–3000 ms**, or **3000–5000 ms** if the ped
  delivers the "GUN_COOL" speech line (`HandsUp_OnEnter`,
  `:3784–3797`). **[randomized duration; deterministic entry]**
- While hands are up the ped faces the aggressor; the state
  ends when the timer expires **or the aggressor closes inside
  2.0 m** (`HandsUp_OnUpdate`, `:3810–3847`).
- At Finish the task simply ends. It does not flee, does not
  stay surrendered, and does not mark the ped arrested — the
  ped's next behaviour is whatever his intelligence does next
  (which, with the gun still on him, is typically the threat
  cascade of §1.2, or the arrest pair of §1.5 if a cop's bust
  machinery is running).

`CTaskHandsUp` itself (`TaskThreatResponse.h:444`) is a pure
presentation task: duration, ped to face, face duration, flags —
exactly the shape LSPDNX already issues.

### 1.4 Police presence and wanted state: assigned, not decided

The game's police machinery never asks a driver whether to run:

- `CTaskPursueCriminal` (the pursuing cop's task) hands every
  seated ped of the pursued vehicle a `CTaskReactToPursuit`
  (`game/task/Crimes/TaskPursueCriminal.cpp:286`, `:407`). Its
  start state "decide[s] if we should flee or instantly pull
  over" (`TaskReactToPursuit.cpp:209–241`) — and the decision is
  purely whether the cop's pursue task still exists: cop still
  pursuing → **FleeInVehicle**; cop gone → Finish (the "pull
  over" is the task ending, not a compliance choice).
  **[deterministic]**
- Fleeing in that task runs at a set speed (combat float
  `kAttribFloatSpeedToFleeInVehicle = 22.0f`,
  `TaskReactToPursuit.cpp:241–265`) until the max flee time or
  until the car is stuck (speed² < 10 after the min flee time),
  then the ped leaves the vehicle and **fights** — the task
  hands him a pistol if he is unarmed
  (`CombatOnFoot_OnEnter`, `:358–381`) — and finally flees the
  area under a forced `TR_Flee` threat response (`:440–460`).
  This is wanted-criminal behaviour, several steps more violent
  than anything a traffic stop produces, and it is included
  here because it is the game's only "driver vs police" model:
  criminal state in, chase out — no dice anywhere in it.

### 1.5 The arrest pair: compliance is choreographed

Per the custody pass (cited, not redone): the script command
creates `CTaskArrestPed` only for a non-player arrester
(`game/script/commands_task.cpp:8539`, guard at `:8548`).
The class itself is the AI cop's task — "Task to arrest a ped
on wanted level 1" (`game/task/Service/Police/TaskPolicePatrol.h:566–568`)
— an FSM that moves to the target and aims at him. Its networked
pair form, `CTaskArrestPed2` (`TaskPolicePatrol.h:399`), runs on
**both** peds: the crook-side states (`TaskPolicePatrol.h:449–465`)
are *CrookWaitWhileProne → CrookGetUp → CrookFaceCopPutHandsUp →
CrookFaceCopWithHandsUp → CrookWaitForHandcuffs →
CrookPutHandcuffsOn*. The crook's hands-up and cuffing are states
of the pair task imposed once the bust lands; the crook never
rolls anything. Resistance is a flag the cop side sets
(`SetTargetResistingArrest`), not a crook decision.

### 1.6 Per-ped flee attributes

Each ped's intelligence carries a `CFleeBehaviour`
(`game/Peds/PedIntelligence.h:638–639`; flags at
`game/Peds/FleeBehaviour.h:28–49`): can use cover / vehicles /
scream, prefer pavements, **never flee**, cower instead of flee,
disable hands-up, disable exit vehicle, force exit vehicle, and
more. Defaults are set at ped creation (e.g. prefer-pavements
and can-scream at `game/Peds/Ped.cpp:2800–2805`) and adjusted by
game systems (dispatch orders set disable-flee-from-indirect-
threats, `game/game/Dispatch/Orders.cpp:745`; taking damage can
set disable-hands-up, `game/event/EventDamage.cpp:4016`). These
flags, the combat-behaviour flags, and the bravery personality
are the whole of the game's per-driver variation — all of it
**attribute data on the ped**, none of it a per-encounter
probability an outside system rolls.

---

## 2. The flee task once running: `CTaskSmartFlee`

Class at `game/task/Response/TaskFlee.h:83` (FSM states at
`TaskFlee.h`, `State_*` enum: Start, ExitVehicle,
WaitBeforeExitVehicle, FleeOnFoot, FleeOnSkis, SeekCover,
CrouchAtCover, ReturnToStartPosition, EnterVehicle,
FleeInVehicle, EmergencyStopInVehicle, ReverseInVehicle,
AccelerateInVehicle, StandStill, HandsUp, TakeOffSkis, Cower,
CowerInVehicle, Finish). The script entry LSPDNX uses,
`TASK_SMART_FLEE_PED`, builds it with the caller's safe distance
and time and enlarged search extents
(`game/script/commands_task.cpp:836–858`). Class statics
(`TaskFlee.cpp:137–145`): default stop distance −1 (unset),
default flee time −1 (unlimited), entity-position check period
1000 ms, vehicle check period 4000 ms, minimum distance from
threat before seeking cover 25 m.

### 2.1 Vehicle vs foot selection

Decided once at `Start_OnUpdate` (`TaskFlee.cpp:3577–3693`),
then continuously revisited:

- **Cower first.** If `ShouldCower()` (cower-instead-of-flee
  flag, or gunfire heard from another interior —
  `ShouldCowerDueToEvent`, `TaskFlee.cpp:412–458`) the ped
  cowers, in or out of the vehicle.
- **On foot:** enter his last-used vehicle immediately if the
  config calls for it and it is closer than the threat;
  otherwise the on-foot transition table takes him to
  FleeOnFoot with weight **1.0** (`TaskFlee.cpp:95`) — there is
  no on-foot dice at entry. (The skiing table, for contrast,
  is the one weighted table in the file: 0.95 flee on skis /
  0.05 take skis off, `TaskFlee.cpp:115–116`.)
- **In a vehicle:** exit and flee on foot only if he *can* exit
  and either the vehicle has no driver or he should flee his
  own vehicle (target is his own car, target is inside/entering
  it, landed plane, no vehicle-use flag —
  `ShouldFleeOurOwnVehicle`, `TaskFlee.cpp:2461–2518`).
  Otherwise he stays in the car: if both accelerating away and
  reversing out are live options, a **[randomized]** tie-break
  rolls `fwRandom < ChancesToAccelerate` — **0.4 timid / 0.7
  aggressive**, by the ped's `BF_CAN_ACCELERATE_IN_CAR` bravery
  flag (`TaskFlee.cpp:3641–3662`; tunables
  `game/task/Response/Metadata.psc`, `m_ChancesToAccelerateTimid/Aggressive`).
  A passenger who cannot exit cowers in the vehicle; everyone
  else goes to **FleeInVehicle**. The default for a seated
  driver is therefore unambiguous: **he drives**.

### 2.2 Destination and movement

- **On foot** there is no destination point. The movement
  sub-task is a `CTaskMoveFollowNavMesh` created with
  `MOVEBLENDRATIO_RUN`, target = the threat's position, and
  `m_bFleeFromTarget = true` with flee safe distance 99999.9
  (`CreateMoveTaskForFleeOnFoot`, `TaskFlee.cpp:360–377`): the
  navmesh runs *away* from the target continuously. The task's
  own default move blend ratio is `MOVEBLENDRATIO_SPRINT`
  (constructor, `TaskFlee.cpp:180–277`); threat response may
  override it. Every position-check period (1000 ms) the flee
  target tracks the threat's current position
  (`UpdateFleePosition`, `TaskFlee.cpp:3105–3188`); reaching
  the end of a route does not end the flee — the flee
  direction is recomputed and the state restarts
  (`FleeOnFoot_OnUpdate`, `TaskFlee.cpp:4435–4559`), or the
  ped cowers at the route's end if flagged. Flee flags can add:
  seek cover beyond 25 m from the threat, prefer pavements,
  look for crowds, steal a car en route (`BF_CanUseVehicles` →
  `LookForCarsToUse`).
- **In vehicle**, `FleeInVehicle_OnEnter`
  (`TaskFlee.cpp:5072–5140`) builds a `CTaskVehicleFlee` at
  **cruise speed 40.0** (35.0 for a network non-sports car,
  20.0 bicycle) with driving flags AvoidCars | AvoidTargetCoors
  | SteerAroundPeds — drive away from the threat's coordinates,
  indefinitely, with EmergencyStop / Reverse / Accelerate
  sub-states for obstructions. Compare LSPDNX's flee-by-car:
  a wander task at 30.0 — same idea, gentler parameters (§4).

### 2.3 What ends it

- **Flee time**, if one was set: the constructor arms a timer
  only when `iFleeTime != -1` (`TaskFlee.cpp:254–256`); on
  expiry the ped returns to his start position (if his flee
  flags say so) or finishes. LSPDNX passes −1: no expiry.
- **Stop distance.** `IsFarEnoughAwayFromTarget`
  (`TaskFlee.cpp:1597–1621`) compares distance to the threat
  against the task's stop distance (LSPDNX's call: **100 m**).
  In FleeOnFoot, reaching it does **not** finish the task by
  default (`m_bQuitIfOutOfRange` is false in the constructor):
  the ped goes to **StandStill** — the first time on a
  **[randomized]** coin flip, `fwRandom::GetRandomTrueFalse()`
  (`TaskFlee.cpp:4473–4500`) — stands for a **[randomized]**
  3000–10000 ms (`StandStill_OnEnter`, `TaskFlee.cpp:4845–4852`),
  and if the threat has closed back inside the stop distance
  when the timer lapses, he flees again (`StandStill_OnUpdate`,
  `TaskFlee.cpp:4853–4885`). A timed flee can finish from
  StandStill; an untimed one settles there and is ended in
  practice by task replacement — a new intelligence task, a
  script task, or capture mechanics interrupting it — not by
  any built-in expiry.
- **In vehicle:** the flee continues until the task is
  replaced, the vehicle becomes undriveable (→ exit and flee
  on foot), the car is stuck (exit after the stuck tunable,
  5.0 s), or route-interception checks force an exit
  (`CheckForExitVehicleDueToRoute`, `TaskFlee.cpp:1166+`).
- **Capture/interruption:** smart flee is a normal task in the
  ped's task tree; any higher-priority task (combat, arrest
  pair, a scripted task) aborts it by the ordinary task
  arbitration. There is no flee-specific "caught" state — in
  LSPDNX terms, the tackle works because the custody claim
  replaces the ped's behaviour wholesale, not because the flee
  task cooperates.

### 2.4 How surrender interrupts the flee

Smart flee listens for priority events while running
(`CheckForNewPriorityEvent`, `TaskFlee.cpp:2927–2994`):

- A fresh **`EVENT_GUN_AIMED_AT`** (the officer aims at the
  fleeing ped) → if `CanPutHandsUp()` (`TaskFlee.cpp:973–1017`)
  — config flag `CF_CanPutHandsUp` set, hands-up not
  suppressed, **on foot**, flee flags allow hands-up, target
  valid and **within 12.0 m** — the flee drops into its
  **HandsUp state**: a `CTaskHandsUp` for a **[randomized]**
  duration uniform in **[1.5 s, 2.5 s]** (tunables
  `m_MinTimeForHandsUp`/`m_MaxTimeForHandsUp`,
  `Metadata.psc:188–189`; draw at `TaskFlee.cpp:4911–4913`).
  Every 1.0 s (`m_TimeBetweenHandsUpChecks`, `Metadata.psc:185`)
  the state re-checks for a fresh aimed-at event
  (`HandsUp_OnUpdate`, `TaskFlee.cpp:4922–4975`): aim gone →
  **flee on foot resumes**; duration elapsed → flee on foot
  resumes and hands-up is suppressed for the rest of this flee.
- A **shot-fired** event while his hands are up → hands-up is
  suppressed and he flees on foot immediately
  (`TaskFlee.cpp:2960–2982`).
- The honest caveat: `CF_CanPutHandsUp` is **set by no game
  code found in this tree** — it is only ever tested
  (`TaskFlee.cpp:976`), and the threat-response flee's config
  flags start at 0 with only `CF_DisableExitVehicle` ever set
  (`TaskThreatResponse.cpp:81`, `:1291`). In shipped ambient
  play the interrupt is therefore armed only where a script or
  event creator sets the flag; the mechanism is real, its
  ambient arming is not evidenced in code. (The aimed-at
  *reaction* of §1.3, which needs no such flag, is the game's
  evidenced surrender path.)

---

## 3. Design note — the roll, rebuilt to mirror the game

**The game's model in one paragraph.** The game never decides
"does this driver comply with the stop." It runs a continuous,
event-driven threat system: a ped who perceives a threat event
passes through a deterministic rule cascade (an unarmed ped
facing an armed threat always flees; mission peds always fight;
friends never fight) and only then reaches a single weighted
dice — his personality's fight/flee weights for the threat's
armament class, modified by group size and by the player's
flee modifier. Surrender is separate and temporary: being
aimed at, perceived, inside 25 m produces a 1.5–5 s hands-up
pose (after exiting a vehicle), which ends into the same
threat system. A driver with a police pursuit actually on him
does not decide at all — the pursuit machinery assigns fleeing
for as long as the pursuit lives. And a stopped driver with
nothing on him does nothing, because no system asks him
anything. Compliance, in the game's model, is not an outcome
that is rolled; it is the absence of a flee trigger.

**Mapping onto LSPDNX's three outcomes.** Inputs LSPDNX
actually knows at the moment it currently rolls (arrival at
Stopped): the driver is seated in his vehicle; his persona —
including the wanted flag the records/pursuit layers maintain,
prior stop count, and the separate impairment roll; the
officer is on duty in a police vehicle behind him (not yet on
foot, not aiming); backup presence is knowable from the backup
state; the officer's armament is knowable (his loadout) but he
is not brandishing it at arrival. Structured as the game
structures it — conditions first, dice last:

1. **Wanted driver → flee by car [deterministic, game-shaped].**
   The game's one police-specific driver behaviour is
   deterministic: a pursued criminal flees while the pursuit
   exists (§1.4). LSPDNX's analogue of "a pursuit exists" at
   stop time is the persona/vehicle wanted state its own
   records layer already keeps. A wanted driver who is
   identified at the stop fleeing in his vehicle mirrors
   `CTaskReactToPursuit`'s shape (flee in vehicle first; foot
   only when the vehicle can't). This replaces probability
   with the game's actual condition.
2. **Officer aiming at the driver → surrender presentation,
   not an outcome change [game-shaped].** The game's aimed-at
   response is the hands-up pose (§1.3, and §2.4's interrupt
   for a flee already running). At a stop this moment is the
   walk-up, not the arrival — LSPDNX already owns it through
   the custody Detain/Arrest verbs at gunpoint. Mirroring the
   game here means *no roll change at all*: it means not
   expecting the arrival roll to do the aiming moment's work.
3. **The residual dice [the only place a probability survives].**
   For the ordinary, non-wanted driver, the game provides **no
   flee trigger and therefore no number**: unprovoked flight
   from a lawful stop does not exist in its model. Any base
   flee rate LSPDNX keeps for gameplay texture is **INVENTED**,
   and should be labelled as such in the code comment that
   carries it. If a number is wanted, the defensible shape is:
   keep it small and split it the way the game splits a seated
   driver's flee — overwhelmingly by car, because a seated
   driver's flee *is* in-vehicle in every game system that
   models it (§2.1), with foot flee reserved for the vehicle
   being unable to go. Suggested values, **INVENTED**: 3% total
   (down from 10%), split 2.4% car / 0.6% foot by the game's
   vehicle-first shape — or keep 10% for game feel, with the
   same 80/20 split (8% / 2%), but either way the figure is a
   design choice wearing no source authority, and the current
   comment's framing (an inherited LSPDNX number) is the
   honest one to keep.
   Two modifiers the game *does* ground, if the design wants
   them, both as conditions rather than probabilities:
   a driver the stop has already escalated (officer out and
   aiming during the stop — a *second* judgement at the
   walk-up, not the arrival) enters the §1.2 cascade, where an
   unarmed driver facing an armed officer **flees
   deterministically** — in stop terms that is the moment a
   detained-at-gunpoint subject runs, which LSPDNX's custody
   layer, not the scenario roll, is positioned to judge; and
   backup presence maps to the game's group modifier only in
   reverse (it raises *fight* weight for grouped peds) — for
   a lone driver it grounds nothing, and this note proposes
   no backup modifier rather than inventing one dressed as
   the game's.

**What would NOT change.** The `TASK_HANDS_UP` custody recipe
(detain hold, arrest beat, watchdog, tackle completion) — the
game's own hands-up is the same bare presentation task
(§1.3), and nothing in the source contradicts a shipped
duration or the watchdog's re-issue discipline. The tackle
context and its thresholds — capture by task replacement is
how the game itself ends flees (§2.3). The pursuit adoption
mechanics (`PursuitStartFromStop` and the phase machinery).
The flee execution calls themselves: flee-by-car's wander and
flee-on-foot's `TASK_SMART_FLEE_PED` are the game's own tasks
with sane parameters; §2's numbers (smart-flee stop distance
100 m = LSPDNX's own argument; vehicle-flee cruise 40.0 in
the game's task vs the wander's 30.0) are flavour differences,
not errors. One item *is* flagged against a shipped comment —
see §4, item 2 — as a finding, not folded into this note as a
silent redesign.

---

## 4. Assumption check

Places where shipped LSPDNX behaviour or its written record
rests on a belief about the game that the source proves wrong
or fails to support:

1. **"No source concretely supports a driver-factor modifier"
   (`pullover.cpp:1177–1179`) — superseded, not wrong when
   written.** It was true of the sources then mined (SanScript
   and the LSPDFR decompilation). The game source now on disk
   *does* concretely support driver factors: the armament
   rule, personality weights keyed to threat armament, group
   and player flee modifiers, wanted state (§1.2, §1.4). The
   shipped flat roll breaks nothing — the comment's factual
   premise is what has expired. This is the design note's
   subject (§3), recorded here so the comment is not quoted
   forward as current.
2. **The flee-foot pair's guarantee is stronger than the flee
   task's own logic (`pullover.cpp:1260–1268`).** The comment
   states smart flee "exits a vehicle it finds the ped still
   seated in, so the pair lands him out and running on either
   task resolution order." `CTaskSmartFlee::Start_OnUpdate`
   does not say that for a **driver**: a still-seated driver
   fleeing a ped outside his vehicle takes the exit branch
   only if the vehicle has no driver or
   `ShouldFleeOurOwnVehicle()` holds — for an ordinary car
   with the officer outside, neither holds
   (`TaskFlee.cpp:3577–3693`, `:2461–2518`), and the task's
   default for him is **FleeInVehicle** — he would drive. The
   script command sets no `CF_ForceLeaveVehicle`
   (`commands_task.cpp:836–858`; the flag's only check is
   `TaskFlee.cpp:2227`). The pair therefore lands him out and
   running only on the resolution order where
   `TASK_LEAVE_VEHICLE` has already taken effect when smart
   flee first updates — which is the order LSPDNX issues them
   in, and the recipe is the original's own inherited one —
   but "either task resolution order" is not a property the
   flee source supports. **Flagged as a finding for
   StarkillerVv's ruling** (comment correction, issue-order
   hardening, or accepted as-is); no redesign is proposed in
   this pass, and shipped hardware behaviour remains the
   authority on what the pair does on the port.
3. **Nothing else.** Every other game-facing belief the stop
   system carries checks out: `TASK_SMART_FLEE_PED` is the
   game's flee task with the semantics the code assumes
   (§2); `IS_PED_FLEEING` backs the tackle's flee test as
   assumed; the hands-up task is the bare presentation task
   the custody recipe treats it as (§1.3); and the roll's own
   provenance comment (an inherited LSPDNX number, a v1 split)
   is accurate as written — the roll was never claimed to be
   the game's, and §3 confirms there is no game number it
   could have been.

---

## 5. Constraints verified

- **Baseline integrity:** the 48-file `src/` manifest of
  `~/workspace/lspdnx-rewrite` was hashed before this pass and
  matched the accepted 9a992f69 source ZIP exactly; re-hashed
  after, it is **byte-identical** — this pass changed no
  source file. Its only writes are this report and its root
  copy.
- **9a992f69 remains frozen and untouched** as the cumulative
  weekend test candidate; `dc2eb6f0` and the v2 line were not
  touched, stacked on, or used as a baseline for any statement
  here.
- **gtav-source tree: read-only throughout** (grep/sed/read
  only).
- **No builds were run and no candidate was produced.**

**Closing statement.** This was a desk pass only: no code, no
candidate, no edits to the LSPDNX tree. The frozen candidate
9a992f69 stays untouched, and `dc2eb6f0` and the v2 line are
unaffected. **The shipped scenario roll — flat 90/7/3 at every
Stopped arrival — remains in force until StarkillerVv rules
on the design note in §3.**
