# AUDIT C — SCENARIOS: CALLOUTS (read-only)

Date: 2026-10-20. Auditor: audit child C (of 11). No source edited, no build run.

## Pin

- Tree: `~/workspace/LSPDNX-on-SHVNX`
- `build/lspdnx.nro` SHA256 `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2` (re-hashed, matches)
- `src/main.cpp` 39,226 lines (matches); `src/callout_tables.h` 687 lines
- Design claims checked against: `CALLOUTS.md` (repo root, 440 lines — not under `docs/`),
  `docs/CALLOUT-ROSTER.md`, `docs/CALLOUTS-PREP.md`
- Descriptors: `kCalloutDescs` at `src/main.cpp:28693`; locked roster `kCalloutLockedDescs` at `:28820`;
  builders `CalloutBuildScene` `:29638`-ish; registry/release `CalloutEndScene` `:29396`;
  actions `CalloutBuildActions`/`CalloutDoAction` `:30444`/`:30594`; tick `CalloutsTick` `:31718`-ish.

Descriptor tier encoding in the table is internal: tier field 1 = T1, 2 = T1.5, 3 = T2
(Manager tags map 1→T1, 2→T1.5, 3→T2 at `:31093`-ish). Counts verified by direct table parse:
**83 shipped = T1 60 + T1.5 9 + T2 14**; per-arch **A1 22, A2 9, A3 4, A4 12, A5 6, A6 24, A7 4, A8 2**
— identical to the PHASE9 self-test's asserted `want[8] = {22,9,4,12,6,24,4,2}` (`:31880`-ish)
and to CALLOUTS.md (A1 22 / A2 8+1 T2 / A3 4 / A4 9+3 T2 / A5 6 / A6 14+10 T2 / A7 4 / A8 2).

## 1. The 83-descriptor trace

Verdicts: `OK` = archetype handler exists, variant handled (no switch-default fall-through that
spawns nothing unintentionally), spawn set within registry caps (≤4 peds / ≤2 vehs / ≤8 props /
1 tow), interaction rows exist at every reachable stage, every outcome path reaches
`CalloutEndScene`'s registry walk. `OK*` = passes with the noted reservation. `F#` = finding §6.

### A1 talk & resolve (22) — builder `:29694`-ish: v1 dispute pair, v2 subject+veh, v6 officer+veh+dwell, else single subject

| # | Descriptor | T | Var | Verdict |
|---|---|---|---|---|
| 0 | Welfare Check | 1 | 3 | OK* (F5: no Arrest row) |
| 1 | Noise Disturbance | 1 | 0 | OK* (F5) |
| 2 | Noise Disturbance - Band | 1 | 0 | OK* (F5) |
| 3 | Parking Dispute | 1 | 1 | OK |
| 4 | Drunk Person Causing Disturbance | 1 | 4 | OK (Breath→DUI Arrest gate f1≥8) |
| 5 | Public Urination | 1 | 0 | OK* (F5) |
| 6 | Customer Refusing To Leave | 1 | 0 | OK* (F5) |
| 7 | Trespassing | 1 | 0 | OK* (F5) |
| 8 | Trespassing - Motel | 1 | 2 | OK* (F5) |
| 9 | Trespassing - Property | 1 | 0 | OK* (F5) |
| 10 | Trespassing - Taxi Yard | 1 | 2 | OK* (F5; region city — see F8) |
| 11 | Neighbor Harassment | 1 | 1 | OK |
| 12 | Domestic Dispute | 1 | 1 | OK |
| 13 | Store Dispute | 1 | 1 | OK |
| 14 | Taxi Driver Dispute | 1 | 1 | OK |
| 15 | Delivery Driver Dispute | 1 | 1 | OK |
| 16 | Garbage Collection Dispute | 1 | 1 | OK |
| 17 | Blocked Driveway Dispute | 1 | 2 | OK* (F5) |
| 18 | Fish Harassment | 1 | 0 | OK* (F5; region county — see F8) |
| 19 | Park Bench Sleeper | 1.5 | 5 | OK (Wake/Leave by design) |
| 20 | Sergeant Requested | 1.5 | 6 | OK (Observe dwell 20 s, f[3]) |
| 21 | Indecent Exposure | 1.5 | 0 | OK* (F5) |

