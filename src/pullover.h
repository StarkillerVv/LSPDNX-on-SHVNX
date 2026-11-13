#pragma once
// Pullover / traffic-stop declarations (extracted from core.h,
// LSPDNX Phase 2 step 6d): the stop state types, the subject
// (Sub*) verb prototypes, the stop log prototypes, the marker
// + timing constants, and the stop externs. The question-names
// string table (kStpQuestionNames, internal-linkage data)
// stays in core.h - data, not a declaration. Definitions:
// pullover.cpp + ped_menus.cpp + core.cpp (state storage).

constexpr int32_t kStopMarkerRotOrder = 2; // EULER_YXZ
constexpr int32_t kMarkerRingType = 23;   // MARKER_RING_FLAT (dev_ng)
constexpr int32_t kParkCore = 0, kParkBehind = 1, kParkMarker = 2;
constexpr int32_t kCodeTaskHandsUp = 0;
constexpr int32_t kMarkerPillarType = 1;  // MARKER_CYLINDER (dev_ng)
constexpr int32_t kSearchFindPct = 20;
constexpr int32_t kStopLogLineCap = 128;
constexpr float kMarkerArriveDist = 3.0f;
constexpr float kStopAbandonMoving = 80.0f;
constexpr float kStopAbandonStopped = 45.0f;
constexpr int32_t kStopAcquireMs = 250;
constexpr int32_t kStopCancelArmMs = 2000;
constexpr int32_t kStopComboWindowMs = 250;
constexpr int32_t kStopRetaskMs = 6000;
constexpr int32_t kStopSirenOffChecks = 2;
constexpr int32_t kStopSuperviseMs = 500;
constexpr int32_t kStopTargetGraceMs = 1500;
constexpr int32_t kStopTimeoutMs = 25000;
constexpr int32_t kStopWindowMs = 3000;
constexpr int32_t kTempActWait = 1;        // TEMPACT_WAIT
constexpr float kWalkupRange = 3.0f; // officer <-> driver, metres

struct StopNatives {
    bool probed = false;
    bool park = false, tempAct = false, clearTasks = false;
    bool keepTask = false, blockEvents = false, fwdSpeed = false;
    bool sirenOn = false, sirenAudioOn = false, closestVeh = false;
    bool drawMarker = false, offset = false;
    bool blipAdd = false, blipColour = false, blipScale = false;
    bool blipRemove = false, blipExists = false, pedDone = false,
         vehDone = false;
    // Custom Pullover layer (section 12).
    bool followTask = false, driveToCoord = false, setHeading = false;
    bool groundZ = false, blipCoord = false;
    // Scenario roll (section 15).
    bool driveWander = false, smartFlee = false, leaveVeh = false;
    bool randomInt = false;
    // Shoot outcome (section 15, the 2026-10-30 addition).
    bool giveWeapon = false, shootAt = false, aimGun = false;
    bool combatPed = false, isShooting = false,
         damagedByWeapon = false, dmgClear = false;
    // Walk-up prompt (section 17): the help-text pair.
    bool helpBegin = false, helpEnd = false;
    // Stop The Ped (section 18): the ordered-out driver's hold.
    bool standStill = false;
    // Vehicle services (section 20): the responder spawn + tow
    // handover. CREATE_VEHICLE / DELETE_VEHICLE / ground / mission
    // ride the phase-2 table (g_p2n), as the garage's do.
    bool createPedIn = false, attachTow = false;
    bool nodeHead = false; // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING
                           // (the service watchdog's relocate)
};

