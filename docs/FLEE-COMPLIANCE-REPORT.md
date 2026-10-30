# FLEE / COMPLIANCE REPLACEMENT + SHOOT-AND-FLEE ADDITION — BUILD REPORT

**Candidate:** `4ce790ceb43395929f1230f077cdc7b5eb558c87c47727e431d1fae87eb6275e`
**Size:** 978,944 B (+4,096 over baseline — one page of page-alignment growth from the added code) · **ModuleId:** `ce5e578570e2de73833d686b59ba237f0faaf973`
**Baseline:** `124924b6…` (974,848 B, dispatch-card revert — the tip this build stacks on). Frozen `9a992f69`, the weekend sheet, FEATURES.md, the repo clone and all delivered artifacts untouched.
**Status:** source-built, all gates green (below). Hardware: **NOT TESTED** — the rows at the end are StarkillerVv's to run. This candidate does not join the accepted stack on delivery.

Everything below is ONE candidate containing three ordered packages: Part 1 (the scenario-roll replacement), Part 2 (the shoot-and-flee addition), and the 2026-10-30 design addition (firearm licence + gate reconciliation + CompuTeLink row + the firearm question), which landed in the same build per his sequencing rule — the persona fields went in with one pass over persona generation, not two.

---

## PART 1 — THE SCENARIO ROLL, REPLACED (docs/STP-FLEE-SOURCE-PASS.md §3)

`StopScenarioRoll()` (src/pullover.cpp §15) no longer rolls flat 90/7/3. Same hook points as shipped — every Stopped arrival, both entries (`StopArrived`, `StopHardStop`), after `StopCountStopped`, before the arrival is announced; nothing resolves during Follow/Mimic; fleet test still suppresses. The structure, in order:

1. **Fail-closed probe gate (unchanged contract).** Without the RNG or either flee task family, the arrival complies, journals `a = 0`, logs `scenario=comply (unprobed)`. No condition is judged either — the wanted branch's execution rides the same wander task.
2. **The shoot gate** (Part 2 — conditions, no dice). See the formula in Part 2.
3. **WANTED → FLEE BY CAR, DETERMINISTIC. No dice.** Precedes all dice, at every arrival.
4. **Residual dice** — ordinary non-wanted drivers only.

**Wanted inputs (named, as ordered — no new lookup built):** the persona record's `wanted` flag on the stop's own linked persona (`g_stop.personaSlot`, validated exactly as `StopCountStopped` validates: slot 0–15, record used, record ready, the record's ped IS the stop's driver). That flag is seeded at generation (`(h % 11) == 0`), overlaid from the durable record (`RecOverlayPersona`), and written since by pursuit-lost, ALPR and callout outcomes — the same single wanted state the ID readout and the interaction layer read. An unlinked or not-yet-generated persona reads clean: no condition fires on a driver the stop doesn't know.

**Residual dice — the constants (tunable in ONE place, src/pullover.cpp §15):**

| Constant | Value | Meaning |
|---|---|---|
| `kScenarioResidualCarPerMille` | 24 | 2.4% flee by car |
| `kScenarioResidualFootPerMille` | 6 | 0.6% flee on foot |
| `kScenarioResidualTotalPerMille` | 30 | 3.0% total (= the two above summed in code) |

Draw: `GET_RANDOM_INT_IN_RANGE(0, 1000)` (per-mille — an integer-percent draw cannot split 2.4/0.6). Bands: draw < 24 flee-car, 24–29 flee-foot, ≥ 30 comply.

**INVENTED labelling, as carried in the code (verbatim from the §15 header):** *"The 3% kept here is INVENTED, StarkillerVv's figure (2026-10-30), labelled as such wherever it is carried: 3% total, split 2.4% car / 0.6% foot by the game's vehicle-first shape… It supersedes the inherited flat 10% (7 car / 3 foot) the original LSPDNX carried — and the old comment's framing ('no source concretely supports a driver-factor modifier'), which the source pass superseded: the game source DOES support driver factors (the armament rule, personality weights, wanted state); conditions 1–2 are them."* The constants' own comment repeats the label: "The residual dice (INVENTED — no game trigger, no game number…)".