### A2 armed threat (9) — builder v7 armored / v0 knife / v1 pistol / v2 pair (2nd armed) / v3–v4 fight pair / v5 single

| # | Descriptor | T | Var | Verdict |
|---|---|---|---|---|
| 22 | Fight | 1 | 3 | OK (engage 60/40 at arrival; sweep resolves) |
| 23 | Bar Fight | 1 | 4 | OK |
| 24 | Person With Knife | 1 | 0 | OK (45/30/25 roll; Drop row 60%) |
| 25 | Knife Attack | 1 | 0 | OK |
| 26 | Open Carry | 1 | 1 | OK |
| 27 | Brandishing Weapon | 1 | 1 | OK |
| 28 | Shots Fired | 1 | 2 | OK (crossfire/flee/freeze roll) |
| 29 | Public Peace Disturbance | 1 | 5 | OK* (F7: stage-0 rows unreachable) |
| 82 | Heavily Armored Gunman | 2 | 7 | OK (carbine+armour 100, engage-on-sight, sweep) |

### A3 scene secure (4)

| # | Descriptor | T | Var | Verdict |
|---|---|---|---|---|
| 30 | Dead Body Found | 1 | 0 | OK (body health-0; Search→Log&Clear) |
| 31 | Construction Worker Dead | 1 | 1 | OK (body + witness, role peds) |
| 32 | Possible Sprayer | 1 | 2 | OK (slumped driver hp40; Check→Search→Log/Tow; tow auto-ends) |
| 33 | Pool Accident | 1.5 | 0 | OK (body builder, as documented) |

### A4 vehicle incident (12)

| # | Descriptor | T | Var | Verdict |
|---|---|---|---|---|
| 34 | Motor Vehicle Accident | 1 | 0 | OK (MVA1 table, intox f0 50%, flee f5 35%→stage 7 sweep) |
| 35 | Motor Vehicle Accident 2 | 1 | 1 | OK (MVA2 table, 2 veh/2 drivers = caps exactly) |
| 36 | Broken Down Vehicle | 1 | 2 | OK (hood, Assist 5 s→drive-off via f[2]) |
| 37 | Vehicle Stopped On Shoulder | 1 | 3 | OK (hazards both sides) |
| 38 | Vehicle Driving Without Lights | 1 | 4 | OK (Warn→drive-off / Cite-Equipment) |
| 39 | Illegal Parking | 1 | 5 | OK (car only; Ticket vs owner record, Tow auto-ends) |
| 40 | Car Accident | 1 | 6 | OK (generic builder else-branch) |
| 41 | Truck Crash | 1 | 7 | OK (truck pool + trucker role ped) |
| 42 | Reckless Dirt Bike | 1.5 | 8 | OK (sanchez + rider) |
| 79 | Hit and Run | 2 | 9 | OK (offender vehs[0] chase-latches; victim vehs[1]+ped) |
| 80 | Aggressive Driver Reported | 2 | 10 | OK (seated, engine on, chase at arrival) |
| 81 | Tractor Pursuit | 2 | 11 | OK (tractor 0x61d6ba8c; county — see F8) |

### A5 traffic duty (6)

| # | Descriptor | T | Var | Verdict |
|---|---|---|---|---|
| 43 | Traffic Control After Crash | 1 | 0 | OK (6 props on arrival, 45 s dwell) |
| 44 | Lane Closure | 1 | 1 | OK (7 props ≤ cap 8, 45 s dwell) |
| 45 | Road Repair Assistance | 1 | 2 | OK (2 worker role peds, 5 props, dwell) |
| 46 | Speed Trap | 1 | 3 | OK (spawns nothing **by design**; ends on StopActive or +3 overspeeds) |
| 47 | Blocking Traffic | 1 | 4 | OK (WarnOff→drive-off / Tow / Leave) |
| 48 | Vehicle Blocking Traffic | 1 | 4 | OK |

### A6 warrant / suspicious (24)