struct Pullover {
    int32_t phase; // 0 idle, 1 pulling over, 2 stopped
    Vehicle veh;
    Ped driver;
    Blip blip;
    Vehicle officerVeh; // player's vehicle when the stop started
    float parkX; // park hint point, as scalars: a Vector3 member
    float parkY; // would give this struct a non-trivial ctor (the
    float parkZ; // SDK's Vector3 has one) and a forbidden init_array
    float lastDistToPark;
    int32_t startedAt;
    int32_t taskedAt;
    int32_t superviseAt;
    int32_t stillChecks;
    bool retasked;
    bool hardStop;
    int32_t holdAt;
    bool sirenSeenOn; // siren observed on under the stop: the
                     // latch the siren-off cancel judges a later
                     // off against, once the arm delay passes (§14)
    int32_t sirenOffChecks; // consecutive off samples (debounce)
    int32_t sirenCheckAt;   // next siren-off sample time
    Vehicle targetVeh;      // sticky cone target held while idle
    const char* targetName; // its name-table name (log; may be null)
    uint32_t targetModel;   // its model hash (log fallback)
    int32_t targetAt;       // last successful acquisition (grace)
    int32_t acquireAt;      // next acquisition refresh
    int32_t windowUntil;    // initiation window close, 0 = closed
    int32_t windowVia;      // gesture that opened it: 1 horn, 2 blip
    int32_t lockoutUntil;   // no new stop may start before this
                            // (set by StopEnd, §11)
    bool prevSiren; // idle-time siren state, for the blip edge
    // Custom Pullover layer state (section 12), zeroed by
    // StopBegin and StopEnd like everything else in this struct.
    int32_t cpMode;      // destination mode (kCpMode*)
    int32_t followState; // follow: 0 driving, 1 endpoint parking,
                         // 2 parked at the endpoint
    int32_t parkKind;    // current parking hint kind (kPark*)
    int32_t parkAt;      // parking-phase entry: the arrival guard
                         // and the timeout run from here
    float markX; // the standing marker (cpMode == kCpModeMarker)
    float markY;
    float markZ;
    float markHeading; // the suspect's heading at confirm time
    Blip markBlip;
    int32_t cpAt;           // next CP supervision time (500 ms)
    int32_t offStillChecks; // consecutive officer-still samples
    float mimicOffX; // Mimic formation (2026-10-19 retune): the
    float mimicOffY; // target's offset in the officer vehicle's
                     // frame, captured once at the engagement's
                     // first Stopped cycle; the drive point is
                     // that offset re-applied to the vehicle's
                     // CURRENT pose — formation keeping, not a
                     // beside-point seek
    bool mimicForm;  // the capture stands for this engagement
    bool mimicSideLeft; // Mimic Side re-wire (2026-11-13): the
                     // selection the standing capture's drive
                     // point was last computed under. The point's
                     // lateral component is the captured offset
                     // negated while the selection is Left —
                     // section 12's read-per-cycle sign restored
                     // on the retune's captured formation — so
                     // a row change flips the live formation on
                     // the next supervision cycle (flip live, no
                     // re-capture) and the flip is logged
    int32_t hornHoldAt;     // horn hold start, 0 = not holding
    bool hornFired;         // this hold already fired its order
    // Persona hookup state (section 16), zeroed by StopBegin and
    // StopEnd like everything else in this struct.
    int32_t personaSlot; // the driver persona's record slot,
                         // linked at StopBegin; -1 = unlinked
                         // (pool full — the stop runs uncounted)
    bool countedStopped; // TimesStopped already counted for THIS
                         // stop: arrivals are per-position, the
                         // count is per-stop (section 16)
    // Walk-up interaction state (section 17), zeroed by
    // StopBegin and StopEnd like everything else in this struct.
    bool idRequested;  // Request ID used at THIS stop: the driver
                       // readout is revealed and Ticket is armed
    bool ticketIssued; // Ticket has fired at this stop: one
                       // citation per stop, the row is spent
    // Stop The Ped state (section 18), zeroed by StopBegin and
    // StopEnd like everything else in this struct.
    bool orderedOut;   // Order Out given at THIS stop: the driver
                       // is out of the car, the stopped hold runs
                       // in its ped form, and D-pad Right at the
                       // ped opens the Stop The Ped page instead
                       // of the traffic stop page
    bool impairRolled; // the per-stop impairment truth exists
    int32_t impairBac; // alcohol reading, hundredths (0 = sober);
                       // rolled once, every test reports it as-is
    bool impairDrugs;  // drug truth, rolled once with the BAC
    int32_t questionIdx; // the Question row's selected question
    bool breathDone;   // a breathalyzer has run at this stop
    bool swabDone;     // a drug swab has run at this stop
    bool friskFound;   // a frisk has found contraband at this stop
    int32_t friskItem; // which item (the frisk table below)
    uint32_t askMask;  // section 26: Questions-page asks at THIS
                       // stop (bit per question row) — the mask
                       // only remembers he asked; the answers
                       // derive from the stop's truths, never
                       // from a roll of their own
    // Traffic Policer state (section 19), zeroed by StopBegin
    // and StopEnd like everything else in this struct.
    // Shoot-outcome state (section 15, the 2026-10-30
    // addition), zeroed by StopBegin and StopEnd like everything
    // else in this struct. The AIM STANDOFF branch is the one
    // shoot branch that keeps the stop alive: the driver is out
    // of the car (orderedOut is set by the branch, so the ped
    // context, the re-seat suspension and the Stop The Ped page
    // all treat him as an ordered-out driver) aiming at the
    // officer under StopScenarioTick's supervision.
    int32_t standoff;      // 0 none, 1 exiting the car,
                           // 2 holding the aim
    int32_t standoffAt;    // next standoff supervision beat
    int32_t standoffSince; // standoff start (the bounded hold
                           // window runs from here)
    bool vehRecRolled; // the vehicle record exists (rolled at
                       // the Request ID reveal, like impairment
                       // at the first test): two independent
                       // verdicts, each read by a readout row
                       // and by the offence detection below
    bool vehInsValid;  // insurance in force
    bool vehRegValid;  // registration in date
    int32_t offenceIdx; // the Offence row's picker position
    uint32_t offenceMask; // offences toggled onto THIS stop's
                          // citation (bit per offence id); spent
                          // with the citation — cleared on issue
    // Vehicle search state (section 20), zeroed by StopBegin and
    // StopEnd like everything else in this struct. Per-area now:
    // each compartment of the search page is its own search with
    // its own outcome (section 18's single whole-car search and
    // its fields are superseded by this menu).
    uint32_t vehSearchedMask; // area bitmask: searched at this stop
    uint32_t vehFoundMask;    // area bitmask: the search found
    int32_t vehAreaItem[5];   // per-area item index (the section
                              // 18 vehicle item table) where found
};

