# Headlight latch investigation — "on works; off-tap and beam-hold dead"

Read-only investigation, 2026-10-19. Defect (StarkillerVv, hardware,
21:21): *"Once i light up headlight of police stanier car, they wont
close or go to high beam.. stuck in place.."* — followed seconds later
by the narrowing fact: *"Its the same with othe cars."* Tree at the
binding-split lineage (`acd39a64`); no file edited, no build run.

## Verdict up front

The defect is in `HeadlightTick`'s **press sample**, not in the
Stanier, not in setting 13, and not in the DLS engine. The tick reads
its press through the generic frontend helper `CtrlDown`, which for
control id 74 only ever queries **group 2 (FRONTEND_CONTROL)** — but
74 (`INPUT_VEH_HEADLIGHT`) is a **group 0 (PLAYER_CONTROL)** vehicle
action with no binding in the frontend map. Every other vehicle
control in this tree is read on group 0 explicitly. The classifier
therefore never sees a press, neither fire function is ever reached,
and the tick's own every-frame disable of vanilla id 74 freezes
whatever light state the car is in — on stays on, no off, no beam
flip, on every car. That is the reported symptom, whole.

One link is not provable from source alone (whether the port's
`(2,74)` query truly never fires, and whether a mod-fired ON ever
happened at all); §5 specs the one-run instrumentation that convicts
it on his next log.

## 1. HeadlightTick end to end (src/main.cpp:8210–8310)

- **Gate**: probes armed (`lightsState`/`setLights`/`setFullbeam`,
  all three registered: true in the host index — §3), `PlayerReady`
  + driver-seat check (the same computation as `DlsTick`), menu
  closed, CompuLink shell closed, welcome gate down. **No model,
  setting, or DLS condition anywhere in the tick** — nothing in the
  gate can single out the Stanier, consistent with the cross-car
  reproduction.
- **Suppression**: while the gate is live, the tick issues
  `DISABLE_CONTROL_ACTION(0, 74)` and `(2, 74)` every frame
  (main.cpp:8279–8280) — vanilla's off→low→high cycle is owned.
- **The sample (the defect)** — main.cpp:8292:
  `down = CtrlDown(kCtrlVehHeadlight) && !CtrlDown(kCtrlLb)`.
  `CtrlDown` (main.cpp:1887–1896) reads
  `IS_CONTROL_PRESSED(2, action) || IS_DISABLED_CONTROL_PRESSED(2, action)`,
  and only falls through to group 0 when `action == kCtrlLeft (189)`
  or `kCtrlRight (190)` — the G-11 extension, deliberately scoped to
  the two frontend D-pad ids. For action 74 it returns the group-2
  result only. dev_ng (`commands_pad.sch:127–131`) defines
  `PLAYER_CONTROL = 0`, `FRONTEND_CONTROL = 2`, and the
  `CONTROL_ACTION` enum places `INPUT_VEH_HEADLIGHT` at ordinal 74
  among the vehicle actions. A frontend-map query for a vehicle
  action has no binding to read.
  **Tree precedent confirms the routing rule**: the horn — the
  tree's other vehicle-context D-pad/button read — is read
  group-0-explicit in `StopHornPressed` (main.cpp:13849–13852,
  groups 0 normal+disabled); the welcome census reads id 74 via
  `WelcomePadDown` over groups 0+2 explicitly (main.cpp:35726).
  Id 74 through `CtrlDown` is the only vehicle action in the tree
  read through the frontend helper.
- **Classifier state**: audited line by line — symmetric, no
  lights-state latch. `g_hl.down/consumed/pressAt` set on the
  rising edge, hold fires once at ≥600 ms, tap fires on release,
  context drops classify-and-fire when the target is still his
  (welcome-gate drop excepted, silent by design). Rebinding
  (`cur != g_hl.veh`) resets the press state and re-reads the live
  beam into the one-slot per-vehicle memory (`g_hl.beamHigh`).
  **No path exists in which a successful ON poisons later
  presses**: `HeadlightFireTap` branches on the live state read,
  never on a stored on/off flag; the only stored state is the beam
  memory. Candidate "classifier poisoned after ON" is **ruled out
  in source**.