| # | Descriptor | T | Var | Verdict |
|---|---|---|---|---|
| 49 | Warrant For Arrest | 1 | 0 | **F3** (flee branch dead-ends) |
| 50 | Outstanding Arrest Warrant | 1 | 0 | **F3** |
| 51 | Suspicious Person | 1 | 1 | OK (A8Roll 15%→A8 at offer) |
| 52 | Suspicious Vehicle | 1 | 2 | OK (veh+ped; Run Plate→stolen f1→Arrest) |
| 53 | Suspicious Car | 1 | 2 | OK |
| 54 | Suspicious Parked Car | 1 | 3 | OK (car only; Run Plate→Tow/Leave) |
| 55 | Suspicious Activity Parking Garage | 1 | 4 | OK |
| 56 | Suspicious ATM Activity | 1 | 5 | OK |
| 57 | Poaching | 1 | 6 | OK (county ped + carbine; Cite-Poaching) — region: F8 |
| 58 | Citizens Arrest | 1 | 7 | OK (holder + wanted-guaranteed suspect) |
| 59 | Supervisor Traffic Stop | 1 | 8 | OK (Observe dwell 20 s) |
| 60 | Suspicious Noise Behind Business | 1.5 | 1 | OK |
| 61 | Vandalizing | 1.5 | 1 | OK |
| 62 | Suspected Stalking | 1.5 | 1 | OK |
| 69 | Stolen Emergency Vehicle | 2 | 9 | OK (ambulance model, stolen-flagged, chase latch) |
| 70 | Stolen Cop Vehicle | 2 | 10 | OK (police model, stolen-flagged) |
| 71 | Stolen Bus Incident | 2 | 11 | OK (bus model, stolen-flagged) |
| 72 | Stolen Bus | 2 | 11 | OK (duplicate skin of 71 by design) |
| 73 | Stolen Commercial Vehicle | 2 | 12 | OK (truck pool, stolen-flagged) |
| 74 | Stolen Dumptruck | 2 | 13 | OK (tipper, stolen-flagged) |
| 75 | Stolen Tanker | 2 | 14 | OK (tanker, stolen-flagged) |
| 76 | Money Truck Theft | 2 | 15 | OK (stockade, stolen-flagged) |
| 77 | Manhunt | 2 | 16 | **F2** (chase never latches) |
| 78 | High Speed Pursuit | 2 | 17 | OK (spawns rolling, stage 21 intercept ≤150 m) |

### A7 robbery (4) / A8 false alarm (2)

| # | Descriptor | T | Var | Verdict |
|---|---|---|---|---|
| 63 | Store Robbery In Progress | 1 | 0 | OK (robber+clerk hands-up; 60 fire / 40 flee; sweep) |
| 64 | Active ATM Robbery | 1 | 1 | OK (robber only) |
| 65 | Silent Store Alarm | 1 | 2 | OK (AlarmRoll: 50%→dry A8, else store-robbery builder) |
| 66 | Bank Needs Assistance | 1 | 3 | **F1** (50/50 A1/A7 roll cannot produce A1) |
| 67 | Fake Call | 1 | 0 (A8) | OK (nothing spawns by design; 8 s on-scene dwell→false alarm, or Report row) |
| 68 | Toilet Paper Bandit | 1.5 | 0 (A8) | OK (same A8 path, as documented) |

**Trace totals: 79 OK (13 of them OK\* with F5/F7/F8 reservations), 4 descriptors carrying a
Logic finding (49, 50 → F3; 77 → F2; 66 → F1). No descriptor falls through a builder default
into an unintentional empty spawn** — the only zero-spawn scenes are the documented ones
(A8 skins + A8-roll conversions, A5 Speed Trap). No builder exceeds registry caps; the maxima
are A4 v1/v9 (2 veh) and A7 v3 (3 peds).

### Cleanup-per-exit verification (the "one struct, total cleanup" claim)

