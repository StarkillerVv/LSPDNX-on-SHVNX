# LSPDNX — Callout Coherence Review (2026-10-21)

Ordered by StarkillerVv: *"Look at all the callouts we have at this point.
For each of them make sure they make sense and are coherent. Find ways to
improve gameplay and immersion so the scene fits the context and is
realistic and believable."*

Scope: all **83 shipped descriptors** in `kCalloutDescs`
(`src/main.cpp` L29733–29836), reviewed against what the scene builders
actually spawn (planner L31313–31685), the actions/objectives the player
gets (L31982–32340, L32799–32880), the spot picker (`CalloutFindSpot`
L31701–31756), the offer/dispatch system (L30386–30540) and the current
tree (build `b3223625…`). Read-only review — no source edited.
Implementation was ordered by StarkillerVv in the same conversation:
the ranked plan in §5 is the build order.

Verdicts: **OK** (scene fits the name) · **WEAK** (right shape, missing
the thing that sells it) · **MISMATCH** (scene contradicts the name,
place or story) · **DUPLICATE** (indistinguishable from another callout).

## 1. Headline

The framework is coherent — offer, registry, cleanup, pursuits, records
all work. **The fiction is not: 83 names collapse into roughly a dozen
actual scenes.**

- **6 exact duplicate pairs** (same archetype + variant + actions, only
  the name/weight differs): Warrant For Arrest = Outstanding Arrest
  Warrant · Suspicious Vehicle = Suspicious Car · Stolen Bus Incident =
  Stolen Bus · Blocking Traffic = Vehicle Blocking Traffic · Person
  With Knife = Knife Attack · Dead Body Found = Pool Accident. Plus
  Trespassing = Trespassing – Property, and Fight = Bar Fight.
- **Three mega-clusters carry ~29% of all offer weight:** A1 v0 (8
  names, one standing ped), A1 v1 (7 dispute names, one facing pair),
  A6 v1 (4 names, one standing ped). Anti-repeat excludes only the last
  descriptor index, so the same scene returns under rotating names.
- **81 of 83 scenes spawn at a random vehicle road node 230–560 m
  away.** Only the two MVA skins use curated spots. Every name that
  promises a *place* — motel, taxi yard, store, ATM, bank, parking
  garage, pool, construction site, bar, driveway, bench, water — is
  delivered as peds standing in a traffic lane.
- **No time-of-day gating anywhere.** Noise complaints at noon, a
  no-lights car at noon, a bench sleeper at midday, a bar fight at
  09:00 — all equally likely at any hour.
- **Dispatch codes disagree with scenes ~1 time in 5** (§4), and the
  dispatch card's zone is the *player's* zone at offer time, not the
  scene's zone.
- One documented bug is **still live: C-F1** — Bank Needs Assistance's
  50/50 clerk-assist/robbery roll is dead; both branches build the
  armed robbery, and it is dispatched **Code 2**.

Tally (a callout can carry two verdicts; primary verdict counted):
**OK ≈ 18 · WEAK ≈ 27 · MISMATCH ≈ 24 · DUPLICATE ≈ 14.**

## 2. Per-callout verdicts

### A1 — Talk & Resolve (22)

Only 4 tableaux exist: v1 = two peds facing each other, no vehicle ·
v2 = one random car + subject standing in front · v6 = car + officer
ped · everything else = **one lone ped standing at the anchor**. No
props, no animations, generic ped models, one generic Question line
("Subject gives their side of it.") and one generic objective for all.

