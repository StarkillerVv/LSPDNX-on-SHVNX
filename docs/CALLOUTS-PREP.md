# Callouts — implementation prep, FINAL (2026-10-19)

Spec sources: StarkillerVv, main chat 2026-10-18/19 (prepare callouts;
Dispatch page; optimization question; dispatch-card screenshot).
Roster: docs/CALLOUT-ROSTER.md — **~177 callouts, 7 packs** (Super 36,
United 25, ChillLS 65, Assorted 24, Simple/AC per PORTING_PLAN §7,
Everyday 5, Sandy 12). Scenarios reimplemented clean-room on our
primitives; no PC code, no scanner audio (no pipeline).

## 0. Menu home — the Dispatch page

Main-menu page "Dispatch" (Scene/Tools pattern). Rows:
**Available for calls** (flag) · **Callout frequency** (Low / Normal /
High) · **End current callout** (enabled only while a callout is
active — the PC packs' End-key equivalent) · status rows (current
callout name + state; **Callouts responded** count from persona stats) ·
**Callout Manager** — the LAST row; opens the manager (below).

## 0b. Callout Manager — temporary page (StarkillerVv, 2026-10-19 05:32)

The Dispatch page's last row opens a **temporary page** (the Custody
page pattern: not in the LB/RB cycle). **Exit rule (his word,
05:33): BOTH exits land back on the Dispatch page — selecting a
callout starts it and returns to Dispatch (status rows now show
the active call); Back returns to Dispatch starting nothing.**
It lists the whole descriptor table —
the roster made playable:
- **Filter row** at top cycles the view: All / by Tier (1, 1.5, 2,
  3, 4) / by Archetype (A1–A8). 177 rows are never one flat list.
- Each row: callout name + tier/archetype tag. **Gated callouts
  show their lock reason** ("needs Pursuit", "needs Backup") and
  cannot be started until the subsystem exists.
- **Select = force-start**: the chosen callout begins through the
  normal offer path (same location picker, same scene registry,
  same stats) — the manager replaces the dice roll, not the system.
  Rules hold: on duty required; one callout at a time (rows lock
  while a callout is active); starting sets busy like an accept.
- Purpose is dual: the roster's test harness (every callout must
  be startable on demand or it can't be soak-tested in the audit)
  and an in-game "request that call" tool.

## 1. Availability

On duty ≠ available (the LSPDFR split). Offers only arrive while on
duty AND available AND not busy (no active callout, stop, custody
transport, or menu-critical state). Going off duty clears the flag;
a Code 4 restores availability after the post-call cooldown.

## 2. The offer + the card (visual spec — VERIFIED assets)

Dispatch timer rolls per the frequency setting. The offer is the
game's advanced feed notification, matching his reference screenshot
anatomically:
- **Picture**: `char_call911` — VERIFIED present in the Switch build
  (`scaleform_generic.rpf → char_call911.ntd`, 64×64, texture census
  `game_nx/census_update/all_textures.tsv`). No custom art.
- **Title**: DISPATCH. **Subtitle**: the on-duty agency's dept line —
  LOS SANTOS POLICE DEPT. / LOS SANTOS COUNTY SHERIFF /
  SAN ANDREAS HIGHWAY PATROL / SAN ANDREAS PARK RANGERS.
- **Body**: "Call: {name}" (name in blue) · "Reported in {zone}"
  (zone name in yellow, from the zone at the scene coords).
- **Lifecycle text** (PORTING_PLAN §7): citizens report → respond
  Code 2/3 (stated in the offer) → scene updates → **Code 4** card on
  resolution ("Code 4 — no further units required"). Frontend beep on
  offer, chirp on Code 4 (soundset cues are a first-use hardware
  check, same class as the radar beeps).

## 3. Accept / decline