`CalloutScene` (`:28968`) is the sole owner: peds[4]+roles, vehs[2], props[8] (TM handles,
owner-flagged), svcVeh/svcPed, blip, all scratch. Every creation path registers at creation
(`CalloutSpawnPed/Veh` → `CalloutRegPed/Veh`; duty props → `CalloutRegProp` after
`TmRegisterPlaced`; tow veh direct to svcVeh, tow ped de-registered from peds[] into svcPed
at `:29660`-ish). `CalloutEndScene` (`:29396`) is the single funnel for all nine exits —
Code 4 classes (0/1/2/7, counted, card), Dispatch End (3), abandon >650 m/10 s (4), 12-min
deadline (5), officer down (6), off-duty (8) — and walks: props by handle → tow (crewed:
ambient release; uncrewed: ped released, veh deleted) → peds (custody-claimed skipped —
Custody owns them; dead → `SET_PED_AS_NO_LONGER_NEEDED`; living → unblock + `CLEAR_PED_TASKS`
+ release) → vehs (skipped if a rear-seat occupant is custody-claimed; near <80 m deleted,
far released) → blip → `s = CalloutScene{}` + state idle + cooldown. The PHASE9 dry run
(`:31938`) asserts the register/walk/empty invariant and the 5th-ped capacity refusal.
**Verdict: claim holds**, with one conditional hole (F6, tow-attached target) and one
documented-by-design caveat: far vehicles / living peds are *released to the engine*, not
deleted — that is the stated release rule in CALLOUTS.md, not a leak.

Interaction path verified: `CalloutHolds` (arrived, on foot, ≤6 m of anchor, no menu/stop) →
D-pad Right opens page 16; DoorLock yields via `CalloutHolds()` in its list (`:5566`);
rows come from the single `CalloutBuildActions` builder shared by count/row/activate, so
the menu trio cannot drift. Scene arrests use the Custody recipe (`CalloutArrestPed`:
claim + handcuffs + hands-up + EV_ARRESTED; `TASK_ARREST_PED` not used).

## 2. Manager (page 22) — math verdict: PASS

- Row construction: unified list = 83 shipped then 59 locked (`CalloutMgrEntryAtF` walks
  shipped first, then locked, in table order). Locked parse: **9 × tier 3 "needs Backup" +
  50 × tier 4 "needs Choreography" = 59; 83 + 59 = 142** — matches `PHASE9 callout manager
  rows=142 locked=59` and the self-test's independent assertions (`CalloutMgrSelfTest`:
  lt3=9, lt4=50, total, tier partition, arch counts, walk monotonicity, window fill).
- 14 filter views (`kMgrFilterCount = 14`: All, T1, T1.5, T2, T3, T4, A1–A8) produce exactly:
  All 142 · T1 60 · T1.5 9 · T2 14 · T3 9 · T4 50 · A1 22 · A2 9 · A3 4 · A4 12 · A5 6 ·
  A6 24 · A7 4 · A8 2. Tier views partition (sum 142); archetype views hold shipped rows
  only (locked rows pass only All/T3/T4 — they carry no archetype, per prep §7).
  Mapping caveat, handled correctly in code: shipped tier-field 3 lands in filter slot 3
  ("Tier 2"), locked tier 3 lands in slot 4 ("Tier 3") — `CalloutMgrPass` vs
  `CalloutMgrPassLocked` keep the two encodings separate.
- Window: Filter row + 17 entries (`kMgrWindow = kMenuMaxDisplayRows-1 = 17`), absolute
  selection with scroll — matches CALLOUTS.md's "Filter row + 17 entries".
- Force-start (`CalloutMgrActivateEntry` → `CalloutForceStart` = `CalloutStageOffer` +
  `CalloutAccept`): busy refusals present and stay on the page — off-duty (feed line),
  state != idle i.e. live scene **or** pending offer (feed line), locked row (lock line).
  Downstream is the shipped accept path (spot picker, registry, EV 0 then 1, Backup seam);
  spot failure lands on "unable to route" + 60 s cooldown + idle, exactly as an accepted
  offer's does. Works regardless of the Available toggle and does not change it, as documented.
- Exit rule: `MenuTick` intercepts page 22 whole (`:2308`); both exits — A on a startable row
  (starts, then `CalloutMgrBackToDispatch`) and Back / LB+Up (`CalloutMgrMenuTick` → same) —
  land on Dispatch page 15 with the cursor on the Manager row; no exit leaves the menu.
  **Both-exit rule PASS.** (Force-start during an active *pursuit* is not refused — F4.)

## 3. Offer lifecycle — verdict: PASS with F4

- Cadence (`CalloutCadenceMs`, `:30915`): Low `CalloutRand(240000,360000)` (~4–6 min),
  Normal 120–240 k (~2–4), High 60–120 k (~1–2), rolled per offer; persisted in LXP10
  (`0x4C585041`, `callouts-a/b.bin`, SavedSettings<8>, pack/unpack roundtrip self-tested;
  availability never persisted). Decline/expiry → flat 60 s (`CalloutDeclineOffer`);
  Code 4 → 90 s (`CalloutEndScene` counted branch); uncounted endings → 60 s.
