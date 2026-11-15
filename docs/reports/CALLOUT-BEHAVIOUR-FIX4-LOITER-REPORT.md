# Callout Behaviour Fix 4 — the loiter layer: nobody stands as a statue anymore

**Candidate:** `44dab6fb7bb97913d76223af36617acec6581d54a0f0df169d535718d23f52ef`
**Size:** 1,171,456 B — **no size collision**: this build grew 4,096 B past the seven-way 1,167,360 B set. Verify by SHA-256 before booting anyway.
**ModuleId:** `33e500ae8fbbe21a8eb289866b8af5e4e65e3911` · badge v0.9.4
**Base:** `8c026f666b2ce152e00908bac96e0833526770baaaeb677bce8bb55293cdf1f9` (Behaviour Fix 3), clean-reproduced byte-for-byte before any edit.
**Source ZIP:** `~/workspace/lspdnx-src-44dab6fb.zip` (SHA-256 `cd6282713554629ced4182dcefc88ce8144ca617c1bca943ebb9c3e4aab4380d`) — 76 entries, every entry byte-identical to the built tree; a rebuild from the extracted ZIP alone reproduces the NRO byte-for-byte.
**Manifest diff vs the base ZIP:** exactly `src/callouts.cpp`, `src/callouts.h`, `src/selftest.cpp`.

## What was wrong (audit §7: the loiter rows)

The low-grade calls whose only defect was the statue: lone peds and loiterers stood frozen at the anchor from accept until the officer arrived and pressed a verb. Two armed/wanted rows shared the shape with higher stakes — Poaching's hunter had no engage at all (A6 never had one), and the Warrant For Arrest subject waited motionless for a Check ID press. Vandalizing's subject stood beside the car he was supposedly vandalizing, doing nothing. Suspected Stalking's own builder comment promised "the victim walks ahead, facing AWAY" — no task ever issued it.

## The change — wander (the loiter layer proper)

One existing builder effect, Fix 1's `kCoFxWanderPed` (`TASK_WANDER_IN_AREA` around the scene anchor), planned on the subject step at spawn. Radius **10 m** for the pure loiterers (Fix 1's A2 radius was 30 m — that man is a threat ranging a scene; these people are hanging around a spot). Verb flows, outcomes, charges, personas: unchanged everywhere.

- **A1 lone peds:** #0 Welfare Check, #1 Noise Disturbance, #4 Drunk, #5 Public Urination, #7 Trespassing, #18 Fish Harassment, #21 Indecent Exposure (the planner's generic branch), plus #2 Noise Disturbance - Band — the frontman only; the three members are dressing.
- **A6 loiterers:** #51 Suspicious Person, #55 Suspicious Activity Parking Garage, #56 Suspicious ATM Activity, #68 Toilet Paper Bandit (the planner's final else), #52 Suspicious Vehicle (he paces around his car), #60 Suspicious Noise Behind Business — the prowler only; the owner who called it in stands by, because standing by is his fiction (the A3 bystander precedent).

**Readings, stated plainly (the brief asked for them resolved and stated):**

- **Drunk #4 and Public Peace #29 get their WANDER here.** §7's row for them reads "Wander (above) + a drunk presentation" — the wander is this build's, the drunk *anim* is Fix 5's presentation layer. Public Peace's subject plans in the A2 planner's else branch; he gets the same wander Fx there.
- **Park Bench Sleeper #19 is deliberately EXCLUDED.** He routes through the same generic A1 branch, but his fiction is a man asleep on a bench — a wandering sleeper would be wrong. He stays presentation-only, Fix 5 (lying anim + the D6 bench-spot table).
- Not touched, by design: the A1 dispute pairs #3, 6, 8–17 (Fix 5), A1 #16/#17 (vehicle scenes, rated BEHAVES), A6 #87 K9 Backup Required (waiting on the K9 unit IS the designed fiction), the A6 tableaux (citizen's arrest, supervisor/backup stops), and every chase skin.

## Poaching (#57) — the borrowed engage, A2's shape verbatim

The hunter gets a 15 m wander at spawn and his situation is rolled **once at plan time** at A2's shipped odds (45 surrender / 30 flee / 25 combat — StarkillerVv's flee-heavy numbers were for Warrant only). A new watch, `CalloutA6EngageTick`, runs A2's pure ring decision (`CalloutA2RingAction`) and A2's executors on the 500 ms scene tick at stage 0: inside 15 m on foot he bolts (stage 2), inside 8.5 m he attacks (stage 3), inside 10 m he surrenders — hands up **indefinite**, stage 1. A2's fallbacks ride along verbatim (missing subject → stage 1; dead subject → stage 1, the sweep closes him).

