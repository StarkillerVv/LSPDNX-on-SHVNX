# CHOREOGRAPHY-PREP — Tier 4 unlock: the Scene Director (2026-10-29)

Analysis + spec ONLY — no code in this document's round, no build, no
candidate. StarkillerVv's order via main chat 2026-10-29: a source
check first (does grade-2 choreography — frame-locked multi-actor
synchronized scenes — actually exist in build 2699?), then the
Tier 4 unlock design in the style of docs/TRANSPORT-OPTIONS12-PREP.md.

Two steps, in order: **Step 1** (§1) settles the synchronized-scene
family against the game's own source, graded the hard way — the
custody lesson governs: a native declared in dev_ng headers proves
NOTHING about its machinery being compiled into build 2699 (the
arrest/cuffed task classes turned out to be compiled OUT via
`#define ENABLE_TASKS_ARREST_CUFFED 0`, making their natives
constant false/0). **Step 2** (§§2–7) is the design: a Scene
Director that carries the 50 locked Tier 4 callouts as DATA (beat
sheets) over the shipped callout machine.

Baseline read for this prep: the shipped callout system in
`src/callouts.cpp` (4,725 lines) + `src/callouts.h` — the
descriptor table, the locked roster at callouts.cpp:60–131, the
scene registry (`CalloutScene`, callouts.h), the 500 ms scene
supervision tick (`CalloutSceneTick500`, callouts.cpp:4088, driven
from `CalloutsTick`, callouts.cpp:4361/4466), and the conclusion
funnel (`CalloutEndScene`, callouts.cpp:720). LSPDFR 0.4.9
decompilation at `~/workspace/lspdfr049-decompiled/` read for the
grade-1 pattern evidence (§2). Game citations are relative to
`src/dev_ng/` under `~/workspace/gtav-source/GTAV Source/`; script
citations are relative to `script/dev_ng/` under the same root.

Concurrency note: a Transport build was editing `src/` in this
tree while this prep was written. This prep read the callout
files read-only and wrote nothing but itself; line numbers are
the read baseline's and will drift by Transport's delta.

---

## 1. STEP 1 — Synchronized-scene source check

### 1.1 VERDICT

**Grade-2 choreography is AVAILABLE in build 2699 — with two
named exceptions inside the family itself.**

The core family is live end-to-end: every core command has a real
implementation that creates, attaches to, or plays a scene
(§1.3); the implementing machinery — `CTaskSynchronizedScene`
plus the `fwAnimDirectorComponentSyncedScene` scene
registry/pool — is fully implemented, registered in the task
class table, and NOT behind any compile-out guard that this check
searched for (§1.4); and the game's own shipped scripts use the
family pervasively, in single-player story content and in
multiplayer content alike (§1.5). The exceptions, both proven
below: (a) two command names in the brief do not exist in this
build at all — `CREATE_SYNCHRONIZED_SCENE_WITH_ORIENTATION` and
`PLAY_SYNCHRONIZED_PED_ANIM` are later-generation names; their
2699 equivalents are `CREATE_SYNCHRONIZED_SCENE` (which already
takes the orientation) and `TASK_SYNCHRONIZED_SCENE` (the ped
path); (b) the `SET_SYNCHRONIZED_SCENE_ABSOLUTE` /
`IS_SYNCHRONIZED_SCENE_ABSOLUTE` pair is registered
`SCR_REGISTER_UNUSED`, which expands to NOTHING in a `__FINAL`
build — real implementations, no registration, exactly the
custody pattern in miniature. Grade 2 is therefore designed IN
(§2, §6 D1), with the ABSOLUTE pair designed OUT permanently and
the two absent names never used.

### 1.2 The family, enumerated from the headers (not from the brief)

Ped/scene block, `core/common/native/commands_ped.sch:4663–4771`
(17 commands): `CREATE_SYNCHRONIZED_SCENE` (:4673),
`CREATE_SYNCHRONIZED_SCENE_AT_MAP_OBJECT` (:4681),
`IS_SYNCHRONIZED_SCENE_RUNNING` (:4687),
`SET_SYNCHRONIZED_SCENE_ORIGIN` (:4694),
`SET_SYNCHRONIZED_SCENE_PHASE` (:4702),
`GET_SYNCHRONIZED_SCENE_PHASE` (:4708),
`SET_SYNCHRONIZED_SCENE_RATE` (:4715),
`GET_SYNCHRONIZED_SCENE_RATE` (:4720),
`SET_SYNCHRONIZED_SCENE_ABSOLUTE` (:4726),
`IS_SYNCHRONIZED_SCENE_ABSOLUTE` (:4731),
`SET_SYNCHRONIZED_SCENE_LOOPED` (:4737),
`IS_SYNCHRONIZED_SCENE_LOOPED` (:4742),
`SET_SYNCHRONIZED_SCENE_HOLD_LAST_FRAME` (:4748),
`IS_SYNCHRONIZED_SCENE_HOLD_LAST_FRAME` (:4753),
`ATTACH_SYNCHRONIZED_SCENE_TO_ENTITY` (:4761),
`DETACH_SYNCHRONIZED_SCENE` (:4766),
`TAKE_OWNERSHIP_OF_SYNCHRONIZED_SCENE` (:4771).

Task path, `core/common/native/commands_task.sch:3528`:
`TASK_SYNCHRONIZED_SCENE` — the ped entry point (a ped joins a
scene by being tasked with a clip from it). There is **no**
`PLAY_SYNCHRONIZED_PED_ANIM` anywhere in this build's headers,
command implementations, shipped scripts, or the SHVNX SDK
header (searched, §1.6): for peds, the task IS the play command.