- Window: `offerExpiresAt = now + 30000` at stage (`:29357`); expiry rides the decline path
  (log "expired"/"declined", EV_CALLOUT outcome 8, silent — no card, no feed spam).
- Card (restored composition, `CalloutPostCard` mode 0, `:29248`): one post per offer;
  CHAR_CALL911, title DISPATCH, dept-line subtitle, line 1 `Call: ~b~{name}~s~`,
  line 2 `~y~{zone}~s~ - Code {2|3}`, line 3 directly under: `~g~A - Accept~s~   ~r~B - Refuse~s~`
  (`:29259`) — matches the restored spec (whitespace between the two prompts is 3 spaces in
  code vs 1 in the doc text; rendering-identical). No per-frame draw, no DISPLAY_HELP.
  Fallback (messagetext unregistered): same text as a plain ticker headed `DISPATCH`.
- A/B reads: frontend Accept/Cancel, passive. Stand-down contexts (menu, CompuTeLink shell,
  selector scene `g_scene.active`, TM placement, TM scene capture, stop, custody transport,
  booking, fleet test) match CALLOUTS.md. **offerBtnBlock latch verified correct**: set on
  any UI-up frame; cleared only when both buttons are seen released with no UI up — since
  MenuTick runs earlier in the frame, the B that closes a menu is still *down* on the frame
  CalloutsTick next sees, so the latch holds and that press can never refuse the offer.
- Gate holes: see **F4** — neither the cadence gate nor the read gate (nor the Manager)
  tests `PursuitActive()`.

## 4. Stage-20 consistency — verdict: PASS

- Latched chase skins (A6 v9–16, A4 v9–11 via `CalloutChaseFlee`; HSP v17 via stage-21
  intercept ≤150 m, gone >700 m → escaped) set `s.stage = 20` on `PursuitStartFromCallout`
  success; latch failure degrades to stage 22 (unlatched drive-wander) with its own
  dead/custody/>300 m endings — no orphan state.
- While stage ≥20, `CalloutSceneTick500` routes to `CalloutChaseTick500` **before** the
  12-min deadline and the abandon rule — the callout stays ACTIVE for the pursuit's whole
  life (officer-down is still checked first, → outcome 6). The pursuit's own endings
  (30 s visual-loss, custody claim, death, off-duty/down give-up) guarantee the mailbox
  is eventually written.
- Mailbox: `PursuitFinish` writes the global `g_puOutcome` (kPuEndArrested 1 / Lost 2 /
  Wrecked 3 / GivenUp 4) before clearing `g_pu`; `CalloutChaseTick500` stage-20 consumes it
  only when `!PursuitActive()`: 1 → callout outcome 1 (arrested), 3 → 0 (resolved),
  default (2, 4) → 2 (escaped). All three are counted classes → responded/Code 4 stats +
  card post through the normal `CalloutEndScene`. External scene endings while the pursuit
  is still live first call `PursuitEndFromCallout()` (give-up) at `:29408`, so the pair
  never outlives each other in either direction.
- Cleanup after a pursuit ending is total by the §1 walk: driver skipped if custody-claimed,
  otherwise task-cleared/released (dead: engine release); suspect vehicle deleted <80 m /
  released far; pursuit blip removed by `PursuitFinish`, scene blip by `CalloutEndScene`;
  chase scenes own no TM props or tow.
- Panel stacking: dispatch panel (w 0.238, h 0.081, x 0.016, bottom edge 0.790) and
  `PursuitDrawPanel` (`:38289`) shares the anchor/left edge; when the dispatch panel is
  drawable (`state == kCoActive && scene.used`) the pursuit panel's bottom is reduced by
  `0.081 + 0.006` (`:38317`) — pursuit directly above dispatch, as documented. Both panels
  suppress on menu-open, so the stacking predicate and the actual draw stay in agreement.
