# Custody Source Pass — the arrest/cuff native family against the game's own source (2026-10-29)

**Investigation ONLY.** No source edits, no builds, no candidates were
produced by this pass. Any change this report concludes is warranted
appears in §6 as a proposal for StarkillerVv's review — none is
required, and the shipped code receives a clean bill (§6.1).

**Ground truth:** the GTA V build 2699 source tree at
`~/workspace/gtav-source/GTAV Source/` (read-only for this pass).
All game citations are `src/dev_ng/…` paths inside that tree.

**Subject tree:** `~/workspace/LSPDNX-on-SHVNX`, verified before the
pass against the accepted candidate **9a992f69** source ZIP: the
48-file `src/` manifest is byte-identical to the ZIP (§7). The
unreviewed candidate `dc2eb6f0` was not touched, not stacked on,
and is not treated as a baseline anywhere in this report.

---

## 1. Headline confirmation — TASK_ARREST_PED with a player arrester is a designed no-op

The established conclusion from the main chat is **proven from the
game's own implementation**, `game/script/commands_task.cpp:8539`:

```cpp
void CommandTaskArrestPed(int CopPedIndex, int CrookPedIndex)
{
    scriptDisplayf("CommandTaskArrestPed\n");

    CPed *pCopPed = CTheScripts::GetEntityToModifyFromGUID<CPed>(CopPedIndex, 0);
    CPed *pCrookPed = CTheScripts::GetEntityToModifyFromGUID<CPed>(CrookPedIndex, CTheScripts::GUID_ASSERT_FLAGS_INCLUDE_CLONES);
    SCRIPT_ASSERT(pCrookPed, "TASK_ARREST_PED - You must specify the crook ped!");
    if(pCrookPed)
    {
        if(!pCopPed || !pCopPed->IsAPlayerPed())
        {
            CTask* pTask = rage_new CTaskArrestPed(pCrookPed);
            CScriptPeds::GivePedScriptedTask(CopPedIndex, pTask, SCRIPT_TASK_ARREST_PED, "TASK_ARREST_PED");
        }
    }
}
```

(commands_task.cpp:8539–8556; the guard is line 8548.)

With a player ped as arrester, the command creates nothing and
assigns nothing. It is not a crash risk and not a degraded path —
it is a silent, by-design no-op. The shelved 2026-10-16 real-cuff
path is therefore closed on source grounds, permanently: there is
no build of this command in which the player can be the arrester.

What `CTaskArrestPed` actually is: the **AI-arrests-a-target**
task. It is a real, ungated class (registered unconditionally at
`game/task/System/TaskClassInfo.cpp:874`), created in exactly
two other places — AI combat behaviour
(`game/task/Combat/TaskNewCombat.cpp:5659`) and this command —
i.e. its designed direction is officer-AI → target, including
AI → player (the player-getting-busted controller usage the
LSPDFR decompilation showed in 2026-10-16 is this same machinery
seen from the other side). LSPDNX's hand-rolled recipe —
TASK_HANDS_UP + SET_ENABLE_HANDCUFFS + its own cuffed state
(`custody.cpp:14–18`) — is not a workaround for a broken native;
it is the only architecture the game supports for a
player-arrester. **Assumption HOLDS, now proven from source
rather than inferred from the decompilation.**

A second, stronger result frames the whole family: the paired
arrest/cuffed task classes the rest of the family queries —
`CTaskArrest`, `CTaskCuffed`, `CTaskInCustody` — are **compiled
out of the shipped game entirely**:

```cpp
#define ENABLE_TASKS_ARREST_CUFFED 0
```

(`game/task/Default/TaskArrest.h:20`, identically
`game/task/Default/TaskCuffed.h:16` — an unconditional define,
not a build option.) Their task-type registrations exist only
inside `#if ENABLE_TASKS_ARREST_CUFFED`
(`TaskClassInfo.cpp:910–915`). Every family member whose body is
written against those classes is therefore a constant
false/0 in build 2699, for every ped, under all circumstances.
This is stronger than the 2026-10-13 record's "task behaviour
unproven": there is no task behaviour to prove.

---

## 2. LSPDNX census — the 19 natives against the 9a992f69 tree

Method: exact-name grep of every family member over the whole of
`src/` (all units, headers, `parked/`, comments), on the verified
9a992f69 tree.