| Callout | Verdict | Why / fix pointer |
|---|---|---|
| Welfare Check (v3) | **MISMATCH** | Healthy bystander standing in a road; no house, caller, or unwell person; resolved by Warn/Cite — citing a welfare subject is the incoherent part. Fix §5-S6, A-caller |
| Noise Disturbance (v0) | WEAK / DUPLICATE | No noise, party, house or complainant exists. §5-S4/S5 |
| Noise Disturbance – Band (v0) | **MISMATCH** | One silent man; a band is a group — 3–4 peds + a vehicle is the whole fix. §5-A |
| Parking Dispute (v1) | WEAK | Arguing pair fits; the disputed car/space does not exist. Give it the v2 vehicle. §5-A |
| Drunk Person Causing Disturbance (v4) | WEAK + logic flaw | No drunk anim/crowd; the BAC roll makes him "drunk" only ~15% (forceDrunk exists, unused here); a pedestrian is arrested for **DUI**. §5-S7 |
| Public Urination (v0) | DUPLICATE | Pure v0 clone; offence never shown or referenced. §5-S4 + Arrest row |
| Customer Refusing To Leave (v0) | **MISMATCH** | Nobody can refuse to leave a road. Needs the clerk as complainant (v1 pair). §5-A |
| Trespassing (v0) | WEAK / DUPLICATE | Subject stands on a public road node — the picker contradicts the call. §5-A |
| Trespassing – Motel (v2) | **MISMATCH** | Car + subject reads as a vehicle stop, not a motel. Drop to v1 pair (manager + trespasser). §5-A |
| Trespassing – Property (v0) | **DUPLICATE (exact)** | Same descriptor as Trespassing, weight differs only. Differentiate (owner pair) or retire. §5-S8 |
| Trespassing – Taxi Yard (v2) | **MISMATCH** | Random civ car, not a taxi; no yard. §5-A |
| Neighbor Harassment (v1) | DUPLICATE (v1 pool) | Plausible pair, zero neighbourhood context. §5-S4/S5 carries it |
| Domestic Dispute (v1) | **MISMATCH (gravity)** | The most sensitive A1 call gets a parking dispute's verbs: no victim check, Question addresses only the subject, Cite offered. Needs distinct handling. §5-A |
| Store Dispute (v1) | DUPLICATE / MISMATCH | Neither ped is clerk or customer; no storefront. §5-S4 |
| Taxi Driver Dispute (v1) | **MISMATCH** | A taxi dispute with no vehicle at all. Needs v2 + a taxi model. §5-A |
| Delivery Driver Dispute (v1) | MISMATCH / DUPLICATE | No van, parcel or doorstep. v2 van carries it. §5-A |
| Garbage Collection Dispute (v1) | MISMATCH / DUPLICATE | No truck, bins or worker casting. §5-A |
| Blocked Driveway Dispute (v2) | WEAK | Best v2 — but the car blocks nothing on a road node, and the natural verbs (Ticket Vehicle / Call Tow, both existing) are missing. §5-A |
| Fish Harassment (v0, county) | **MISMATCH (flagship)** | No water, pier, rod or angler; citation is the generic Disturbance, not the fishing citation that exists on A6 v6. §5-B (waterside spots) |
| Park Bench Sleeper (v5) | **MISMATCH (visual)** | Verbs/objective are perfect ("Wake the sleeper") — the sleeper is standing upright in a road. Bench-adjacent spot table is the honest fix. §5-B |
| Sergeant Requested (v6) | WEAK | Unique dialogue, real concept — but the stopped car is empty; seat its driver (CalloutPlanSeat exists). §5-A |
| Indecent Exposure (v0) | MISMATCH / DUPLICATE | Normally-clothed v0 clone, and **no Arrest row** (v0) for the A1 offence that most expects one. §5-S8 |

### A2 — Armed Threat (9)

Arrival engine: armed singles roll 45% surrender / 30% flee / 25%
fight; `Order: Drop the Weapon` at stage 0; fight pairs 60% separate /
40% one attacks **the officer**.