- Observation (not graded): the mailbox is a single global and stage-20 consumption does not
  check the ended pursuit's origin. Cross-talk would need a second pursuit to start *and*
  finish inside the ≤500 ms between the callout pursuit's finish and the next scene tick;
  the single-pursuit latch guard plus pursuit ending conditions (fastest is officer
  off-duty/down, which itself ends the scene via the outcome-6/off-duty paths) make this
  practically unreachable.

## 5. Accepted objective panel + Code 4 cards — verdict: PASS

- Objective panel (drawn per-frame from 500 ms-prebuilt text, only while Active and no menu):
  `DISPATCH` title bar, call name as row 2, objective as row 3; **w 0.238, h 0.081, rows at
  scale 0.27 (offsets +0.027 / +0.052), left edge 0.016, bottom edge 0.790** — byte-for-byte
  the "small + low form 2026-10-20" in CALLOUTS.md; both text rows route through
  `MenuFitScale` against the 0.222 inner budget.
- Objective text per archetype/variant/stage (`CalloutObjectiveRefresh`) covers all 8
  archetypes including the speed-trap counter form and the dwell countdown form.
- Code 4 cards (`CalloutPostCard` modes 1/2): same messagetext machinery, CHAR_CALL911,
  DISPATCH + dept line, body `Call: ~b~{name}~s~` / `Code 4 - scene clear` or
  `Code 4 - false alarm` — the documented compact form ("Reported in"/Code lines gone);
  ticker fallback headed `DISPATCH`. Posted only for counted outcomes, with the false-alarm
  wording selected by outcome 7.

## 6. Findings

### F1 — Logic — Bank Needs Assistance can never produce its A1 clerk-assist half
Descriptor is A7 variant 3 with `kCoFlagBankRoll` (`src/main.cpp:28771`). In
`CalloutStageOffer` (`:29346-29351`) the roll's <50 branch *sets* arch=A7/variant=3 and the
≥50 branch leaves the descriptor's own arch/variant untouched — which is also A7/3. Both
outcomes build the bank-robbery scene (robber + guard + clerk, `:30087`). The documented
"50/50 clerk assist A1 / bank robbery" (CALLOUTS.md, A7 list; flag comment at `:28670`
"A1 clerk assist / A7") is unreachable: there is no A1 assignment anywhere in the roll.
Scenario: every Bank Needs Assistance offer, forced or rolled, is a robbery.