struct MarkerPlace {
    bool active;
    float x, y, z;
    int32_t lastMs;
    bool armA;
    bool armB;
};

struct ContactBind {
    bool active;
    Ped ped;    // the subject: a pedestrian, or a driver
    Vehicle veh; // the subject's vehicle (driver contacts);
                 // 0 for a pure ped contact
    bool driverOut; // Order Out given in THIS contact (the
                    // contact's orderedOut)
    int32_t personaSlot; // the subject's persona record slot
                         // (PersonaEnsureSlot at bind); -1 =
                         // unlinked (the pool was full — the
                         // contact runs unrecorded, the
                         // StopBegin rule for the same case)
    // The interaction state: the Pullover struct's section
    // 17–19 fields, mirrored one-for-one (the subject
    // accessors below switch between the two records).
    bool idRequested;
    bool ticketIssued;
    bool impairRolled;
    int32_t impairBac;
    bool impairDrugs;
    int32_t questionIdx;
    bool breathDone;
    bool swabDone;
    bool friskFound;
    int32_t friskItem;
    uint32_t askMask;
    bool vehRecRolled;
    bool vehInsValid;
    bool vehRegValid;
    int32_t offenceIdx;
    uint32_t offenceMask;
    bool outPrev; // the section 27 mirror's edge state:
                  // ContactDriverOut's value last tick
    bool owned;   // a READ-ONLY bind (2026-10-21): the
                  // subject belongs to another live system
                  // (backup / callout / EMS / pursuit / tow
                  // responder). The menu opens on him —
                  // identity, Info and the read-only STP
                  // verbs live — but the Custody entry is
                  // inert (a claim would steal him from his
                  // owner). Resolved dynamically by
                  // ContactSubjectOwned: the flag arms the
                  // bind, the predicates + the absence of a
                  // custody entry decide it moment to moment.
};

enum StopEndWhy {
    kStopLetGo = 0,      // Pullover page End Stop (the original's menu release)
    kStopSirenOff = 1,   // deliberate siren off (L3), armed + debounced
    kStopLost = 2,       // target/driver gone: silent cleanup
    kStopAbandoned = 3,  // player drove away from the stop
    kStopDuty = 4,       // duty dropped mid-stop: silent cleanup
    kStopFled = 5,       // scenario roll: the driver fled (section 15)
    kStopTowed = 6,      // tow service took the car (section 20)
    kStopInsured = 7,    // insurance service took the car (section 20)
};

extern StopNatives g_sn;
extern Pullover g_stop;
extern MarkerPlace g_place;
extern ContactBind g_contact;
extern int32_t g_stopRightArmAt;
extern bool g_stopRightArmPed;
extern Vehicle g_stopRightArmVeh;
extern bool g_stopRightArmSolo;
extern bool g_stopOutMenuPrev;