While the card is up (~30 s): **Y = accept** (SuperCallouts' own
interact key). Expiry = decline. Accepting: scene blip + GPS route,
availability → busy, ALPR/radar suspend (their spec'd behavior).
Declining/expiry starts a 60 s offer cooldown.

## 4. Cadence (concrete defaults)

Frequency: Low = offer every ~4–6 min · Normal = ~2–4 min ·
High = ~1–2 min (rolled in-band). Post-Code-4 cooldown 90 s before
the next roll. One callout at a time — no exceptions.

## 5. Scene system — 8 archetypes, ~177 skins

Callouts are NOT built one by one. Each is a **descriptor** (name,
tier, archetype, response code, region flavor, weight) driving one
of 8 scene builders; a new callout is a table row + flavor, which is
how ~45 Tier-1 callouts ship on 8 builders:

- **A1 Talk & resolve** — arrive, question (Ped menu), resolve by
  warn / cite / arrest / leave. (Disturbances, disputes, welfare,
  trespass, drunks, harassment.)
- **A2 Armed threat** — compliance roll on approach (the scenario
  roll's machinery): surrender → custody; flee → pursuit seam;
  fight → combat. (Brandishing, knife, shots fired, bar fight.)
- **A3 Scene secure** — secure the spot, search the area, log it;
  service call-out when that tier exists. (Dead body, sprayer,
  hazards.)
- **A4 Vehicle incident** — TM cones out, breathalyzer where apt,
  tow to close. (MVAs, broken-down, blocking, shoulder stops.)
- **A5 Traffic duty** — TM scene + the mechanic is the callout:
  traffic control, lane closure, **SpeedTrap** (the radar).
- **A6 Warrant / suspicious** — approach, ID via the records system,
  resolve to custody or clear. (Warrants, suspicious person/vehicle/
  parked car, poaching, citizens arrest.)
- **A7 Robbery in progress** — armed scene, combat first, flee →
  pursuit seam, custody mop-up. (Store/ATM/bank robbery, silent
  alarm true-positive.)
- **A8 False alarm** — arrive, nothing there (or a prank), Code 4
  with a dry line. (FakeCall, silent alarm false-positive, some
  suspicious reports roll A8 as their outcome.)

Resolution conditions are per-archetype and objective text is one
line, always visible on the Dispatch status row pattern (persistent
panel family). Every scene outcome that produces a suspect hands
them to the EXISTING systems: custody pipeline for arrests, records
for warrants/stats, tow/transport services for vehicles/bodies.

## 6. Tier 1 launch list (deduped across packs, archetype-mapped)

A1: WelfareCheck · NoiseDisturbance · NoiseDisturbanceBand ·
ParkingDispute · DrunkPersonCausingDisturbance · PublicUrination ·
CustomerRefusingToLeave · Trespassing (+Motel/Property/TaxiYard
skins) · NeighborHarassment · DomesticDispute · StoreDispute ·
TaxiDriverDispute · DeliveryDriverDispute · GarbageCollection-
Dispute · BlockedDrivewayDispute · FishHarassment (county).
A2: Fight · BarFight · PersonWithKnife / KnifeAttack (one impl) ·
OpenCarry / Brandishing Weapon (one impl) · ShotsFired ·
PublicPeaceDisturbance.
A3: DeadBodyFound · ConstructionWorkerDead · PossibleSprayer.
A4: MotorVehicleAccident · MotorVehicleAccident2 (Everyday's
spawn-point XMLs port as data) · BrokenDownVehicle ·
VehicleStoppedOnShoulder · VehicleDrivingWithoutLights ·
IllegalParking · CarAccident · TruckCrash.
A5: TrafficControlAfterCrash · LaneClosure · RoadRepairAssistance ·
SpeedTrap · BlockingTraffic / VehicleBlockingTraffic.
A6: WarrantForArrest / Outstanding Arrest Warrant (one impl) ·
SuspiciousPerson · SuspiciousVehicle / SuspiciousCar ·
Suspicious Parked Car · SuspiciousActivityParkingGarage ·
SuspiciousATMActivity · Poaching (county) · CitizensArrest ·
SupervisorTrafficStop (observe-and-report variant).
A7: StoreRobberyInProgress · ActiveATMRobbery · SilentStoreAlarm
(A7 or A8 roll) · BankNeedsAssistance (A1/A7 roll).
A8: FakeCall.
Remaining Tier-1-eligible skins (SuspiciousNoiseBehindBusiness,
ParkBenchSleeper, SergeantRequested, BankNeedsAssistance skins…)
are Tier 1.5 — same builders, later table rows.

## 7. Later tiers (exact)

- **Tier 2 — Pursuit subsystem**: HighSpeedPursuit · HitAndRun ·
  StolenEmergencyVehicle · StolenBusIncident · StolenCommercial-
  Vehicle · StolenCopVehicle · StolenDumptruck · StolenBus ·
  StolenTanker · MoneyTruckTheft · AggressiveDriverReported ·
  TractorPursuit · Manhunt · Heavily Armored Gunman (combat-plus).
- **Tier 3 — Backup/services**: TrafficStopBackup ×3 ·
  TrafficStopBackupRequired · K9BackupRequired · PrisonTransport ·
  AmbulanceEscort · InjuredCop · OfficerShootout · coroner-grade
  DeadBodyFound upgrade.
- **Tier 4 — heavy choreography**: Mafia 1–4 · PrisonBreak ·
  Kidnapping · HostageSituationReported · MurderInvestigation ·
  RobberyAtHumaneLabs · GangShootout · ArmedTerroristAttack ·
  PrisonTrespass · HomeBurglary / ResidentialBurglary ·
  IllegalPoliceCarTrade · JewelryRobbery · MansionRobbery ·
  HumanTraffickingTip · PursuitStandoff · WantedFugitiveAirport ·
  IntoxicatedPilot · HelicopterCrash · ResidenceOnFire · Fire ·
  AttackingAnimal · AnimalTrafficHazard · CyclistOnTheHighway ·
  DisturbanceAtMetroStation · DrugTransaction · IllegalDumping ·
  IllegalAircraftCargo · LaserStrikeReport · SuspiciousAmmoPurchase ·
  InformantPanicAlarm · ScreamingReported · SecurityAlert ·
  BountyHuntersReported · CourthouseSecurityOperation ·
  BusAssistance · TransitFareEvasion (3 location skins) ·
  RoadwayHazardPersonInTraffic · DetectiveRequestingAssistance ·
  TowtruckDispute · Impersonator · InjuredCop skins · LostMC ·
  LSGTF · Car Theft Attempt (AC) · Bank Robbery Attempt (AC) ·
  BankRobbery (Sandy) · Drug Overdose · StarChase/explosives class
  (PORTING_PLAN §7 deferrals) — **Aliens: his call at build time**
  (rare A8 joke or cut).

## 8. Locations

Spawn band 250–500 m from the player on road nodes / parking /
public spots; spot tables precomputed at boot from regions.xml +
station/region data + Everyday's MVA spawn XMLs. Region weighting:
the roll favors the player's current region flavor (city calls in
the city, county/ranger calls in the county — Poaching only rolls
in SAPR/LSSD country). "Reported in" = zone name at the spot.

## 9. Optimization contract (binding)

Timers, not ticks (250–1000 ms polls; per-frame = drawing a prebuilt
panel only) · zero scanning while unavailable/idle · spawn budget
≤8 peds / ≤4 vehicles per scene, staged model loads · **total
cleanup via the scene registry on EVERY exit path** (Code 4,
decline-after-spawn, timeout, flee-out-of-range, death, off duty)
with per-scene state in the scene struct, never shared globals
(UnitedCallouts 1.5.8.2's changelog documents those exact bugs) ·
one callout at a time · location picking is table work only ·
descriptor table is static const data (image, not BSS).

## 10. Build order

Framework + Dispatch page → A1/A6/A8 (talk, warrant, false alarm —
the everyday spine) → A4/A5 (vehicle + traffic, TM/radar synergies)
→ A2/A3/A7 (threat, secure, robbery) → Tier 1.5 skins → Tier 2 with
Pursuit → Tier 3 with Backup → Tier 4 as appetite allows.
Self-test gains PHASE8 lines: descriptor count by tier/archetype,
registry empty-after-dry-run invariant, offer/accept/Code 4 state
machine dry-run (no world spawn).