| Callout | Verdict | Why / fix pointer |
|---|---|---|
| Fight (v3) | WEAK | The pair never fights *each other* — they calm down or one attacks you. Make the 40% branch fight the other ped (Shots Fired already does this). §5-A |
| Bar Fight (v4) | **DUPLICATE (exact) + MISMATCH** | Builder treats v3‖v4 as one branch; no bar, patrons or bouncer. §5-A |
| Person With Knife (v0) | **OK** | Most coherent A2 call: weapon, posture, compliance roll and verbs agree. |
| Knife Attack (v0) | **DUPLICATE (exact) + MISMATCH** | An "attack" with nobody attacked. Add an injured victim (health Fx from A3) or merge. §5-A |
| Open Carry (v1) | **MISMATCH (behaviour)** | A possibly *lawful* carrier gets the full threat script: 55% he flees or fights on approach, Drop-the-Weapon first, no Check ID / permit path. §5-A |
| Brandishing Weapon (v1) | WEAK / DUPLICATE | Same scene as Open Carry; the menace fits this name, but nobody is being threatened — add a hands-up victim ped. §5-A |
| Shots Fired (v2) | OK / WEAK | The only A2 scene where the named event happens after arrival (40% shooter fires at the other ped). Docked for the frozen tableau before the trigger. |
| Public Peace Disturbance (v5) | WEAK / DUPLICATE | One unarmed "loud drunk" (neither loud nor drunk) under the threat archetype, with a *harsher* binary Arrest/Let Go — its stage-0 Question/Warn rows are dead code (AUDIT-C F7). Restore A1 verbs. §5-A |
| Heavily Armored Gunman (v7, T2) | OK gameplay / WEAK visual | Armour 100 is a stat only — he is a random civilian model with a carbine. Armoured ped model makes the name visible (verify model/hash first). §5-A |

### A3 — Scene Secure (4)

| Callout | Verdict | Why / fix pointer |
|---|---|---|
| Dead Body Found (v0) | WEAK | Body at a road node; an archetype named "scene secure" has zero scene dressing — no cones, witness or coroner mention. §5-A dressing, S9 text |
| Construction Worker Dead (v1) | MISMATCH (place) | People are right (construction models, witness with a line); the worksite is absent. Cones/barricades/work light already exist in A5 props. §5-A |
| Possible Sprayer (v2) | **MISMATCH (name vs story)** | The built scene and its own dialogue are an **unresponsive-driver / overdose** call ("Driver is unresponsive — possible overdose. Log the scene for EMS."). Rename the descriptor — data-only. §5-S3 |
| Pool Accident (v0) | **MISMATCH — worst in A3** | Byte-identical to Dead Body Found: a drowning victim in a traffic lane. Rename/fold in, or residential gating + bystander. §5-A |

### A4 — Vehicle Incident (12)

| Callout | Verdict | Why / fix pointer |
|---|---|---|
| Motor Vehicle Accident (v0) | **OK** | Best A4 scene: curated spots, burst tyre, seated driver, 50% intox / 35% flee variety. |
| Motor Vehicle Accident 2 (v1) | OK | Two cars, opposing heading, curated spots — genuinely distinct from v0. Damage still invisible (engine health only). |
| Broken Down Vehicle (v2) | OK | Hood up, driver waiting, Assist (5 s repair) or Tow — coherent end to end. Minor: hazards not set. §5-S10 |
| Vehicle Stopped On Shoulder (v3) | WEAK | Hazards sell it; nothing puts it on a shoulder; gameplay is a DUI check on a possibly innocent stopped driver, sober = walk away, no assist verb. |
| Vehicle Driving Without Lights (v4) | **MISMATCH** | A **parked** car, hazards flashing, headlights never turned off by any native, can spawn at noon. Needs lights-off Fx + night gating + motion. §5-A |
| Illegal Parking (v5) | OK (weak placement) | Verbs exactly right (Ticket files against the owner record / Tow). Spot can't express *illegal* — offset/angle the car. §5-S10 |
| Car Accident (v6) | WEAK / near-DUPLICATE | vs MVA: driver standing instead of seated, no burst tyre — invisible differences. Give it spun heading + tyre burst. §5-A |
| Truck Crash (v7) | WEAK | Truck + trucker differentiate; nothing says *crash* — reads as broken down. Burst tyre + jack-knife angle + cones. §5-A |
| Reckless Dirt Bike (v8) | MISMATCH (static) | Parked Sanchez, rider standing beside it. Seat the rider / wander step. §5-A |
| Hit and Run (v9, T2) | **OK** | Best narrative in A4: victim + wreck + fleeing offender → pursuit. One flaw: the offender's car is undamaged. §5-S10 |
| Aggressive Driver Reported (v10, T2) | WEAK/OK | "Reported" excuses not witnessing it; spawn is any-car and the card gives no description to identify it by. |
| Tractor Pursuit (v11, T2) | OK | County gating + the tractor carry it. Engine-off parked start is the only flat note. |