int32_t TrafficStopMenuRowCount();
bool StopPedHolds();
bool StopRightArmHolds();
bool StopWalkupHolds();
bool StopActive();
void StopRemoveBlip(Blip& h);
bool StopPadJust(int32_t action);
void StopDriverName(const PersonaRec& p, StrBuf& out);
Vehicle SubjectVeh();
void StopBegin(Vehicle veh, Ped driver, Vehicle officerVeh, const char* via);
bool StopDriverOut();
void StopEnd(int32_t why);
void StopEnterParking(int32_t kind);
float StopPlaceAxis(int32_t idA, int32_t idB);
void StopServiceRequest(int32_t kind);
bool StopWalkupContext(Ped ped, bool ready);
float StopDist2D(Vector3 a, Vector3 b);
void StopLogCp(const char* line);
bool StopBlipSweepRemove(Blip h);
void StopLogTarget(char* line, int& len, int cap, const char* name, uint32_t model);
void StopLogStart(const char* name, uint32_t model, const char* via);
void StopLogAcquire(const char* name, uint32_t model);
void StopLogLost(const char* name, uint32_t model);
void StopLogEnd(const char* why, const char* name, uint32_t model);
void StopLogCp(const char* line);
void StopLogTicket(const char* name, uint32_t model, int32_t citations, int32_t offCount, int32_t total, const char* names);
void StopLogBac(char* line, int& len, int cap, int32_t bac);
void StopLogBreathalyzer(const char* name, uint32_t model, int32_t bac, int32_t code);
void StopLogDrugSwab(const char* name, uint32_t model, bool positive);
void StopLogFrisk(const char* name, uint32_t model, bool found, const char* item, bool firearmUnlicensed);
void StopLogVehSearch(const char* name, uint32_t model, const char* area, bool found, const char* item);
bool StopNearStopCar(Ped ped, bool ready);
void StopRollVehRecord();
void StopServiceTeardown();
Vehicle StopVehicleCandidate(Ped ped);
Vehicle StopAcquire(Vehicle officerVeh, Ped playerPed, Ped& outDriver);
void StopArrived();
void StopAskFeedTick();
void StopAskQuestion();
void StopBacText(int32_t bac, StrBuf& out);
void StopBreathalyzer();
bool StopCandidate(Vehicle officerVeh, Ped playerPed, Vehicle v, Ped& outDriver, float& outDist);
void StopCpTick(Ped ped, bool ready, int32_t now);
void StopDrawMarker();
void StopDrugSwab();
void StopFrisk();
void StopHardStop();
bool StopHornJust();
enum StopTicketOutcome : int32_t {
    kStopTicketNone = 0,    // no selected offence filed
    kStopTicketPartial = 1, // some, not all, filed
    kStopTicketAll = 2,     // every selected offence filed
};
// Scenario outcomes (section 15): the EV_SCENARIO journal's
// integer encoding (api.h) and the roll's return vocabulary —
// one outcome per Stopped arrival. 3 is the shoot outcome of
// the 2026-10-30 addition (its branch is carried by the
// stations.txt scenario line, not by a second journal value).
constexpr int32_t kScenarioComply = 0, kScenarioFleeVeh = 1,
                  kScenarioFleeFoot = 2, kScenarioShoot = 3;
// The shoot outcome's branches (the post-gate split draw's
// bands; ScenarioShootBranch below is the pure classifier).
constexpr int32_t kShootBranchCar = 0,     // fire while fleeing
                  kShootBranchFoot = 1,    // shoot, then flee
                  kShootBranchStandoff = 2; // aim and hold
// The post-gate split: ONE draw, three bands. The CAR share
// is the named constant StarkillerVv's correction 2 set the
// shape of (car fire is the MAIN branch, share > 50% — 0.3's
// behaviour is the model, LSPDFR 0.4.9's standard explicitly
// not followed); the foot-shoot band takes the next slice and
// the standoff takes the remainder.
constexpr int32_t kShootCarSharePct = 60;  // draw < 60: car
constexpr int32_t kShootFootSharePct = 20; // 60..79: foot;
                                           // 80..99: standoff