Two seams make his endings real:

- **The threat sweep now owns him.** The sweep's predicate gains the v6 subject, and the tick invokes it at stage ≥ 1 — so an engaged poacher resolves exactly like an A2 subject: arrested in custody → outcome 1, fled past 300 m → outcome 2 (with the sweep's S9 wanted write), dead → outcome 0. (The plain Arrest verb also still ends an A6 scene at outcome 1 on claim — belt and braces, exactly as A2 lives with both.)
- **The D1 arrest gate applies to him the same way it applies to A2's** — the brief's instruction, carried by the borrowed machinery: `CalloutPedArrestGated` now routes the poaching subject through `CalloutA2ArrestGated(s.a2Sit, s.stage)` verbatim. Before he reacts, the custody Arrest verb and the callout Arrest verb both refuse with "Ped cannot be arrested yet". Detain is not gated, as before.

## Warrant For Arrest (#49) — the borrowed engage, his weights, and the gate judgment

The on-foot subject (the seated Outstanding #50 skin gets none of this — its window serve flow is shipped and unchanged) gets a 15 m wander at spawn and a situation rolled at plan time at **StarkillerVv's D7 weights: 55 flee / 25 surrender / 20 combat** (pure `CalloutA6WarrantSituationFor`, pinned in the battery). Check ID keeps its shipped 55/45 comply/flee as the close-up resolution — the arrival reaction does not replace it; the two instruments coexist, below.

His stage model is not A2's, so the watch reconciles it rather than copying it:

- The warrant guarantee moves him stage 0 → stage 1 on an early tick. **The watch arms at stage 1 only** — never stage 0 — so the guarantee always lands first (it lands long before any on-foot approach can happen; scenes spawn 230–560 m out).
- Flee/combat land on **stage 3**, where the shipped C-F3 sweep already owns a fled warrant subject's endings (arrest in custody → 1, >300 m → 2, dead → 0). Surrender raises his hands indefinitely and leaves the stage at 1.
- His situation **clears when the engage fires** — stage 1 is his resting state, so the sit itself is the resolution latch here, where A2's stage carries it.
- **If Check ID lands first** (stage 2 comply / stage 3 fled), the watch stands down and clears the sit: the scene's own instrument resolved the approach, and the engage yields to it.

**The gate judgment — surfaced, per the brief, not buried.** Does D1 apply here? Yes, in the shape the machinery carries naturally: `CalloutPedArrestGated` routes the warrant subject through the new pure `CalloutA6WarrantGated(sit, stage)` = **(flee or combat draw) AND (stage 0 or 1)**. Reasoning:

1. For the flee/combat draws, the man's reaction must resolve before an arrest claim — that is exactly D1's logic, and it is what the borrowed engage is *for*. Gating those draws is the gate following the engage, not a new rule invented for this scene.
2. **The surrender draw is never gated.** It IS the comply path wearing the engage's clothes — the man has already decided to give up. Gating him would re-statue the scene: an officer who walks up to a surrendering warrant subject and presses Arrest must not be refused.
3. **The gate lifts when Check ID lands.** Stage 2 (comply) or stage 3 (fled) means the scene's own resolution instrument has engaged, so the custody that follows a comply is never refused — the two instruments can never deadlock each other.
4. The gate lifts when the ring fires (the sit clears), when he dies (the sit clears; his endings stay exactly as shipped), and it never applies to Detain.

## Vandalizing (#61) — the crime in progress

New builder effect `kCoFxVandalAnim`, planned on the subject's step with the vehicle step as its parameter: at spawn he **turns to face the car** (`TASK_TURN_PED_TO_FACE_ENTITY`, the tree's probed pair) and plays a **looping anim at it** through the choreo `TASK_PLAY_ANIM` machinery (request dict + play, AF_LOOPING). The arrival latch **clears the task** (`TASK::CLEAR_PED_TASKS` in the arrival block) and the shipped scene takes over, per spec; any verb that tasks him supersedes it the same way.