- **Fire functions**: tap — read state; on →
  `SET_VEHICLE_LIGHTS(veh, 1 FORCE_OFF)`; off →
  `SET_VEHICLE_LIGHTS(veh, 2 FORCE_ON)` + `SET_VEHICLE_FULLBEAM(veh, g_hl.beamHigh)`.
  Hold — flip `beamHigh`; if the read says on,
  `SET_VEHICLE_FULLBEAM(veh, beamHigh)`; off = memory only (spec).
  Both fires share exactly one common node before any write:
  the press sample, and one shared read (`HeadlightReadState`).
  Both gestures dead together ⇒ the fault sits at a common node.

## 2. The state read and the writes (dev_ng-verified)

- `GET_VEHICLE_LIGHTS_STATE(VEHICLE_INDEX, INT &bLightsOn, INT &bFullBeam) -> BOOL`
  — `commands_vehicle.sch:3398`, hash `0x9a899383ad37fc41`,
  registered: true. dev_ng's param notes: the outs are INTs
  *"because script doesn't allow BOOL & parameters"* and *"will
  only ever be 0 or 1"*; the BOOL return's meaning is documented
  nowhere. It is **not** a mode enum and not separate low/high
  reads: one on flag + one full-beam flag.
- `HeadlightReadState` (main.cpp:8199–8223) already ignores the
  return and trusts the outs only when the −1 sentinels were
  overwritten (the 2026-10-19 audit hardening, PHASE2-DLS-MEMORY.md
  §3 of the audit). If this port's handler never writes the outs,
  every fire dies here — tap returns silently, hold flips memory
  only. This is candidate #2 (§4): it fits "both gestures dead" but
  **cannot** explain a mod-fired ON.
- `SET_VEHICLE_LIGHTS(VEHICLE_INDEX, VEHICLE_LIGHT_SETTING)` —
  `commands_vehicle.sch:1963`, hash `0xe5283b3a324d3fb0`,
  registered: true. Enum (`commands_vehicle.sch:108–114`):
  0 NO_OVERRIDE, **1 FORCE_OFF, 2 FORCE_ON**, 3 SET_ON, 4 SET_OFF.
  The code's constants (1/2) are the FORCE pair — the pair
  Rockstar's own freemode scripts ship for player toggles that
  must hold; the SET pair is momentary. Correct as written.
- `SET_VEHICLE_FULLBEAM(VEHICLE_INDEX, BOOL)` —
  `commands_vehicle.sch:1501`, hash `0x7eeabc35fcfa08b7`,
  registered: true. The code passes the remembered BOOL. Correct
  as written.
- **No pair mismatch**: the read reports exactly the two booleans
  the two writes control. There is no "lights mode" value the
  write never produces.

## 3. DLS interaction — background check only (re-ranked)

Per the narrowing fact this is no longer the primary suspect, and
source exonerates it for **every** car, stage active or not:

- The only `SET_VEHICLE_LIGHTS` / `SET_VEHICLE_FULLBEAM` call sites
  in the tree are `HeadlightFireTap`/`HeadlightFireHold` (grep +
  hash census, re-run for this investigation). Nothing re-asserts
  vehicle light state per frame anywhere.
- `DlsMemApplyMode` writes only FlashSeq words in the 20 siren-lamp
  records of a setting block. The sequencer's headlight channel is
  fed by the settings **header** words +0x38/+0x3C, which the
  engine never writes (PHASE2-DLS-MEMORY.md, headlight regression
  §1; code comment main.cpp:7579–7581). Head/tail special items are
  parsed but inert for every config source (independence rule);
  the Stanier's embedded choreography ships none.