### A5 — Traffic Duty (6)

| Callout | Verdict | Why / fix pointer |
|---|---|---|
| Traffic Control After Crash (v0) | WEAK | There *is* a crash car, but invisible damage and its driver is ignored by every verb (no Speak/Tow rows); gameplay is a coherent 45 s coned dwell. §5-A |
| Lane Closure (v1) | WEAK / MISMATCH-lite | v0's crash car with closure furniture — the *cause* belongs to the other call. Drop the car, add workers (v2 proves the no-car branch). §5-A |
| Road Repair Assistance (v2) | **OK** | Most coherent A5: crew + barricades + work light, no stray vehicle. Workers idle-stand (no work anims exist in the builder). |
| Speed Trap (v3) | WEAK | Nothing spawns (by design) — but the trap has **no location**: overspeeds/stops anywhere on the map complete it. Add the dwell code's own radius term (~50 m of the anchor). §5-A |
| Blocking Traffic (v4) | OK | Car genuinely stopped in a roadway; Move On / Tow verbs fit. |
| Vehicle Blocking Traffic (v4) | **DUPLICATE (exact)** | Byte-identical to Blocking Traffic; combined weight 14 makes this the single most likely A5 roll. Differentiate as the *unoccupied* variant (car-only + Ticket/Tow). §5-S8 |

### A6 — Warrant / Suspicious (24)