**Anim provenance, stated honestly:** no car-smash clip is cited anywhere in the game's script code on disk — that was searched (SP + MP scripts, the scenario lists, the melee dicts). The shipped pair is the game's own angry-gesture loop, **dict `misscommon@response`, clip `damn`** — the exact `TASK_PLAY_ANIM` call the game's own taxi script makes (`Taxi_GotYouNow.sc`, SP source in the build 2699 tree). It is cited, it plays, and it reads as a man raging at the car he is damaging. If a literal swing is wanted later, that is a hardware-probe item (candidate dicts tested on the console), not a clip name to guess into a build — an uncited name that silently never plays would be worse than a cited gesture that does.

## Suspected Stalking (#62) — the comment, implemented

The builder comment always read "the victim walks ahead, facing AWAY — somebody is being stalked now", and no task existed. Now:

- **The victim** gets a new effect, `kCoFxWanderFwd`: a wander area centred **12 m ahead of her own spawn point** along the scene heading, radius 6 m — she keeps walking away from him, milling 6–18 m ahead of where she started, ahead of the subject, initial heading away.
- **The subject** gets a plain 8 m wander anchored at his own spawn — behind her. A follow-at-distance posture: he trails, she walks on.

The comment at the plan site now records that the tasks exist.

## Disclosures

1. **The inherited Question-press edge (Fix 1 has it identically; stated, not redesigned).** The rings measure officer→subject and fire on the 500 ms tick; the Callout page's verbs unlock within 6 m of the *anchor*. A subject who has wandered far from his anchor can be Questioned (the generic Question branch sets stage 1 on press) before a ring fires, and a stage-0-guarded watch then never fires — for Poaching, exactly Fix 1's shipped edge. For Warrant the watch runs at stage 1, so a Question press does not disarm it; Check ID's own stages do, deliberately (above).
2. **Wander is an area task.** A loiterer can be up to his radius from the anchor when the officer arrives; the blip and the page are anchored as shipped. 10 m (15 m for the two engage scenes) keeps him in the scene's immediate area — he is findable on sight, which is the point of the fiction.
3. **A wandering subject can be hit by traffic or wander into a road** over a long drive-up — the game's own behaviour for tasked peds, the same exposure Fix 1's A2 wander already shipped with. A dead loiterer resolves through the shipped dead-subject paths; a dead poacher hands over to the sweep exactly like A2's.
4. **Nothing else moved.** Outcomes, charges, personas, verb flows, Check ID's odds, the guarantee's write, and every other archetype are byte-for-byte the shipped logic; the manifest diff is three files and every hunk is accounted for above.

## Gates

- Base `8c026f66` clean-reproduced byte-for-byte before editing · fingerprint **5/5** · signature **PASS** · post-checks **PASS**
- Clean build == incremental build **byte-identical** (`44dab6fb…`)
- Census **116, delta 0** — the new pure decisions are pinned inside the existing callout Check2 battery (the warrant roll boundaries 54/55 and 79/80; the warrant gate's full truth table), the Fixes 1–3 pattern
- Host suite **162 passed, 0 failed** — plainly: the suite covers the pure DLS decision functions only; this build's proof is the boot-battery pins above and the hardware rows below

## Hardware rows

- (a) **Loiterers** — take any of Welfare Check, Noise Disturbance, Public Urination, Trespassing, Suspicious Person, Suspicious ATM Activity: the person is **moving around the spot** when you arrive, not standing frozen. Same for the man by the Suspicious Vehicle and the prowler behind the business on Suspicious Noise.
- (b) **Poaching** — the hunter is moving through the area with his carbine. Walk up on foot: he bolts, turns on you, or puts his hands up and **stays** up. Try the Arrest verb *before* he reacts — it refuses with "Ped cannot be arrested yet"; after he reacts, arrest works normally.
- (c) **Warrant For Arrest** — the man is walking about when you arrive. Most of the time (**55%**) he **runs** when you close in on foot; sometimes he gives up (hands up, stays up), sometimes he fights. A run/fight-drawn man refuses Arrest until he has reacted or you have checked his ID; a give-up-drawn man can be arrested straight away. Check ID still works exactly as before.
- (d) **Vandalizing** — the man is **at the car, facing it, working it over** (looping angry anim) when you arrive; the moment you arrive on scene he stops and the normal scene takes over.
- (e) **Suspected Stalking** — the victim is **walking away** ahead, and the subject is trailing behind her, not standing next to her.
