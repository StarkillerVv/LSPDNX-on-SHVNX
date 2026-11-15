# Callout Behaviour — Fix 8: The Three Leftovers

**Build:** `1c24700e9cc7c1030855b96ca2844a346aa0b6dbb9512179c9783cc01647c696`
(`lspdnx-1c24700e.nro`, 1,183,744 B — a NEW unique size, no collision with any
earlier candidate; ModuleId `733c21e631693bd047d2fafd2ade638dd0508100`)
**Base:** `7ce798c2` (Fix 7, the behaviour programme's tip) — reproduced
byte-for-byte before any edit.
**Badge:** v0.9.4. **Census:** 116 (unchanged). **Host suite:** 162/0.
**Fingerprint:** 5/5. **Signature:** PASS. **Clean == incremental:** byte-identical.
**Post-checks:** PASS.
**Source ZIP:** `lspdnx-src-1c24700e.zip`
(SHA-256 `1b2b86668c9b9ecba80d275a9e97b3883d08b301105f8b87e60a6a7832cb2237`,
76 files — manifest diff vs the 7ce798c2 ZIP is exactly three files:
`src/callouts.cpp`, `src/callouts.h`, `src/selftest.cpp`).

StarkillerVv's order (2026-11-14 18:27): "Fix the three leftover." All three
parts are in this one build. No odds changed, no outcome/charge changes, no
other descriptor touched.

## Part A — Park Bench Sleeper ON a real bench (D6)

Fix 5 proved no bench POSITION DATA exists in any file on disk — so the scene
finds the bench in the RUNNING world instead, around its own anchor.

- **Native:** `OBJECT::GET_CLOSEST_OBJECT_OF_TYPE` — dev_ng
  `commands_object.sch:710`, hash `0x87a467676bdf8c35`; SDK `natives.h:14535`
  matches; host native index `registered: true`. Probe-gated
  (`g_con.closestObj`). The call passes all three registration flags FALSE —
  the bench is borrowed, never owned.
- **Model set (13, all verified):** the placeable street benches of
  `v_seating_tables.xml` — `prop_bench_01a` … `prop_bench_11`. Every hash was
  checked against the game's own archetype enum by name (joaat):
  `script/dev_ng/core/game/data/model_enums.sch` in the build 2699 source
  tree (e.g. `prop_bench_01a` = `0x6BA514AC` — the joaat Fix 5 already
  recorded). Excluded by name, stated: the `_DAM` / `_LOD*` wreckage and LOD
  shells, `PROP_BENCH_DAM`, the bus-shelter bench (`BUSSTOP5_BENCH`), the
  backyard furniture family (`PROP_BYARD_BENCH*`), the set piece
  `PROP_LD_BENCH01`, the gym benches, heist-interior benches.
- **Search:** the nearest instantiated bench within **150 m** of the anchor,
  and within **8 m** of the anchor's height (no rooftop / underpass snaps).
  Three attempts, because the anchor may be 230–560 m from the officer and
  the bench may not be streamed yet: (1) at accept, (2) first scene tick with
  officer↔anchor ≤ **220 m**, (3) first tick ≤ **120 m** (PC's own
  victim-spawn distance). A miss at the final band — or an arrival with the
  search still pending — is the conclusion: the fallback line fires once and
  the shipped posture stands. **No relocation ever happens after arrival.**
- **On a find:** the anchor MOVES to the bench — position + bench heading +
  90° (the bench's long axis runs 90° off the prop's facing, so the sleeper
  lies ALONG it), z = bench z + **0.5 m seat offset** (bench seats run
  ~0.45–0.55 m; the hardware row judges the number). The sleeper spawns lying
  with Fix 5's lying anim. A tick-retry find teleports the built ped
  (`SET_ENTITY_COORDS` + `SET_ENTITY_HEADING`, custody.cpp's own arg shape),
  re-issues the lying anim (a teleport drops the task), and moves the scene
  blip (`SET_BLIP_COORDS`). The moved anchor flows through the same
  stored-anchor consumers Fix 6 audited — no split-brain.
- **Proof:** one-off stations line in Fix 6's voice —
  `callout spot bench 'Park Bench Sleeper' found` / `… ' none`.

## Part B — Active ATM Robbery (A7 v1) gets its ATM

The same live-discovery pattern, the ATM family.

- **Model set (4, all verified the same way):** the placeable machines of
  `v_utility.xml` — `prop_atm_01` (`0xCC179926`), `prop_atm_02`
  (`0xBCDEFAB5`), `prop_atm_03` (`0xAEA85E48`), `prop_fleeca_atm`
  (`0x1E34B5C2`). Excluded: the `_SCREEN` / `_L1` LOD shells.
- **On a find:** the anchor moves to the ATM (position + ATM heading); the
  robber spawns 0.65 m in front of it, facing it (heading + 180°), and AIMS AT
  THE ATM ENTITY from spawn. `A7Engage` untouched. Proof line:
  `callout spot atm 'Active ATM Robbery' found` / `… ' none`.
- **The Fx plumbing, honestly:** `kCoFxAimAt`'s executor only carried ped
  build-handles, so it gained the sentinel `kCoAimSceneObject = -1` for
  `fx.iparam` — the executor resolves that to `s.objHandle` instead of a
  build step. An object entity is a valid `TASK_AIM_GUN_AT_ENTITY` target;
  a stale or zero handle aims at nothing. The `s.objHandle` / `s.objState` /
  `s.objBand` scene fields are plain members (the struct's standing rule —
  no NSDMI): the funnel's struct reset clears them.
- **Fallback:** no ATM in radius keeps the shipped posture exactly, and the
  report says so — the `' none'` line is the fallback, visible in
  stations.txt. Fix 2's exception is retired as a statement only when
  discovery lands.

## Part C — Person With Knife / Knife Attack: the two PC branches

The PC source was re-read in full
(`AssortedCallouts/Callouts/PersonWithKnife.cs`). The shipped 45/30/25
situation roll is UNCHANGED — only the two branches Fix 1 left behind are
implemented, mapped onto the stages and executors already in the tree.

### C1 — mid-flee turn-fight (FleeStab)

While the flee situation runs (stage 2, subject fleeing via
`CalloutFleePed`), an officer ON FOOT inside the turn ring makes the subject
turn and FIGHT (`CalloutCombatPed`, stage 3) — PC's stab-at-close-range. The
ring is the pure `CalloutA2TurnRing`: **8.5 m** for the flee draw (PC's
`<8.5 m on foot` during the flee, `FightAgainst(player)`). Wired into the
scene tick beside Fix 1's stage-0 watch, ahead of the threat sweep so a turn
it lands is swept the same tick. Variant 0 only — Brandishing (v1) has no
flee situation of its own, so its flee stays sweep-owned as shipped. The D1
gate needs nothing: a turned subject has resolved, and arrest follows the
combat flow as shipped.

### C2 — the victim (AttackOtherPed)

The combat situation gains its victim. At plan time, when the roll lands on
combat:

- The **subject gets NO wander** (one spawn task per ped — the combat task
  replaces it) and attacks THE VICTIM from spawn, so the officer arrives on
  a stabbing in progress, not a man waiting to fight the officer.
- The **victim** is a civilian planned 3 m in front of the subject (PC's
  shape: `CREATE_RANDOM_PED` at the suspect + 3 m), facing him, **Health =
  150** (PC's figure). His step carries all three Fx (the cap, exactly):
  health, the subject's combat on him (Fix 3's convention — the later step
  carries it), and his own flee from the subject
  (new `kCoFxFleeFrom = 24`: `TASK_SMART_FLEE_PED(victim, subject, 10 m,
  -1)` — dev_ng `commands_task.sch:1406`, the tree's own bool shape, the
  same `g_sn.smartFlee` probe `CalloutFleePed` rides).
- **Desc 24 gains the victim; desc 25's shipped dressing does not survive
  into this branch** — in the combat roll the 40-hp dressing ped IS the
  victim now (150 hp, 3 m). In every other situation the dressing stands
  byte-identical (40 hp, 1.2 m / 1.6 m) and desc 24 stays solo.
- **Stage-0 trigger (PC's):** the shipped ring's direct-officer combat does
  NOT run in this branch. The pure `CalloutA2VictimAction` fires the flee at
  **15 m on foot** — PC's AttackOtherPed close trigger — landing stage 2;
  from there the C1 watch's **10 m** ring (PC's second watch: officer <10 m
  → `FightAgainst(player)`) owns the turn-fight. The shipped
  `CalloutA2RingAction` and the A6 borrowers are untouched.
- **Victim citizenship:** lazy persona, like every other scene ped — no
  plan-time persona Fx; personas ensure through the shipped read/write
  paths, the same treatment as Brandishing's victim and the pair scenes'
  Second.
- **Endings stay keyed to the SUBJECT:** the threat sweep's A2 Second term
  gains a variant-0 exclusion — in the knife scenes the Second is the victim,
  never a threat — so a victim alive, fled, or downed neither resolves nor
  blocks the scene. **This changes the shipped ending behaviour of Knife
  Attack (desc 25): its dressing victim blocked the sweep until now** — a
  deliberate, brief-directed correction inside the two in-scope descriptors.
  Brandishing (v1) keeps the shipped treatment — its hands-up victim still
  counts as a threat. The D1 gate applies to the subject in this branch until
  its trigger resolves, same as the other branches (it reads (sit, stage) and
  lifts when the flee lands on stage 2).

### Not carried from the PC source (stated)

- `SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER(1.5)` — live in FleeStab and
  AttackOtherPed, but a global AI-melee side effect, outside the brief's
  three parts.
- PC's paincount arrest-unblock (≥3 / ≥2) — our D1 gate model (his amendment)
  already governs and lifts at resolution.
- PC's backup request in AttackOtherPed — not in the brief.
- PC's 2.5 s wait when the fleeing suspect's speed is >3: the brief's trigger
  is the distance, full stop — the 500 ms tick watch is the mapping.
- PC's victim spawns only when the officer is <120 m, and his flee is 2 s
  after the attack starts: our victim exists from spawn and his flee is
  planned the same frame (the staged-build discipline) — the read after the
  first 2 s is the same.
- The zone / flavour class for a bench- or ATM-moved scene is still read at
  the pre-move spot (≤150 m away — the same zone in practice); the offer
  card already used the officer's zone.

## Gates

| Gate | Result |
|---|---|
| Base reproduced byte-for-byte (`7ce798c2`) | ✓ before any edit |
| Fingerprint audit | 5/5 |
| Signature audit | PASS |
| Clean == incremental | byte-identical (`1c24700e…`) |
| Post-checks | PASS |
| Host suite | 162/0 |
| Self-test census | 116 (all Fix 8 pins folded into the existing Check2) |

The boot battery pins: `CalloutA2TurnRing` (8.5 / 10.0 / 0 / 0),
`CalloutA2VictimAction` (15.0 boundary, vehicle approach fires nothing),
`CalloutObjectScene` (only A1 v5 desc 19 and A7 v1 desc 64), the bench table
(13 models, first `0x6BA514AC`, last `0x4CECE57B`, bounded) and the ATM table
(4 models, first `0xCC179926`, last `0x1E34B5C2`, bounded).

## Files changed (3)

- `src/callouts.h` — `closestObj` probe field; `objHandle`/`objState`/`objBand`
  scene fields; `kCoFxFleeFrom = 24`; `kCoAimSceneObject` sentinel; pure-helper
  declarations.
- `src/callouts.cpp` — probe line; bench (13) + ATM (4) model tables with
  joaat-verified hashes; `CalloutFindWorldObject` / `CalloutDiscoverObject` /
  `CalloutLogObjectSpot`; accept attempt + tick retry bands (220 m / 120 m);
  A7 v1 planner branch; A2 v0 planner restructure; Fx executor sentinel +
  flee-from case; `CalloutA2TurnRing` / `CalloutA2VictimAction`;
  `CalloutA2SingleTick` victim branch; `CalloutA2TurnTick` + tick call site;
  threat-sweep variant-0 exclusion.
- `src/selftest.cpp` — Check2 pins for the two rings, the gate, and both
  model tables.

## Hardware rows (simple words)

- **(a) Sleeper:** take the Park Bench Sleeper call in town — he is lying ON a
  bench, not on the ground. stations.txt shows the line
  `callout spot bench 'Park Bench Sleeper' found`. If no bench is near the
  spot, he lies where he always did and stations shows `… ' none'`.
- **(b) ATM robbery:** take the Active ATM Robbery call — the robber stands
  at a real ATM, gun pointed at the machine. stations shows
  `callout spot atm 'Active ATM Robbery' found` (or `' none'` if no ATM was
  near).
- **(c) Knife, turn-fight:** take Person With Knife, let him run (the flee
  roll), then chase him DOWN ON FOOT — when you get within arm's reach he
  turns and stabs at you.
- **(c) Knife, victim:** take Person With Knife or Knife Attack and roll the
  attack (1 in 4) — when you arrive he is already stabbing another man; the
  victim breaks away and runs, the knife man runs when you close in, and he
  turns on you if you run him down on foot.