**Downstream, unchanged:** flee-car = `StopEnd(kStopFled)` → `TASK_VEHICLE_DRIVE_WANDER` (30.0, 786469) on pre-teardown handles → pursuit adoption via `PursuitStartFromStop`; flee-foot = `StopEnd(kStopFled)` → `TASK_LEAVE_VEHICLE` + `TASK_SMART_FLEE_PED` (100.0, −1). Tackle, custody, the aiming/surrender moment (walk-up, custody verbs) untouched. No backup-presence modifier (the note proposes none). Both flee executions were factored verbatim into `StopScenarioFleeCar` / `StopScenarioFleeFoot` so the wanted branch, the residual draw and Part 2's branches all run the one shipped path.

**§4.2 bystander — FLAGGED, NOT FIXED (per the brief):** the flee-foot comment's claim that the leave/flee pair "lands him out and running on either task resolution order" is the subject of StarkillerVv's separate pending ruling. The comment text is preserved **verbatim** with its code — it now lives inside `StopScenarioFleeFoot`, re-indented to its new nesting, wording untouched. This build takes no position on the claim.

**Journal:** one `EV_SCENARIO` per arrival, as shipped: `a = 0` comply / `1` fleeveh / `2` fleefoot. New log lines: wanted flee reads `scenario=fleeveh (wanted)`; residual outcomes keep the shipped plain strings (`scenario=fleeveh`, `scenario=fleefoot`, `scenario=comply`).

---

## PART 2 — THE SHOOT-AND-FLEE ADDITION

### Decision table (in order, as ruled)

| # | Entry | Content |
|---|---|---|
| (0) | The addition as ordered | A gated shoot outcome alongside the flee outcomes of the scenario roll. |
| (1) | Correction 1 | On-foot only; the AIM STANDOFF branch added. |
| (2) | Correction 2 | Car fire restored as the MAIN branch; split = a named constant with car share > 50%; GTA 0.3 behaviour is the model; LSPDFR 0.4.9's standard explicitly NOT followed. |
| (3) | Clarification 3 | The car fire happens WHILE FLEEING, during the pursuit — not at the stopped window. |
| (4) | Design addition (2026-10-30, later the same day) | The persona firearm trait gets its legal half (firearm licence); "armed" in the gate is reconciled to the exact formula below; CompuTeLink shows the licence; the Ask Questions set gains the firearm question. Built into THIS candidate (see the design-addition section). |

### The gate

**`carries ∧ (¬licensed ∨ wanted ∨ felony-warrant)`** — printed exactly as ruled. No dice, no percentage on the gate itself. A clean persona at a clean stop NEVER produces a shoot outcome; a licensed carrier is never in the gate on the carry leg (he enters via the wanted/warrant leg exactly as any wanted driver does).

**Gate inputs (all read at the roll point, off the stop's own validated persona record):** `carries` and `firearmLicensed` (PersonaRec fields, stamped at generation from the seed — design-addition section), and `wanted` (the same flag Part 1 reads). The felony-warrant leg reads that same resolved wanted state: the stop resolves ONE wanted state and no second warrant object exists in the tree — no lookup was built. The driver is armed to match at resolution: `GIVE_WEAPON_TO_PED(drv, WEAPON_PISTOL, 250, false, true)` (callouts' `CalloutGiveWeapon` arguments, verbatim pattern) — hash `0x1B06D571`, `kScenarioWeapon`.

### Branch selection (one draw, the only draw in the addition)

The split constant: **`kShootCarSharePct = 60`** (car share > 50% as ruled), with `kShootFootSharePct = 20`; the standoff takes the remainder (20). Draw: `GET_RANDOM_INT_IN_RANGE(0, 100)` via the pure seam `ScenarioShootBranch`: < 60 car, 60–79 foot, 80–99 standoff.

**Per context:** at a Stopped arrival the driver is always seated, so the arrival context is always the vehicle context and the one draw decides. The car band keeps him in the car (flee-car funnel). The two non-car bands take him OUT of the car first (`TASK_LEAVE_VEHICLE`), which creates the on-foot context those branches then occupy. There is no second draw and no silent dice anywhere: the gate has none, the residual draw belongs to Part 1, and this split draw is the addition's only one.

### MAIN — car fire while fleeing

Execution: journal `a = 3` + log `scenario=shoot car` + feed "Shots fired - driver fleeing!" at the stop → arm → the shipped flee-car funnel → on a taken latch, **`PursuitAdoptCarFire(drv)`** marks the adoption itself (`PursuitState.carFire` — the gated state crosses through the pursuit's existing adoption state; no parallel tracker; the mark is validated against the live pursuit's suspect and dies with the state reset at every ending). If the latch is refused (a busy pursuit), he still flees on the wander, never fires, the journal stands at 3 (the gate resolved at the stop), and the log names it: `scenario=shoot car (no pursuit latch - fire unowned)`.

