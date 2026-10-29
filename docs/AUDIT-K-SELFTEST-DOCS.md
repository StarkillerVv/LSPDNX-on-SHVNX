# AUDIT K — Self-Test Integrity + FEATURES.md + Flaw Register Re-Grade + Doc Drift

Read-only audit (Area K of 11), 2026-10-20. Nothing under `src/` was
edited, nothing was built, nothing was fixed. The register re-grade
lives in this doc only — `docs/AUDIT-FLAW-REGISTER.md` was not touched.

## Pin (verified on disk this audit)

- Tree: `~/workspace/lspdnx-rewrite`
- `build/lspdnx.nro` — **798,720 B**, SHA256
  `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2` ✓
  matches the brief's pin byte-for-byte.
- ModuleId read from the NRO header @0x40 (20 B):
  `ce33de9e4cb97d660ab0096e8e39032042d6abe7` ✓ (this is the value
  FEATURES.md's header claims — see §2).
- `src/main.cpp` — **39,226 lines** ✓.
- CR-03 draws-off test NRO: **still exists** —
  `build/tests/lspdnx-drawsoff-cr03.nro`, **761,856 B**, SHA256
  `82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3` ✓.
  Production switch `kToolsDrawsOffForCr03Test = false`
  (main.cpp:180); the draws-off branch it gates is at main.cpp:28615.

---

## 1. Self-test integrity

Method (the Phase 1 audit's): enumerate every `TestReport` field,
every printed PHASE line in `WriteSelfTestFile`, trace each printed
number/verdict to the assert behind it in `SelfTest::Step` stage 3
(main.cpp:11950–12681) and the sub-selftests it calls.

### 1.1 Field sweep — read-but-never-assigned = ∅ CONFIRMED

`struct TestReport` (main.cpp:11748–11832) has **104 fields**
(`coArch[8]` counted once, as one array field).

- Assignment paths: the stage-3 capture block (main.cpp:~12585–12677)
  assigns the great majority from stage-local values. Five groups are
  assigned by **side channel** inside the sub-selftests themselves,
  before the capture block and the writer run (all in the same stage-3
  case, so ordering is sound):
  - `coT1, coT15, coT2, coArch[8]` — `CalloutsTableSelfTest`,
    main.cpp:31904–31907
  - `coMgrRows, coMgrLocked` — `CalloutMgrSelfTest`, main.cpp:32056–32057
  - `bkPanicWeapons, bkPanicIgnored` — `BackupPanicSelfTest`,
    main.cpp:36525–36526
  - `bkEmsHospitals` — `EmsTablesSelfTest`, main.cpp:36637
  - `puT2` — `PursuitT2SelfTest`, main.cpp:38419
- Read path: `WriteSelfTestFile` (main.cpp:12707–13010) reads via
  `const TestReport& t`. Every field the writer reads has an
  assignment. **Read-but-never-assigned = ∅ — the Phase 1 claim
  re-verified on the current tree.**
- Assigned-but-never-read = **exactly one**: `coT2` (declared
  main.cpp:11799, assigned main.cpp:31906, no reader anywhere).
  This is register C-02, still open — see §3. (The Tier 2 count does
  reach the file, via PHASE11's `puT2` from the other test.)

### 1.2 Printed-line inventory

`WriteSelfTestFile` composes, in order: header `passed=/failed=`,
PHASE0 ×9 (api version / setagency / agency get / agency event /
persona ensure / license / setcites / getcites / welcome),
PHASE1 ×5 (tables / snapshot / menu / boot duty / mp maps),
PHASE2 dls ×4 + garage ×1, PHASE4 ×3, PHASE5 ×4 physical lines
(traffic catalog / scene / dui templates / one dui line carrying
anchor+incidence+cleanup+homes), PHASE6 ×4, PHASE7 ×3, PHASE8 ×5,
PHASE9 ×4, PHASE10 ×8, PHASE11 ×5, PHASE2 dlsmem ×2,
PHASE3 ×2 (cpstore / persona), PHASE2 + PHASE1 PASS/FAIL tails.
Three lines are **state lines with no verdict claimed** (boot duty,
mp maps, cpstore) and one is **verdict-by-tail only** (garage
stations — its `Check2(garageStations == 9)` counts into `p2Failed`,
so the PHASE2 tail carries it). None of these four is theatre:
none asserts a number it doesn't check, except as noted in 1.3(c).

### 1.3 Assert table (printed claim → assert → verdict)

| Printed line | Assert behind it (source) | Verdict |
|---|---|---|
| PHASE0 api/setagency/get/event/ensure/license/cites | Stage 0–2 counted `Check()`s (main.cpp:11876–11949); event scan walks the ring window (post-§21.8 form) | Genuine |
| PHASE0 welcome `panel= rows=7 life=30000 census=` | `WelcomeSelfTest` (38935ff): `kWelcomeRowCount == 7`, `kWelcomeLifeMs == 30000`, census ≤ 64, tail cap 2000, verbatim duty/skip lines, one timer fill | Genuine (print literals duplicate asserted constants) |
| PHASE1 tables `agencies=16 loadouts= stations=11 inventories=5` | Loop over 16 agencies, `totalLoadouts == 30`, `sizeof(kStations) == 11`, `kInventoryCount == 5` (11970ff) | Genuine |
| PHASE1 snapshot roundtrip | Model/comp/weapon/health serialize→parse equality (12040ff) | Genuine |
| PHASE1 menu `rows=4` | `menuOk` conjunction (12008–12033): `kMenuRows == 4`, families of pages 0/1/3/10/11/12/13/14/22/23/24, `!MenuPageInMenu(9/22/7/1)`, `LockerMenuRowCount()==10`, `DispatchMenuRowCount()==6`, `CalloutMgrMenuRowCount()==kMenuMaxDisplayRows`, `ToolsMenuRowCount()==10`, `TrafficStopMenuRowCount()==9`, `TrafficStopInfoRowCount()==7`, `PulloverMenuRowCount()==10`, `CustodyMenuRowCount()==9`, `PedMenuRowCount()==7`, `PedInfoRowCount()==7` | Genuine — every task-listed row count (25-page family shape, Ped 7, PedInfo 7, Custody base 9) is pinned. Two limits: (a) `CustodyMenuRowCount()==9` pins only the boot state — the conditional +1 Cancel row's *row count* is never asserted in its visible state (its gate logic is, in `CustodyTransportSelfTest`); (b) `kMenuPageCount == 25` itself is **not** asserted anywhere (see 1.3c) |
| PHASE2 dls police/parser/cycle/sheriff | Embedded 20 lights, stage items, headlight-independence (stage-3 itemCount == 0), XML parser shapes, cycle derivation, sheriff resolve (12070–12150) | Genuine |
| PHASE2 garage `stations=` | `Check2(garageStations == 9)` counted, line unverdicted (see 1.2) | Genuine |
| PHASE4 duty `points=11` | `pointsOk` checks **only** `kDutyPoints[4]` coords (452.57/−992.75/30.69); spawn pin + roster pin are real | **Weak — the printed "11" has no count assert** (see 1.3c) |
| PHASE4 vehicles `total= snowlast` | Total == 21 over `kAgencyVehicles`, per-entry model/name, NYSP snow pair hashes at [3] (12160ff) | Genuine |
| PHASE4 locker `rows= presets= uniforms= parked=` | `LockerMenuRowCount()==10` + all row descs + LXP13 range; presets == 36 (+ LSPD 6); uniforms == 9 with all 9 model hashes / reach / slots pinned; parked == 144 + per-agency pick range (12244–12332) | Genuine — 36 / 9 / 144 all equality-pinned |
| (selector roster, inside PHASE4 verdict) | `kSceneRoster.count == 17`, `items[0].model == 0x79FBB0C5` (police first), all named, no duplicates (12210ff) | Genuine — 17 police-first pinned |
| PHASE5 traffic `catalog=48 valid=` | `kTmCatalogCount == 48` + family counts 4/9/9/15/5/6 + per-row name/model/radius set (12349ff); `kTmMaxPlaced == 250 && kTmSceneSlots == 4` | Genuine — 48 and cap 250 equality-pinned |
| PHASE5 dui templates/anchor/incidence/cleanup/homes | `ChkSelfTest`: templates == 3, props == 62, dropped == 19, Great Ocean 25-cone shape, Route 68 3 barriers + 34 cones, `ChkImpairPct` day 15 / night 25 (21853ff) | Genuine |
| PHASE6 charges/citations/items | `kClChargeCount == 255`, groups 22, `kClCitationCount == 118`, groups 9, pat 63, veh 98 + full table invariants; G-09 fix present (no `revokeChance ≤ 100` bound; `suspChance` bound kept) (12393ff) | Genuine |
| PHASE6 records `persons=40 cases=48` | `RecordsSelfTest` roundtrips 3 synthetic records through caps-sized buffers | **Weak — the printed 40/48 have no count assert** (see 1.3c) |
| PHASE6 map19 `=15` | Loop over 15 offences → real citation with fine > 0 (12459ff) | Genuine |
| PHASE7 tools ×3 | Settings roundtrip + legacy-radius migration, ALPR determinism, radar zone/quadrant/speed classifiers (12469ff, 27471ff) | Genuine |
| PHASE8 custody dropoffs `count=5 mrpd=479.84,-1021.21,27.59` | `CustodyDropsSelfTest`: count == 5, MRPD exact, county flags, nearest-math anchors (27202ff) | Genuine |
| PHASE8 custody arrests / models / presentation | Records pack roundtrip at edge values; city/county model choice incl. out-of-range default; prop hashes, busy-state shape, cuff-decision shape (27244–27340) | Genuine |
| PHASE8 custody transport reliability `blip=entity wd=18s reroutes=2 fallback=25m cancel=row` | `CustodyTransportSelfTest` (27244ff): window in **band 15000–20000**, reroutes == 2 exact, fallback **inequality** (`kPtxFallbackRadius > kPtxArriveDist`; constants are 18000 / 25.0 / 9.0 at 25835ff), reset zero-shape, cancel-gate stage shape | Mostly genuine — two of four printed numbers are band/inequality-backed, not equality-pinned (see 1.3c) |
| PHASE9 callouts `t1= t15= arch=` | `CalloutsTableSelfTest`: t1 == 60, t15 == 9, t2 == 14, arch == {22,9,4,12,6,24,4,2}, zones == 94, MVA floors (31868ff) | Genuine — total 83 = 60+9+14 equality-pinned |
| PHASE9 manager `rows= locked=` | `CalloutMgrSelfTest`: locked tiers 9 + 50, tier partition {60,9,14,9,50}, total == 142, filter walks, window == `kMenuMaxDisplayRows` (31987ff) | Genuine — 142 / 59 equality-pinned |
| PHASE10 backup ×3, panic, autopanic, ems ×3 | Matrix/registry/pick dry runs; weapons == 40 with ignored == 3 asserted in-test (36516); hospitals: 4-entry table shape + nearest anchors (36637ff — the printed `4` is a literal assignment matching the `[4]` declaration at 34847, loop-bound — benign) | Genuine |
| PHASE11 pursuit ×5 | Latch shape; phase boundaries 30 s/90 s + speed monotonic + PIT ladder **inequalities only** (`PursuitPitChancePct(2) > 0`, `(3) > (2)` — the exact 25/40 at 36888ff are not equality-pinned); T2 == 14 + stolen-family == 8; level ladder + composition + first-auto 90000 / gap 60000 equality-pinned; deploy pool mask-8 shape (38344ff) | Genuine, one weak pin (PIT exact values) |
| PHASE2 dlsmem ×2 | Live backend state (scan/anchor/applied id/stage/applies/restores/vfail + RESTOREFAIL verdict) | Genuine (state reporting, not constants) |
| PHASE3 persona `pull=` | Pullable roundtrip through the API (diagnostic, deliberately uncounted — the counted verdict rides this line) + live pool counters | Genuine |

#### (c) The weak-pin set (all values CORRECT today; the pins are the gap)

1. `PHASE4 duty points=11` — no count assert; the count rests on the
   `kDutyPoints[11]` declaration (dutyflow_tables.h:19). A generator
   emitting 10 entries would zero-fill the 11th and still pass.
2. `PHASE6 … persons=40 cases=48` — no assert anywhere on
   `kRecPersonCap` (main.cpp:22029) or `kRecCaseCap` (22030).
3. `kMenuPageCount == 25` and `kCustodyCap == 4` — task-listed caps
   with no self-test pin (custody loops use the cap, never assert it).
4. Band/inequality pins behind exact printed numbers: transport
   watchdog window (band 15–20 s vs printed 18 s), transport fallback
   (`>` arrive distance vs printed 25 m), PIT chances (inequalities
   vs the exact 25/40 in FEATURES/PURSUIT).

### 1.4 Coverage gaps (register G-03 re-assessed in §3)

Still no counted PHASE line for: the DoorLock catalog (count 746 /
sortedness — the binary search at main.cpp:4849 depends on it), the
headlight handler's probe triplet (`g_p2n.lightsState/setLights/
setFullbeam`, gate at 8642ff), the §20 tow/insurance service machine,
and — new since G-14 — that machine's watchdog constants
(`kSvcStuckMs/kSvcProgressM/kSvcMaxReloc`, 16953–16955). No store
tag (LXP4–LXP13) is asserted anywhere. This audit verified the door
invariant directly: **746 entries, strictly ascending, unique** —
the invariant holds; the guard still doesn't exist.

---

## 2. FEATURES.md verification

Read line by line against current source. Header pin first:
**798,720 B / SHA256 `78bc6999…` / ModuleId `ce33de9e…` — all three
verified on disk (§Pin). The tow build's re-pin is accurate.**

### 2.1 Claim table (grouped; every bullet in the file is covered)

| # | Claim (FEATURES.md) | Verdict | Evidence |
|---|---|---|---|
| 1 | Header pin 798,720 B / 78bc6999… / ce33de9e… | **holds** | §Pin (hashed + header read this audit) |
| 2 | Off-duty boot + interrupted-shift civilian recovery; snapshot 12 comps / 8 props | holds | `kSnapComps=12` (429), `kSnapProps=8` (430); snapshot roundtrip asserted |
| 3 | 16 agencies, 30 loadouts | holds | Self-test equality pins (11970ff) |
| 4 | Phone fully disabled on duty | holds | `DutyPhoneTick` in Run order |
| 5 | Duty only at a station duty point, on foot within 2 m, D-pad Right, no range toggle/quick key | holds | `kDutyPointRange = 2.0f` (1292) |
| 6 | Locker: 9 uniforms (the named SanScript set), Last Duty Outfit (LXP13), six sliders + Top, Inventory = all 30 + Random, R3 face camera, MRPD point z 30.69 | holds | Uniform table equality-pinned (12279ff); `LockerFaceCamera` (10770); points pin (12185ff) |
| 7 | Selector: 9 of 11 garage stations, MRPD garage bay, full 17-car roster police-first, 12 named colours + Default (factory pair, writes nothing), latched Extra-row count, Select & Continue in the bay, washed/fixed, engine/brakes/transmission Level 4 | holds | Roster pin (12210ff); `kSceneColors` = 12 entries + Default stop (11147ff); garage == 9 asserted; Level-4 spawn spec (10060, 11118, 11318) |
| 8 | 11 station blips sprite 60 short-range, self-healing; MRPD wanted-free 65 m | holds | `kMrpdZoneRadius = 65.0f` (4589); blip keeper § in stations code |
| 9 | DoorLock: 746-model catalog, unlocked by default, toggles remembered, paired doors, 1.5 m, same floor, yields to other D-pad Right contexts | holds | `kDoorModelCount = 746` (door_models.h:12); `kDoorInteractRange = 1.5f` (4806); yield lattice at toggle site (5562ff) |
| 10 | DoorLock parenthetical: "(Known latent item, audit G-01: the toggle press read is group-2-only — source-verified…)" | **WRONG (stale)** | See §2.2 NH-1 |
| 11 | DLS: memory scan heap-first, snapshot/restore, fail-dark; per-model XML + SD override + 6 universal extra slots; D-pad Left tap cycle / hold mute | holds | Extra slots 1–6 in `DlsSelName` (8760ff); engine sections passim |
| 12 | Headlights independent of every config (never writes a white lamp); own control D-pad Right in car, tap on/off, hold high/low; latch fix = direct group-0 read + `hl` log line | holds | Headlight sample is a dedicated group-0 read (8712ff); white-lamp rule in DLS section header (5835ff area) |
| 13 | Headlight parenthetical: "the seated booking-confirm press also flips the headlights once — audit G-02" | holds | G-02 confirmed open, §3 |
| 14 | Honest scope: stage write global per setting id; Fleet Test 16 models | holds | `kFleetTestCount = 16` (9290) |
| 15 | Stop core: ±45° cone, 15 m, horn/siren-blip, DLS stage 3 only, stop never touches officer's lights, siren-off ends it after arming delay | holds | `kStopRange = 15.0f`, cone + cancel-arm constants (13090ff area) |
| 16 | Custom Pullover: Follow / Mimic / Mark Position / horn-hold reposition; persisted knobs | holds | §12 constants + CpStore (610ff) |
| 17 | Mimic retune: formation capture, 2.5 m/s crawl cap, no beside-seek, stays put on foot | holds | `kMimicCreepSpeed = 2.5f`, formation fields + §13 comment (13390ff area) |
| 18 | Mimic Side: "The old Mimic Side row still cycles and persists, but the mirror no longer reads it" | **holds** | `CpMimicLeft()` readers are only the row label/value/adjust (18420ff), the store, and the PHASE3 print (12964) — no drive-path reader exists |
| 19 | Scenario roll ~90/7/3; stop counts on record before the roll; un-pullable flag; let-go releases; stop-blip orphan sweep + recycling guard, logged | holds | Roll comment + sites (14338ff); orphan sweep (14044ff) |
| 20 | Target-agnostic doctrine: any ped → Stop The Ped, any occupied car → window interact, records created on first contact, formal stop wins | holds | Contact press paths (15634ff) |
| 21 | Traffic Stop menu: 9 rows named; Info page; Questions page 7 questions, rows at 0.42 in wider panel, feed-stacked Q&A; Order Out switches menu in place | holds | Row counts equality-pinned; Questions geometry `rowScale 0.42 / w 0.320` for page 23 (3044ff) |
| 22 | 15 offences with the exact fines listed ($100/$200/$350, $150, $200, $400, $75, $150, $750 ×2, $300, $150, $500, $400, $150); one citation per stop; detected offences refuse without evidence | holds | `kOffences[15]` table read in full (16358ff) — every fine matches |
| 23 | Stop The Ped: actions page, Frisk 25%, Tests & Citation page, Info page with the 7 readouts | holds | Frisk roll `< 25` (16190); Ped/PedInfo rows == 7 pinned |
| 24 | Vehicle menu: D-pad Right + A at any car; Search 5 compartments × 20%; tow really attaches + watchdog re-route; insurance flatbed | holds | Search areas == 5; tow watchdog = G-14 fix (16953ff, 17413ff). Wording note: FEATURES says the fallback is "a placement beside the car" — the code places at the handover point behind the car (`StopServiceRelocate(now, true)`); mechanism accurate, one word loose |
| 25 | Custody: cap 4; the 9 rows + conditional Cancel Transport; presentation/cuff rounds; Tackle; Route to Jail (5 booking stations); booking writes Arrests +1, charges never auto-filed | holds | `kCustodyCap = 4` (24251); rows 9 + conditional (25356ff); drops == 5 pinned |
| 26 | Transport reliability (2026-10-20): blue entity blip spawn→end, one ETA line from actual spawn distance, watchdog 18 s / ≥5 m progress / 2 re-routes / fallback at scene, Cancel recalls while coming | holds | `kPtx*` constants (25835ff: 18000 / 5.0 / 2 / 25.0); blip (25886ff); ETA composition "Transport: <model> en route - <d> m, ETA ~<n>s" (26317ff) matches the quoted example's shape |
| 27 | CompuTeLink: plain D-Pad Up, computer vs tablet, rename chain CompuLite → CompuLink → CompuTeLink (2026-10-19 ×2), big text, two-column person page, grouped label/value | holds | Rename recorded in COMPULITE.md header + source strings; geometry in Comp draw sections |
| 28 | MG-menu gate: opener stands down while MG menu open, one `computelink gate blocked mg-open` stations line per suppressed press | holds | Gate log ring in SaveStationLog (4330ff area) |
| 29 | Penal code 255 charges / 22 groups, 118 citations / 9 groups; court 85% guilty, fines 25–100%, jail to LIFE, suspend/revoke read back at next stop | holds | Counts equality-pinned; `kCourtGuiltyPct = 85` (22397) |
| 30 | Radar (full replace): single bottom-centre readout `Speed Radar: {n} MPH`, threshold 5–200, every speeder captures (card + own red 60 s blip), newest capture flagged, game model names with fleet/"unlisted" fallbacks | holds | `ToolsDrawRadarReadout` single line (28440ff); sanitize 5–200 (27471ff area); `VehicleModelName` never-null chain (5835ff) |
| 31 | Radius row: shared 10–100 m / 5 m steps / default 70, one-second blue ring; ALPR envelope was 45 m, follows shared value now | holds | `ToolsSanitizeRadius` (27471ff area); Tools row 4 = Radius (27705ff) |
| 32 | ALPR: 4 quadrants, ~2 s cycle, parked cars too, red alert card, reason line at 0.30 (raised from 0.24), stable per plate | holds | Reason line `DrawTextC … 0.30f` with the 0.24→0.30 comment (28468ff) |
| 33 | Emergency vehicles exempt from radar + ALPR (2026-10-19) | holds | `VehicleModelKey`-based emergency gate (28118ff) |
| 34 | Traffic Manager: 48-prop catalog, cap 250, ghost placement, captures (no punch / no wheel / bumper aliases suppressed), obstacle braking, per-prop zones 5 m barriers / 2 m else, spike strips, 4 scene slots, Close Road 4-barricade line | holds | 48 + 250 equality-pinned; `TmZoneRadius` family-2 → 5.0 else 2.0 (19394ff); G-13 captures (19887ff) |
| 35 | DUI Checkpoint: Scene-page op, 2 templates (Great Ocean 25-cone line; Route 68 barriers + 34 cones) + free placement, standing setups, short-range yellow blips, adoption, funnel → Detain → inspection stop → Release/tow/pursuit, 15% day / 25% night, orientation fix (133.4° → 49.9°), single-instance fix, blip-range fix, prompts on D-pad Left | holds | Template totals 25 + (3 + 34) = 62 equality-pinned in `ChkSelfTest`; incidence 15/25 pinned; `ChkMakeBlip` short-range (memory + keeper code) |
| 36 | Dispatch: original feed card (CHAR_CALL911 / DISPATCH / dept subtitle), call name blue, zone yellow with Code riding, green A / red B line inside the card, ~30 s window, 60 s expiry cooldown / 90 s finished cooldown, objective panel 0.238 wide / rows 0.27 / bottom 0.790 | holds | Card restored 2026-10-20 (`CalloutPostCard`, 29247ff: `"~g~A - Accept~s~ ~r~B - Refuse~s~"` at 29259; offer accept/refuse = A/B at 31782ff); panel geometry (31847ff) |
| 37 | 83 playable callouts with the archetype split 22/8/4/9/6/14/4/2 "plus all 14 Tier 2" | holds (read as written) | The split is the pre-Tier-2 split: source arch totals incl. T2 skins are {22,9,4,12,6,24,4,2} (31899), and the T2 deltas (+1 A2, +3 A4, +10 A6) reconcile the two exactly; total 83 equality-pinned |
| 38 | Callout Manager: 142 rows, filters, force-start, wide 0.70 panel | holds | 142 equality-pinned; wide page `w = 0.70f` for page 22 (3031) |
| 39 | Backup: LB + D-pad Right, 5 pages, 11 types × 6 regions, caps 4 ground + 1 air, stock-uniform dress pinned, freemode excluded | holds | `kBkTypeCount = 11` (backup_tables.h:20); dress fix in Backup spawn path |
| 40 | Backup at a stop: queue behind officer's car, first at 1.5 m clearance / 1 m left, slotted behind, drive the last metres, dismissed at stop end, join pursuit instead | holds | `BackupStopParkPoint` (32755ff): lateral −1.0 (left), bumper clearance 1.5 m, slot step = unit length + 1.5 m |
| 41 | Refusal reasons name their gate; Assist/K9/Partner; Tactical (SWAT/Felony/Panic 3+2/Group); Services (EMS/Fire/Coroner, report ~40 s after clear); Units dismiss sweeps Backup only; auto-dispatch off by default + 30 s suggested row | holds | Coroner report `now + 40000` (33702); refusal strings in Backup request path |
| 42 | Better EMS: composition rules (fire/wreck >850/under-850 threshold as written: "vehicle under 850 engine health", >2 patients, closer fire station), patients within 50 m, nearest of Mount Zonah/Pillbox/Sandy/Paleto, player-patient below 90%, response speed bands 30/18/12/8, speed-6 scene zone | holds | Hospitals == 4 with nearest anchors pinned (36637ff); engine-health threshold 850 (35177); speed band function (997ff) |
| 43 | Auto-Panic: gunfire only, 40-weapon table, ignored causes, packages + defaults, 120 s cooldown, escalation instead when units on scene | holds | `kDwWeaponCount == 40`, ignored == 3 (36516ff); `kPanicCooldownMs = 120000` (34531) |
| 44 | Pursuit: phases 0–30 s @26, 30–90 @33, 90+ @40 m/s; levels 1–5; panel 0.300 wide / rows 0.27 / left edge / bottom 0.790 (2026-10-20, matches dispatch box); bail-out, surrender (<0.5 m/s, 4 s, 2+ cars), PIT at phase 2 with 25%/40% effects, spike row, roadblocks first at 90 s then per 60 s with level composition, endings (evading charge / wanted / wrecked), lifetime stats persist | holds | Phase table 26/33/40 (36875ff); `PursuitPitChancePct` = 25/40 exact (36888ff); panel geometry (38314ff); first-auto/gap equality-pinned |
| 45 | Corner hints: own bar, same texts/spot/lifetime, background alpha 128 vs game's ~200, last post wins | holds | `kHintBgAlpha = 128` (2737); record+draw-once design (2711ff) |
| 46 | Welcome screen: once per session, 30 s timer bar, any button dismisses + press consumed | holds | `kWelcomeLifeMs = 30000` (38547), asserted in self-test |
| 47 | Main menu (LB + Up) cycles Scene · Tools · Dispatch, lands on Tools stop or no stop; Pullover only LB + Left; chrome = compact panel, **light selection band with dark text**, family-wide incl. locker + selector, `< value >` sliders, LB/RB flipping | holds | Selection rect (233,237,241) + text (22,26,32) in DrawMenu (3149ff) **and** the selector's own draw (11493); main-menu family = pages 10/13/15 |
| 48 | Input captures: bumpers + D-pad + A + B never reach game while a menu is open; melee suppressed; INPUT_REPLAY_* family rides every capture | holds | G-12 fix present (§3) |

### 2.2 Non-holds (complete list — 2)

**NH-1 — WRONG (stale): the DoorLock G-01 parenthetical (claim 10).**
FEATURES says the DoorLock toggle press read "is group-2-only".
Current source: `CtrlJust` (main.cpp:1960–1978) adds a group-0 read
for actions 189/190 — the G-11 fix — and the DoorLock toggle calls
`CtrlJust(kCtrlRight)` (kCtrlRight = 190, main.cpp:5562). The toggle
therefore reads groups 0+2 today. The defect mechanism the
parenthetical describes no longer exists; what remains outstanding
is only the hardware proof (a logged door toggle). Same root as
register G-01 (§3) and BACKUP.md's DoorLock note (§4 D-6).

**NH-2 — STALE by omission: the "Not in this build" list and
transport options 1+2.** The list itself was checked item by item
and everything in it is accurate: Tier 3 (9) + Tier 4 (50) locked =
59 rows ✓ (equality-pinned); Deadly Weapons damage model out,
research-gated, final item ✓; audio probe on hold ✓; siren editor =
separate Livelights NRO ✓; megaphone deferred ✓; EUP catalog parked
at 144 ✓; per-car lamp mapping parked ✓; five police DLC packs
downloaded-only ✓; AI PIT out / pursuit stats global / Slow Down +
Stop Traffic rows parked ✓ — and the **pursuit panel rework is
correctly NOT listed** (it shipped 2026-10-20, claim 44). But the
prepped-not-built **transport options 1+2** (docs/
TRANSPORT-OPTIONS12-PREP.md, 2026-10-20: "Prepare 1 and 2" —
option 3 is the shipped reliability round) appear nowhere in
FEATURES: not claimed as built (correct — no trace of them in
source), and not listed as not-in-build either. Consistency gap,
not a false claim.

**Non-holds count: 2** (1 wrong, 1 omission). All other ~48 grouped
claims hold, including every item the brief named: header pin,
transport options consistency (subject to NH-2), pursuit panel
absent from Not-in-build, audio probe + DW damage still out,
chrome light band, Mimic Side knob status, DoorLock G-01 note
(NH-1), and the tow/watchdog, transport-reliability, corner-hints,
live-panels and callout-offer-restore bullets (claims 24, 26, 45,
44/36, 36 — all present and accurate).

---

## 3. Flaw register re-grade

Every entry in `docs/AUDIT-FLAW-REGISTER.md`, re-graded against the
current tree. Verdicts: **CONFIRMED-OPEN** (still present as
described), **CLOSED** (fix present in source), **STALE** (entry
text no longer describes the tree). The register's own rule — an
entry closes only on a hardware retest — is respected: "CLOSED"
below means *closed in source, exactly as the register's own
FIXED dispositions claim*; retest status is the register's to track.

| Entry | Verdict | Evidence |
|---|---|---|
| CR-01 radar null model name | **CLOSED** (mechanism superseded) | `VehicleModelName` now **never returns nullptr**: game name → `VehicleModelKey` → `"unlisted"` (5835ff), contract comment (5664ff) records CR-01/02 as the cause. The register's post-fix census "`grep '\.Add(VehicleModelName('` is now 0" is itself stale — the count is **1** (transport ETA line, 26317) — and safe precisely because the function can't return null. Stronger than the register's site-guard fix |
| CR-02 CompuLite vehicle list null | **CLOSED** (same) | List/card sites compose `VehicleModelName` (23205, 23223), never-null per above |
| CR-03 RenderThread abort (game-side) | **STALE** (verdict unchallenged, text superseded) | Register's last word: 4 logged firings, draws-off build `e46159df` (745,472 B) shipped as discriminator. Current facts: **5 firings**; the draws-off run **completed clean** (622 sweeps, `draws=OFF`, per docs/CR3-DRAW-CENSUS.md + CR3-ACCEPTANCE.md); the radar panel was then **replaced** — radar draws 62 → 8/frame, worst 205 → 143, cruise 99 → 45 (`ToolsDrawRadarReadout`, 28440, replaces the censused `ToolsDrawRadar`); the test NRO on disk is `82d2bda5…` / 761,856 B, not `e46159df` / 745,472 B; production switch is false (180). The open item today is the **two-leg acceptance drive** (docs/CR3-ACCEPTANCE.md: Leg A radar ≥622 sweeps, Leg B ALPR worst-case), not the discriminator the register describes. W-01 sub-verdict inside CR-03: accurate and still instrumented (counters in stations.txt, 4272–4282; canary armed, 27950) |
| L-01 roadblock cruiser cleanup | **CLOSED in source** (register's own disposition accurate; soak retest still open per its rule) | `PursuitDeployCleanup` (37293) walks `depProps[16]` + `depSlot[2]` (37007ff); called from endings funnel (37329), bypass despawn (37824), stand-down (37962/37973); deployment path has no CREATE_VEHICLE/CREATE_PED of its own |
| L-02 blip graveyard saturation | **CONFIRMED-OPEN** (register accurate; remedy shipped, entry correctly held open pending soak retest) | Orphan sweep at every StopEnd + `blip orphan swept` log (14044ff); recycling guard `BlipHandleIsLive` (13949) + `BlipGraveyardForget` at creation sites; 8-slot bound unchanged (`kBlipGraveyard = 8`, 13922) |
| G-01 DoorLock group-2 toggle read | **STALE** — the headline re-grade | Premise dead: `CtrlJust` reads group 0 for 189/190 since the G-11 fix (1975–1977), and DoorLock's toggle is `CtrlJust(kCtrlRight)` (5562) — it has read groups 0+2 since that build. The register's G-11 text even says G-01 "stays gated on StarkillerVv's explicit call", but the shared-helper fix mooted it as a side effect; nobody updated G-01. What remains is only the retest the register itself names (a logged `doorlock` toggle line from an on-foot press). Entry should read: mechanism closed by G-11, hardware proof outstanding. Register's cited lines (toggle ≈4659, CtrlJust 1504–1506) are also long moved (5562 / 1960) |
| G-02 booking-confirm headlight flip | **CONFIRMED-OPEN** (register grading current — it is LIVE) | `HeadlightTick` gate (8664): seated + menu-closed + `CompShellOpen` + welcome — **no custody/booking term**. Booking prompt fires on `StopPadJust(kCtrlRight)` while seated (27167ff). Run order: `HeadlightTick()` before `CustodyTick()` (39157ff). Same physical D-pad Right press = frontend 190 (booking) + vehicle 74 (headlight tap). FEATURES claim 13 acknowledges it as known/expected. Only the register's line cites drifted (20085 → 27172; 27606 → 39157) |
| G-03 self-test coverage gaps | **CONFIRMED-OPEN, widened** | Still no PHASE line for DoorLock catalog, headlight probes, or the §20 service machine (§1.4); G-14's watchdog constants joined the uncovered set after the register entry was written; LXP tags also unasserted. The register's "48 printed PHASE lines" count is itself stale (the writer now composes ~59 lines). Door catalog invariant manually verified this audit: 746, sorted, unique — holds today, unguarded |
| G-04 per-persona pursuit counters absent | **CONFIRMED-OPEN** (documented deviation, accurate) | Stats stay global in `PursuitStatsData` / LXP12 (36759ff); per-person record remains the filed evading charge. FEATURES Not-in-build agrees |
| G-05 AI PIT not in v1 | **CONFIRMED-OPEN** (documented deviation, accurate) | PIT judgement is player-contact only (sampler at 38048ff); no AI PIT path exists |
| G-06 roadblock crewing deviation | **CLOSED — SUPERSEDED, register accurate** | §2b fields Backup-pipeline units: `BackupRequestRoadblockUnit` (33032), called by the deployment engine (37674); capability mask 8 pool asserted in `PursuitDeploySelfTest` |
| G-07 AI cars share DLS pattern on shared ids | **CONFIRMED-OPEN** (documented, inherent — accurate) | Writes remain global per setting id (6726, 32096) |
| G-08 self-test live-context menu term | **CLOSED** (register accurate) | `MenuPageInMenu(14)` term absent from `menuOk`; the comment at 11991ff records exactly this fix |
| G-09 self-test threshold-as-percentage | **CLOSED** (register accurate) | No `revokeChance ≤ 100` bound in the PHASE6 check; comment at 12416ff records why; `suspChance` bound kept |
| G-10 padded-Vector3 brace-init | **CLOSED** (register accurate) | Census today: the only `Vector3{` in the tree is the zero value at 29419 (callout teardown fallback) — valued brace-inits = 0 |
| G-11 D-pad Left/Right group-2 sliders | **CLOSED** (register accurate — and see G-01: this fix is what mooted it) | `CtrlJust`/`CtrlDown` group-0 terms for 189/190 (1975, 1984) |
| G-12 recording prompt leak | **CLOSED** (register accurate) | `CaptureReplayControls` defined (2035), called by menu capture (2171), both placement captures (14765, 19927), welcome gate frames (38847/38857/38883) |
| G-13 placement wheel + RB cover leaks | **CLOSED** (both rounds in source, register accurate) | Both placement captures carry the full bumper alias blocks incl. 44/58/68/69/89/90/152/153 + frontend ids + wheel family: Stop (14745ff), TM (19887ff) |
| G-14 service drive-in flat clock / fabricated tow | **CLOSED in source** (register text verified against the shipped fix in every particular; retest pending per its rule) | `kSvcStuckMs = 18000`, `kSvcProgressM = 5.0f`, `kSvcMaxReloc = 2` (16953–16955); fallback placement via `StopServiceRelocate(now, true)` after the 2 node relocates (17424ff); node probe `g_sn.nodeHead`; 120 s backstop = `kSvcDriveTimeoutMs = 120000` (16938); enroute target-lost releases + resets with `fail reason=target` (17397ff); stage logging via `StopServiceLog` on the StopLogCp channel (17027ff): `stage=enroute / reroute n= / fallback / handover arrived= / fail reason=responder\|target / released`. Register's baseline line cites (17257–17283) are pre-fix, as labelled |
| C-01 stale callout-descriptor comments | **CONFIRMED-OPEN** | Struct comment still "1 = Tier 1 launch, 2 = Tier 1.5" (28677ff) and banner still "Tiers 2/3/4 are NOT here" (28690) — while tier 3 in the table IS Tier 2 (14 rows, asserted). Register's cites moved (21153 → 28677, 21162 → 28690) |
| C-02 `coT2` write-only | **CONFIRMED-OPEN** | §1.1: declared 11799, assigned 31906, never read |
| C-03 retired menu pages keep code | **STALE in detail** | Census note still true in kind, but the retired/excluded set is now **1, 2, 7 and 9** (`MenuPageInMenu`, 2257–2272: page 9 retired with the Character page, 2026-10-19) — the entry lists only 1, 2, 7 |
| C-04 zone display names hand-transcribed | **CONFIRMED-OPEN** (watch, accurate) | Names still hand-transcribed in callout_tables.h; the count (94) is now asserted (31901), transcription accuracy remains soak-only (register's guard) |
| W-01 GET_ALL_VEHICLES ABI | **CLOSED** (register accurate) | Instrumentation still in the shipped build: counters on the stations.txt tools line (4272–4282), canary armed in `ToolsEnumerate` (27950) |
| W-02 K9 SIT clipset | **CONFIRMED-OPEN** (watch; nothing in source contradicts it) | — |
| W-03 dispatch card icon parameter | **CONFIRMED-OPEN** (watch, accurate) | Messagetext icon argument `4` still commented "FIRST-USE on this port" at the call (29275ff) |
| W-04 Y-accept surface for callout offers | **STALE** | No Y surface exists: offers accept on A (`CtrlJust(kCtrlAccept)`, 31782), refuse on B (31784), and the card itself prints "A - Accept / B - Refuse" (29259) — his 2026-10-19 A/B decision, also what FEATURES claim 36 documents. The soak sheet repeats the stale item (§4 D-13) |
| W-05 headlight remainder | **CONFIRMED-OPEN** (watch, uncontradicted) | Handler now reads group 0 directly (8712ff) per the latch fix; the Stanier/Interceptor remainder framing stands |
| W-06 PIT sampler thresholds | **CONFIRMED-OPEN** (watch, values verified) | Clean-PIT gate `dh > 35.0f && scrub > 0.4f` (38048); chances 25/40 (36888ff) |
| W-07 driveable/engine-health probes | **CONFIRMED-OPEN** (watch, uncontradicted) | Probes + fail-open use present (36819ff, 38198) |
| W-08 radar/ALPR beep cues | **CONFIRMED-OPEN** (watch; nothing in source contradicts it) | — |
| W-09 on-foot group-2 question beyond DoorLock | **STALE in part** | Its Left/Right half was resolved by G-11 (group-0 reads for 189/190); duty/garage prompts ride `StopPadJust` groups 0+2 (13494ff), not the CtrlJust family the entry describes; what remains (group-2 Up/Down/A/B on foot) is called menu-proven by the register's own G-11 evidence |

**Register summary counts re-check:** Crash "2 verified, both
FIXED + 1 NOT OURS" ✓. Leak 2 ✓. Logic 14 = G-01…G-14 ✓ (but one of
the 14, G-01, is mis-graded per above). Cosmetic 4 ✓. First-use
watch "8" = W-02…W-09 ✓ (one of them, W-04, is stale; W-09 stale in
part). "Documented deviations/seams 6 + 11": the seams paragraph
does list 11, but the deviation entries are **4** (G-04…G-07) — the
"6" does not reconcile with the register's own contents (K-08).

---

## 4. Doc drift sweep (subsystem docs — numbers and pins only)

These docs are accretive as-built records with dated build pins in
their headers; header pins are historical by design and are not
flagged. What is flagged: headline numeric/behavioural claims that
a reader would take as current, where the tail of the same doc (or
the source) has moved on **without a supersession note at the stale
lines**. Where a doc corrects itself in a later section, that is
noted — the drift is the uncorrected in-place text.

| # | Doc | Stale claim | Current value (evidence) |
|---|---|---|---|
| D-1 | CALLOUTS.md (self-test example block) | `arch=22/8/4/9/6/14/4/2` | **22/9/4/12/6/24/4/2** — `want[8]` in `CalloutsTableSelfTest` (31899); the doc's numbers are the pre-Tier-2 split. (Its `rows=142 locked=59` example is current ✓) |
| D-2 | RADAR-ALPR.md (header, Tools page rows) | 9 rows: ALPR at row 4, DLS at rows 5–8, `kToolsDlsBase = 5`, no Radius row | **10 rows**: Radius at row 4, ALPR at 5, DLS at 6–9, `kToolsDlsBase = 6` (1641, 27705ff). The doc's own Radius amendment (§, 2026-10-19 20:45) records the move; the header table was never updated |
| D-3 | RADAR-ALPR.md (header) | "The main menu is now {10 Scene, 13 Tools}"; "during a stop it still opens on Pullover" | Main menu is **{10 Scene, 13 Tools, 15 Dispatch}**, lands on Tools stop-or-no-stop; Pullover opens only via LB + D-pad Left (FEATURES claim 47; Run opener code 39100ff) |
| D-4 | MENU-CHROME.md (Round 3, the doc's final word on selection) | "Selected row: blue band, white text"; round-3 section says the light band "is gone" | **Light band (233,237,241) with dark text (22,26,32)** since his 2026-10-19 reference — DrawMenu (3149ff) + selector (11493). The reversal is recorded in source comments and FEATURES, never in MENU-CHROME.md. (Its other numbers hold: panel 0.265, rows 0.33, title 0.64, footer 0.25; its 2026-10-20 corner-hints section is fully current: alpha 128, h 0.036, x 0.010, scale 0.35, inset 0.008 = `kHint*` at 2737ff ✓) |
| D-5 | BACKUP.md (header) | "Self-test lines: PHASE10 ×5" | **×8** printed PHASE10 lines (matrix / registry / region pick / panic weapons / autopanic machine / ems hospitals / ems patients / ems compose) |
| D-6 | BACKUP.md (menu section) | "DoorLock's toggle read … (its group-2-only defect, §21.5, is otherwise untouched — still his call)" | Same G-01 staleness as NH-1: the toggle reads groups 0+2 via the G-11 `CtrlJust` fix (1975ff, 5562) |
| D-7 | BACKUP.md ("The pursuit seam — live vs seamed") | "`BackupSetPursuit` — a named state … Nothing in this build sets it" | Pursuit drives the seam (36738ff); BACKUP.md predates the Pursuit build its own text anticipates. (Its other numbers hold: 11 types × 6 regions, caps 4 + 1, `panic weapons=40 ignored=3` — both asserted, 36516ff) |
| D-8 | PHASE3-PULLOVER.md (§12 table + settings table, lines 830 / 1021 / 1064) | Mimic = beside-point seek, offset (±4.0, −2.0), officer-speed **floored at 4.0 (8.0 on foot)**; "Mimic Side … read per tick — a mid-mimic edit flips sides" | Formation capture + **2.5 m/s cap, no floor**, Mimic Side unread (source §13 constants; FEATURES claim 17/18). The doc's own §13.7 addendum (line 4314ff) records the retune correctly — the §12 lines carry no supersession marker |
| D-9 | PHASE4-DUTYFLOW.md (headline + §4) | "The main menu (LB + D-pad Up) now holds DLS only" / "family holds exactly one page" | Historical to its build pin (307,200 B, `c331e162…`); current main menu = Scene · Tools · Dispatch (D-3). Its duty-flow numbers hold: 11 points/stations, roster assert 17 police-first (§8, line 709 — matches source), garage 9/11 |
| D-10 | CUSTODY.md (Integration, coroner seam note) | "No coroner code exists yet" (of the transport-shaped seam) | Coroner shipped in the Backup/Better EMS round: report posts ~40 s after clear (33702), FEATURES claim 41. The doc's transport numbers are otherwise current — its 2026-10-20 reliability section (tail) matches source exactly (18 s watchdog, ETA ÷ 15 m/s, Cancel row 9, self-test line quoted verbatim), and the superseded C3 "enroute 45 s" text carries an explicit supersession note ✓ |
| D-11 | docs/CR3-DRAW-CENSUS.md | Headline census: radar panel 62/frame, worst 205, cruise 99; draw sites at main.cpp:25404/25486 | Describes the pre-replace tree (its own pin: gate build `30fa1cdb`). Current: radar readout **8/frame**, worst **143**, cruise **45** (docs/CR3-ACCEPTANCE.md accounting); `ToolsDrawRadar` no longer exists (`ToolsDrawRadarReadout`, 28440) |
| D-12 | docs/CR3-ACCEPTANCE.md | Pin: build `04b64ee9` / 765,952 B; "the pursuit panel rework — deferred … not part of this test / not in scope" | Current build is `78bc6999` / 798,720 B (tow build); the pursuit panel rework **shipped** 2026-10-20 (claim 44). The two-leg acceptance itself remains the open CR-03 item — no result is recorded in the tree |
| D-13 | docs/AUDIT-P3-SOAK-SHEET.md (item 7) | "Y accepts two callout offers (W-04)" | A accepts / B refuses (31782ff) — same staleness as register W-04 |
| D-14 | docs/TRANSPORT-OPTIONS12-PREP.md (baseline note) | "Baseline read: src/main.cpp 38,718 lines" | 39,226 lines now (the doc flags its own line numbers as drifting; the count is its baseline label, flagged for completeness) |
| — | TRAFFICMANAGER.md | No drift found in headline numbers | 48-prop catalog ✓, placed cap 250 ✓, 4 scene slots ✓, LXTM format ✓, zone radii (5 m family-2 / 2 m else, via FEATURES + `TmZoneRadius`) ✓ |
| — | COMPULITE.md | No drift found in headline numbers | 255/22 charges, 118/9 citations, docket cap 48, LXP8 tag — all match source (§1.3, §2 claim 29). (Its title still reads "COMPUTELINK"; the body records the CompuTeLink rename correctly) |
| — | PURSUIT.md | No drift found in headline numbers | Phases 26/33/40 (78ff), PIT 25%/40%, lost 30 s, levels +90 s, roadblock timing — all match source; its panel section is the 2026-10-20 rework, current (0.300 / 0.27 / 0.790) |
| — | STORAGE-LAYOUT.md | No numeric drift | 64 KiB / ≤63-char flat-file host contract and the settings path remain the shipped reality; the doc predates the LXP stores and makes no per-store claims |
| — | PHASE3-PULLOVER.md (rest) / PHASE4-DUTYFLOW.md (rest) | Spot-checked numbers hold | Stop supervision 500 ms / retask 6 s / timeout 25 s (`kStopSuperviseMs/kStopRetaskMs/kStopTimeoutMs`), graveyard 8 (§23.1), scenario 90/7/3; duty vehicles total 21, snow pair, MRPD spawn pin — all match source |

---

## 5. Findings (graded)

| ID | Grade | Finding |
|---|---|---|
| K-01 | **Logic** | Register **G-01 is mis-graded**: its defect mechanism (group-2-only DoorLock toggle read) was eliminated as a side effect of the G-11 `CtrlJust` fix, yet G-01 still reads VERIFIED-DEFECT / "stays gated on his call" — and the stale description is repeated in FEATURES.md (NH-1) and BACKUP.md (D-6). The only genuinely open remainder is the hardware proof the register itself names (a logged door toggle). Evidence: main.cpp:1975–1977, 5562. |
| K-02 | **Logic** | Self-test weak pins (§1.3c): printed/cap constants with no equality assert — duty points "11", records persons 40 / cases 48, `kMenuPageCount` 25, `kCustodyCap` 4 — plus band/inequality pins behind exact printed numbers (transport wd 18 s, fallback 25 m, PIT 25/40). All values correct today; a generator or constant slip in any of them passes the boot test silently — the G-03 failure class, in miniature, inside otherwise genuine lines. |
| K-03 | **Logic** | G-03 coverage gaps persist and widened (§1.4): DoorLock catalog sortedness, headlight probe triplet, §20 service machine (+ its new G-14 watchdog constants), and all LXP store tags remain outside the counted self-test. (Door invariant verified manually this audit: 746 / sorted / unique.) |
| K-04 | **Cosmetic** | FEATURES.md non-holds = 2: NH-1 (G-01 parenthetical wrong) and NH-2 (transport options 1+2 absent from Not-in-build). Everything else in FEATURES.md — all ~48 grouped claims incl. the header re-pin — verified holds. |
| K-05 | **Cosmetic** | Register CR-03 text is a full chapter behind the tree (5th firing, completed draws-off run, radar draw diet 62→8 / 205→143, test-NRO re-pin, two-leg acceptance as the open item). The game-side verdict itself is unchallenged; the paper is. |
| K-06 | **Cosmetic** | Register W-04 stale (A/B accept; no Y surface) and W-09 stale in part (Left/Right half resolved by G-11; prompts ride StopPadJust). Soak sheet item 7 repeats W-04 (D-13). |
| K-07 | **Cosmetic** | `coT2` remains the tree's only write-only TestReport field (register C-02, confirmed). Harmless; the count reaches the file via `puT2`. |
| K-08 | **Cosmetic** | Register triage summary "Documented deviations/seams 6 + 11" doesn't reconcile: deviations are 4 entries (G-04…G-07); seams are 11 as listed. |
| K-09 | **Cosmetic** | Doc drift D-1…D-14 (§4) — the largest single items: CALLOUTS.md's arch example (pre-T2 split printed as the self-test line), RADAR-ALPR.md's header (Tools rows + main-menu shape + stop-opens-Pullover), MENU-CHROME.md's unrecorded light-band reversal, PHASE3-PULLOVER.md §12's unmarked superseded Mimic description. No subsystem doc's *tail* was found wrong where it records its latest round. |
| K-10 | **Cosmetic** | Register line citations have drifted throughout (expected in a living register; sampled: G-01, G-02, C-01, CR-01's grep census). Noted once so nobody treats a register line number as current. |

**No Crash or Leak findings in Area K.** The two historical crashes
(CR-01/CR-02) are closed in source by a stronger mechanism than the
register records; CR-03 remains a game-side fault whose open item
is the two-leg acceptance drive, not any code in this tree.