- The color rule's premise for setting 13 specifically: the fleet
  table for `police` (main.cpp:5618–5623) carries **no 0xFFFFFF
  lamp at all** (reds/blues only), so `DlsMemIsWhiteLamp(13, ·)` is
  false for all 20 ids and the rule never engages there — nothing
  for its premise to fail on. (Settings 1/4/7 likewise carry no
  whites; the rule's live cases are 2/5/6/8/12.)
- Stage 3 on the Stanier is apply-default: the block stands
  restored, the engine writes nothing while the stage holds.

**His pending stage-0-vs-active answer still discriminates the
remnant**: if the gestures are dead at stage 0 with the siren off —
and dead in a civilian car (no DLS instance at all) — the DLS
branch is behaviourally closed too, not just source-closed. If
they somehow worked at stage 0 and died only with a stage applied,
this section would need re-opening against the evidence (nothing
in source predicts that outcome).

## 4. The game's own behaviour on control 74

- Control 74 **is** the game's headlight control; the design
  intent is that the mod's every-frame disable keeps vanilla from
  ever seeing the press while the disabled-aware sample lets the
  mod see it. The disable half is shipped and (per the symptom) at
  least partly effective — the lights are *stuck*, not cycling
  vanilla-style on each press. The sample half is routed to the
  wrong group (§1). There is no evidence of a frame-by-frame fight
  (which would present as flicker or reversion), and no second
  writer exists to fight with.
- Where did the ON come from, if the sample never fires? Source
  cannot prove the mod has ever fired this control on hardware —
  and his gesture check was never reported before tonight. The
  plausible ON sources are the game's own: engine-on auto-lights
  (the game lights low beam with the engine, the state he then
  cannot change), or a vanilla press landing in a gate gap (e.g.
  the pause-menu loop in `Run()`, where no disable is issued).
  Either way the freeze that follows is the mod's suppression
  doing exactly what it was told, with a dead sample behind it.

## 5. Ranked mechanisms + discriminators

1. **Press sample routed to group 2 only (prime suspect;
   defect convicted in source, port behaviour to confirm).**
   `CtrlDown(74)` never queries group 0, where INPUT_VEH_HEADLIGHT
   lives; the tree's own vehicle reads (horn) and census reads
   (74 in WelcomePadDown) are group-0-explicit. Explains: both
   gestures dead, all cars, all stages, lights frozen in whatever
   state they hold. Discriminator: instrumentation line `hl raw`
   — group-0 bits toggle with the physical press while
   `CtrlDown(74)` stays 0.
2. **`GET_VEHICLE_LIGHTS_STATE` outs never written on this port
   (sentinel fail at HeadlightReadState).** Both fires die at the
   shared read. Fits both-gestures-dead; cannot explain a mod-fired
   ON (the ON would have to be the game's). Discriminator: `hl tap`
   / `hl bind` lines logging `ok=0` while the sample (`cd=1`)
   demonstrably fires.
3. **FORCE-pair write ignored / game re-asserts its own light
   state.** No source support: the pair is Rockstar's own
   hold-state idiom, no re-asserting writer exists in the tree,
   and a fight would flicker rather than latch. Discriminator:
   `hl tap` logs `write=OFF postOn=0` (the native accepted and the
   state read confirms off) while his eyes report the lamps still
   lit — only that combination promotes this above #1/#2.
4. **DLS engine fighting the tick once a stage is active.**
   Exonerated in source (§3): no headlight-adjacent write exists
   in the apply path on any setting; header channel never written;
   setting 13 has no white lamps for the color rule to concern.
   His stage-0-vs-active answer closes it behaviourally.
5. **Classifier poisoned by the successful ON / per-vehicle
   memory latch.** Ruled out in source (§1): the state machine is
   symmetric, holds no on/off state, and resets on release, drop,
   and rebind.

## 6. Recommended fix shape (not built — investigation only)

Give HeadlightTick a dedicated group-0 disabled-aware sample for
id 74, mirroring `StopHornPressed`'s proven shape:

```cpp
const bool hlDown =
    (PAD::IS_CONTROL_PRESSED(0, kCtrlVehHeadlight) ||
     PAD::IS_DISABLED_CONTROL_PRESSED(0, kCtrlVehHeadlight)) &&
    !CtrlDown(kCtrlLb);
```

and use it at main.cpp:8292 in place of `CtrlDown(kCtrlVehHeadlight)`.
Do **not** widen `CtrlDown` itself: its group-2-first semantics are
load-bearing for the frontend actions, and its group-0 extension
was deliberately scoped to 189/190 by the G-11 fix. Keep the
(0+2) disables exactly as they are. If the §7 log instead convicts
#2, the fix moves to the read (a port-truth state source), not the
sample — which is why the instrumentation run comes first if there
is any doubt on hardware.

## 7. Minimal instrumentation spec (one run convicts)

Station-log lines via the existing station-log dirty/save path,
transitions and fire events only (no per-frame spam):

| Site | Line |
|---|---|
| HeadlightTick sample (main.cpp:8292), on any raw-bit change | `hl raw t=<ms> veh=<h> g0=<pressed><disPressed> g2=<pressed><disPressed> cd=<0/1> down=<0/1> cons=<0/1>` — the four raw bits for id 74 read explicitly per group, plus `CtrlDown(74)`'s result and the classifier state |
| Binding block (main.cpp:8283–8290) | `hl bind t=<ms> veh=<h> model=<hash> ok=<0/1> on=<o> beam=<b>` — HeadlightReadState's verdict at bind |
| HeadlightFireTap (main.cpp:8224) | `hl tap t=<ms> veh=<h> ok=<0/1> preOn=<o> preBeam=<b> write=<OFF/ON/NONE> postOn=<o2> postBeam=<b2>` — re-read immediately after the write |
| HeadlightFireHold (main.cpp:8232) | `hl hold t=<ms> veh=<h> mem=<before>-><after> ok=<0/1> on=<o> wrote=<0/1> postBeam=<b2>` |

His run: any car, DLS stage 0, lights on → one tap, one hold;
repeat at stage 3. Reading the log: g0 bits move + `cd=0` ⇒ #1
convicted. `cd=1` + fires log `ok=0` ⇒ #2. Fires log healthy
writes + confirmed post-state while the lamps visibly ignore them
⇒ #3, and his stage rows close #4 either way.

## Resolution — fix built (2026-10-19)

Built on the custody cuff round (`b1a2573b…`): **770,048 B,
SHA256 `756b40fe9e54bdd9d6d8f59e85807ff65e2e21c4e6355cdb50ca2414004b8ea2`,
ModuleId `d11c05aeb87e6a2d1717928db16cbe602d2f5755`** —
fingerprint 5/5, signature PASS, post-checks PASS,
byte-identical double build, zero warnings, TASK_ARREST_PED
census 0. Rank #1 was convicted in source (§1), so the sample
fix shipped directly in the §6 shape — a dedicated group-0
disabled-aware read at the one site,
`(IS_CONTROL_PRESSED(0, 74) || IS_DISABLED_CONTROL_PRESSED(0, 74))
&& !CtrlDown(kCtrlLb)`; `CtrlDown` itself untouched (census:
`CtrlDown(kCtrlVehHeadlight)` 0 call sites after; every other
consumer the identical set). The (0+2, 74) disables, the
600 ms classifier and the beam memory are unchanged.

Rather than a separate §7 instrumentation run, the
instrumentation was folded into the fix itself, narrowed to
the fires: every tap/hold fire logs one stations.txt line —
`hl tap t=<ms> veh=<h> pre=<on>,<beam> ok=<0/1> src=<read|tracked|none> write=<OFF|ON|NONE> post=<on>,<beam>`
(holds add `mem=<b>-><b>`, write `BEAM|NONE`) — pre/post are
the raw outs (-1 = untouched sentinel), ok= is the pre-read's
sentinel validity. And because rank #2 would have kept
killing fires silently even with the sample fixed, the fires
no longer branch on the read alone: `HeadlightCtl` carries a
tracked on/off state for the bound vehicle (seeded from the
live read at binding, updated by every fire's write); a
sentinel-invalid read branches on the tracked state instead
(`src=tracked`), a valid read stays authoritative
(`src=read`), no state at all logs `src=none` / `write=NONE`.

**Reading his retest log — the two worlds.** (a) Lines say
`src=read` and `post=` agrees with his eyes (e.g. a tap from
lit lamps logs `pre=1,x write=OFF post=0,x`): the port writes
the outs, rank #2 is dead, the sample was the whole defect —
case closed. (b) Lines say `ok=0` + `src=tracked` and the
lamps obey: the port never writes the outs (rank #2 was real
all along), and the tracked fallback is what carries the
toggle — also case closed, by the other door. `src=none`, or
`post=` contradicting his eyes with healthy writes logged,
would reopen rank #3 — neither is expected.

One knowingly-open consequence, recorded in
PHASE2-DLS-MEMORY.md with the fix: audit **G-02** — the
seated booking-confirm press now classifies as a headlight
tap (the sample it always reached is finally alive), so the
headlights flip once per booking confirm. Not fixed here —
G-02 is a Phase 4 register item awaiting StarkillerVv's
call.

---

## Resolution addendum — the third world (2026-10-20, build after `df5cc7a7…`)

Hardware verdict on the 756b40fe lineage (StarkillerVv,
2026-10-20 21:02): *"Once i lightup my headlight, they wont
go off anymore, and no highbeam either."* The press sample
fix held (a tap lights the lamps — the ON write fires and
the FORCE_ON state holds), so the defect sat downstream of
the sample, and §5's two-world reading missed the world we
were actually in:

**World (c) — the read is sentinel-valid but not truthful.**
Every fire after the ON branched on `pre.on == false`: the
read's on-out never reflected the FORCE_ON write. Whether
the port's outs are swapped (on carrying the beam flag —
0 in low beam, which fits both dead symptoms with one
defect: tap re-fires ON forever; hold sees "lights off" and
flips memory only) or the on-out simply never tracks the
forced state cannot be separated from source: the natives
verify three-way (dev_ng + SDK + host index), MG ships no
call site for any of the three, and the game binary stores
no plain-text hash table to read the handler from. What
source DOES convict is the structure: the fires branched on
the unverified read while the tick's own write history —
ground truth in every read world — sat as a fallback that a
valid-but-lying read could permanently outrank. The
756b40fe claim "correct in both worlds" covered the
read-dead world and missed this one.

**Fix (authority swap, same shape):** `HeadlightBranchState`
now runs on the tracked state whenever the fire's vehicle
carries one (src=tracked); the live read is demoted to
bind-seed + the log's pre=/post= evidence, and remains the
branch authority only for a fire with no tracked state. The
writes are unchanged (FORCE pair 1/2, FULLBEAM bool — both
dev_ng-verified; mode 2 demonstrably works on his
hardware). Tracked is provably the only-writes channel
inside a binding: control 74 is disabled every gate-live
frame and the tree-wide stomper census (re-run 2026-10-20)
still shows the two fire functions as the ONLY
SET_VEHICLE_LIGHTS / SET_VEHICLE_FULLBEAM call sites in the
tree. Known residue, by construction: in a swapped-outs
world the bind seed can take the beam flag for the on flag
(or vice versa), so the FIRST tap after a fresh bind may go
the cosmetically wrong way once (e.g. lamps already lit at
bind read as off → first tap re-applies ON + remembered
beam); from the first fire on, the tracked state is ours
and the toggle alternates exactly. His retest log is the
proof channel: healthy lines now read `src=tracked` with
write alternating OFF/ON/BEAM; the raw post= outs will
additionally convict the read itself (outs frozen/swapped
while the lamps visibly obey).