Entity path, `core/common/native/commands_entity.sch:696–733`:
`PLAY_SYNCHRONIZED_ENTITY_ANIM` (:696),
`PLAY_SYNCHRONIZED_MAP_ENTITY_ANIM` (:713),
`STOP_SYNCHRONIZED_ENTITY_ANIM` (:726),
`STOP_SYNCHRONIZED_MAP_ENTITY_ANIM` (:733). The header states the
split explicitly (commands_entity.cpp:3502's verify, §1.3):
entity anim is NOT for peds — "Use Task synchronized scene
instead."

Satellites (same machinery, not needed by this design, listed so
the family boundary is honest): `PLAY_SYNCHRONIZED_CAM_ANIM`
(commands_camera.sch:958); the synchronized-audio set
(commands_audio.sch:1344–1395: PREPARE / PLAY / STOP
SYNCHRONIZED_AUDIO_EVENT, SET_SYNCH_SCENE_AUDIO_*,
INIT_SYNCH_SCENE_AUDIO_*, SET_VARIABLE_ON_SYNCH_SCENE_AUDIO);
and the network family (`NETWORK_CREATE_SYNCHRONISED_SCENE` and
kin, commands_network.cpp:12554+) — network scenes are out of
scope for a single-player port and this prep never uses them.

The brief's other name, `CREATE_SYNCHRONIZED_SCENE_WITH_ORIENTATION`,
is likewise absent everywhere searched. It is not needed:
2699's `CREATE_SYNCHRONIZED_SCENE(scenePosition, sceneOrientation,
RotOrder)` (commands_ped.sch:4673) already carries the
orientation.

### 1.3 Command implementations — real work, quoted

All in `game/script/`, all registered `SCR_REGISTER_SECURE`
(commands_ped.cpp:14470–14486; commands_task.cpp:9454;
commands_entity.cpp:6434–6438; commands_camera.cpp:3824) — except
the ABSOLUTE pair (§1.6).

- **CREATE_SYNCHRONIZED_SCENE** — `CommandCreateSynchronizedScene`,
  commands_ped.cpp:12317. Converts the script eulers to a
  quaternion, takes the current script thread id, and calls
  `fwAnimDirectorComponentSyncedScene::StartSynchronizedScene(scriptThreadId)`
  (:12326); on a valid id it registers a
  `CScriptResource_SyncedScene` with the script handler (the
  scene's lifetime is owned by the calling script, :12344–12346),
  sets the origin, and returns the id; −1 on failure. Real work.
- **TASK_SYNCHRONIZED_SCENE** — `CommandTaskSynchronizedScene`,
  commands_task.cpp:2271. Validates the scene id
  (`IsValidSceneId`, :2275), resolves the ped, ejects it from a
  vehicle / detaches it (a synced scene owns the ped's transform),
  finds the clip, then constructs the task and hands it over:
  `rage_new CTaskSynchronizedScene(static_cast<fwSyncedSceneId>(sceneId), …)`
  (:2349) and `CScriptPeds::GivePedScriptedTask(PedIndex, pTask,
  SCRIPT_TASK_SYNCHRONIZED_SCENE, …)` (:2355). Real work.
- **PLAY_SYNCHRONIZED_ENTITY_ANIM** —
  `CommandPlaySynchronizedEntityAnim`, commands_entity.cpp:3490.
  For objects it constructs a `CTaskSynchronizedScene` and sets
  it on the object (`pObj->SetTask(pTask)`, :3548); for vehicles
  it sets the task on the vehicle's secondary task tree (:3562).
  It refuses peds by design (:3502). Real work.
- **The property commands** (origin / phase / rate / looped /
  hold-last-frame / attach / detach / take-ownership /
  is-running) — commands_ped.cpp:12379–12555: every one validates
  the id through `IsValidSceneId` and forwards to the matching
  `fwAnimDirectorComponentSyncedScene` static (e.g.
  `SetSyncedScenePhase`, :12433–12450; `AttachSyncedScene`,
  :12512). None is a stub; the two getters return neutral values
  (1.0f / 0.0f) only on an invalid id, which is a guard, not a
  constant return.
- **PLAY_SYNCHRONIZED_CAM_ANIM** — commands_camera.cpp:2069,
  same shape (validate camera + scene + clip, play). Real work.

No member of the core family is a no-op, a stub, or a constant
return. The family's failure mode is the opposite of the arrest
family's: it fails LOUDLY (SCRIPT_VERIFY / asserts — the header
itself documents the "Unable to create Synchronized scene!"
assert and its causes, commands_ped.sch:4663–4670).

### 1.4 The machinery — compiled IN, and what was searched

**The task class.** `CTaskSynchronizedScene : public
CTaskFSMClone`, declared at `game/task/Animation/TaskAnims.h:1126`
— immediately AFTER an `#endif //__BANK` (:1123), i.e. the class
is NOT inside the bank-only block that swallows its neighbours.
Full FSM implementation in `game/task/Animation/TaskAnims.cpp`:
constructor :3637, `UpdateFSM` :3781, states Start / Homing /
RunningScene / Exit (TaskAnims.h:1133–1139), `RunningScene_OnEnter`
:4465, `RunningScene_OnUpdate` :4557, `CleanUp` :4098, abort
handling `ShouldAbort` :5159 / `DoAbort` :5220 — roughly 1,800
lines of live code, not a skeleton. It is registered in the task
class table: `T2N(TASK_SYNCHRONIZED_SCENE, CTaskSynchronizedScene)`
at `game/task/System/TaskClassInfo.cpp:473`, with the type enum
at `game/task/System/TaskTypes.h:190` ("Task for synchronizing
an in game animated scene across multiple peds / objects").

**The scene registry.** `fwAnimDirectorComponentSyncedScene`
(`rage/framework/src/fwanimation/directorcomponentsyncedscene.h:75`,
`.cpp` 2,056 lines) owns the pool: `static atArray<SyncedScene>
sm_SynchronizedScenes` (.h:441), sized at `StaticInit()` (:74)
from the `SyncedScenes` config pool (`GetSizeOfPool(…, 1)` —
code-side fallback 1; the shipped pool size is config DATA, not
in this tree, §1.7). `StartSynchronizedScene` (.cpp:~1060)
allocates a slot (freeing an unowned scene first if the pool is
full), `UpdateSyncedScenes` (.cpp:1022) advances every active
scene per frame and REAPS a scene that was created but had
nothing added to it in the same frame (the assert at :1052 —
this is a design constraint, §3.3). Scenes are reference-counted
(`AddSyncedSceneRef`/`DecSyncedSceneRef`, .cpp:966/975): a scene
dies when its last attached entity leaves. Per-entity playback
integrates through each entity's anim director
(`animdirector.cpp:447–460` reads the component's scene time /
rate / loop state). A network sibling exists
(`game/network/General/NetworkSynchronisedScene.cpp`) and a
camera-side consumer (`game/camera/syncedscene/SyncedSceneDirector.cpp`)
— corroboration that the system is load-bearing, not vestigial.
Note, for the record: `rage/framework/src/fwanimation/syncedscene.h`
(the `fwSyncedSceneEntity` / `CSyncedSceneInfo` parsable types)
IS `#if __BANK` tooling data (authoring), not the runtime
registry — the runtime registry is the director component above;
the distinction is stated so nobody quotes the wrong file later.

**The compile-out hunt — what was searched, not just found.**
Following the TaskArrest.h pattern, this check searched for:
(a) any `#define ENABLE_* 0` (or similar) naming the family in
the task header, the director-component files, and the three
command files — NONE exists (the `ENABLE_` occurrences in
commands_ped.cpp are ENABLE_HORSE / ENABLE_NETWORK_LOGGING /
ENABLE_DRUNK and unrelated command names; directorcomponentsyncedscene.cpp
contains zero `ENABLE_` tokens); (b) `#if 0` blocks around the
class, the registry, or the command bodies — none found; the
only conditional around the class declaration is the `__BANK`
block that ENDS before it (TaskAnims.h:1123); (c) the
registration macros actually used — SECURE for the whole core
family, UNUSED only for the ABSOLUTE pair (§1.6); (d) platform /
config conditionals (`__SWITCH`, ORCA, NINTENDO, platform
`#if`s) in the family files — none found. What this check cannot
do is inspect the compiled Switch binary's symbol table from
source alone — that residual is §1.7, and it is why the design
still pilots grade 2 behind a probe (§6 D6) instead of assuming
it.

### 1.5 Shipped-script usage — the strongest evidence

The game's own scripts use the family pervasively, in BOTH
script trees:

- **Single-player (story) content:** 222 script files call
  `CREATE_SYNCHRONIZED_SCENE` and 233 call
  `TASK_SYNCHRONIZED_SCENE` (file counts from recursive search
  of `script/dev_ng/singleplayer/`). The story trigger scenes
  are the canonical users — e.g.
  `singleplayer/include/private/Mission_Flow/TriggerScenes/Armenian/trigger_scene_armenian2.sch:203`
  creates the Simeon scene and :206 tasks a ped into it
  (`TASK_SYNCHRONIZED_SCENE(ped[0], iSimeonScene,
  "missarmenian2leadinoutint_alt2", "arm_2_int_alt2_leadin", …)`);
  the Armenian / CarSteal / Chinese / FBI / Family / Finale /
  HeistAgency trigger-scene families all follow the same shape.
  Ambient SP content uses it too (strip club, prostitution,
  family-task anim arrays).
- **Multiplayer (freemode) content:** the generic cutscene
  system is built on it —
  `multiplayer/include/public/Freemode_Content_Generics/fm_content_generic_cutscenes.sch:860`
  creates a scene per cutscene scene, then tasks player clones
  (:477), ped clones (:500), vehicles via
  `PLAY_SYNCHRONIZED_ENTITY_ANIM` (:519), vehicle passengers
  (:534) and props (:553) into it, polling
  `GET_SYNCHRONIZED_SCENE_PHASE` for move-on (:610–615, :893).
  Interaction / props / submarine / beach-washup scripts use
  the phase/rate/origin commands the same way.

Usage on this scale, in shipped story content the port
necessarily carries, is the evidence the arrest family never
had: Rockstar's own SP scripts would not run without this
machinery.

### 1.6 The two traps (both designed around, §3)

1. **The ABSOLUTE pair is final-build dead.**
   `SET_SYNCHRONIZED_SCENE_ABSOLUTE` and
   `IS_SYNCHRONIZED_SCENE_ABSOLUTE` have real implementations
   (commands_ped.cpp:12452 / :12461) but are registered with
   `SCR_REGISTER_UNUSED` (commands_ped.cpp:14478–14479). The
   macro, `rage/script/src/script/wrapper.h:1332–1344`, is
   commented "For marking things we think are dead-stripped"
   and under `#if __FINAL` expands to NOTHING — in a final
   (retail) build the commands are never registered; in
   non-final builds they go to `RegisterUnusedCommand`. The
   SHVNX SDK header nevertheless carries an inline for
   `SET_SYNCHRONIZED_SCENE_ABSOLUTE` (natives.h:16251) — SDK
   presence proves nothing, the same lesson as the custody
   pass. **Design rule: no beat may use the ABSOLUTE pair, for
   anything, ever.** Nothing in this design needs it (absolute
   vs relative scene playback is an authoring nicety, not a
   beat requirement).
2. **Two brief names don't exist in 2699.**
   `CREATE_SYNCHRONIZED_SCENE_WITH_ORIENTATION` and
   `PLAY_SYNCHRONIZED_PED_ANIM` appear in NO header, NO command
   implementation, NO shipped script, and NOT in the SDK
   natives.h (grep count 0 for both, all four places). They are
   names from a later native generation. The design uses the
   2699 names: `CREATE_SYNCHRONIZED_SCENE` (orientation already
   a parameter) and `TASK_SYNCHRONIZED_SCENE` (the ped play
   path). Any future brief or PC reference that names the other
   two is talking about a different build.

The rest of the family IS in the SDK header with hashes
identical to the game's registrations — spot-checked:
`CREATE_SYNCHRONIZED_SCENE` 0x8f5f4164bf5fb513
(natives.h:16227 = commands_ped.cpp:14470),
`TASK_SYNCHRONIZED_SCENE` 0x950b26f4c891073f (natives.h:22293 =
commands_task.cpp:9454), `PLAY_SYNCHRONIZED_ENTITY_ANIM`
0xaa8557afe4a4a184 (natives.h:3380 = commands_entity.cpp:6434).
That alignment is necessary for the eventual build, not
sufficient — the standing rule (SDK + host native index +
on-port probe before reliance) still applies, and §6 D6 makes
the probe a gate.

### 1.7 What Step 1 could NOT settle (honest unknowns)

- **Binary identity.** All of §1 is source-side. That the
  Switch port's compiled binary retains this machinery is
  inferred from shipped-SP-script dependence, not read from
  the binary. The pilot probe (§6 D6) is the settler.
- **Plugin-context ownership.** `CommandCreateSynchronizedScene`
  keys the scene to the CURRENT GTA script thread and registers
  a script resource against it (commands_ped.cpp:12326, :12344).
  An SHVNX plugin is not a script thread; which thread context
  a plugin-issued native call executes under, and therefore who
  owns / reaps the scene on plugin-side error paths, is NOT
  determinable from this tree. The design (§3.3) therefore
  treats scene ids as volatile: one scene at a time, created
  and consumed inside one beat window, validity re-polled
  (`IS_SYNCHRONIZED_SCENE_RUNNING`) every tick, and every
  grade-2 beat has a grade-1 fallback issuance (§4.3) if
  creation returns −1 or the id dies early.
- **Pool size.** The `SyncedScenes` pool is config data
  (directorcomponentsyncedscene.cpp:74–82; code fallback 1).
  The design needs exactly ONE live scene at a time (one
  callout at a time is already the shipped rule), so even the
  fallback size suffices by construction — but the shipped
  number itself is not in the tree.
- **Clip data.** A synced scene plays AUTHORED clip sets (one
  dictionary whose clips were authored against a shared scene
  origin — the trigger scenes' `miss…` dictionaries). Which
  stock dictionaries in the shipped game carry multi-actor
  sets usable for Tier 4 beats is a data question this source
  tree cannot answer; §5's grade-2 rows name the beat they
  need, and sheet authoring (§6 D6) includes a dictionary
  census against the game files before any grade-2 sheet is
  written. If no suitable stock set exists for a beat, that
  sheet degrades to grade 1 (§2) — it does not block the tier.

---

## 2. GRADE MAPPING — what grade 1 and grade 2 actually are

**Grade 1 — task-sequence choreography.** Actors are issued
independent scripted tasks (animations, go-to, drive, aim,
hands-up, flee, combat) from a supervising tick, and the
sequence advances on polled conditions (time, distance, task
state, events). The actors are never frame-locked; two actors
starting "the same" animation start within one supervision
tick of each other. **This is LSPDFR's own pattern, and the
only one it has:** LSPDFR is a RAGE Plugin Hook plugin — it has
no synchronized-scene surface at all. Its internal controllers
drive paired behaviour by issuing `Tasks.PlayAnimation` to
both parties from the same Process() pass — the arrest
controller plays the paired `mp_arresting` clips, `…_a` on the
officer and `…_b` on the suspect, in the same function
(decompiled `WNnwopOpLsawSJewaRDFOSVEpVKC.cs:1943` and :1984);
gestures, surrender idles (`anim@mp_player_intuppersurrender`,
ibid. :1085) and investigate idles are issued the same way; and
the callout API itself is a Process()-tick contract
(`Mod/Callouts/Callout.cs:382`, `Process()`; `End()` :346) —
every LSPDFR callout ever written, including the PC versions
of most names in §5, is a grade-1 timed task queue by
construction. LSPDNX's shipped archetypes A1–A8 are already
grade-1 machines of exactly this kind (stage machines on the
500 ms tick).

**Grade 2 — synchronized scenes.** One scene id, one origin,
one shared phase clock; every actor's clip is an authored
member of the same dictionary set, tasked in with
`TASK_SYNCHRONIZED_SCENE` (peds) or
`PLAY_SYNCHRONIZED_ENTITY_ANIM` (vehicles/props), and the
engine advances all of them frame-locked to the scene's phase
(§1). Grade 2 buys exactly one thing grade 1 cannot fake:
**interlock** — beats where two bodies must occupy authored
relative positions at the same phase (a hostage held against a
taker, a victim bundled through a car door, a hand-to-hand
exchange), where a one-tick skew reads as broken.

**Consequence of the §1 verdict (AVAILABLE):** grade 2 is
designed IN, as an issuance KIND inside the beat format (§4) —
not as a second engine. Of the 50 Tier 4 names, exactly **3**
have a defining beat that is an interlock (§5); the other
**47** are grade 1 outright. Had the verdict been NOT, those
3 would degrade to grade-1 paired issuance (both actors issued
their clips in the same tick; cost: up to one 500 ms tick of
skew on the interlock beat, and the hostage/victim relative
placement becomes a teleport-to-mark instead of an authored
blend) and nothing else in this prep would change — the
Director, the format, and the other 47 sheets are
grade-agnostic. That is deliberate: grade 2 is a spice in 3
sheets, not the foundation of 50.

---

## 3. THE SCENE DIRECTOR

### 3.1 Where it lives — inside the shipped machine, nowhere else

The Director is a stage-machine extension of the existing
callout scene, not a new subsystem:

- **One scene at a time** — already the shipped rule
  (callouts.cpp:38–46 header contract). The Director runs only
  while `g_co.state == kCoActive` and `g_co.scene.used`.
- **It rides the existing supervision cadence:**
  `CalloutSceneTick500` (callouts.cpp:4088), the 500 ms scene
  tick driven from `CalloutsTick` (callouts.cpp:4466). No new
  tick, no per-frame work (the shipped optimization contract,
  callouts.cpp:38: "polls are timer-based (500 ms scene tick;
  nothing per-frame but drawing the prebuilt objective
  panel)"). Proposed placement: a `CalloutChoreoTick500(now)`
  call inside `CalloutSceneTick500`, AFTER the staged-build
  stand-down (a half-built scene never choreographs — the
  B-01 gate at callouts.cpp:4096–4106 stands) and BEFORE the
  archetype stage forks, for scenes whose descriptor carries
  a beat sheet; sheet-less scenes never enter it.
- **State rides the scene struct.** `CalloutScene` already
  carries builder-defined progress (`stage`, `stageAt`,
  callouts.h) and scratch (`f[6]`, `dwellMs`, …). The Director
  needs four more fields, proposed as a block beside the
  service-tow block: `sheetIdx` (−1 = none), `beatIdx`,
  `beatAt` (the beat's entry time; every timeout reads it),
  `syncScene` (the live grade-2 scene id, 0 = none). No new
  global state; `CalloutEndScene`'s struct reset clears them
  with everything else, exactly as it clears the tow state.
- **Stage space.** Choreographed scenes use a reserved stage
  band, proposed **30–39** ("sheet running"), disjoint from
  the archetype stages (0–9), the Tier 2 chase stages
  (20–22 — whose tick fork at callouts.cpp:4124 pre-empts the
  deadline/abandon rules; sheet scenes are NOT chase stages
  and never take 20–22), and the svc stages. While
  `stage` is in 30–39, `CalloutChoreoTick500` owns stage
  advancement; the archetype machines stand down for that
  scene (the A2/A7 engage hooks and the threat sweep are
  re-entered only through the interruption contract, §3.4).

### 3.2 Actor-slot ownership — the registry is the ownership

The Director owns NO entities. Every choreography actor is a
scene ped in the existing registry — `CalloutScene::peds[4]`
with `roles[4]` (callouts.h) — spawned by the existing staged
build (`CalloutPlanScene` / `CalloutDriveBuild`, 8 build steps
max, 4 peds / 2 vehicles budget, callouts.cpp:38) and released
by the existing funnel. Consequences, all inherited, none
re-invented:

- **Menu binding:** a choreography actor is a system-owned ped
  (`CalloutPedOwned`, callouts.cpp:242). The ped menu binds
  him READ-ONLY (ped_menus.cpp:704–705: menu + Info + the
  read-only verbs live), and a custody claim on him is inert
  with the feed line naming the owner ("Callout owns this
  ped", ped_menus.cpp:1063–1070). Choreography changes none
  of this during a sheet — see D3 (§6) for the one proposed
  exception window.
- **Custody claims mid-scene:** while a slot is UNDER A BEAT
  (issued and not yet complete), the actor is not claimable
  in any sense that moves him: the read-only bind already
  prevents the verbs from taking him, and the Director never
  yields a slot voluntarily mid-beat. A slot becomes
  claimable through the normal route only when the sheet
  RELEASES it (a beat action, §4: `kBeatReleaseSlot`) — at
  which point the sheet's claim on the slot ends, the ped
  stays in the scene registry (the funnel still owns his
  lifetime), and the ordinary contact/custody binding rules
  apply to him from that tick on. A sheet that never releases
  its principal keeps him system-owned until the funnel —
  which is precisely how the shipped A2/A6/A7 threats already
  behave (they resolve through `CalloutThreatSweep`'s custody
  test, callouts.cpp:3793–3810, not through claims).
- **Vehicles and props** likewise stay registry property
  (`vehs[2]`, `props[8]`); a grade-2 beat may task a vehicle
  slot into a scene (`PLAY_SYNCHRONIZED_ENTITY_ANIM`) but may
  not create, delete, or hand off any handle.
- **The one scene blip** keeps its one owner (create at
  accept, keep/re-assert in the tick, bury at the funnel —
  the 2026-10-21 lifecycle). The Director never touches it.

### 3.3 Beat issuance

On the tick where a beat becomes current, the Director issues
it ONCE (issuance is an entry action, never re-issued per
tick — the custody watchdog's "arm pump" lesson,
custody.cpp:2921, applies verbatim: re-issuing a live anim
task restarts its raise phase). Issuance kinds (§4.2):
independent task/anim/drive orders per slot (grade 1), or a
synchronized-scene group (grade 2). Grade-2 issuance obeys
the engine's own constraints, learned in §1:

1. **Create immediately before use.** A scene created and left
   unpopulated for a frame is reaped by the engine
   (`UpdateSyncedScenes`, directorcomponentsyncedscene.cpp:1022–1058;
   header warning, commands_ped.sch:4665–4670). So a grade-2
   beat creates its scene and tasks EVERY member into it in
   the same issuance pass — one tick, no exceptions.
2. **One live synced scene at a time** (pool discipline,
   §1.7). A grade-2 beat's scene is torn down (members
   stopped / task-cleared) before the next grade-2 beat
   creates its own; `syncScene` in the scene struct is the
   single handle, and beat exit always zeroes it.
3. **Validity is polled, never assumed.** Every tick a
   grade-2 beat is current, the Director checks
   `IS_SYNCHRONIZED_SCENE_RUNNING(syncScene)` and the scene
   phase (`GET_SYNCHRONIZED_SCENE_PHASE`) — the same two
   polls Rockstar's own scripts use
   (fm_content_generic_cutscenes.sch:610–615). A scene that
   dies early (creation returned −1, id reaped, plugin-context
   ownership surprise, §1.7) triggers the beat's FALLBACK
   issuance (each sheet's grade-2 beats carry a grade-1 twin
   issuance, §4.3) — the sheet continues; the player never
   sees the seam.
4. **No ABSOLUTE pair, no network scenes, no camera/audio
   satellites in v1** (§1.6, §1.2). The beat format has no
   field that could name them.

### 3.4 The interruption contract — every exit is named

A sheet can be interrupted from outside (the player) or
inside (an actor). Every interruption has exactly one named
exit, and every exit lands either in the archetype machine
(degrade) or in `CalloutEndScene(outcome, code4Card)`
(callouts.cpp:720) with one of its existing outcome codes
(0 resolved, 1 arrested, 2 fled/escaped, 3 ended by officer,
4 abandoned, 5 timeout, 6 officer down, 7 false alarm,
8 silent). The Director invents no outcome and no cleanup
path: on ANY exit it first stops the current beat's issuances
(clear tasks / stop synced anims on surviving actors), zeroes
`syncScene`, and hands over.

| Interruption | Detected by (existing polls) | Exit |
| --- | --- | --- |
| Player engages early (fires on / damages an actor, or closes to melee before the sheet's engagement beat) | Actor damaged-event / health drop between ticks; actor auto-enters combat (task state no longer the issued one) | **DEGRADE_TO_ARCHETYPE** — beats abort, surviving actors fall back to free behaviour (combat/flee as their archetype dictates), stage leaves the 30–39 band, and the scene's archetype machine (A2/A7 engage + `CalloutThreatSweep`) owns all endings from that tick. The sheet is done; the callout is not. |
| Principal actor dies mid-beat | `IS_ENTITY_DEAD` on the principal slot at the tick | **END_DEAD_PRINCIPAL** → `CalloutEndScene(0, true)` (resolved; the A3 body route / coroner hand-off then applies to the body as it does today). |
| Non-principal actor dies | `IS_ENTITY_DEAD` on that slot | **SLOT_RETIRED** — the slot is struck from the sheet; beats whose ONLY actor is retired are skipped; beats needing a retired slot as counterpart degrade to their fallback issuance (§4.3). Sheet continues. |
| Actor flees (task replaced by flee, or actor > 300 m from anchor) | Task-state poll / the ThreatSweep distance idiom (callouts.cpp:3812) | If principal: **END_FLED** → `CalloutEndScene(2, true)` (the S9 wanted-record consequence rides the existing sweep path). If supporting: SLOT_RETIRED as above. |
| Actor handle invalid / entity gone (streamed out, deleted by the game) | `DOES_ENTITY_EXIST` fails at the tick | SLOT_RETIRED; if principal, **END_VANISHED** → `CalloutEndScene(0, false)` (silent-resolved: nothing to resolve, no card claim of an arrest). |
| Grade-2 scene dies early | §3.3 poll (3) | **BEAT_FALLBACK** — the beat re-issues as its grade-1 twin; sheet continues. Never an EndScene cause by itself. |
| Player drives away | The shipped abandon rule, unchanged (650 m for 10 s, callouts.cpp:4138–4149) | **END_ABANDONED** → `CalloutEndScene(4, false)`. The Director stands down with the scene; beats simply stop being ticked. |
| Player goes off duty / scene superseded | Existing funnel callers | **END_SILENT** → `CalloutEndScene(8, false)`, the shipped silent path; the funnel's registry release frees every actor. |
| Officer down | Existing tick rule (callouts.cpp:4118–4121) | **END_OFFICER_DOWN** → `CalloutEndScene(6, false)`. |
| Sheet overruns the scene | The shipped 12-minute scene deadline (callouts.cpp:2386, tick check :4130) | **END_TIMEOUT** → `CalloutEndScene(5, false)`. Unchanged; sheets are sized far under it (§4.4). |
| A beat overruns ITS timeout | `now − beatAt > beat.timeoutMs` (mandatory field, §4.2) | **BEAT_TIMEOUT** — the beat's own timeout action fires (advance / degrade / abort-to-archetype per the sheet row, §4.2). This is the load-bearing row: it is what makes a stuck scene impossible (§3.5). |

### 3.5 Why a stuck scene is impossible by construction

Three independent bounds, each already proven in the shipped
code or imposed by the format:

1. **Every beat carries a mandatory timeout** (`timeoutMs`,
   §4.2 — a sheet row without one does not compile into the
   table; the self-test asserts it, §7). No advance condition
   is ever the only way out of a beat.
2. **Every actor loss has a named exit** (§3.4) evaluated on
   the same tick that evaluates advance conditions — the
   interruption checks run BEFORE the advance checks, so a
   dead/fled/vanished actor can never leave a beat waiting on
   a condition only he could satisfy.
3. **The scene itself is bounded** by machinery the Director
   does not touch: the 12-minute deadline, the 650 m abandon
   rule, the officer-down rule, and the funnel's registry
   release on every outcome. A sheet inherits all four for
   free.

The worst case for any sheet is therefore: beats time out one
by one (each ≤ its timeout), the sheet exhausts or degrades,
and the scene ends through a named funnel outcome. There is
no state in which the Director waits forever, because there
is no wait without a clock.

---

## 4. THE BEAT-SHEET FORMAT AS DATA

### 4.1 Philosophy — the descriptor table, one level down

Shipped callouts are `CalloutDesc` rows (callouts.h) resolved
to one of 8 archetype builders — "no per-callout code"
(callouts.cpp:20). Tier 4 keeps the rule and moves the
variation down one level: a Tier 4 descriptor row gains ONE
field, `sheet` (index into the sheet table, −1 = none), and
its archetype becomes the **degrade target** — the machine
§3.4 falls back to — rather than the scene's driver. A sheet
is a static const array of beats in the same style as
`CalloutBuildStep` / `CalloutBuildFx` (callouts.h): plain
fields, enums for kinds, no pointers but the sheet's own
table, nothing allocated. 50 Tier 4 callouts = 50 descriptor
rows + 50 beat arrays over ONE Director.

### 4.2 The structs (sketch — names are the prep's, the build brief may rename)

```cpp
// Actor slots: indices into CalloutScene::peds[4] / vehs[2],
// exactly the registry the staged build fills. A sheet may
// address at most the shipped budget: 4 peds, 2 vehicles.
enum ChoreoSlot : int32_t {
    kSlotPrincipal = 0, // the person the call is about
    kSlotSecond    = 1, // counterpart (victim / partner / hostage)
    kSlotThird     = 2,
    kSlotFourth    = 3,
    kSlotVeh0      = 4, // vehs[0]
    kSlotVeh1      = 5, // vehs[1]
    kSlotPlayer    = 6, // never tasked; distance/event source only
    kSlotNone      = -1
};

enum ChoreoAction : int32_t {
    kBeatNone        = 0,
    kBeatAnim        = 1, // TASK_PLAY_ANIM(slot, dict, clip) — grade 1
    kBeatSyncScene   = 2, // this slot joins the beat's scene id
                          // with (dict, clip) — grade 2; the
                          // beat's FIRST sync row creates the
                          // scene at the anchor, §3.3
    kBeatTaskGoTo    = 3, // TASK_GO_TO_ENTITY / COORD
    kBeatTaskDrive   = 4, // TASK_VEHICLE_DRIVE_* on a veh slot
    kBeatTaskGeneric = 5, // aim / hands-up / flee / combat /
                          // leave-vehicle / enter-vehicle,
                          // selected by `iparam` (a small enum
                          // mirroring the shipped call sites)
    kBeatWait        = 6, // hold current tasks; advance only
    kBeatFx          = 7, // a CalloutBuildFx-shaped effect
                          // (weapon/armour/health/persona…)
    kBeatReleaseSlot = 8, // the Director's claim on the slot
                          // ends (§3.2); ped stays registered
    kBeatObjective   = 9  // set the panel objective line
                          // (the 500 ms tick's prebuilt panel)
};

enum ChoreoAdvance : int32_t {
    kAdvNone      = 0, // never advances on its own: timeout
                       // or interruption only (legal, bounded)
    kAdvTime      = 1, // now − beatAt >= iparam (ms)
    kAdvDistLt    = 2, // player within fparam (m) of the slot
    kAdvDistGt    = 3, // slot farther than fparam (m) from anchor
    kAdvPhase     = 4, // synced-scene phase >= fparam (grade 2)
    kAdvAnimDone  = 5, // slot's issued clip finished / task inactive
    kAdvEvent     = 6, // iparam: damaged / arrived / custody-claimed /
                       // entered-vehicle / exited-vehicle
    kAdvTaskState = 7  // iparam task-state probe (the g_con idiom)
};

enum ChoreoAbort : int32_t { // the beat's answer to §3.4
    kAbortFree      = 0, // clear tasks; archetype owns the actor
    kAbortFlee      = 1, // issue the archetype flee, then free
    kAbortSkip      = 2, // strike the beat; next beat, fallbacks in
    kAbortDegrade   = 3, // DEGRADE_TO_ARCHETYPE for the whole sheet
    kAbortEndScene  = 4  // CalloutEndScene(iparam outcome, card)
};

struct ChoreoBeat {
    int32_t slot;        // ChoreoSlot (kSlotNone = scene-level row)
    int32_t action;      // ChoreoAction
    const char* dict;    // anim rows only (0 otherwise)
    const char* clip;    // anim rows only
    int32_t iparam;      // action/advance/abort payload
    float   fparam;      // distance / phase payload
    int32_t advance;     // ChoreoAdvance
    uint32_t timeoutMs;  // MANDATORY, > 0 (§3.5)
    int32_t onTimeout;   // ChoreoAbort, or kAbortSkip meaning
                         // "advance as if the condition had fired"
    int32_t onAbort;     // ChoreoAbort for §3.4 interruptions
                         // that target this beat's slots
};

struct ChoreoSheet {
    const char* name;        // == the descriptor's name
    int32_t degradeArch;     // kCoArch* — §3.4's fallback machine
    const ChoreoBeat* beats; // static const table
    int32_t beatCount;
    int32_t grade;           // 1 or 2 (2 iff any beat is kBeatSyncScene)
};
```

A beat is a GROUP of consecutive rows sharing one beat index
in practice: the table is read as runs — every row of the run
issues together (one per slot), the run advances when its
scene-level row's advance condition fires. (The build brief
may fold this into an explicit `beat` field per row; the
prep's claim is about expressiveness, not field layout.)

### 4.3 Fallback twins

Every `kBeatSyncScene` run carries, immediately after it, the
grade-1 twin rows (same slots, `kBeatAnim` issuance, advance
`kAdvAnimDone`/`kAdvTime`) flagged as fallback-only. The
Director uses them in exactly two cases: BEAT_FALLBACK
(§3.4 — the scene died or never formed) and sheet degrade of
a single beat (a counterpart slot retired). Authoring cost is
real and counted in §6 D6: a grade-2 sheet is authored twice
at its interlock beats. This is the price of §1.7's honest
unknowns, and it is paid only by the 3 grade-2 sheets.

### 4.4 Sizing rules (self-test enforced, §7)

- Beats per sheet ≤ 24; total sheet runtime at timeouts ≤
  240 s (one third of the scene deadline — a sheet that
  "fails long" still leaves the archetype machine two thirds
  of the scene to resolve it).
- Slots used ≤ registry budget (4 peds / 2 vehs) — the staged
  build cannot spawn more, so a sheet that names a fifth ped
  is a table error, caught by the self-test, not a runtime
  surprise.
- Every row's `timeoutMs` in [1000, 60000].

### 4.5 Worked example — "Hostage Situation" (grade 2), filled in

Scene as staged by the build (descriptor: Tier 4, degrade
archetype A2): anchor at a storefront. Slot 0 = hostage taker
(role Robber), slot 1 = hostage (role Subject), slot 2 =
accomplice (role Second), slot 4 = getaway car (vehs[0],
parked at the kerb, engine off). Player = slot 6 (source
only). Clip names below are PLACEHOLDER-FREE in structure but
representative in content: the dictionary census (§1.7) is
what confirms which stock set carries a held-hostage pair;
the sheet's shape does not depend on the answer.

| # | Slot | Action | Dict / clip / payload | Advance | Timeout → | On abort |
| --- | --- | --- | --- | --- | --- | --- |
| 0a | 0 | SyncScene (creates scene at anchor) | held-hostage set, taker clip | — (run row) | — | Degrade |
| 0b | 1 | SyncScene (joins 0a's scene) | same set, hostage clip | — | — | Degrade |
| 0c | 2 | Anim | lookout idle loop | — | — | Free |
| 0d | scene | Objective | "Hostage situation — approach with care" | Phase ≥ 0.05, else Time 3000 | 5000 → Skip (fallback twins issue) | Degrade |
| 1a | 0 | TaskGeneric | aim gun at player (on approach) | — | — | Free |
| 1b | 1 | Anim | held idle (grade-1 loop, scene done) | — | — | Free |
| 1c | scene | Wait | — | DistLt(player→slot 0) < 12 m | 90000 → Degrade | Degrade |
| 2a | 0 | Anim | demand gesture loop | — | — | Free |
| 2b | scene | Objective | "The taker is demanding a way out" | Time 20000 OR DistLt < 6 m | 30000 → Skip | Degrade |
| 3a | 0 | SyncScene (new scene at anchor) | release set, taker clip | — (run row) | — | Flee |
| 3b | 1 | SyncScene (joins 3a's scene) | release set, hostage clip | Phase ≥ 0.98 | 8000 → Skip (fallback: 3a′/3b′) | Flee |
| 3a′ | 0 | Anim (fallback twin) | surrender step-back clip | — | — | Flee |
| 3b′ | 1 | TaskGoTo (fallback twin) | run to player-side mark | AnimDone | 8000 → Skip | Free |
| 4a | 1 | ReleaseSlot | hostage claimable / talkable | — | — | — |
| 4b | 0 | TaskGeneric | hands up, 60 s (the kCoFxHandsUp idiom) | — | — | Free |
| 4c | scene | Wait | — | Event custody-claimed(slot 0) OR DistGt(slot 0) > 300 m | 120000 → Degrade | Degrade |

Reading the sheet: beats 0 and 3 are the interlocks (the
reason this call is grade 2); everything between and after
is ordinary grade-1 supervision. If the player rushes at
beat 1, §3.4's first row fires: tasks clear, the taker and
accomplice become the A2 machine's threats, the hostage is
freed behaviour (flee/cower as A2 dictates), and
`CalloutThreatSweep` resolves the call — the sheet's failure
mode is a callout LSPDNX already ships, not a new one. If
the taker is shot dead at beat 2: END_DEAD_PRINCIPAL is NOT
fired (the hostage is the call's subject but the taker is
its principal threat — the sheet marks slot 0 principal, so
his death ends the sheet via beat abort → Degrade, and the
A2 sweep closes the scene resolved; the hostage's survival
is the sweep's business). If the hostage (slot 1) dies at
beat 0: SLOT_RETIRED cannot apply (beat 3 needs her), so her
rows degrade to fallbacks and the onAbort for 0b is Degrade —
the call becomes a barricaded-suspect A2. Every row's exit
was decided at authoring time, in the table, where a
reviewer can see it.

---

## 5. THE 50 — classification of the locked Tier 4 roster

Extracted verbatim from `kCalloutLockedDescs` (callouts.cpp:60–131):
59 locked rows total — 9 Tier 3 (out of scope here; Tier 3 is
a separate order) and **50 Tier 4**, listed below in roster
order. Grade per §2: **G1** = expressible entirely as
task-sequence choreography; **G2** = has a defining interlock
beat needing a synchronized scene (fallback twins mandatory,
§4.3). Flags: † = expressible only in the degraded form
named; ‡ = content not derivable from the name alone — sheet
authored against its degrade archetype at build time, grade
provisional.

| # | Callout | Grade | What its scene actually needs |
| --- | --- | --- | --- |
| 1 | Mafia 1 | G1 | Mob meet that turns: talk beats, then combat/flee degrade to A2/A7. |
| 2 | Mafia 2 | G1 | Same family, vehicle variant: arrival drive-in beat, meet, degrade. |
| 3 | Mafia 3 | G1 | Same family, multi-actor variant: 4-slot meet, timed escalation. |
| 4 | Mafia 4 | G1 | Same family, pursuit-exit variant: meet degrades into the chase stages' handoff (sheet ends, pursuit owns). |
| 5 | Prison Break | G1 | Scale, not interlock: inmates flee/combat in waves, guard actors, alarm timing — timed task queues. |
| 6 | Kidnapping | **G2** | The bundle: victim forced into the vehicle is a paired struggle at the car door — interlock. Rest (arrival, demand, chase-out) is G1. |
| 7 | Hostage Situation | **G2** | Held-hostage tableau + release (§4.5, the worked example). |
| 8 | Murder Investigation | G1 | Static scene: body (A3 route), investigator idles, witness talk beats. |
| 9 | Robbery At Humane Labs | G1 | Facility robbery in progress: robbers at work anims, engage → A7 degrade. |
| 10 | Gang Shootout | G1 | Two hostile groups: combat issuance + relationship setup; no paired anims. |
| 11 | Armed Terrorist Attack | G1 | Armed multi-actor assault: A2 at scale, timed reinforcement beat. |
| 12 | Prison Trespass | G1 | Perimeter intruders: wander/climb beats, engage or flee on approach. |
| 13 | Home Burglary | G1 | Burglar inside/at a residence: search anims, exit-and-flee or surrender on engage. |
| 14 | Residential Burglary | G1 | Same family, occupied variant: occupant actor adds a talk/flee beat. |
| 15 | Illegal Police Car Trade | G1 | Two-party exchange meet: drive-in, talk, either bust (both flee/combat) or walk-away timeout. |
| 16 | Jewelry Robbery | G1 | Smash-and-grab: robber work anims at counters, timed fill, flee-to-car beat. |
| 17 | Mansion Robbery | G1 | Crew inside a large property: staged positions, loot anims, degrade on engage. |
| 18 | Human Trafficking Tip | G1 † | Victims unloaded from a truck in sequence — sequential independent exits (G1); degraded form: victims exit pre-staged at the rear doors (no vehicle-interior spawn choreography). |
| 19 | Pursuit Standoff | G1 | Boxed vehicle: driver idle/refusal beats, negotiation timing, surrender or bolt degrade. |
| 20 | Wanted Fugitive Airport | G1 | Fugitive on foot in a terminal area: search/wander beats, flee latch on sight. |
| 21 | Intoxicated Pilot | G1 † | Aircraft as veh slot + pilot exit/stagger beats; degraded form: pilot already out of a parked aircraft (no taxi/landing choreography — the veh steps are ground steps). |
| 22 | Helicopter Crash | G1 † | Wreck dressing (veh + props), casualties to the A3/EMS routes, survivor talk; degraded form: the crash is pre-staged — no falling-aircraft beat exists in the format, none is faked. |
| 23 | Residence On Fire | G1 † | Occupants evacuate (go-to beats), casualties, responder dressing; the FIRE itself is not choreographable — no fire system exists in LSPDNX — degraded form: post-fire scene, smoke-era dressing only. |
| 24 | Fire | G1 † | As 23, non-residential anchor; same limit, same degraded form. |
| 25 | Attacking Animal | G1 † | Animal actor (a ped-slot model swap — builder must accept animal models) in engine combat against a victim actor; no anim interlock is possible or needed. |
| 26 | Animal Traffic Hazard | G1 † | Animal actor wandering a roadway + spooked-driver talk beat; same animal-model note. |
| 27 | Cyclist On The Highway | G1 | Cyclist on a bicycle veh slot: ride/wander beat, stop-and-talk on approach. |
| 28 | Disturbance At Metro Station | G1 | Two-party dispute at a transit anchor: A1 talk structure with a fight degrade. |
| 29 | Drug Transaction | **G2** | The hand-to-hand exchange is the call: two actors, one package, authored relative placement — interlock. Bust/flee beats around it are G1. |
| 30 | Illegal Dumping | G1 | Crew unloading a truck: work anims, timed load beats, flee on engage. |
| 31 | Illegal Aircraft Cargo | G1 † | Cargo transfer at a parked aircraft: carry/load anims between veh slots; degraded as 21 (aircraft pre-staged, ground beats only). |
| 32 | Laser Strike Report | G1 † | No choreographable offender (the source is off-scene, airborne): investigation + witness talk beats only; the sheet is honest about being a talk scene. |
| 33 | Suspicious Ammo Purchase | G1 | Store scene: buyer at counter anim, clerk actor, arrest-or-clear talk resolution. |
| 34 | Informant Panic Alarm | G1 | Informant actor in hiding idle, contact talk beat, ambush degrade variant. |
| 35 | Screaming Reported | G1 | Domestic/dispute reveal: two actors, argument anims, A1 resolution with fight degrade. |
| 36 | Security Alert | G1 | Guard + suspect at a facility anchor: challenge talk, flee/combat degrade. |
| 37 | Bounty Hunters Reported | G1 | Hunter pair + target: three-actor standoff beats, degrade to A2. |
| 38 | Courthouse Security Operation | G1 | Posted actors + a disruption beat (one actor bolts or fights), crowd-idle dressing. |
| 39 | Bus Assistance | G1 | Bus veh slot + driver + passengers: boarding/alighting go-to beats, dispute variant. |
| 40 | Transit Fare Evasion | G1 | Rider vs driver/inspector dispute on a bus: talk beats, runner degrade. |
| 41 | Roadway Hazard - Person In Traffic | G1 | Person wandering lanes (wander task + traffic near-miss dressing), escort-off-road resolution. |
| 42 | Detective Requesting Assistance | G1 | Detective actor holding a scene: talk, then a suspect reveal beat (second actor engages). |
| 43 | Towtruck Dispute | G1 | Two-party argument over a hooked vehicle: A1 dispute shape, tow veh as prop slot. |
| 44 | Impersonator | G1 | Fake-cop actor with a stopped driver: two-actor talk, arrest-the-impersonator resolution. |
| 45 | Lost MC | G1 ‡ | Biker group meet/ride-past: grouped idle + mount-and-leave drive beats. (Name-only skin; sheet authored against A2/A6 at build time.) |
| 46 | LSGTF | G1 ‡ | Gang-task-force scene: grouped actors, warrant-service beats against A6. (Name-only, as 45.) |
| 47 | Car Theft Attempt | G1 | Thief at a parked car: lockpick/work anim, interrupted → flee on foot or in the car. |
| 48 | Bank Robbery Attempt | G1 | Crew casing/positioning outside a bank: staged approach beats, abort-and-flee or commit degrade. |
| 49 | Bank Robbery | G1 | Crew inside: counter/vault work anims, hostage-floor idles are INDEPENDENT loops (no interlock — nobody is held), exit-to-car flee beat. |
| 50 | Drug Overdose | G1 | Casualty on the ground (A3 body route), companion actor panic/talk beats, EMS hand-off as shipped. |

**Counts (from the extracted list, counted row by row):**
50 Tier 4 rows — **47 grade 1, 3 grade 2** (Kidnapping,
Hostage Situation, Drug Transaction), **0 inexpressible**.
9 rows carry the † degraded-form flag (18, 21, 22, 23, 24,
25, 26, 31, 32; rows 23/24 share one limit) and
2 carry ‡ (45, 46). No name is refused: every row is
expressible in the §4 format, the flagged ones at the stated
degradation. The three grade-2 rows degrade to grade 1 at the
cost stated in §2 if their clip census (§1.7) comes back
empty.

---

## 6. DECISION POINTS (his calls — the build brief takes them as answered)

| # | Question | Recommendation |
| --- | --- | --- |
| D1 | Grade 2 in or out, given §1's verdict (AVAILABLE, ABSOLUTE pair excepted)? | **IN, as scoped** — an issuance kind inside the format, used by exactly 3 sheets, fallback twins mandatory. The verdict being AVAILABLE does not argue for more grade 2 than the content needs; the 47/3 split is the content's, not the technology's. |
| D2 | Actor cap per scene: the shipped registry budget (4 peds / 2 vehs), or extend the registry for Tier 4 (e.g. 6 peds)? | **Keep 4 / 2.** The budget is load-bearing across the funnel, the build executor and the threat sweep; every §5 sheet was classified against it and fits. A sheet that wants a crowd dresses it with pre-staged ambient actors outside the registry (unowned, unscripted) — or waits for a separate registry proposal. |
| D3 | Can a choreography actor be custody-claimed mid-scene? | **Only through ReleaseSlot** (§3.2): never mid-beat, never by tearing a slot out of a sheet. The read-only bind already enforces the player side; ReleaseSlot is the sheet author's deliberate door, and sheets that end in an arrest (Hostage Situation §4.5) use it as their final beat. |
| D4 | Player drives away mid-sheet / goes off duty: any choreography-specific handling? | **None.** The shipped abandon rule (650 m / 10 s → outcome 4) and the silent off-duty funnel (outcome 8) already answer both; the Director adds no grace period, no remote completion, no sheet resume. A sheet is a place, and leaving the place ends it. |
| D5 | Sheet failure policy: when a sheet degrades (D-egrade to archetype), does the callout keep its Tier 4 name/card, or re-badge as the archetype? | **Keep the name.** The dispatch card promised this call; the degrade is an internal resolution path, like the A2 compliance roll's outcomes today. The stations log records `choreo degrade sheet=<name> beat=<n>` so the rate is measurable per sheet. |
| D6 | Build slicing: engine + pilot first, or all 50 at once? | **Engine + TWO pilots, gated.** Build 1: the Director, the format, the self-test (§7), and two sheets — "Hostage Situation" (grade 2 flagship; its build doubles as the §1.7 on-port probe: scene creation from plugin context, pool behaviour, phase polling — if the probe fails, the sheet runs on its fallback twins and grade 2 is re-ruled before any other grade-2 sheet is authored) and "Drug Transaction" (grade 2, smallest interlock; validates the twin mechanism cheaply). Build 2: the remaining grade-2 sheet (Kidnapping) + the first grade-1 batch (~12 sheets, families first: Mafia 1–4, burglaries). Build 3+: the rest in family batches. Never all 50 in one candidate — a format defect found at sheet 40 must not strand 39 accepted sheets. |
| D7 | The clip census for grade-2 beats: when? | **Before Build 1's sheets are finalized** — a desk pass over the shipped game's animation dictionaries for held-hostage / bundle / exchange sets (the trigger scenes prove such sets exist for Rockstar's beats; Tier 4 needs sets whose content matches ITS beats). A sheet whose census is empty ships grade-1-only (twins promoted to primary) and loses nothing but the interlock. |
| D8 | Animal and aircraft rows († 21, 22, 25, 26, 31): builder extensions (animal models in ped steps, aircraft in veh steps) in the Tier 4 build, or defer those rows? | **Defer the extensions, not the rows.** Rows 25/26 need ONE builder change (accept animal models in a ped step — a model-class check, not new machinery) and are worth including in Build 2. Rows 21/22/31 stage their aircraft pre-parked through the EXISTING veh step if the model streams as a vehicle — include if the pilot's staged build accepts the model, else those three rows wait for a separate aircraft note. Rows 23/24 (fire) ship in their degraded form permanently unless a fire system is ever ordered — the prep does not smuggle one in. |

## 7. BUILD ORDER + SELF-TEST NOTES (for the eventual brief)

Per D6: **Build 1** = Director + format + Hostage Situation +
Drug Transaction. **Build 2** = Kidnapping + grade-1 family
batch 1 + the animal-model builder note (D8). **Build 3+** =
remaining families in roster order. Each build is one
candidate, full gates, separately attributable per sheet —
a sheet can be struck from a batch without touching the
engine.

Self-test additions (PHASE9 family idiom, native-free, table
assertions in the `CalloutsTableSelfTest` style):

- Sheet table exactness: every Tier 4 descriptor's `sheet`
  index resolves; sheet names match descriptor names; the
  roster count stays 50 Tier 4 rows (the §5 list, verbatim).
- Format invariants per sheet: beatCount in [1, 24]; every
  row timeoutMs in [1000, 60000]; timeout-sum ≤ 240 s; slots
  within budget; every `kBeatSyncScene` run followed by its
  fallback twin run; `degradeArch` is a real kCoArch*.
- Director state machine on a zeroed scene struct: sheet
  start → beat advance on a synthetic time condition → beat
  timeout → degrade — exercised without natives, the way the
  custody seams are tested today.

Native census for Build 1 (the standing rule applies to each:
SDK inline + host index + probe before reliance): the §1
family's SECURE core — `CREATE_SYNCHRONIZED_SCENE`,
`IS_SYNCHRONIZED_SCENE_RUNNING`, `GET_SYNCHRONIZED_SCENE_PHASE`,
`TASK_SYNCHRONIZED_SCENE`, `PLAY_SYNCHRONIZED_ENTITY_ANIM`,
`STOP_SYNCHRONIZED_ENTITY_ANIM` (hashes at §1.6) — plus the
already-probed shipped set the grade-1 actions reuse
(TASK_PLAY_ANIM family, go-to/drive/hands-up/flee/combat as
the archetypes already use them). **The ABSOLUTE pair is
excluded by name; TASK_ARREST_PED census stays 0.**

Hardware retest shape for Build 1 (written for the build's
own sheet, not this prep): accept Hostage Situation three
ways — (1) patient: let the sheet run to the release beat,
arrest the taker at beat 4; (2) rusher: close fast at beat 1,
expect DEGRADE_TO_ARCHETYPE and a normal A2 resolution;
(3) killer: shoot the taker mid-sheet, expect a resolved
ending and no stuck objective panel. Plus one Drug
Transaction accepted and interrupted. A sheet that cannot
fail these three ways does not ship.

---

## 8. CLOSING STATEMENT

This was a **desk job only**: no code was written, no
candidate was built, and nothing in the LSPDNX tree was
edited for this prep — the callout sources were read
read-only (a Transport build was working in the tree
concurrently; this prep neither touched nor depended on its
in-flight state). The 50 Tier 4 rows stay locked exactly as
shipped — `kCalloutLockedDescs`, "needs Choreography" —
until StarkillerVv rules on §§6–7 and orders the build.
Transport and Tier 3 are separate scopes ordered the same
day; this prep does not touch, sequence, or pre-empt either.

Settled by this prep: grade-2 choreography EXISTS in build
2699 (§1 — implementations, machinery, registration, and
pervasive shipped-script use), minus the ABSOLUTE pair and
two later-generation names that were never in this build.
The Tier 4 unlock is therefore a data problem — 50 beat
sheets over one Director riding the shipped 500 ms tick and
the shipped conclusion funnel — with grade 2 as a
three-sheet ingredient, not a foundation.

NOT settled, stated honestly (§1.7): binary-level retention
of the synced-scene machinery in the Switch port (the pilot
sheet is the probe); scene ownership semantics when the
creating call comes from a plugin rather than a script
thread (the fallback twins are the insurance); the shipped
`SyncedScenes` pool size (the design needs one); and the
stock clip-set census for the three grade-2 beats (D7 —
a sheet whose census is empty ships grade 1 and loses only
its interlock).
