# Callout roster — merged pool (2026-10-18)

All packs in `~/workspace/lspdfr-nx/reference/pc-mods/`. Rosters taken from
each pack's own INI toggles (ground truth), not marketing pages.

## NEW — SuperCallouts 4.0.1.0 (SuperPyroManiac) — 36
CarAccident, HighSpeedPursuit, Robbery, AttackingAnimal, Kidnapping,
TruckCrash, PrisonTransport, HitAndRun, StolenCopVehicle, StolenDumptruck,
AmbulanceEscort, Aliens, OpenCarry, Fire, OfficerShootout, SuspiciousCar,
Manhunt, Impersonator, ToiletPaperBandit, BlockingTraffic, IllegalParking,
KnifeAttack, DeadBody, FakeCall, Trespassing, Vandalizing, InjuredCop,
IndecentExposure, Fight, PrisonBreak, Mafia1, Mafia2, Mafia3, Mafia4,
LostMC, LSGTF.

## NEW — UnitedCallouts 1.5.8.2 (sEbi3) — 25
StolenEmergencyVehicle, MoneyTruckTheft, StolenBusIncident,
StolenCommercialVehicle, GangShootout, ArmedClown, PersonWithKnife,
ArmedTerroristAttack, ShotsFired, PublicPeaceDisturbance, DrugTransaction,
WarrantForArrest, DisturbanceAtMetroStation, CyclistOnTheHighway,
StoreRobberyInProgress, WelfareCheck, K9BackupRequired,
TrafficStopBackupRequired, SuspiciousATMActivity, RobberyAtHumaneLabs,
IllegalPoliceCarTrade, ResidentialBurglary, MurderInvestigation,
JewelryRobbery, HostageSituationReported.
(Actively maintained — 1.5.8.2 changelog dated 2026-09-18; its location-near-
player system and per-callout location lists are the model for our spawner.)

## NEW — EverydayCallouts 1.1.0 — 5
TrafficStopBackup, TrafficStopBackup2, TrafficStopBackup3,
MotorVehicleAccident (single-vehicle; intoxicated-driver 50%, flee-on-sight
35% rolls in its INI), MotorVehicleAccident2 (two-vehicle).
Ships spawn-point XMLs for both MVA variants + traffic-stop backup —
portable location data, filed with the pack.

## NEW — ChillLSCallouts 1.5.2.1 (BB) — 65
ScreamingReported, InformantPanicAlarm, NeighborHarassment, SecurityAlert,
PursuitStandoff, VehicleStoppedOnShoulder, NoiseDisturbance,
NoiseDisturbanceBand, ParkingDispute, SergeantRequested, StolenTanker,
SuspiciousAmmoPurchase, ConstructionWorkerDead, DeadBodyFound,
BankNeedsAssistance, StolenBus, TaxiDriverDispute, PublicUrination,
PropertyTrespassing, SupervisorTrafficStop, SilentStoreAlarm,
PossibleSprayer, TransitFareEvasion, BusAssistance, ParkBenchSleeper,
BountyHuntersReported, DeliveryDriverDispute, PoolAccident,
IllegalAircraftCargo, BlockedDrivewayDispute, LaserStrikeReport,
GarbageCollectionDispute, HelicopterCrash, BrokenDownVehicle,
ResidenceOnFire, WelfareCheck, CourthouseSecurityOperation,
SuspiciousVehicle, SuspiciousNoiseBehindBusiness, AnimalTrafficHazard,
RoadwayHazardPersonInTraffic, WantedFugitiveAirport,
VehicleBlockingTraffic, AggressiveDriverReported, RecklessDirtBike,
VehicleAccident, CitizensArrest, SuspiciousPerson,
DetectiveRequestingAssistance, TrafficControlAfterCrash,
RoadRepairAssistance, IllegalDumping, TowtruckDispute, HumanTraffickingTip,
HitAndRun, SuspiciousActivityParkingGarage, MansionRobbery,
CustomerRefusingToLeave, DrunkPersonCausingDisturbance, SpeedTrap,
VehicleDrivingWithoutLights, LaneClosure, SuspectedStalking,
TrespassingAtTaxiYard, ActiveATMRobbery.
(Same BB as ChillTrafficManager. Flavor = everyday/low-intensity calls —
the natural content partner for Traffic Manager scenes (TrafficControl-
AfterCrash, LaneClosure, RoadRepairAssistance) and the radar (SpeedTrap).
Ships CalloutInterfaceAPI + a texture .oiv — neither ports; scenarios do.
117 MB download is 78 scanner .wavs + 11 language packs — flavor only.)

## NEW — SandyCallouts 1.2.1 — 12
StoreDispute, TractorPursuit, SuspiciousPerson, Poaching,
MotelTrespassing, IntoxicatedPilot, HomeBurglary, BarFight, BankRobbery,
PrisonTrespass, DomesticDispute, FishHarassment.
(Rural/county flavor — the Sandy Shores + ranger set: Poaching and
FishHarassment are SAPR content for the Beaver Bush station's agency;
TractorPursuit and IntoxicatedPilot have no city-pack equivalent.)

## Already in the library
- Assorted Callouts — 24 (full catalog: ASSORTED-CALLOUTS-CATALOG.md).
- SimpleCallouts 1.3.5.3 + ACCallouts 1.7.2.2 — MVP 9 picked in
  PORTING_PLAN §7 (Brandishing Weapon, Heavily Armored Gunman, Shots Fired,
  Suspicious Parked Car, Outstanding Arrest Warrant, Manhunt, Drug
  Overdose, + AC's Car Theft Attempt, Bank Robbery Attempt).

**Merged pool: ~177 candidate callouts.** Scenarios are reimplemented
clean-room from names/setups on our own primitives (the house rule for
every pack); no PC code or audio ships.