// The scenario structure's pure halves (section 15; the
// self-test drives these on synthetic inputs — flags and
// draws in, outcome out; the draws themselves are not
// testable and carry no checks):
//   ScenarioClassify — conditions before dice. The shoot
//     gate, as reconciled by the 2026-10-30 design addition:
//     carries ∧ (¬licensed ∨ wanted ∨ felony-warrant) -> the
//     shoot outcome (the felony-warrant leg reads the same
//     resolved wanted state — the stop resolves ONE wanted
//     state, so the classifier takes it once); wanted alone
//     -> flee by car (deterministic); anything else ->
//     kScenarioComply, meaning NO condition fired and the
//     residual draw decides (a licensed carrier on a clean
//     stop never shoots and never flees on the gate: the
//     gate needs its reason).
//   ScenarioResidualOutcome — the residual draw's bands
//     (per-mille: 24 car / 6 foot / rest comply — the 3%
//     total StarkillerVv set, INVENTED, see pullover.cpp).
//   ScenarioShootBranch — the post-gate split draw's bands.
// (The firearm traits themselves — carries and the licence —
// are persona seed derivations: PersonaSeedCarries /
// PersonaSeedFirearmLicensed, core.h, stamped onto the
// record by GeneratePersona's one pass.)
int32_t ScenarioClassify(bool wanted, bool carries,
                         bool licensed);
int32_t ScenarioResidualOutcome(int32_t draw);
int32_t ScenarioShootBranch(int32_t draw);
// The illegal-carry discovery decision (2026-10-30,
// IDCARD-AUDIT Item 2): the pure half of StopFrisk's
// truth-find branch — the find IS the subject's firearm
// (pat-table item 0) exactly when the persona carries, holds
// no valid firearm licence, and the frisk's shipped find
// roll succeeded. Knowledge only: the discovery files
// nothing, flags nothing, and writes nothing — the manual
// File Charge flow is untouched. The self-test drives the
// four-cell table on synthetic inputs.
bool FriskFirearmFind(int32_t carries, int32_t licensed,
                      bool rollSucceeded);
// The flee-exit gate (F5 remedy, 2026-10-30): the pure half
// of BOTH exit supervisors — the stop's flee-foot sequence
// (pullover.cpp) and the pursuit's bail-exit sequence
// (backup_pursuit.cpp). A scripted leave and a scripted flee
// can never be issued as a pair (a second script-task
// delivery flushes the first's still-queued event), so each
// supervisor issues the leave alone and asks this gate, per
// beat, what to do with the flee: wait while he is seated
// and the window is open; issue it when the exit is
// confirmed; issue it degraded when the window expires with
// him still seated (smart flee's own start then decides
// vehicle-vs-foot — it may choose vehicle escape, so the
// degraded issue is NOT a guaranteed foot flee); and stop,
// issuing nothing, when he is dead / gone or a custody
// entry claims him — custody outranks even a confirmed
// exit, so the flee is unreachable past a claim.
constexpr int32_t kExitGateWait = 0, kExitGateFlee = 1,
                  kExitGateFleeLate = 2, kExitGateStop = 3;
int32_t FleeExitGate(bool alive, bool custody, bool out,
                     int32_t elapsedMs, int32_t timeoutMs);
// The standoff's live predicate (the stopped hold's ped-form
// stand-still refresh stands down while it reads true — the
// standoff tick owns the driver's task) and the scenario
// machines' per-frame entry (PulloverTick calls it in every
// phase: the shoot-then-flee sequence outlives its stop by
// design, the standoff lives inside one).
bool StopStandoffActive();
void StopScenarioTick(Ped ped, bool ready, int32_t now);
// The pure half of StopIssueTicketCore's confirmation choice
// (G-09: driven by the filing tally only — the durable counter
// is the records layer's re-sync, never this function's
// arithmetic; the self-test exercises this matrix directly).
int32_t StopTicketClassify(int32_t selectedCount, int32_t filedCount);
void StopIssueTicketPed();
void StopIssueTicketRow(const char*& label, StrBuf& value);
void StopOffenceCycle(int32_t dir);
void StopOffenceRow(const char*& label, StrBuf& value);
bool StopPedContext(Ped ped, bool ready);
bool StopPedPageAvailable();
void StopPedTick(Ped ped, bool ready);
void StopReadoutRow(int32_t which, const char*& label, StrBuf& value);
void StopReissuePark();
void StopServiceTick(Ped ped, bool ready, int32_t now);
void StopToggleOffencePed();
void StopVehicleSoloTick(Ped ped, bool ready);
void StopVehicleTick(Ped ped, bool ready);
void StopRequestId();
bool StopWalkupGate(Ped ped, bool ready);
uint32_t SubjectLogModel();
bool SubjectOrderedOut();
Ped SubjectPed();
int32_t SubjectPersonaSlot();
void StopAskFeedPush(const char* text);
void StopBreathalyzerWindow();
void StopCpSetFollow(bool on);
void StopCpSetMimic(bool on);
void StopDrugSwabWindow();
uint32_t StopLogModel();
void StopOrderOut();
void StopPlaceBegin();
void StopRollImpairment();
