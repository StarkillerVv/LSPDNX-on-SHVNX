# CALLOUT BEHAVIOUR FIX 1 — the A2 engage core (2026-11-14)

Programme: callout behaviour fixes, build 1 of the series. Source of the
conviction: `CALLOUT-BEHAVIOUR-AUDIT-2026-11-14.md` §1/§2a/§7 (the statue
mechanic; the PC knife line-cited from Assorted Callouts'
`PersonWithKnife.cs`). Scope: the A2 archetype's armed single ONLY —
Person With Knife (24), Knife Attack (25), Brandishing Weapon (27) —
plus the shared `CalloutA2Engage`. No other archetype, variant, outcome,
charge, persona, or verb flow was touched.

## Candidate

- NRO: `lspdnx-e385b303.nro` — 1,167,360 B
- SHA-256: `e385b3031eeddef7ae2e8447e0a1bec82aed5ffa9e9aaacfc653f26b81b30200`
- ModuleId: `4c564f32cff81273789f9086cd8f712e618162ed`
- Badge: v0.9.4 · Base: `c5b93184…` (reproduced byte-for-byte from the
  untouched tree before any edit)
- Source ZIP: `lspdnx-src-e385b303.zip` (SHA-256
  `f3ab315a5fa1130fe997572e6f5cbab1fc3c7dc8145b2a235404d8fd48aa54a0`) —
  all 76 entries byte-identical to the built tree; a rebuild from the
  ZIP alone reproduces the NRO byte-for-byte.
- ⚠ SIZE COLLISION: 1,167,360 B is now shared FIVE ways (`0209ead8`,
  `a318a62b`, `c510560a`, `c5b93184`, this `e385b303`). SHA-256 is the
  only distinguisher — verify by hash before booting.
- Manifest diff vs the `c5b93184` ZIP — exactly 5 files:
  `src/callouts.cpp`, `src/callouts.h`, `src/core.h`, `src/custody.cpp`,
  `src/selftest.cpp`.

## What changed

### 1. Spawn task = wander (the statue is gone)

New Fx kind `kCoFxWanderPed = 13`, applied by the builder's existing Fx
pass the way it already issues hands-up: `TASK_WANDER_IN_AREA` around
the scene anchor (radius 30 m, wait 3–6 s — dev_ng
`commands_task.sch:1436`, hash `0x5315f7ac22dc95f1`, SDK-verified and
registered = true in the host native index; probe-gated as
`g_con.wanderArea`). The knife pair's subject (v0) and the Brandishing
subject (v1, descIdx 27) get the entry at plan time, after the weapon
Fx. Open Carry (26) gets neither wander nor roll — no engage by design,
unchanged. A wandering subject breaks nothing downstream: when an
engage branch or a verb tasks the ped, the new task supersedes under
the tree's one-task issuance rule (2026-10-30 mechanic).

### 2. Arrival re-based to PC's rings