| # | Native | LSPDNX usage today |
|---|---|---|
| 1 | TASK_ARREST_PED | **Absent.** No call, no comment names it. The ban is documented in prose at custody.cpp:17–18 ("The native arrest task stays banned… it is never called anywhere in this file"). |
| 2 | IS_ARREST_TYPE_VALID | **Absent.** (Was in the shelved 2026-10-13 build only.) |
| 3 | IS_PED_RUNNING_ARREST_TASK | **Absent.** |
| 4 | IS_PED_BEING_ARRESTED | **Absent.** |
| 5 | IS_PED_CUFFED | **Absent.** Nothing in the tree polls it — see Q2. |
| 6 | GET_PED_ARRESTER | **Absent.** |
| 7 | GET_PED_CUSTODIAN | **Absent.** |
| 8 | IS_PED_ARRESTING | **Absent.** |
| 9 | GET_PED_ARRESTING_TARGET | **Absent.** |
| 10 | IS_PED_TAKING_CUSTODY | **Absent.** |
| 11 | SET_ENABLE_HANDCUFFS | **CALLED — the family's only live member in LSPDNX.** 6 call sites, all gated on the availability probe `g_cun.handcuffs` (below): custody.cpp:404 (true, presentation), custody.cpp:478 (false, strip), custody.cpp:1016 (true, arrest tail), custody.cpp:3095 (true, tackle completion), callouts.cpp:1040 (true, callout Arrest verb), backup_pursuit.cpp:5503 (true, pursuit custody claim). |
| 12 | SET_ENABLE_BOUND_ANKLES | **Absent.** |
| 13 | GET_ENABLE_HANDCUFFS | **Absent.** |
| 14 | GET_ENABLE_BOUND_ANKLES | **Absent.** |
| 15 | CAN_PLAYER_PERFORM_ARREST | **Absent.** (Was in the shelved 2026-10-13 build only.) |
| 16 | IS_PLAYER_BEING_ARRESTED | **Absent.** |
| 17 | SET_PLAYER_ARRESTED | **Absent.** |
| 18 | RESET_PLAYER_ARREST_STATE | **Absent.** |
| 19 | PREVENT_ARREST_STATE_THIS_FRAME | **Absent.** |

**The availability gate.** Every SET_ENABLE_HANDCUFFS call is
conditioned on `g_cun.handcuffs`, set once by the probe at
custody.cpp:84:

```cpp
g_cun.handcuffs = nativeIsAvailable(0xa1b68dbb639cafd5ULL);
```