### F2 — Logic — Manhunt (A6 v16) never flees: persona stage-write defeats the arrival chase gate
Build sets `s.f[0] = PersonaEnsureSlot(drv)` for v16 (`:30035`). The warrant-guarantee block
in the scene tick (`:31625-31640`) fires for variants 0/7/**16** at `s.stage == 0` and sets
`s.stage = 1` as soon as the persona is ready. Persona generation is deferred to the core
tick, so in the normal case it completes during the 250–500 m drive to the scene — before
arrival. The arrival chase gate requires `s.stage == 0 && CalloutIsChaseDesc()` (`:31608`;
v16 is inside the chase range at `:31467`). Result: the driver (parked, engine off) never
flees, `PursuitStartFromCallout` never fires, and the skin degenerates into the generic
A6 else-branch talk scene (Question/Check ID/Leave on a seated driver). Cleanup is still
total via the normal paths; the *chase* the descriptor exists for does not happen.

### F3 — Logic — A6 warrant skins: the 45% flee branch dead-ends the scene's interaction
`CalloutDoAction` Check ID for A6 v0 (`:30670`): 55% comply → stage 2, 45% → stage 3 +
`CalloutFleePed`. But `CalloutBuildActions` for v0 (`:30550-30555`) yields rows only at
stage ≤1 (Check ID) and stage 2 (Arrest/Let Go) — **stage 3 yields zero actions**, and the
scene tick's threat sweep runs only for A2/A7 and A4-stage-7 (`:31643-31648`), never for A6.
A fled warrant subject therefore has no escape outcome and no arrest verb through the
callout's own documented interaction path; the scene idles until the officer uses Dispatch
"End current callout" (uncounted), walks >650 m from the *anchor* for 10 s, or hits the
12-minute deadline. Cleanup is total on all three — this is a resolution dead-end, not a
leak. Affects descriptors 49 and 50.

### F4 — Logic — Offer gate, A/B read gate and Manager force-start all omit `PursuitActive()`
`CalloutOfferGate` (`:29286-29292`) tests stop/custody/booking/menu/shell/placement/fleet
but not an active pursuit; the offer read gate (`offerInputFree`, `:31778-31781`) has the
same omission; `CalloutMgrActivateEntry` checks only on-duty + callout state. The tree
knows this term — the Radar/ALPR suspend predicate includes `PursuitActive()` (`:27909`).
Scenario: officer available + idle, a stop flees and latches a pursuit (the stop is no
longer "active" once latched) → the cadence can post a dispatch offer mid-pursuit, and A
can accept it, building a second scene in parallel; likewise an offer already pending when
a pursuit latches remains answerable by A/B during the chase. The prep's availability rule
("not busy — no active callout, stop, custody transport, or menu-critical state") is
implemented for every busy state except pursuit.

### F5 — Logic (low) — Generic A1 skins have no Arrest verb, against the archetype's documented verb set
CALLOUTS.md's A1 summary is "Question → Warn/Cite/Arrest/Let Go". In `CalloutBuildActions`
(A1 branch) the Arrest row appears only for variant 1 (disputes) and as "Arrest (DUI)" when
a breath result f[1] ≥ 8 exists. The 11 generic skins (descriptors 0,1,2,5,6,7,8,9,10,17,18,21)
can only Warn, Cite or Let Go through the Callout page. Playable and cleanly terminable —
a scope mismatch with the doc, not a dead end.

### F6 — Leak (low, conditional) — Tow-attached target vehicle leaves every registry
In `CalloutTowTick` stage 2 (`:29725`), a successful `ATTACH_VEHICLE_TO_TOW_TRUCK` clears
`s.vehs[0] = 0` ("rides the hook now"). From that moment the target is in no registry: not
the scene's, not the tow's. If the scene then ends while the tow is crewed, the target rides
off attached to the ambient-released tow — by design. But if the tow is *uncrewed* at
`CalloutEndScene` (driver dead or out of the seat), the release deletes the tow vehicle
(svc branch, `:29445`-ish) and the detached target is simply left in the world, unregistered
and never released. Narrow (tow must have attached, driver must be out, scene must end
before the tow's stage-3 despawn), but it is the one exit path where a scene-spawned
vehicle escapes the "total registry cleanup" claim.

### F7 — Cosmetic — Public Peace Disturbance's stage-0 menu rows are dead code
`CalloutBuildActions` A2 stage-0 gives v5 Question/Warn/Arrest/Leave rows, but arrival
runs `CalloutA2Engage` first, whose v5 branch sets stage 1 ("menu-driven") before the
Callout page can ever open (the page requires `arrived`). The rows the player actually
gets are stage-1 Arrest/Let Go. No functional loss beyond the missing Warn option
(cf. F5's pattern).

### F8 — Logic (low) — Region gate is bypassed when the player's zone class is 0
`CalloutPickDesc` (`:29303`-ish) skips region-gated descriptors only when
`d.region != 0 && cls != 0 && d.region != cls` — with cls 0 (zone native missing/lookup
miss, or the table's cls-0 zones PROL / ISHEISTISLAND / CAYO) city-only and county-only
skins (Fish Harassment, Poaching, Tractor Pursuit; Noise-Band, Taxi Yard) all become
eligible anywhere. Force-start bypassing region is documented (harness); the *rolled*
offer bypass in cls-0 zones is not. In practice cls 0 is rare in normal map play.

## Section verdicts (summary)

1. Descriptor trace: **79/83 clean pass, 4 with Logic findings** (F1, F2, F3×2); spawn sets,
   registry caps and cleanup funnel verified per archetype; zero unintentional empty spawns.
2. Manager math: **PASS** (142 = 83 + 59; 14 views exact; both exits → Dispatch).
3. Offer lifecycle: **PASS with F4** (cadence/window/suppression/latch/card all as specified;
   pursuit missing from the busy gates).
4. Stage-20: **PASS** (mailbox mapping, precedence over deadline/abandon, cleanup, panel stacking).
5. Objective panel + Code 4 cards: **PASS** (geometry and composition match the post-restore spec).

Grades tally: Crash 0 · Leak 1 (F6, low/conditional) · Logic 6 (F1, F2, F3, F4, F5-low, F8-low) · Cosmetic 1 (F7).