The situation is now rolled ONCE at plan time
(`CalloutA2PickSituation`, the shipped 45 surrender / 30 flee / 25
combat odds kept verbatim — only the moment moved; PC also rolls at
accept) and stored in the scene (`a2Sit`). Execution moved out of the
arrival latch entirely: `CalloutA2Engage`'s armed-single branch is
retired (the pair branches — fight pair, shots fired, public peace,
gunman, shootout — are untouched, and still draw the same roll at
arrival). A new watch, `CalloutA2SingleTick`, runs on the 500 ms scene
tick at stage 0 and fires the pure ring decision
`CalloutA2RingAction(sit, dist, onFoot)` — distances measured to the
SUBJECT, every ring requiring the officer ON FOOT
(`!IS_PED_IN_ANY_VEHICLE(officer, false)`, PC's test):

- flee situation, <15 m → `CalloutFleePed` (the tree's smart flee),
  stage 2, "Subject runs!"
- combat situation, <8.5 m → `CalloutCombatPed`, stage 3,
  "Subject attacks!" (8.5 m is PC FleeStab's fight ring)
- surrender situation, <10 m → hands-up, stage 1, "Subject
  surrenders - hands up." (10 m is PC PutHandsUp's ring)

The resolutions land on the shipped stages, ahead of the threat sweep
in the same tick, so endings, the sweep, and the custody flows are
exactly as before. Brandishing's victim keeps his shipped 60 s
hands-up (already PC-true).

Preserved fallbacks the old branch carried: a subject who never
spawned leaves stage 1 (the G-11 pattern); a subject downed before any
ring (traffic, a fall) is handed to the sweep at stage 1, which closes
him as resolved (outcome 0) — the old arrival roll's corpse handover.
And while any custody entry stands on the subject (a Stop The Ped
detain), the rings stand down and re-arm if the entry clears, so the
watch never tasks a ped the custody system is holding.

### 3. Surrender is indefinite

The ring's surrender issues `TASK_HANDS_UP(subject, -1, officer, -1,
0)` — PC's `PutHandsUp(-1)`. The old 8,000 ms expiry (half the original
complaint) is dead. One scope call, stated plainly: the "Order: Drop
the Weapon" verb's success is the same stage-1 surrender, so its
hands-up obeys the same rule (8,000 → −1 at `kCoActDrop`). The verb's
roll, disarm, stages, and refusal branch are unchanged.

### 4. The arrest gate (his amendment: "Gate it — PC way")

PC's `SetPedCantBeArrestedByPlayer` in tree terms. The pure half is
`CalloutA2ArrestGated(sit, stage)` = a situation was rolled and the
stage still stands at 0; the ped-level form is `CalloutPedArrestGated`
(core.h) — the live scene's own Subject only. The gate lifts the
moment a trigger resolves, because every resolver (the three rings,
the Drop verb's success or refusal) lands on stage 1/2/3. Enforced,
with the spoken refusal `Notify("Ped cannot be arrested yet")` (the
tree's existing verb-refusal voice — no new UI, no new outcomes), at
both arrest-claim funnels:

- `CalloutArrestPed` — the Callout page's Arrest verb (after its
  shipped dead/missing handling, which is unchanged);
- `CustodyArrest` (custody.cpp) — the custody menu's Arrest verb,
  ahead of BOTH the fresh claim and the detained→arrested upgrade.

**Detain, one line:** detain is not gated — `CustodyDetain`'s
kCustDetained claim is untouched; only arrest claims (and the
detain→arrest upgrade) refuse.

Not gated, deliberately: tackle completion (a physical takedown, not
the arrest verb — it is one of the flows a fleeing man is resolved
through) and `PursuitClaimSuspect` (pursuit suspects; an A2 single's
flee is a foot flee, never pursuit-adopted, and post-flee the stage is
2 so the gate reads open anyway).

## Stated gaps (not silently carried)

- **FleeStab's second act.** On PC, after the 15 m flee fires, the
  suspect turns and fights if the officer closes to 8.5 m during the
  flee. Here, once stage 2 lands the fleeing man belongs to the threat
  sweep / custody flows (tackle, arrest) — the mid-flee turn-fight is
  NOT re-created. Named for a later build if he wants it.
- **AttackOtherPed's victim beat.** PC spawns a victim for the suspect
  to attack at <120 m. The tree's combat situation carries PC's fight
  outcome without the victim spawn; Knife Attack's injured victim
  remains shipped scene dressing, unchanged.
- **Arrest-block equivalence.** No `SetPedCantBeArrestedByPlayer`
  equivalent was invented; the gate above is the tree-form refusal at
  the claim funnels, per the amendment's own terms.
- **Cadence.** PC polls its rings per frame; the watch rides the
  tree's 500 ms scene tick. Distances are PC's; cadence is the tree's.
- **Wander form.** PC's `Tasks.Wander()` is the standard wander; the
  tree issues the area form bounded to 30 m around the anchor (§7's
  "wander around the anchor"), so the subject stays in the scene's
  neighbourhood for the drive-up.

## Gates

- Base `c5b93184` clean-built from the untouched tree and reproduced
  byte-for-byte before editing.
- Fingerprint 5/5 · signature audit PASS · post-checks PASS ·
  clean == incremental byte-identical.
- Host suite 162/0 — plainly: it covers the pure DLS decision
  functions only; this build's pure halves (`CalloutA2RingAction`,
  `CalloutA2ArrestGated`) are pinned in the boot battery instead.
- Census 116, delta 0 — the ring + gate pins are folded into the
  existing callout Check2 (ring boundaries at exactly 15.0 / 8.5 /
  10.0 m read "no fire"; a vehicle approach fires nothing; the gate
  stands at stage 0 for all three situations and lifts on stages
  1/2/3; an unrolled scene is never gated). Boot headline `passed=8`
  preserved.
- Rebuild from the delivered ZIP alone reproduces the NRO
  byte-for-byte (scratch-verified).

## Hardware rows (simple words)

- (a) **Person With Knife** — the man is WANDERING when you arrive,
  not standing in the lane. Walk up on foot: inside ~15 m he bolts,
  or he turns on you up close; when he surrenders, his hands STAY UP
  while you walk up and cuff him.
- (b) Same for **Knife Attack** and **Brandishing Weapon**.
- (c) **The gate:** before he engages, try the custody menu's Arrest
  on him — refused, with "Ped cannot be arrested yet". After he has
  surrendered, fled, or fought, arrest works as normal.
- (d) **Detain still works at any time** — it was not gated.