A6 objective is "Investigate" for everything except v0 ("Serve the
warrant"), v3 ("Run the plate") and v8 stage 9 — the cheapest
coherence loss in the set (text-only fix, §5-S5).

| Callout | Verdict | Why / fix pointer |
|---|---|---|
| Warrant For Arrest (v0) | **OK** | Wanted guaranteed, Check ID → 55% comply / 45% flee; the C-F3 fix is verified — stage 3 now resolves custody/fled/dead. |
| Outstanding Arrest Warrant (v0) | **DUPLICATE (exact)** | Identical except weight. Differentiate: subject seated in his car. §5-S8 |
| Suspicious Person (v1) | OK (baseline) | Question / Check ID (20% warrant roll) / Let Go. The baseline the next three abuse. |
| Suspicious Vehicle (v2) | WEAK | Owner stands beside the car doing nothing to it. |
| Suspicious Car (v2) | **DUPLICATE (exact)** | Identical except weight. Drop to the v3 car-only builder or retire. §5-S8 |
| Suspicious Parked Car (v3) | OK | Car only, nobody home — the suspicious skin that matches its name. Run Plate → stolen: Tow. |
| Suspicious Activity Parking Garage (v4) | **MISMATCH** | Generic lone ped on a street. No garage, no car. City-gate now; garage spots in §5-B. |
| Suspicious ATM Activity (v5) | **MISMATCH** | Same lone ped. No ATM, victim or tampering. §5-B |
| Poaching (v6, county) | WEAK | Carbine + county models half-sell it; no vehicle, carcass or hunting context, and Cite – Poaching is available before any questioning. Add his vehicle; gate the cite behind Question. §5-A |
| Citizens Arrest (v7) | WEAK | Two peds standing facing each other; subject not hands-up, holder has no grip — and the holder's one line ("Caught him breaking in…") plays on a street. HandsUp Fx on the subject + stage-gate the rows. §5-S6 |
| Supervisor Traffic Stop (v8) | **MISMATCH / DUPLICATE** | Another officer's stop with **no patrol car**, near-identical to A1 Sergeant Requested (same car, cop, offset, 20 s dwell). Add the patrol car as vehicle 2 + the Speak With Officer row. §5-A |
| Suspicious Noise Behind Business (v1) | DUPLICATE + MISMATCH | Exactly Suspicious Person; no business, alley or noise source. §5-A (caller ped) |
| Vandalizing (v1) | DUPLICATE + MISMATCH | Exactly Suspicious Person; nothing being vandalised. Add a damaged car to stand at. §5-A |
| Suspected Stalking (v1) | DUPLICATE + MISMATCH | One ped — a stalker with nobody being stalked. Add the victim as Second ped. §5-A |
| Stolen Emergency Vehicle (v9) | OK | Ambulance model correct; chase latch on arrival. |
| Stolen Cop Vehicle (v10) | OK | Police Stanier, correct. |
| Stolen Bus Incident (v11) | DUPLICATE | See next. Differentiate: the real driver standing by as victim + chase. §5-S8 |
| Stolen Bus (v11) | **DUPLICATE (exact)** | Identical in every field including weight. |
| Stolen Commercial Vehicle (v12) | WEAK | Truck pool is Benson/Mule/Biff only — light box trucks, no heavy class. §5-S10 |
| Stolen Dumptruck (v13) | OK | Tipper — a real dump truck. |
| Stolen Tanker (v14) | OK | Tanker, correct. |
| Money Truck Theft (v15) | OK | Stockade — the armoured money truck, correct. |
| Manhunt (v16) | OK mechanically / WEAK visually | C-F2 fix verified coherent (guarantee held until arrival, chase gate gets first claim). Visually: any random civ car, no subject description, objective "Investigate". §5-S5 |
| High Speed Pursuit (v17) | OK | Target already rolling; intercept latch ≤150 m, escaped >700 m. |

### A7 — Robbery (4) + A8 — False Alarm (2)

All A7 scenes spawn on a road node — no store, ATM or bank exists in
any of them. Arrival: 60% robber opens fire / 40% flees; threat sweep
resolves dead / custody / escaped. No surrender branch.

| Callout | Verdict | Why / fix pointer |
|---|---|---|
| Store Robbery In Progress (v0) | OK gameplay / WEAK location | Robber + hands-up clerk is the right tableau — on a road, robber not aiming at the clerk. §5-B spots |
| Active ATM Robbery (v1) | **MISMATCH** | Thinnest A7 skin: robber alone at a road node. No ATM, victim or tool. §5-B |
| Silent Store Alarm (v2) | OK mechanic / WEAK location + code | The 50% dry roll is realistic for a silent alarm. But it is coded **Code 3** — a silent alarm demands a quiet approach. §5-S2 |
| Bank Needs Assistance (v3) | **MISMATCH — C-F1 still live** | Both BankRoll branches build the robbery (clerk-assist half unreachable); the "guard" is a uniformed LSPD cop model, idle, pistol in hand; the clerk lacks the hands-up the store clerk has. And the armed robbery is dispatched Code 2. §5-S1 |
| Fake Call (v0) | OK | Nothing spawns, by design; dwell/report closes as false alarm. |
| Toilet Paper Bandit (v0) | DUPLICATE + MISMATCH | Identical A8 path — no house, no TP, no prankster to catch. Re-skin as A6 v1 without the A8 roll: a catchable prankster. §5-S8 |

## 3. Cross-cutting findings

**Spot picker.** Two paths only: MVA skins get the nearest curated
point (deterministic — patrolling the same area yields the *same*
corner repeatedly); the other 81 get a vehicle road node. No ped node,
no POI/named-place table, no land-use check. Region gating (78/83 are
region 0 = anywhere) uses the **player's** zone at offer, and the
class-0 bypass (PROL/Cayo/miss) still lets everything roll everywhere.

**Dispatch card vs scene.** The card's zone is read at offer time from
the player; the scene is picked at accept, 230–560 m away, possibly in
another zone — the accept path re-reads the zone and discards it, so
the live box repeats the offer zone for the whole call. The card has
**no detail line**: name + zone + code only — no street, no caller
report ("RP states…"), nothing to identify an Aggressive Driver's car by.

**Objectives and dialogue are per-archetype, not per-callout.** Every
A1 stage 0 says "Speak with the subject"; every A6 non-special variant
says "Investigate"; Question always answers "Subject gives their side
of it." Fifteen-plus callouts share one line of fiction.

**Consequences holes** (`CalloutEndScene` + threat sweep):
- **Escape writes nothing.** A fled knife subject or robber leaves no
  wanted record and often no persona — unlike Pursuit's Lost ending,
  which writes wanted=1. Fleeing a callout is free.
- **Let Go on a felony warrant** ends "scene clear" with no hint on
  the Code 4 card that the warrant is still live.
- **A3 Log & Clear dispatches nothing** — Possible Sprayer's own text
  says "log for EMS", but no EMS/coroner service is ever requested.
- **A1 generic skins have no Arrest row** except v1 disputes and
  DUI-after-breathalyzer (AUDIT-C F5 persists) — an Indecent Exposure
  subject can only be warned, cited or released.

**Backup contradiction.** `BackupAutoCountForArch` suggests Code 3
patrol ×2 for *any* A2 and ×1 for *any* A7 regardless of the card
code — Open Carry (Code 2, possibly lawful) gets two Code 3 units,
while a felony warrant, a dead body and a fleeing robber get none.

## 4. Dispatch code corrections

Code 3 set is mostly right. The errors:

| Callout | Now | Should be | Why |
|---|---|---|---|
| Bank Needs Assistance | 2 | **3** | Always an armed bank robbery as shipped |
| Silent Store Alarm | 3 | **2** | A *silent* alarm = quiet approach; Code 3 blows it |
| Warrant For Arrest / Outstanding Arrest Warrant | 2 | 3 | "FELONY WARRANT – arrest on sight", 45% flee |
| Stolen Bus Incident / Stolen Bus | 2 | 3 | Same chase family as Stolen Cop Vehicle (3) |
| Stolen Dumptruck | 2 | 3 | Stolen Tanker, its sibling, is 3 |
| Aggressive Driver Reported | 2 | 3 | Drives off into a pursuit; Hit and Run sibling is 3 |
| Tractor Pursuit | 2 | 3 | A call named "Pursuit"; HSP is 3 |
| Domestic Dispute / Fight / Bar Fight | 2 | 3 | In-progress violence; a lone knife carrier is 3 |
| Citizens Arrest | 2 | 3 | Civilian physically holding a wanted suspect |

Net effect matters: Code 2 currently covers 81% of the roster, so the
field carries almost no information. These moves rebalance it.

## 5. Ranked improvement plan (the build order)

All fixes use **existing primitives only** — `CalloutPlanPed/Veh/Fx`,
`CalloutPlanSeat`, hands-up/health/weapon Fx, TM duty props, existing
action rows (`Check ID`, `Ticket Vehicle`, `Call Tow`, `Breathalyzer`),
the staged-build planner (budget ≤4 peds / ≤2 vehicles per scene) —
except §5-B, which is one new data system in an existing pattern.
**Standing rules apply:** verify every new model/native in dev_ng /
the SDK headers before it ships (the armoured ped and security-guard
models below are *candidates, unproven*); compose native-bound
Vector3 via MakeVec; TASK_ARREST_PED stays 0; if descriptor counts
change, the PHASE9 self-test wants (t1=60 / t15=9 / arch counts) must
be updated in the same build — differentiation is preferred over
deletion partly for this reason.

### Tier S — text / data / one-branch fixes (one gated build)

- **S1. Fix BankRoll (C-F1).** In `CalloutStageOffer` (L30481–86):
  roll <50 → A1 v3 (clerk assist: Question → Warn/Cite/Leave);
  ≥50 stays A7 v3. Give the bank clerk HandsUp like the store clerk;
  the guard loses his pistol (interim) pending the model check in A.
  Bank code → 3 (§4).
- **S2. Code pass.** Apply the whole §4 table — descriptor data only.
- **S3. Rename Possible Sprayer → "Unresponsive Driver"** (one
  string) and set its A3 objective to "Check the driver and log for
  EMS". The scene already *is* that call.
- **S4. Per-name Question dialogue.** `kCoActQuestion` switches on
  `descIdx`: one bespoke line per callout (welfare neighbour, band
  rehearsal, clerk "asked him three times", angler on the pier…).
  Zero new machinery; makes duplicate scenes at least *read*
  differently. This is the cheapest immersion in the whole plan.
- **S5. Per-name / per-variant objectives.** Same switch in
  `CalloutObjectiveRefresh`: A6 v9–15 "Stop the stolen vehicle",
  v16 "Apprehend the manhunt subject", v4 "Check the parking
  garage", v5 "Check the ATM", v6 "Investigate the hunter", v7
  "Take custody of the suspect"; A1 v0/v1 pools get named
  objectives ("Check on the resident", "Identify the noise source",
  "Speak with the clerk and the customer"…).
- **S6. Citizens Arrest + Welfare outcomes.** Subject gets
  `kCoFxHandsUp`; Citizens Arrest rows stage-gate (Speak With
  Holder first, then Arrest/Release). Welfare Check: drop the
  citation, bespoke Question + "Resident OK — clear" outcome.
- **S7. Drunk Person honesty.** Pass the existing `forceDrunk` into
  the A1 v4 breath roll (A4 already uses it) and rename its unlock
  to **Arrest (Public Intoxication)** — a pedestrian does not get a DUI.
- **S8. Differentiate the exact duplicates** (descriptor/builder
  touches, no deletions):
  Outstanding Arrest Warrant → subject seated in his car ·
  Suspicious Car → v3 car-only builder · Stolen Bus Incident → add
  the real driver as victim Second ped, Stolen Bus stays pure chase ·
  Vehicle Blocking Traffic → unoccupied car-only + Ticket/Tow ·
  Trespassing – Property → v1 owner + trespasser pair ·
  Toilet Paper Bandit → A6 v1 prankster skin, no A8 roll.
- **S9. Consequence pass.** Threat-sweep escape writes wanted=1 to
  the subject's persona/record (mirror Pursuit Lost); A3 Log & Clear
  fires the existing coroner/EMS service seam; Code 4 wording for a
  let-go warrant subject notes the warrant is still live; A3 second-
  stage objective/notify names the coroner ("Scene logged — coroner
  dispatched").
- **S10. Small tells.** Broken Down + hazards Fx · Hit and Run
  offender car gets engine-health 250 + tyre burst · Illegal Parking
  car offset half a lane / +25° · Stolen Commercial pool gains a
  heavy truck hash (shared with A4 Truck Crash — both change).
- **S11. Anti-repeat.** Replace the 1-deep last-index exclusion with
  a short ring (last 4–6 descriptors) + a cooldown on identical
  (arch, variant). Kills Bus→Bus and Suspicious Vehicle→Car runs.

### Tier A — small builder changes (one gated build, after S)

- **Dispute objects.** Parking + Taxi Driver disputes move to a
  combined branch: vehicle + facing pair (3 plan steps, in budget);
  Taxi pulls a taxi model, Delivery a van-class vehicle. Blocked
  Driveway gains Ticket Vehicle + Call Tow rows and a homeowner ped.
- **Domestic Dispute handling.** Question addresses both peds (the
  A3 v1 witness pattern), Issue Citation removed for this
  descriptor, Arrest kept. Same tableau, different police work.
- ** premises pairs.** Customer Refusing / Trespassing – Motel /
  Trespassing – Taxi Yard drop to v1 complainant pairs with bespoke
  lines (S4 carries them).
- **Noise – Band tableau.** 3–4 grouped peds + a vehicle.
- **Fight mechanics.** The pair's 40% branch fights *each other*
  (`CalloutCombatPed(second, subject)`, the Shots Fired pattern);
  Break It Up becomes reachable at stage 0. Bar Fight differentiates
  by casting: bigger group + a bouncer/complainant ped.
- **Knife Attack victim.** Second ped with low health Fx (A3
  pattern) — attacker + injured victim is unmistakably an attack.
- **Open Carry lawful path.** Replace the threat roll with Check ID
  first: mostly lawful release, small % wanted/no-permit → Arrest
  opens. Brandishing keeps the roll and gains a hands-up victim ped.
  Same pistol tableau, opposite police work — the real distinction.
- **Public Peace Disturbance verbs.** Restore Question + Warn where
  the menu actually lives (stage 1) instead of Arrest/Let Go only.
- **Sergeant / Supervisor.** Seat the stopped car's driver in
  Sergeant Requested; Supervisor Traffic Stop gains the officer's
  patrol car as vehicle 2 (Stolen Cop model constant) + Speak With
  Officer row.
- **A3/A4 dressing.** A3 v0/v1 and Truck Crash place TM props on
  arrival (cones cat 0, barricade cat 12, work barricades cat 15,
  work light cat 36 — the `CalloutPlaceDutyProps` pattern, registry
  cleanup already exists). Crash cluster tells: Car Accident gets
  tyre burst + spun heading (+120–160°); Truck Crash gets burst
  tyre + +90° jack-knife angle.
- **Traffic duty causes.** Traffic Control v0's driver gains the A4
  Speak/Breath/Tow rows; Lane Closure drops the crash car and gains
  1–2 worker peds.
- **Speed Trap anchor.** Overspeed locks / the resolving stop count
  only within ~50 m of the anchor (the dwell code's own radius
  pattern); objective names the posting.
- **Moving offences move.** Vehicle Driving Without Lights: lights-
  off Fx (the headlight system's probed SET_VEHICLE_LIGHTS pair) +
  the wander step so the car is driving; Reckless Dirt Bike: rider
  seated, engine on, wander step if it holds. (Night gating is §5-B.)
- **Poaching.** Hunter gains his civ vehicle; Cite – Poaching moves
  behind Question.
- **Pool Accident.** Residential-zone gating on the spot retries +
  a standing bystander with the Question Witness row — or fold into
  Dead Body as its T1.5 skin. Do not keep "Pool" on a road node.
- **T1.5 A6 trio.** Vandalizing: subject stands at a damaged civ car
  (engine-health Fx). Suspected Stalking: victim Second ped ahead,
  facing away. Suspicious Noise Behind Business: caller/owner Second
  ped with a witness line.
- **Armored Gunman silhouette.** Armoured ped model — **verify the
  model/hash in dev_ng/SDK before shipping**; if none is proven,
  keep the civ model and say so in the build report.

### Tier B — one system, biggest single gain (its own build)

- **B1. Named-spot tables (`spotType`).** Reuse the MVA-table
  machinery (generator + `callout_tables.h` + a `CalloutFindSpot`
  flag): ~10–20 road nodes *adjacent to* each of: stores, ATMs,
  motels, parking garages, pools/residential, construction sites,
  bars, parks/benches, banks, driveways, waterside/fishing, taxi
  yard. Scenes still spawn on road nodes — but the right road,
  outside the right building. This is the only fix that cures the
  location MISMATCHes instead of papering over them. Picker picks
  randomly among the nearest-k (which also fixes MVA determinism).
- **B2. Time-of-day windows.** Two fields per descriptor + one
  filter in `CalloutPickDesc`, using the clock probe the tree
  already owns (the DUI checkpoint night-window pattern): Noise /
  Band evenings-night, Driving Without Lights dusk/night only,
  Bar Fight evening/night, Sleeper night/early morning, Pool day.
- **B3. Dispatch detail line.** One extra prebuilt row in the
  offer/live box: street/landmark from the spot (free once B1
  lands) + a per-archetype caller line ("RP: clerk, silent alarm
  tripped"). Also fix the zone string: re-read at accept and use
  the scene's zone, not the player's offer zone.
- **B4. Agency weighting.** Weight multiplier in `CalloutPickDesc`
  by on-duty agency: SAHP upweights A4/A5/T2 vehicle skins, SAPR
  upweights Poaching/county, sheriff downweights city-only skins.
  (Backup auto-dispatch should key off the §4 codes while this is
  open: no Code 3 suggestion for a Code 2 A2 skin.)

## 6. What is already right — do not churn

Person With Knife · Shots Fired's arrival behaviour · Warrant serve
flow (post C-F3) · Manhunt latch (post C-F2) · Suspicious Parked Car ·
MVA 1 and 2 · Broken Down Vehicle · Illegal Parking's verbs · Hit
and Run · Tractor Pursuit · the stolen family's vehicle models
(ambulance / Stanier / bus / Tipper / Tanker / Stockade all correct) ·
High Speed Pursuit · Road Repair Assistance · Blocking Traffic ·
Fake Call · Silent Store Alarm's 50% dry roll. The Tier 2 chase
family is the most coherent part of the roster.
