# Callout Behaviour Fix 3 — Fight / Bar Fight / Shots Fired: the violence is already happening

**Candidate:** `8c026f666b2ce152e00908bac96e0833526770baaaeb677bce8bb55293cdf1f9`
**Size:** 1,167,360 B — ⚠ **SEVEN-WAY size collision** at this size (0209ead8, a318a62b, c510560a, c5b93184, e385b303, 552d8cac, and this one). Verify by SHA-256 before booting.
**ModuleId:** `d5c4253761f2472f4f131d53e7c603c2a58e88b2` · badge v0.9.4
**Base:** `552d8cac0c69e6800a472df554c97e23a361acb3217e917ca058cf45f157fa14` (Behaviour Fix 2), clean-reproduced byte-for-byte before any edit.
**Source ZIP:** `~/workspace/lspdnx-src-8c026f66.zip` (SHA-256 `583d8fb78878461b17431da9148612e2ad2fe8d3940815569b39ef3616483a53`) — 76 entries, every entry byte-identical to the built tree; a rebuild from the extracted ZIP alone reproduces the NRO byte-for-byte.
**Manifest diff vs the base ZIP:** exactly `src/callouts.cpp`, `src/callouts.h`, `src/selftest.cpp`.

## What was wrong (audit rows #22, #23, #28)

A Fight in which nobody is fighting when you arrive, and a Shots Fired call that is completely silent until you get there. Both pairs stood facing each other, idle, until the arrival latch rolled the branch that started the violence.

## The change (§7's shape, Fix 1's pattern)

The situation is now rolled **once at plan time** with the shipped odds kept verbatim (pure `CalloutA2PairSituationFor`, stored in the new `CalloutScene::a2PairSit`):

- **Fight / Bar Fight:** 60% break-up / 40% brawl.
- **Shots Fired:** 40% shootout / 30% shooter flees / 30% both freeze.

The violence situations execute **at spawn** through one new builder effect, `kCoFxCombatAt` — `CalloutCombatPed` planned in both directions on the pair's later step, so both handles exist when it runs (the kCoFxAimAt convention from Fix 2):

- **Brawl:** the pair is already swinging when the officer pulls up.
- **Shootout:** the pair is already shooting — with their shipped weapons (the second's pistol; the subject is unarmed by shipped design and charges the shooter, see the disclosure below).

The non-violence situations keep a **non-violent spawn posture**: the facing standoff the pair already spawns in. That posture is the situation — a confrontation that has not erupted yet; the officer's arrival is what tips it (the break-up pair calms, the shooter runs, the freezing pair freezes). Only the violence branches moved to spawn, per the brief.

## Arrival, after the move

- **Break-up pair (Fight):** arrival calms them into stage 1 — the shipped 60% outcome, line and stage verbatim.
- **Brawling pair (Fight):** the arrival roll is now only the **second act** (pure `CalloutA2PairSecondAct`): **60% break up** (both peds' tasks are *cleared* — the separation is real, not a stage number laid over a running fight — then stage 1, shipped line), **20% scatter** (both smart-flee, stage 2), **20% turn on the officer** (both combat the officer, stage 3). The 60% break-up weight is the shipped one; the remainder is split evenly — the shipped structure had no scatter/turn branches for a fight already in progress, so that split is this build's stated choice inside §7's shape, not a recovered PC number (both PC originals are unreadable — PC-UNKNOWN in the audit).
- **Shootout pair (Shots Fired):** arrival lands it on stage 3, the combat stage the shipped branch used, shipped line; the threat sweep owns the endings from there.
- **Flee / freeze pairs (Shots Fired):** the shipped branches execute at arrival, verbatim (shooter smart-flees, stage 2 / both freeze, stage 1).

The **Break It Up verb is untouched** — it still separates a pair the officer reaches into the same stage-1 rows. Outcomes, charges, and endings are unchanged everywhere.

## Disclosures

1. **One deliberate widening vs the shipped Shots Fired branch.** The shipped arrival branch tasked combat in one direction only (the armed second → the subject). At spawn, that would leave the unarmed subject standing as a statue target for the whole drive — the exact defect class being fixed — so the spawn combat is planned in **both directions** (the Fight pattern): the subject charges the shooter and melees. "Shoot each other" is also the shipped notification's own wording.
2. **A subject can now die before the officer arrives.** Verified against the scene machinery, not assumed: the threat sweep counts a dead pair member as resolved and keeps the scene open while the other lives (`CalloutThreatSweep` — it runs from stage 1, so nothing can end early at stage 0); if both die, the scene closes as resolved (outcome 0) when the sweep first runs; task calls landing on a dead ped in the arrival branches are inert. A pre-arrival death therefore degrades a scene to its survivor — it cannot soft-lock or break an ending.
3. **Attention.** The pair's combat is ped-on-ped: it does not touch the player's wanted level or any mod system before arrival. Nearby ambient peds may react to the gunfire (fleeing bystanders) — that is the game's own flavour, the same gunfight the shipped branch started, only earlier. Bar Fight's two patrons are bystanders as shipped — no combat is planned on them.

## Gates

- Base `552d8cac` clean-reproduced byte-for-byte before editing · fingerprint **5/5** · signature **PASS** · post-checks **PASS**
- Clean build == incremental build **byte-identical** (`8c026f66…`)
- Census **116, delta 0** — the new pure decisions are pinned inside the existing Check2 battery (situation boundaries for v2/v3/v4 + the second-act boundaries), the Fixes 1–2 pattern
- Host suite **162 passed, 0 failed** — plainly: the suite covers the pure DLS decision functions only; this build's proof is the boot-battery pins above and the hardware rows below

## Hardware rows

- (a) **Fight / Bar Fight** — on the brawl rolls (40%), they're already swinging when you pull up; on arrival they break up, scatter, or turn on you. On the other rolls they break up as you arrive, as before.
- (b) **Shots Fired** — on the shootout rolls (40%), gunfire is already happening as you arrive, and the unarmed man is fighting back, not standing in it. The runner still runs and the freezing pair still freezes, at arrival as before.