(0xa1b68dbb639cafd5 is SET_ENABLE_HANDCUFFS's hash — custody.cpp:42.)
The flag layer is therefore best-effort by design: if the native
did not resolve on the port, all six sites skip silently and the
rest of the cuffed package (cuffs prop + mp_arresting idle +
LSPDNX's own state) is unaffected.

**LSPDNX's cuff state is its own.** The shipped "cuffed" concept
is `CustodyEntry::cuffed` (custody.h:51–57) — a *decision* field:
set by every arrest claim, cleared only by the Cuff/Uncuff verb
or the entry's terminal clear, read through `CustodyCuffWanted`
(custody.cpp:360). No engine query feeds it, and no engine query
is consulted anywhere in the custody lifecycle. The engine-side
handcuff flag is write-only from LSPDNX's perspective: set at
claim, cleared at strip, never read back.

**The in-tree written assumption** (the only one): custody.cpp:
332–339 describes SET_ENABLE_HANDCUFFS as "a ragdoll-only flag
(dev_ng commands_ped.sch:4144 — 'whether hands should be cuffed
when ragdolling')" and says the flag is "kept, for ragdoll
correctness", with the real presentation carried by the cuffs
prop + the mp_arresting idle. §3.11 grades this PARTIAL.

---

## 3. Per-native findings

Citations: *Impl* = the game command implementation;
*Reg* = its registration line in the same file (SCR_REGISTER_SECURE
vs SCR_REGISTER_UNUSED is R*'s own bookkeeping of whether shipped
scripts call the command — it does not change what the body does).

### 3.1 TASK_ARREST_PED
- *Impl:* commands_task.cpp:8539–8556 (quoted in §1).
  *Reg:* :9467, SECURE.
- *Does:* creates `CTaskArrestPed` for the **arrester** ped,
  aimed at the crook — only when the arrester is not a player
  ped (or is null). With a player arrester: nothing.
- *LSPDNX:* banned, absent (§2 #1).
- **Verdict: ASSUMPTION HOLDS** — the player-arrester no-op is
  by design, proven at the guard line.

### 3.2 IS_ARREST_TYPE_VALID
- *Impl:* commands_task.cpp:8582–8595, delegating to
  `CArrestHelpers::IsArrestTypeValid`
  (`game/task/Default/ArrestHelpers.cpp:167`).
  *Reg:* :9469, **UNUSED**.
- *Does:* a **paired-animation scene-clearance test**, nothing
  else. For ARREST_CUFFING (0) it force-loads the MP_ARRESTING
  clip dictionary and shape-tests the `a_arrest_on_floor` /
  `b_arrest_on_floor` mover capsules and the camera clip against
  the world, at the crook's ground position, oriented cop→crook;
  for ARREST_UNCUFFING (1) the `A_UNCUFF` / `B_UNCUFF` set.
  Returns true iff no clip mover or camera path hits the world.
  For any other arrest-type value it returns **true
  unconditionally** (ArrestHelpers.cpp, final else). It reads no
  ped state — no flags, no tasks, no cuffed status; positions
  are used only as the scene's origin/orientation.
- *LSPDNX:* absent (shelved build only).
- **Verdict: NOT USED today; the 2026-10-13 record's
  characterization is WRONG in substance** — it does not report
  "which type fits the peds' current positions" in any
  state sense; it reports whether the paired arrest animation
  has physical room to play. No shipped consequence (the only
  build that called it is shelved).

### 3.3 IS_PED_RUNNING_ARREST_TASK
- *Impl:* commands_task.cpp:8556–8580. *Reg:* :9468, SECURE.
  **Not** macro-gated — this is live code.
- *Does:* answers "is **this ped** running an arrest task" from
  the *arrester's* side: true iff the ped has a `CTaskArrestPed2`
  (TASK_ARREST_PED2), either as a found task or as the scripted
  task under its `CTaskPlayerOnFoot`. `CTaskArrestPed2` is the
  police-patrol bust task, created at
  `game/task/Service/Police/TaskPolicePatrol.cpp:3657`. Note it
  does **not** look for TASK_ARREST_PED (`CTaskArrestPed`) at
  all. It says nothing about a victim ped, and nothing about
  any state LSPDNX creates.
- *LSPDNX:* absent.
- **Verdict: NOT USED.** (The one family query that observes
  real shipped machinery — the AI-bust arrester — and the one
  with no conceivable reading of LSPDNX's manual state.)

### 3.4 IS_PED_BEING_ARRESTED
- *Impl:* commands_task.cpp:8597–8607. *Reg:* :9472, SECURE.
- *Does:* the entire body is `#if ENABLE_TASKS_ARREST_CUFFED`
  (find the ped's active TASK_CUFFED, return
  `CTaskCuffed::IsBeingCuffed()`). With the define at 0 it
  compiles to `return false`.
- *LSPDNX:* absent.
- **Verdict: NOT USED — and constant-false in build 2699** for
  every ped under all circumstances (the class it queries is
  not in the binary).

### 3.5 IS_PED_CUFFED
- *Impl:* commands_task.cpp:8627–8637. *Reg:* :9483, SECURE.
  **Not** macro-gated — live code. Quoted in full:

```cpp
bool CommandIsPedCuffed(int iPedIndex)
{
    if (const CPed* pPed = CTheScripts::GetEntityToQueryFromGUID<CPed>(iPedIndex))
    {
        // Just check the handcuffed flag rather than checking for the cuffed state,
        // as other higher priority states may have bumped it off temporarily.
        return pPed->GetPedConfigFlag(CPED_CONFIG_FLAG_IsHandCuffed);
    }

    return false;
}
```

- *Does:* returns the ped's **IsHandCuffed config flag** — the
  exact flag SET_ENABLE_HANDCUFFS writes (§3.11). The comment
  states the intent: the flag is deliberately read *instead
  of* task state, because the flag is the durable record.
- *LSPDNX:* absent — nothing polls it.
- **Verdict: NOT USED; the standing characterization is
  WRONG.** The 2026-10-13 record ("SET_ENABLE_HANDCUFFS only
  change ragdoll visuals; the cuff STATE is IS_PED_CUFFED",
  read since then as arrest-task state) inverts the design:
  IS_PED_CUFFED *is* the flag. Under LSPDNX's manual recipe it
  returns **true** for every cuffed prisoner (whenever the
  probed native resolved and the claim set the flag). Full
  treatment in Q2. No shipped consequence — no caller exists —
  but the record must be corrected (§6.2).

### 3.6 GET_PED_ARRESTER
- *Impl:* commands_task.cpp:8609–8625. *Reg:* :9476, **UNUSED**.
- *Does:* body entirely `#if ENABLE_TASKS_ARREST_CUFFED`:
  the arrest ped recorded in the subject's active CTaskCuffed,
  only while `IsBeingCuffed()`. Compiles to `return 0`.
- *LSPDNX:* absent.
- **Verdict: NOT USED — constant 0 in build 2699.**

### 3.7 GET_PED_CUSTODIAN
- *Impl:* commands_task.cpp:8639–8649. *Reg:* :9490, **UNUSED**.
  **Not** macro-gated — live code reading `CPed::GetCustodian()`
  (`game/Peds/Ped.cpp:26888`): the ped's `m_pCustodianPed` if
  set, else the custodian of its CTaskInCustody (or the cloned
  task-info equivalent).
- *Does:* reports the **durable custody holder** — who holds
  custody of this ped — as opposed to the arrester (§3.6), who
  is the transient actor performing the cuffing right now.
  The distinction is real in the design. It is also moot in
  the shipped game: the only writers of that state are
  `CTaskArrest::FinishedHandShake_OnEnter`
  (`game/task/Default/TaskArrest.cpp:1012`,
  `m_pTargetPed->SetInCustody(true, GetPed())` — inside the
  compiled-out class) and a `__BANK` debug helper
  (ArrestHelpers.cpp, `CArrestDebug::LocalPedTakeCustody`).
  `CPed::SetInCustody` (Ped.cpp:26943) has no other callers in
  the tree, and CTaskInCustody itself is registered only under
  the disabled define (TaskClassInfo.cpp:913).
- *LSPDNX:* absent.
- **Verdict: NOT USED — and constant 0 in build 2699**, not
  because the command is gated but because every writer of the
  state it reads is compiled out.

### 3.8 IS_PED_ARRESTING
- *Impl:* commands_task.cpp:8682–8694. *Reg:* :9474, **UNUSED**.
- *Does:* body entirely `#if ENABLE_TASKS_ARREST_CUFFED`:
  the ped's active TASK_ARREST → `CTaskArrest::IsArresting()`
  (TaskArrest.cpp:1811 — performing a synced-scene, fallback,
  or full arrest). Compiles to `return false`.
- *LSPDNX:* absent.
- **Verdict: NOT USED — constant false in build 2699.**

### 3.9 GET_PED_ARRESTING_TARGET
- *Impl:* commands_task.cpp:8696–8714. *Reg:* :9478, **UNUSED**.
- *Does:* same gating: the active CTaskArrest's target ped
  while `IsArresting()`. Compiles to `return 0`.
- *LSPDNX:* absent.
- **Verdict: NOT USED — constant 0 in build 2699.**

### 3.10 IS_PED_TAKING_CUSTODY
- *Impl:* commands_task.cpp:8716–8729. *Reg:* :9485, **UNUSED**.
- *Does:* same gating: `CTaskArrest::IsTakingCustody()`
  (TaskArrest.h:129 — the arrest FSM is in its State_TakeCustody).
  Compiles to `return false`.
- *LSPDNX:* absent.
- **Verdict: NOT USED — constant false in build 2699.**
  (Adjacent non-family commands seen at the same site —
  GET_PED_TAKING_CUSTODY_TARGET, IS_PED_BEING_UNCUFFED,
  GET_PED_UNCUFFER, commands_task.cpp:8731/8651/8666 — share
  the identical gating and fate; none is used by LSPDNX.)

### 3.11 SET_ENABLE_HANDCUFFS
- *Impl:* `game/script/commands_ped.cpp:1898–1909`.
  *Reg:* :13935, SECURE.

```cpp
void CommandSetEnableHandCuffs(int FirstPedIndex, bool enable)
{
    CPed *pPed= CTheScripts::GetEntityToModifyFromGUID<CPed>(FirstPedIndex);

    if (pPed)
    {
        pPed->SetPedConfigFlag( CPED_CONFIG_FLAG_IsHandCuffed, enable );

        if (pPed->GetRagdollConstraintData())
            pPed->GetRagdollConstraintData()->EnableHandCuffs(pPed, enable);
    }
}
```

- *Does:* **two** things. (1) Sets the persistent config flag
  `CPED_CONFIG_FLAG_IsHandCuffed` on the ped — the flag
  IS_PED_CUFFED reads (§3.5), and that gameplay code reads
  (below). (2) Drives the ragdoll wrist constraint
  (`CRagdollConstraintComponent::EnableHandCuffs`,
  `game/physics/RagdollConstraints.cpp:86`) — when the ped
  ragdolls, its wrists are bound; the constraint state is also
  what the network layer re-applies to clones
  (NetObjPed.cpp:7092). The only other writer of the flag in
  the tree is `CTaskCuffed::SetCuffedFlags`
  (TaskCuffed.cpp:1100–1107) — compiled out — plus `__BANK`
  debug toggles. In the shipped game, **this command is the
  flag's only live writer**: whoever sets handcuffs in build
  2699 does it through here.
- *What reads the flag* (Q1's second half): get-up pose
  selection uses the cuffed get-up set for a flagged ped
  (`game/task/Movement/TaskGetUp.cpp:5014`); vaulting aborts
  (`game/task/Movement/Climbing/TaskVault.cpp:2789`); a flagged
  player ped gets the encumbered climb-height cap
  (`game/task/Default/TaskPlayer.cpp:7975`); further reads in
  TaskInWater (:674), TaskParachute (:1621), TaskAmbient
  (:5985), TaskMoveFollowLeader (:1092), TaskEnterVehicle
  (:1465, :8691) and a corpse-LOD exception in TaskDamageDeath
  (:4004). No reader exists in the weapon system (no hits
  under `game/Weapon/`).
- *LSPDNX:* the family's one live member — 6 call sites (§2),
  all probe-gated, set at arrest claim, cleared at strip.
- **Verdict: ASSUMPTION PARTIAL.** The in-tree comment
  (custody.cpp:332–339) and the 2026-10-13 record call it
  "ragdoll visuals only". The ragdoll constraint is real, but
  it is not the whole effect: the same write sets the flag
  that (a) *is* the game's cuffed-state query (§3.5) and
  (b) genuinely encumbers the ped's movement — no vaulting,
  cuffed get-ups, capped climbing. **Consequence for shipped
  behaviour: none adverse, and none that any code depends on
  either way.** Nothing in LSPDNX branches on the flag being
  visual-only; the extra engine effects run in the same
  direction as the design (a cuffed prisoner *should* be
  encumbered), and the presentation layers LSPDNX adds on top
  (prop + idle) are unaffected. The comment understates the
  mechanism, it does not misdescribe any behaviour the code
  relies on.

### 3.12 SET_ENABLE_BOUND_ANKLES
- *Impl:* commands_ped.cpp:1923–1933. *Reg:* :13937, SECURE.
- *Does:* the ankle twin of §3.11 — sets
  `CPED_CONFIG_FLAG_IsAnkleCuffed` and drives the ragdoll
  ankle constraint (`EnableBoundAnkles`).
- *LSPDNX:* absent. LSPDNX's recipe never claimed ankle
  binding.
- **Verdict: NOT USED** (and available in exactly the same
  live, flag-backed form if a future design ever wanted it —
  an observation, not a proposal).

### 3.13 GET_ENABLE_HANDCUFFS
- *Impl:* commands_ped.cpp:1911–1921. *Reg:* :13936, **UNUSED**.
- *Does:* returns the IsHandCuffed flag — the same read as
  IS_PED_CUFFED (§3.5), word for word.
- *LSPDNX:* absent.
- **Verdict: NOT USED.**

### 3.14 GET_ENABLE_BOUND_ANKLES
- *Impl:* commands_ped.cpp:1935–1945. *Reg:* :13938, **UNUSED**.
- *Does:* returns the IsAnkleCuffed flag.
- *LSPDNX:* absent.
- **Verdict: NOT USED.**

### 3.15 CAN_PLAYER_PERFORM_ARREST
- *Impl:* `game/script/commands_player.cpp:1855–1868`.
  *Reg:* :4973, **UNUSED**. Delegates to
  `CTaskPlayerOnFoot::CheckShouldPerformArrest(true)`
  (`game/task/Default/TaskPlayer.cpp:3696`).
- *Does:* **nothing, in this game.** The whole body of
  `CheckShouldPerformArrest` is inside `#if CNC_MODE_ENABLED`
  — the Cops-vs-Crooks mode that is not compiled into the
  shipped game; with the mode off, the parameters themselves
  compile away and the function is `return false`. Even read
  as designed (CnC on), it checks a network-game context: the
  player's `CanPerformArrest` config flag, a nearby *remote
  player* ped that is incapacitated, `CanBeArrested`, and the
  arrest input — it licenses the player's own TASK_ARREST_PED2
  incapacitated-arrest flow. It has no connection to the
  script command TASK_ARREST_PED, whose player guard (§1) is
  independent and unconditional.
- *LSPDNX:* absent (shelved build only).
- **Verdict: NOT USED today; the 2026-10-13 gate was
  false-by-construction, not true-but-meaningless** — in a
  non-CnC build the gate cannot return true at all, and in any
  build it never licensed the command it was paired with.
  (Record note, not a re-diagnosis: AGENTS.md already records
  that *which* of the shelved build's six new calls crashed
  the 2026-10-16 hardware test is unknown. This source adds
  only that a strictly-read gate could not have passed — so
  either the shelved flow proceeded despite it or the crash
  sat in a later call. Source cannot decide between those,
  and the hardware history stands as recorded.)

### 3.16 IS_PLAYER_BEING_ARRESTED
- *Impl:* commands_player.cpp:1809–1833. *Reg:* :4970, SECURE.
- *Does:* true iff the player ped has an active TASK_BUSTED
  (when `bCheckBustedTask` is set) **or** its arrest state is
  Arrested (`GetIsArrested()` — §3.17's state). Live code,
  real state.
- *LSPDNX:* absent — LSPDNX never queries the player's own
  busted state.
- **Verdict: NOT USED.**

### 3.17 SET_PLAYER_ARRESTED
- *Impl:* commands_player.cpp:1835–1843. *Reg:* :4971, **UNUSED**.
- *Does:* `pPlayer->SetArrestState(ArrestState_Arrested)`
  (`game/Peds/Ped.cpp:26227`) — latches the player ped's
  arrest state (which CGameLogic then acts on, §3.19); for
  the local player it also deactivates special abilities
  (Ped.cpp:26235–26248).
- *LSPDNX:* absent.
- **Verdict: NOT USED.**

### 3.18 RESET_PLAYER_ARREST_STATE
- *Impl:* commands_player.cpp:1845–1853. *Reg:* :4972, SECURE.
- *Does:* `SetArrestState(ArrestState_None)` — clears the
  latched state before game logic transitions on it.
- *LSPDNX:* absent.
- **Verdict: NOT USED.**

### 3.19 PREVENT_ARREST_STATE_THIS_FRAME
- *Impl:* `game/script/commands_misc.cpp:5352–5355` —
  `CGameLogic::SuppressArrestState()`, a one-line setter for
  `sm_bSuppressArrestStateTransitionThisFrame`
  (declaration `game/control/gamelogic.h:162`, static at
  gamelogic.cpp:113). *Reg:* commands_misc.cpp:6104, SECURE.
- *Does:* **real, and precisely scoped.** In CGameLogic's
  per-frame update (single-player path), the busted
  transition is:

```cpp
//Test whether player has been ARRESTED.
if(pPlayerInfo->GetPlayerPed()->GetIsArrested() && !sm_bSuppressArrestStateTransitionThisFrame)
{
    ...
    pPlayerInfo->SetPlayerState(CPlayerInfo::PLAYERSTATE_HASBEENARRESTED);
    CGameLogic::sm_GameState = CGameLogic::GAMESTATE_ARREST;
    ...
}
```

(gamelogic.cpp:257–268; the suppression flag is then cleared
unconditionally at the end of the same update, :272.) So the
command defers — for exactly one frame per call — the entire
Busted sequence: the player-state transition, GAMESTATE_ARREST
(respawn-at-station flow), the arrest stat, and the audio
notification. Holding the deferral means calling it **every
frame**, which is exactly its designed use: a script that is
itself running the player's bust presentation keeps game logic
from seizing the state machine out from under it.
- *LSPDNX:* absent.
- **Verdict: NOT USED.** Not cosmetic — it gates a game-state
  transition — but see Q6 for why no LSPDNX use is claimed.

---

## 4. The six questions, answered from source

**Q1 — SET_ENABLE_HANDCUFFS / SET_ENABLE_BOUND_ANKLES: what do
they set, and what reads it?**
Each sets a persistent ped config flag (IsHandCuffed /
IsAnkleCuffed) **and** activates the matching ragdoll
constraint (wrists / ankles bound when the ped ragdolls)
(commands_ped.cpp:1898–1909, :1923–1933; RagdollConstraints.
cpp:86). The flag is read well beyond ragdoll: cuffed get-up
poses (TaskGetUp.cpp:5014), vault abort (TaskVault.cpp:2789),
player climb cap (TaskPlayer.cpp:7975), water/parachute/
ambient/follow/vehicle-entry behaviours, and a corpse-LOD
exception (§3.11). No weapon-system reader exists. The
standing characterization "ragdoll visuals only" is therefore
**corrected**: ragdoll binding is one of two effects, and the
flag half is a genuine movement encumbrance. For LSPDNX the
correction is benign — the recipe's flag produces real
engine-side cuffed behaviour underneath LSPDNX's own
presentation, which is what the design always wanted.

**Q2 — IS_PED_CUFFED: what state, set by what — and can the
manual recipe satisfy it?**
It reads the IsHandCuffed config flag and nothing else
(commands_task.cpp:8627–8637, with the designer's comment
saying the flag is read *instead of* the cuffed task state).
The flag's live writers in build 2699 reduce to one: the
SET_ENABLE_HANDCUFFS command (the CTaskCuffed writer is
compiled out; the rest are bank/debug). **Yes — it becomes
true under LSPDNX's manual recipe**, on every prisoner the
recipe cuffs, because the recipe is precisely a caller of the
flag's only live writer. It is not, and never was, exclusively
arrest-task state. **Latent-defect check: CLEARED.** No live
LSPDNX code polls IS_PED_CUFFED expecting anything (census
§2 #5: the name appears nowhere in src/), so the wrong
characterization has no shipped consequence — it lives only
in the 2026-10-13 record (§6.2 corrects it).

**Q3 — CAN_PLAYER_PERFORM_ARREST: what does it check; could
it be true while TASK_ARREST_PED no-ops?**
It delegates to `CheckShouldPerformArrest`, whose body is
entirely `#if CNC_MODE_ENABLED` (TaskPlayer.cpp:3696). In the
shipped (non-CnC) game it returns false unconditionally — the
2026-10-13 gate could not have returned true at all. And the
two are independent in every build: the check licenses the
player's own CnC incapacitated-arrest flow (network players,
incapacitated targets, arrest input); the script command's
player guard is separate. So the pairing was never
"true-but-meaningless" — it was a gate from a different
feature, closed in this build, guarding a command that
no-ops for players by its own rule (§3.15).

**Q4 — IS_ARREST_TYPE_VALID: real criteria.**
Pure scene geometry (ArrestHelpers.cpp:167). CUFFING tests
the on-floor paired clips (`a_arrest_on_floor` /
`b_arrest_on_floor` + camera), UNCUFFING the uncuff pair,
each force-loading MP_ARRESTING and capsule/sphere-testing
the clip movers and camera path against the world at the
crook's ground position, oriented from cop to crook. True =
the paired animation has room to play. No ped state of any
kind is consulted; any type other than 0/1 returns true
unconditionally (§3.2).

**Q5 — The task-read family: any non-task path? Custodian vs
arrester, precisely.**
BEING_ARRESTED, ARRESTER, ARRESTING, ARRESTING_TARGET and
TAKING_CUSTODY are purely CTaskCuffed/CTaskArrest-backed —
and, the stronger fact, their bodies are compiled out with
those classes, so they are constant false/0 in build 2699
(§3.4, §3.6, §3.8–§3.10). RUNNING_ARREST_TASK is live but
observes only the arrester side of the AI police-bust
machinery (TASK_ARREST_PED2), never a victim and never
LSPDNX state (§3.3). CUSTODIAN is the family's one non-task
read — a ped-level custody pointer with a task fallback —
but every writer of that pointer is compiled out too, so it
is constant 0 in the shipped game (§3.7). **No member of the
family can observe LSPDNX's manual state through any path —
with the single exception of the flag reads (IS_PED_CUFFED /
GET_ENABLE_HANDCUFFS), which observe exactly the flag the
recipe writes (Q2).**
Semantics, precisely: the **arrester** is the ped recorded in
the victim's active CTaskCuffed as performing the cuffing —
transient, meaningful only while `IsBeingCuffed()`. The
**custodian** is who *holds* the ped once cuffed — a
ped-level pointer set at the arrest's take-custody handshake
(TaskArrest.cpp:1012) and carried by the ped (and its
CTaskInCustody) thereafter. Cuffing actor vs custody holder;
in the shipped binary both are dead letters.

**Q6 — The player-side family: the state machine, and
PREVENT's real use.**
The state is `CPed::m_arrestState` (Ped.cpp:26227;
`GetIsArrested()` = state == ArrestState_Arrested, ped.h:
1425). In the game's own play it is set to Arrested by the
busted machinery — a police-patrol bust completing
(TaskPolicePatrol.cpp:6104) and busted vehicle exits
(TaskExitVehicle.cpp:9491, :9505) — and by the
SET_PLAYER_ARRESTED command; it is cleared at ped
creation/population/death (PedFactory.cpp:1386,
pedpopulation.cpp:3953, TaskDamageDeath.cpp:6477) and by
RESET_PLAYER_ARREST_STATE. CGameLogic polls it every frame
while the player is PLAYING and, unless suppressed that
frame, transitions to PLAYERSTATE_HASBEENARRESTED /
GAMESTATE_ARREST (gamelogic.cpp:257–268) — the Busted
sequence. IS_PLAYER_BEING_ARRESTED reads the same state plus
the TASK_BUSTED task (§3.16). **PREVENT_ARREST_STATE_THIS_
FRAME is a real mechanism, not a cosmetic one**: it is the
one-frame gate on that transition (§3.19), designed for a
script running its own bust sequence to call every frame.
**For LSPDNX, the source supports no current use, and none
is proposed**: LSPDNX's player is the officer; the vanilla
busted path is never intercepted anywhere in the shipped
mod, and no shipped or prepped design calls for deferring
it. The bounded opportunity note (§6.3) records only that
*if* a future design ever wanted to run a scripted sequence
across the player's own bust, this command — re-issued every
frame — is the source-supported lever, with RESET_PLAYER_
ARREST_STATE as its release. That is the implementation's
own designed purpose; nothing further is claimed for it.

---

## 5. Summary of verdicts

| Native | Verdict |
|---|---|
| TASK_ARREST_PED | ASSUMPTION HOLDS (player-arrester no-op, by design, commands_task.cpp:8548) |
| IS_ARREST_TYPE_VALID | NOT USED; 2026-10-13 characterization WRONG (scene-clearance test, not ped-state fit) |
| IS_PED_RUNNING_ARREST_TASK | NOT USED (live; observes AI-bust arresters only) |
| IS_PED_BEING_ARRESTED | NOT USED; body compiled out — constant false |
| IS_PED_CUFFED | NOT USED; standing characterization WRONG (it *is* the handcuff flag; the manual recipe satisfies it) |
| GET_PED_ARRESTER | NOT USED; body compiled out — constant 0 |
| GET_PED_CUSTODIAN | NOT USED; live read, all writers compiled out — constant 0 |
| IS_PED_ARRESTING | NOT USED; body compiled out — constant false |
| GET_PED_ARRESTING_TARGET | NOT USED; body compiled out — constant 0 |
| IS_PED_TAKING_CUSTODY | NOT USED; body compiled out — constant false |
| SET_ENABLE_HANDCUFFS | USED (6 sites); "ragdoll-only" characterization PARTIAL — flag + constraint + movement encumbrance; no shipped consequence |
| SET_ENABLE_BOUND_ANKLES | NOT USED |
| GET_ENABLE_HANDCUFFS | NOT USED |
| GET_ENABLE_BOUND_ANKLES | NOT USED |
| CAN_PLAYER_PERFORM_ARREST | NOT USED; CnC-gated — false-by-construction in the shipped game |
| IS_PLAYER_BEING_ARRESTED | NOT USED |
| SET_PLAYER_ARRESTED | NOT USED |
| RESET_PLAYER_ARREST_STATE | NOT USED |
| PREVENT_ARREST_STATE_THIS_FRAME | NOT USED (real one-frame Busted-transition gate; no current LSPDNX application) |

Of the 19: one is called (SET_ENABLE_HANDCUFFS); its actual
semantics are a superset of what the code assumes, in the
design's favour. Five are constant-valued because the classes
behind them are not in the binary. One more is constant 0
because its state's writers are not in the binary. One is
CnC-gated false. The rest are ordinary unused commands. No
member of the family is load-bearing anywhere in LSPDNX
beyond the single flag write, and that write does what the
shipped design needs.

---

## 6. Proposed scope

### 6.1 Shipped code — NO correction warranted (clean bill)

No live assumption is wrong *with a shipped-behaviour
consequence*. The only reliance in the tree is the
SET_ENABLE_HANDCUFFS write; the source shows that write does
everything the design assumes (ragdoll wrist binding) plus
more in the same direction (the game's own cuffed flag, with
its movement encumbrance). Nothing polls a family member
expecting the manual recipe to satisfy it, so Q2's latent
defect does not exist. Nothing gates on CAN_PLAYER_PERFORM_
ARREST or IS_ARREST_TYPE_VALID — those left the tree with the
shelved 2026-10-16 build and never returned. **No diff is
proposed, none was applied, and no build was run.** A clean
bill is this pass's outcome for the code.

### 6.2 Recommended record amendments (documentation only — NOT a candidate scope)

The corrections belong to the standing record, not the code.
For StarkillerVv's review; this pass does not edit memory or
AGENTS.md itself.

1. **IS_PED_CUFFED** (2026-10-13 "Verified arrest natives"):
   replace "the cuff STATE is IS_PED_CUFFED" (as arrest-task
   state) with: IS_PED_CUFFED returns the IsHandCuffed config
   flag — the same flag SET_ENABLE_HANDCUFFS writes
   (commands_task.cpp:8627). It is true for LSPDNX-cuffed
   peds. SET_ENABLE_HANDCUFFS is the flag's only live writer
   in build 2699.
2. **SET_ENABLE_HANDCUFFS semantics**: not "ragdoll visuals
   only" — flag (cuffed state + movement encumbrance: cuffed
   get-ups, no vaulting, capped climbing) plus the ragdoll
   wrist constraint (commands_ped.cpp:1898).
3. **The task-read family**: BEING_ARRESTED / ARRESTER /
   ARRESTING / ARRESTING_TARGET / TAKING_CUSTODY are not
   "unproven on this port" — their bodies are compiled out
   (`#define ENABLE_TASKS_ARREST_CUFFED 0`, TaskArrest.h:20)
   and they are constant false/0 in build 2699. GET_PED_
   CUSTODIAN is constant 0 (all SetInCustody writers compiled
   out). Any future design must not reach for them.
4. **CAN_PLAYER_PERFORM_ARREST**: CnC-only
   (TaskPlayer.cpp:3696, body inside `#if CNC_MODE_ENABLED`);
   returns false in the shipped game. It was never a valid
   gate for TASK_ARREST_PED.
5. **IS_ARREST_TYPE_VALID**: a paired-clip world-clearance
   test (ArrestHelpers.cpp:167), not a ped-state validity
   check.
6. The in-tree comment at custody.cpp:332–339 ("ragdoll-only
   flag") understates §3.11 in the same way as item 2. It is
   harmless where it sits (it argues for the prop + idle
   layers, which remain the presentation), but if the file is
   ever opened for another authorized reason, the comment
   could be corrected then. **Not** proposed as a standalone
   edit — a comment-only candidate is not worth a build
   cycle, and this pass authorizes none.

### 6.3 Opportunity note (explicitly not a proposal)

Two source facts exist that no current design uses: (a)
IS_PED_CUFFED / GET_ENABLE_HANDCUFFS are live reads of the
flag LSPDNX already writes — an engine-side "is this ped
cuffed" query that works for LSPDNX's own prisoners (and
only for them, since the command is the flag's only live
writer); (b) PREVENT_ARREST_STATE_THIS_FRAME is the
supported lever for deferring the player's own Busted
transition, frame by frame (Q6). Neither has a consumer in
the shipped mod or in any prepped design on record. They are
recorded here so a future design that needs one of them
starts from the source fact rather than from the superseded
2026-10-13 characterization. No diff, no scope, no
recommendation to adopt either.

---

## 7. Constraints verified

- **Baseline integrity:** the 48-file `src/` manifest of
  `~/workspace/LSPDNX-on-SHVNX` was hashed before this pass and
  matched the accepted 9a992f69 source ZIP exactly; it was
  re-hashed after this pass and is **byte-identical** — this
  pass changed no source file.
- **9a992f69 and WEEKEND-ACCEPTANCE-SHEET.md: untouched.**
  The candidate remains frozen as the cumulative weekend
  test candidate; nothing in this report alters its status.
- **dc2eb6f0: not touched, not stacked on, not a baseline**
  for any statement in this report.
- **gtav-source tree: read-only throughout** (grep/sed/read
  only; no writes).
- **No builds were run and no candidate was produced.** The
  only files this pass created are this report and its root
  copy.

---

## Amendment — 2026-10-29, appended after delivery (original text above preserved)

The whole-tree census of `CPED_CONFIG_FLAG_IsHandCuffed` across
`src/dev_ng` (the pass's widest grep, which completed after the
report was delivered) returned additional flag readers that the
targeted directory greps behind §3.11 and Q1 had not covered.
They are recorded here; **no verdict changes** — §3.11's PARTIAL
is strengthened, since every additional reader is a further
engine behaviour the flag drives, all in the design's favour.

Additional readers of the IsHandCuffed flag:

- **Arm IK blocked** — `CArmIkSolver::IsBlocked()` returns true
  for a handcuffed ped (`game/ik/solvers/ArmIkSolver.cpp:1002`):
  a cuffed ped's arms do not IK-reach; they stay bound. This is
  a first-order presentation fact the original §3.11 list
  missed.
- **AI target prioritization** — the ped target evaluator
  assigns a handcuffed ped the dedicated *Cuffed* priority
  values (`m_PrioPlayer2PlayerCuffed` /
  `m_PrioMissionThreatCuffed`) in place of the standard ones
  (`game/Peds/PedWeapons/PedTargetEvaluator.cpp:3109, 3113`).
- **Vehicle seat-entry refusal** — entry points whose anim
  info is marked `CannotBeUsedByCuffedPed` score 0 for a
  handcuffed ped (`game/modelinfo/ModelSeatInfo.cpp:1984`).
- **Damage-response suppression** — a damage-event response
  path early-returns for a handcuffed ped ("Don't do anything
  if handcuffed, for now", `game/event/EventDamage.cpp:3935`).
- **Cannot be shoved** — the shove eligibility check returns
  false for a handcuffed ped (`game/Peds/Ped.cpp:28224`).
- Further reads: PedEventScanner event gating
  (`game/Peds/PedEventScanner.cpp:7924`), internal Ped.cpp
  reads (:17774, :26211), PlayerInfo player-side reads
  (:2226, :3638), and a physics instance check
  (`game/physics/gtaInst.cpp:3204`). The flag itself (not only
  the ragdoll constraint) is network-synced in the ped arrest
  flags (`NetObjPed.cpp:3891, 5725`) — single-player-irrelevant,
  recorded for completeness.

**One sentence corrected:** §3.11 and Q1 state "No reader
exists in the weapon system (no hits under `game/Weapon/`)".
The `game/Weapon/` half stands (no hits there), but the
sentence as a whole is superseded by the PedTargetEvaluator
finding above: weapons-adjacent targeting code under
`game/Peds/PedWeapons/` **does** read the flag. Read §3.11's
reader list together with this amendment.

Q1's corrected bottom line is unchanged in direction and
stronger in degree: the handcuff flag is read by ragdoll,
movement, get-up, vault, climbing, IK, seat-entry, targeting,
damage-response and shove code — it is a general
encumbrance/state flag, and LSPDNX's recipe sets it through
its only live writer. The clean bill in §6.1 is unaffected.