Firing, inside the pursuit's own supervision: **`PursuitCarFireTick500`** (src/backup_pursuit.cpp), called on the 500 ms beat beside the PIT tick. It issues **`TASK_DRIVE_BY(u.ped, officer, 0, MakeVec(0,0,0), 50.0f, 100, true, 0)`** — the push-underneath form ("the ped can be left to continue driving whilst shooting", commands_task.sch:1807; the tree's proven script calls use the same shape: vehicle_ai_test.sc:613 underneath TRUE, combat_test.sc:2739 for the range/frequency figures, now named `kPuCarFireAbortRange` / `kPuCarFireFrequency`). The firing-pattern argument is **0 — the game's own default**: commands_task.cpp:4896 substitutes `FIRING_PATTERN_BURST_FIRE_DRIVEBY` for a zero pattern, so the fire discipline is the game's, not an invention. No drive-by native was invented: `TASK_DRIVE_BY` `0x0e6c3a4efa9d9d35`, `IS_DRIVEBY_TASK_UNDERNEATH_DRIVING_TASK` `0x99d3be8c39ba34ff`, `CLEAR_DRIVEBY_TASK_UNDERNEATH_DRIVING_TASK` `0xd639b91d6baf25c6` — all verified in dev_ng AND registered=true in the host index. The tick issues only while the underneath task reads absent (never stacked), only while the suspect is seated, not bailed, not surrendered; the target is the pursuing officer. **Firing ends when the pursuit ends, any outcome:** `PursuitFinish` and `PursuitBail` clear the underneath task explicitly before the state reset / the leave. Side effect, intended: the pursuit's existing shots-fired level climb (`IS_PED_SHOOTING` watch) trips on the car fire naturally.

### MINORITY — shoot, then flee (on foot)

Log `scenario=shoot foot`, journal `a = 3`, arm, `StopEnd(kStopFled)`, then a small supervised sequence machine (`StopShootFootArm` / `StopShootFootTick`, file-scope in pullover.cpp — the StopServiceTick shape: the beats need an owner after the stop has ended; ticked every frame from PulloverTick via `StopScenarioTick`). Stage 0: `TASK_LEAVE_VEHICLE`; when he stands out (or after a 3.5 s timeout), **`TASK_SHOOT_AT_ENTITY(drv, officer, 2500, 0)`** (FIRING_TYPE_DEFAULT; hash `0x913e191f1f726271`, registered) + feed "Shots fired!". Stage 1: at fire-window + 750 ms, the shipped smart-flee issuance breaks him into the flee-foot funnel. Degradations, all logged: still seated at the timeout or no live officer → straight to the flee (`scenario=shoot foot (no shots - fled)`); dead/gone → machine clears; a custody entry appearing mid-sequence (a tackle) clears it — custody owns him.

### MINORITY — aim standoff (on foot)

The stop stays LIVE. At resolution: journal `a = 3`, log `scenario=shoot standoff`, feed "Driver aiming a weapon!", arm, **`s.orderedOut = true`** (load-bearing: it suspends the re-seat guard, opens the ped context and the Stop The Ped page, and makes him an ordered-out driver for every shipped verb), `TASK_LEAVE_VEHICLE`, and his weapon-damage record is cleared (`CLEAR_PED_LAST_WEAPON_DAMAGE`) so the supervision's damage reading can only mean a shot taken DURING the standoff. Supervision: **`StopStandoffTick`**, named tick on the stop side, 500 ms cadence (`kStopSuperviseMs`), conditions in this order on every beat:

1. **Custody claim** (`CustodyHasEntry(driver)`) → stand down silently, clear nothing. Detain / Arrest / the tackle land on him exactly as on any ordered-out driver — no parallel custody path exists.
2. **Driver gone/dead** → state clears (the stop's own target-lost path ends the stop).
3. **FIRST SHOT — event-driven, no dice:** officer `IS_PED_SHOOTING`, OR partner/backup crew shooting (new `BackupCrewShooting` scan over Backup's own registry — partner + unit drivers/passengers), OR the driver `HAS_PED_BEEN_DAMAGED_BY_WEAPON(drv, 0, 0)` (a round that landed between polls) → **return fire**: `TASK_COMBAT_PED(drv, shooter, 0, 16)` (callouts' combat call verbatim; hash `0xc1a74225341aa9fb`, registered), log `standoff=return fire`, standoff ends — whether he then stands and fights or breaks is the combat task's own business, the game's division.
4. **Submit:** officer within **`kStandoffSubmitDist = 2.0f`** (the game's own aimed-at close range, pass §1.3) → custody's detain presentation `TASK_HANDS_UP(drv, -1, officer, -1, 0)`, log `standoff=submit`, standoff state clears — the stop stays live, orderedOut stays set, the hold's ped-form keeps him standing, and the officer claims him with the shipped Detain/Arrest verbs.
5. **Break and run:** the bounded hold window **`kStandoffHoldMs = 12000`** expires with nobody fired and the officer not closed → the shipped flee-foot funnel (`StopEnd(kStopFled)` + the pair), log `standoff=fled (hold expired)` — and NO second EV_SCENARIO (the arrival's one event already stands).
6. Otherwise **hold**: re-issue `TASK_AIM_GUN_AT_ENTITY(drv, officer, 1000, false)` (the felony stop's own aim call and its re-issue discipline; hash `0x636b3584208a6d73`, registered). If he never gets out (3.5 s, blocked door), the branch degrades to the flee-by-car through the one funnel (`standoff=fled car (no exit)`).

Custody compatibility is structural, not a parallel path: the standoff state lives on the stop (`Pullover.standoff/standoffAt/standoffSince`, zeroed by StopBegin/StopEnd like all stop state); the ped-form stand-still refresh stands down while a standoff is live (`StopStandoffActive()`) so it never overwrites the aim; a stop that ends for any shipped reason during a standoff clears his tasks via StopEnd's release block — the shipped abandon rule governs.

### Journal

`EV_SCENARIO a = 3` is the shoot outcome (0 comply / 1 fleeveh / 2 fleefoot stand), journalled **at the stop where the gate resolved**, with the branch in the stations.txt line (`scenario=shoot car` / `foot` / `standoff`) — the car branch executes later inside the pursuit, but the outcome was decided at the stop and the one-event-per-arrival invariant leaves it no second home; no pursuit-side marker was needed. **Reader check:** no in-tree consumer enumerates EV_SCENARIO's `a` values — the journal is read only through the generic EVENT_GET API, which returns type/a/b opaquely. Nothing to extend in a reader; the encoding's documentation home, the api.h comment, was extended honestly (`3 shoot outcome`).

### Auto-panic wiring — VERIFIED, sound, no fix needed

Traced end to end in the built tree:

- **The poll runs in every relevant context.** `BackupAutoPanicTick(ped, now)` is called from `BackupTick` on the 250 ms supervise beat (`kBkSuperviseMs = 250`, backup_pursuit.cpp:4224), gated only on player-ready + on-duty. It is NOT gated on stop or pursuit state — so it polls during the pursuit (car fire), after the stop has ended (foot shots, standoff return fire), and during a live stop (standoff) alike.
- **The suspect's weapon attributes.** He is armed with WEAPON_PISTOL `0x1B06D571`, which sits in the Deadly Weapons table (dw_tables.h:43) with `panicIgnore = false` — attribution by name outright. The shipped `(0,0)` any-weapon `HAS_PED_BEEN_DAMAGED_BY_WEAPON` fallback would catch it regardless.
- **Cooldown/ignore interactions (shipped contract, named — not gaps):** the 120 s panic cooldown (`kPanicCooldownMs = 120000`) means a second shoot-out inside it does not re-dispatch; the probe set is fail-closed by design. Both predate this build and are unchanged.

### Degradation (stated once, in code and here)

The outer probe gate fails → comply (Part 1). The gate fires but a shoot-specific native is unprobed (`GIVE_WEAPON_TO_PED`, or the drawn branch's `TASK_SHOOT_AT_ENTITY` / `TASK_AIM_GUN_AT_ENTITY`) → the outcome degrades to the deterministic flee-by-car, journalled as what happened (`a = 1`, log `scenario=fleeveh (shoot unprobed)`), never as a shoot outcome that did not occur. Car-fire natives unprobed pursuit-side → the adoption logs it (`pursuit: car fire adopted but drive-by unprobed - suspect will not fire`) and he simply never fires. All six stop-side and three pursuit-side hashes are registered in the host index, so these paths are belt-and-braces.

---

## DESIGN ADDITION — FIREARM LICENCE, DISPLAY, QUESTION (2026-10-30)

**Generation rule, exactly as implemented (one pass, `GeneratePersona`, duty.cpp):** carrying is a seed trait — `PersonaSeedCarries(seed)`: `seed != 0 && seed % 8 == 5` (`kPersonaCarryMod = 8`, `kPersonaCarryResidue = 5`; 1 persona in 8 carries). Licence validity is NOT an independent roll: `PersonaSeedFirearmLicensed(seed)` = carries ∧ `seed % 11 != 0` (`kPersonaWantedMod = 11` — generation's own wanted residue, duty.cpp's `(h % 11) == 0`). A normal carrier therefore ALWAYS has a valid licence, and an unlicensed carrier exists **only** inside the can-be-wanted population — illegal carry correlates with the personas who can be wanted/warranted by construction, with no second dice. The correlation CAN be expressed this way, so the stop-rule fallback was not needed.

**Fields + persistence (named):** `PersonaRec.carries` and `PersonaRec.firearmLicensed` (core_types.h), stamped in GeneratePersona's one pass from the two pure functions (records_computelink.cpp, beside RecDob; declared in core.h). **Persistence: seed derivation — NO stored field, NO saved-format change, no format version bumped.** The durable record is seed-keyed (LXP7/LXP8), so the traits re-derive identically at every sighting, exactly like the name and DOB; `RecOverlayPersona` does not carry them and needs no change.

**Chargeable state:** the penal-code layer already has the natural home — the Lucianboi pack's felony charge **"(F)Possession of Deadly Weapon"** (compulite_tables.h, kClCharges), fileable against the persona through the existing manual File Charge flow (`RecFileCharge`, the CompuTeLink charge page) — the same layer pattern the pursuit's evading charge uses (found by name, filed by index). The illegal-carry state is recorded (fields + seed derivation) so it is chargeable wherever the officer lawfully knows it. **Gap named, nothing invented:** no automatic filing trigger was added, and no in-play discovery path surfaces the illegal state in ordinary play — the CompuTeLink page reads "no valid licence" for carrier and non-carrier alike (his display rule below), and no search/frisk models a firearm find; in practice the charge lands when the officer otherwise learns of the weapon (a shoot outcome ending in custody/booking, where the firearm is in hand). No parallel charges path was built.

**CompuTeLink display:** the persona page (kClPedCard) gains a row directly under the driver "License" row: label **"Firearm licence"**, value **"Valid"** for a licensed carrier, **"None"** for everyone else — the driver licence's own state wording (LicenseStateName's Valid/None), the illegal state reading as no valid licence, non-carriers reading "None", never blank. Derived from the record's seed on the page; nothing stored.

**The question:** the §26 Ask Questions set (page 23) gains its 8th question, **"Is there a firearm in the vehicle?"** (`kTsQuestionCount` 7 → 8), answered by `StopQuestionAnswer` case 7 under the set's shipped honesty idiom — answers read the stop's truths only, with persona-state overlays; no second honesty system, no per-ask roll. Exact overlay behaviour, in the illegal-items question's own precedence: (1) unlicensed carrier → **over-denial** in the contraband form ("No. Why would there be? I don't have anything like that.") — it stands for the whole stop, since no firearm find state exists to make it moot; (2) wanted driver (licensed or not, carrying or not) → the **wanted dodge** ("No! Nothing. Search it if you want." — the set's own wanted line); (3) licensed carrier, not wanted → **truthful** ("Yes - there's a pistol in the glovebox. It's licensed, officer."); (4) everyone else → truthful "No, officer. No firearms."

---

## NAMED CONFLICTS

- **Brief's original gate wording vs the design addition:** the build brief's Part 2 gate ("armed + wanted/warrant") conflicts with the later design addition's reconciled formula wherever they differ. **The addition (his later ruling) governs** — decision-table entry (4). Where they overlap (the wanted leg) they agree.
- **0.4.9's standard vs correction 2:** the pass's decomp references describe LSPDFR behaviour; correction 2 rules 0.3's behaviour the model and 0.4.9's standard explicitly not followed for the split. Ruling governs; the split is his 60/20/20, not a decomp figure.
- **§4.2 flee-foot comment:** flagged in Part 1 — preserved verbatim, not fixed, not reworded, per the brief's bystander rule.
- No other pass/ruling conflicts found: the pass's conditional idiom (conditions first, dice last; wanted deterministic) and the rulings agree throughout.

## SELF-TEST

No shipped self-test expectation encoded the old roll (there were none — the old constants were referenced only inside pullover.cpp), so nothing was removed or rewritten. **Added: +4 Check2** in selftest.cpp, named:

1. `ScenarioClassify` matrix over (wanted, carries, licensed) — gate on the carry leg alone, gate on the wanted leg (licensed or not), licensed-clean → residual, wanted-unarmed → fleeveh, clean → residual.
2. `ScenarioResidualOutcome` band edges (0/23 car, 24/29 foot, 30/999 comply).
3. `ScenarioShootBranch` band edges + the assertion `kShootCarSharePct > 50`.
4. Firearm seed traits (`PersonaSeedCarries` / `PersonaSeedFirearmLicensed` residues, incl. seed 77 = both residues → the unlicensed carrier; seed 0 never carries).

The draws themselves are not testable and carry no checks, as the brief allows. FEATURES.md's "~90% comply" text belongs to the pinned baseline doc and was NOT touched (it lags the new 97%-of-ordinary-stops structure; noted here, re-pinned only on StarkillerVv's word).

## GATES + CENSUS

- Incremental and clean `build.sh` **byte-identical** (cmp clean). Fingerprint **5/5**, signature audit **PASS**, post-checks **PASS** on both builds.
- Census: **179** (Check 9 / Check1 10 / Check2 160) vs the **175** baseline (9/10/156) — delta = exactly the +4 Check2 above, each justified.
- **TASK_ARREST_PED census: 0.**
- Manifest: 48 files before and after; **11 changed**, each justified: `pullover.cpp` + `pullover.h` (Part 1 + Part 2 stop side, standoff/foot machines, seams), `backup_pursuit.cpp` + `backup_pursuit.h` (car fire, adoption mark, crew-shooting scan), `ped_menus.cpp` (scenario tick hook, standoff stand-still guard, §26 question), `api.h` (EV_SCENARIO encoding comment only), `selftest.cpp` (+4 Check2), and the design addition's four: `core_types.h` (the two PersonaRec fields), `duty.cpp` (the one generation pass), `records_computelink.cpp` (the seed derivations + the CompuTeLink row), `core.h` (the derivations' declarations).
- Tests NRO restored: `build/tests/lspdnx-drawsoff-cr03.nro` = `82d2bda5…` ✓.

---

## HARDWARE ROWS (simple words)

1. **Wanted stop → flee-car every time.** Stop a driver the computer shows as WANTED: he flees by car every single time — no randomness. A pursuit should latch.
2. **Ordinary stops → flee is rare (3%).** Normal stops almost always just stop now (was 10% fleeing before). STATISTICAL / NOT FORCED — you cannot make this happen on demand; judge it over many stops, or not at all.
3. **Unlicensed carrier → he may shoot.** A driver carrying without a licence (computer: firearm licence "None" — but so are non-carriers, so you cannot pick him out in advance) can produce a shoot outcome even when he is NOT wanted: mostly he flees by car AND SHOOTS during the pursuit; sometimes he gets out, shoots, then runs; sometimes he gets out and just aims at you. OPPORTUNISTIC — this persona mix is rare by design (~1 in 90 stops); rows 3–5 score NOT FORCED if they never come up.
4. **Shoot outcome, car branch (the majority):** after he flees, he fires from the moving car during the pursuit. Firing stops when the pursuit ends (arrest, lost, bail, wreck).
5. **Standoff — you hold fire:** he aims and holds (~12 seconds). Walk up close (within ~2 m) and he puts his hands up — then Detain/Arrest him as normal. Stay back and he runs when the hold runs out.
6. **Standoff — somebody fires:** if YOU fire first, or your partner/backup fires first, he returns fire (fights or breaks, the game's combat behaviour). If you cuff him mid-standoff (Detain/Arrest/tackle), the standoff just ends into custody.
7. **Licensed carrier → nothing special.** A licensed carrier on a clean stop never shoots and answers the new question truthfully. A licensed carrier who IS wanted can still shoot (wanted leg) and flees by car deterministically if he doesn't.
8. **New question:** on the Questions page, "Is there a firearm in the vehicle?" — licensed carrier admits it; unlicensed carrier denies it flat; wanted driver dodges; everyone else says no.
9. **Computer check:** a persona page now shows "Firearm licence: Valid / None" under the driver licence. Most read None; a Valid one is a licensed carrier.
10. **Auto-panic sanity:** if he shoots you and your health/armour drops, the panic should call backup as before (120 s cooldown still applies between panics).
