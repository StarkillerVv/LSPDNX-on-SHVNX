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
// Search/frisk find rates (extended scan X-6, 2026-11-14):
// the shipped flat rates stand for a clean persona; when
// the subject's persona carries contraband the same rolls
// are SEEDED by that truth and the find chance rises
// materially — frisk 25% -> 60% per press, vehicle search
// 20% -> 50% per compartment. (PC's rates are binary-only /
// UNVERIFIABLE; these are the LSPDNX seeded values.)
constexpr int32_t kFriskFindPct = 25;
constexpr int32_t kFriskFindPctSeeded = 60;
constexpr int32_t kSearchFindPctSeeded = 50;
// Frisk yield shape (DECISION 4, StarkillerVv's pick
// 2026-11-14; extended scan section 3): a frisk yields
// Stop The Ped's declared haul — 2..5 items, each drawn
// by tier at Red 15 / Yellow 30 / Green 55 (the tiers
// are the pat-down table's own sev classes) — instead of
// the shipped single 25% find roll. The rates above keep
// exactly one job: the illegal-carry discovery draw (the
// one binary find the verb still has). A persona carrying
// contraband (X-6) draws his haul at the shifted weights
// below — contraband's share of the haul rises from 45%
// of items to 75%.
constexpr int32_t kFriskTierRedPct = 15;    // clean persona
constexpr int32_t kFriskTierYellowPct = 30; // (Green = the rest)
constexpr int32_t kFriskTierRedPctSeeded = 40;    // carrier
constexpr int32_t kFriskTierYellowPctSeeded = 35; // (Green 25)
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
constexpr int32_t kTempActGoForward = 9;   // TEMPACT_GOFORWARD
// FIX11 (2026-11-14, S4-9 hold-horn): PC's CheckForceRedLightRun
// issues GoForwardStraight for 2000 ms. TEMPACT_GOFORWARD = 9 is
// dev_ng commands_vehicle.sch:323 (TEMPACTION enum); the game's
// own test scripts call it with 3000 ms (vehicle_test.sc:1223 /
// 1265 / 1402 / 1438). IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS
// (0x7f25db35334461e0, dev_ng commands_vehicle.sch:1301) is
// likewise called by the shipped scripts taxiLauncher.sc:1769
// and AM_TAXI.sc:7968.
constexpr int32_t kCpFastMs = 60;  // FIX11: the fast re-issue loop
constexpr int32_t kCpMarkMs = 700; // FIX11: the marker drive loop
constexpr float kWalkupRange = 3.0f; // officer <-> driver, metres

struct StopNatives {
    bool probed = false;
    bool park = false, tempAct = false, clearTasks = false;
    bool keepTask = false, blockEvents = false, fwdSpeed = false;
    bool sirenOn = false, sirenAudioOn = false, closestVeh = false;
    bool drawMarker = false, offset = false;
    bool blipAdd = false, blipColour = false, blipScale = false;
    bool blipSprite = false, blipGetSprite = false; // SET_BLIP_SPRITE /
                          // GET_BLIP_SPRITE (blip variety, 2026-11-14)
    bool blipRemove = false, blipExists = false, pedDone = false,
         vehDone = false;
    bool blipArm = false; // SET_THIS_SCRIPT_CAN_REMOVE_BLIPS_
                          // CREATED_BY_ANY_SCRIPT (2026-11-14)
    // Custom Pullover layer (section 12).
    bool followTask = false, driveToCoord = false, setHeading = false;
    // FIX11 (S4-9): the hold-horn red-light run + the stop's
    // door lock. IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS
    // 0x7f25db35334461e0 (dev_ng commands_vehicle.sch:1301;
    // called by the shipped scripts taxiLauncher.sc:1769 and
    // AM_TAXI.sc:7968); SET_VEHICLE_DOORS_LOCKED
    // 0x3b2646b62e7bbe11 (dev_ng commands_vehicle.sch:1693;
    // the duty-car lock in menu.cpp already writes it, and
    // MG uses it in submenus_all.sch:1371/1373 and
    // util_vehicle_catalog.sch:973); the readback
    // GET_VEHICLE_DOOR_LOCK_STATUS 0xa09765d2ade13cae
    // (dev_ng commands_vehicle.sch:1774) is likewise already
    // probed by the duty-car lock. followTask stays probed
    // (the follow task is issued in a different shape now,
    // but the probe table keeps the hash).
    bool stoppedAtLights = false, doorsLocked = false,
         doorLockStatus = false;
    bool groundZ = false, blipCoord = false;
    // Scenario roll (section 15).
    bool driveWander = false, smartFlee = false, leaveVeh = false;
    bool randomInt = false;
    // Shoot outcome (section 15, the 2026-10-30 addition).
    bool giveWeapon = false, shootAt = false, aimGun = false;
    bool combatPed = false, isShooting = false,
         damagedByWeapon = false, dmgClear = false;
    // Walk-up prompt (section 17). The help-text pair
    // (BEGIN/END_TEXT_COMMAND_DISPLAY_HELP) is GONE
    // (2026-11-15, helptext inventory D2): the game's own
    // help bar is dead — zero call sites — and the flags
    // those probes wrote were never read anywhere. The
    // CornerHint "Speak with driver" prompt is a different
    // prompt and still stands.
    // Stop The Ped (section 18): the ordered-out driver's hold.
    bool standStill = false;
    // Vehicle services (section 20): the responder spawn + tow
    // handover. CREATE_VEHICLE / DELETE_VEHICLE / ground / mission
    // ride the phase-2 table (g_p2n), as the garage's do.
    bool createPedIn = false, attachTow = false;
    bool nodeHead = false; // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING
                           // (the service watchdog's relocate)
    // Batch 2 (BF2): the stop subjects' new vocabulary — the
    // hashes were verified in dev_ng and are already probed
    // by the callouts' set (g_con: wanderArea / playAnim /
    // reqDict) and custody's set (g_cun: goToEnt / enterVeh),
    // re-probed here so the stop system gates on its own set:
    //   TASK_WANDER_IN_AREA 0x5315f7ac22dc95f1
    //     (commands_task.sch:1436)
    //   TASK_PLAY_ANIM 0x49d97b076e3590ac
    //     (commands_task.sch:1577)
    //   REQUEST_ANIM_DICT 0x8fb472886552d737
    //     (commands_streaming.sch:102)
    //   IS_ENTITY_PLAYING_ANIM 0xfcf559c8631abed7
    //     (commands_entity.sch:452)
    //   TASK_GO_TO_ENTITY 0xc149e50fbb27dd70
    //     (commands_task.sch:1321)
    //   TASK_ENTER_VEHICLE 0xb486640392ec50bb
    //     (commands_task.sch:1881)
    bool wanderArea = false, playAnim = false, reqDict = false;
    bool isPlayingAnim = false, goToEnt = false, enterVeh = false;
    // TASK_WARP_PED_INTO_VEHICLE 0x73a521eac1ef5c1b
    // (commands_task.sch:2239) — the walk-back's hard-
    // deadline fallback, CustodyPlace's own shape.
    bool warpIn = false;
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
    // FIX11 (S4-9): the fast re-issue clock (60 ms follow/mimic
    // loops), the marker drive clock (700 ms), and the stop's
    // door-lock state (LockPlayerDoors: the tracked vehicle, the
    // last written state, the readback assert clock, the 500 ms
    // evaluation clock). markWarned = the "Stay close" warning
    // fired for the current marker send; hornRunUntil = the
    // red-light run maneuver's end (0 = no maneuver).
    int32_t cpFastAt;
    int32_t cpMarkAt;
    int32_t lockAt;
    int32_t lockHeld;    // 0 unknown, 1 unlocked, 2 locked
    int32_t lockAssertAt;
    Vehicle lockVeh;
    bool markWarned;
    int32_t hornRunUntil;
    int32_t offStillChecks; // consecutive officer-still samples
    // FIX11: the formation capture (mimicOffX/mimicOffY/mimicForm/
    // mimicSideLeft) is DELETED — PC's MimicMe has no captured
    // offset; the chase-ahead point is computed live every 60 ms
    // from the officer vehicle's front. The Mimic Side row is
    // deleted with it (the store field mimicSide stays; the value
    // is vestigial — the store format must not change).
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
    // Batch 2 (BF2, B-4): the scenario roll is PENDING, not
    // spent — set at each arrival at Stopped (StopArrived /
    // StopHardStop) and cleared the first tick the officer
    // reaches the window on foot (PulloverTick's walk-up
    // hook), when the roll runs. A stop that never gets a
    // walk-up ends unrolled: the roll resolves in front of
    // the officer, never at the park.
    bool scenarioPending;
    // SF-2 (stops audit F-11): the roll has RUN this stop —
    // set by StopScenarioRoll itself, and only when the roll
    // read a READY persona (TS-P4 C-2). Arrivals arm
    // scenarioPending only while this stands false, so the
    // encounter's dice are rolled once per encounter: the
    // re-arm used to re-draw the invented residual 3% at
    // every reposition (≈8.7% by the third roll, ≈14% by
    // the fifth), taxing exactly the drivers already judged
    // compliant. Zeroed at StopBegin and in StopEnd's zero
    // block beside scenarioPending.
    bool scenarioRolled;
    // Passenger persona joins (extended scan X-13,
    // 2026-11-14): the occupant set is latched ONCE, at the
    // stop's first arrival at Stopped (the persona count's
    // own moment) — the peds in passenger seats 0..2 (front
    // + the two rear seats, the search page's compartment
    // model) each resolve a persona slot through the same
    // ensure path as the driver. v1 READS the joins only:
    // the Info pages' occupant rows show each passenger's
    // ID / licence / wanted behind the stop's Request ID
    // reveal, so a wanted passenger is known at the window
    // before anyone is ordered out. A full pool leaves a
    // slot -1 and that passenger simply has no join — the
    // driver's own unlinked-stop discipline.
    Ped occupantPed[3];     // the latched passenger peds
    int32_t occupantSlot[3]; // their persona slots, -1 = none
    int32_t occupantSeat[3]; // the seat each was latched from
                             // (Batch 2, BF2 B-5: the hold's
                             // per-occupant refresh reads the
                             // seat, never the latch order —
                             // seat 0 empty and seat 1 taken
                             // do not share an index)
    int32_t occupantCount;  // latched occupants (0..3)
    bool occupantsLatched;  // the set is frozen for this stop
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
    bool testRefused;  // the breath attempt failed to
                       // provide (the persona's refusal
                       // trait): no reading exists at this
                       // stop, and the picker's fail-to-
                       // provide row detects off this latch
    bool friskFound;   // a frisk haul at this stop held
                       // contraband (Red/Yellow) and latched
    int32_t friskCount; // DECISION 4: the latched haul's size
    int32_t friskItems[5]; // and its item indices (2..5 items,
                           // the pat-down table)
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
    // FIX11: the D-pad step repeat clocks (one per direction —
    // the tree's own NavStep shape: just-pressed, then 280 ms
    // initial hold, then 70 ms repeat; PC's marker loop runs
    // at 70 ms).
    int32_t nextUp, nextDown, nextLeft, nextRight;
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
    bool testRefused;
    bool friskFound;
    int32_t friskCount;
    int32_t friskItems[5];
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
// Blip variety (2026-11-14, docs/BLIP-VARIETY-PROPOSAL.md):
// the shared sprite setter for every restyled/new blip family.
// Sets the sprite through the g_sn probe and, the FIRST time a
// given sprite id is applied in the session, reads it back with
// GET_BLIP_SPRITE and logs one line (`blip sprite <id> ok`, or
// the mismatch with the read value) — the station keeper's
// sprite-60 proof pattern, generalised. BlipVerifySprite is the
// readback half alone, for sites whose set rides another probe
// set (the checkpoint's station-probe path).
void BlipSetSprite(Blip b, int32_t sprite);
void BlipVerifySprite(Blip b, int32_t sprite);
bool StopPadJust(int32_t action);
void StopDriverName(const PersonaRec& p, StrBuf& out);
Vehicle SubjectVeh();
void StopBegin(Vehicle veh, Ped driver, Vehicle officerVeh, const char* via);
bool StopDriverOut();
void StopEnd(int32_t why);
void StopEnterParking(int32_t kind);
void StopServiceRequest(int32_t kind);
float StopPlaceAxis(int32_t idA, int32_t idB);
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
// The callout lines' own ring (duty.cpp): CalloutLogCp is
// StopLogCp's shape on a separate ring, so a manager session's
// per-start lines survive the Pullover ring's churn.
void CalloutLogCp(const char* line);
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
// The horn HELD (same four-variant read as StopHornJust,
// control 86: groups 0 + 2, normal + disabled): the tone
// section's L3 hold/release edge reads it — one reader of
// the physical L3, the game still owns the control.
bool StopHornDown();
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
// DECISION 4's pure halves (the frisk yield shape above):
//   FriskTierForDraw — one item's tier from a 0..99 draw:
//     0 Red, 1 Yellow, 2 Green (the pat-down table's sev
//     numbering), at the clean or carrier weights by the
//     subject's contraband truth.
//   FriskHaulCount — the haul size from a 0..3 draw:
//     2 + draw (2..5 items); out-of-range draws clamp.
//   FriskTablePartitionOk — the draw's tier ranges ARE
//     the shipped table's sev partition (Red [0,19),
//     Yellow [19,35), Green [35,63) — kClPatDrawCount is
//     the Red+Yellow boundary): read off the table itself,
//     so a future table edit that moves a boundary fails
//     the boot battery instead of skewing the tiers.
// The self-test drives all three on synthetic inputs.
int32_t FriskTierForDraw(int32_t draw, bool carrier);
int32_t FriskHaulCount(int32_t draw);
bool FriskTablePartitionOk();
// X-13's presentation decision, pure: a latched occupant's
// record may be shown at the window exactly when his join
// still validates — slot linked, record used, generated
// (ready), and the record's ped still the latched ped
// (Gate D: since 2026-10-28 a slot can be reclaimed once
// its ped no longer exists, so the check is load-bearing).
// The self-test drives the table on synthetic inputs.
bool StopOccupantRevealable(bool slotLinked, bool recUsed,
                            bool recReady, int32_t recPed,
                            int32_t ped);
// The Info pages' occupant rows: how many latched
// occupants the CURRENT readout subject carries (the
// stop's, when the subject is the stop; a contact subject
// has none). Rows 7.. of StopReadoutRow render them.
int32_t StopOccupantRowCount();
// X-9's read half (extended scan P4 F-2): seed the stop's
// vehicle-search fields from the plate-keyed session
// memory at StopBegin, so a car searched standalone
// arrives at its stop already searched (and a coupled
// search's marks, written through by VehSearchMark, meet
// the next encounter). Implemented in ped_menus.cpp with
// the memory it owns.
void VehSearchMemSeedStop();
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
// Batch 2 (BF2): the walk-back's shared numbers (PC's
// LSPDFR+ PedBackIntoVehicleLogic: navmesh walk 1.45f,
// 10,000 ms to the car, re-seat 6,000 ms; the hard
// deadline is the CustodyPlace shape, one extra window).
// The stop's walk-back machine (pullover.cpp) and the
// custody release's walk-back state (custody.cpp) both
// read these — one set of numbers, two owners.
constexpr int32_t kWalkBackWalkMs = 10000;
constexpr int32_t kWalkBackEnterMs = 6000;
constexpr float kWalkBackSpeed = 1.45f;
constexpr float kWalkBackArriveM = 2.0f;
constexpr float kWalkBackRangeM = 25.0f;
// Batch 2 (BF2, B-16): the seated driver's looping idle —
// pure. Sober: the taxi driver's lean toward the window,
// oddjobs@taxi@driver / leanover_idle, AF_LOOPING —
// taxiService.sc:2969-2970 (a seated driver, gated on
// IS_PED_SITTING_IN_VEHICLE). Drunk: the drunk driver's
// seated idle, random@drunk_driver_2 / driver_idle_m,
// AF_LOOPING — re_drunkdriver.sc:217-219 (the game's own
// IS_ENTITY_PLAYING_ANIM check on the player ped while
// drunk driving; the TASK_PLAY_ANIM form is the same
// file's :2430, commented-out there). Both flags = 1.
bool StopSeatedAnimFor(bool drunk, const char*& dict,
                       const char*& clip, int32_t& flags);
// Batch 2 (BF2, B-15): the walk-back gate — pure: the
// vehicle must exist, the man must be out of any vehicle
// and on foot, nobody may own him (custody) or be aiming
// at him (standoff), and he must stand within 25 m of his
// car (PC's PedBackIntoVehicleLogic bound, LSPDFR+).
bool StopWalkBackApplies(bool vehOk, bool out, bool custody,
                         bool standoff, float distM);
// Batch 2 (BF2, B-15): the re-seat's free-seat pick — pure:
// the first free seat in driver-first order (-1, 0, 1, 2),
// or -2 when every seat is taken. The four bools are "this
// seat is free" in that order.
int32_t StopWalkBackSeatFor(bool drvFree, bool frontFree,
                            bool rearLFree, bool rearRFree);
// Batch 2 (BF2, B-24): the shoot-foot sequence's stage-0
// decision — pure. 0 = fire (he is out and there is
// someone to shoot at), 1 = hold one more exit window
// (still seated, first window spent), 2 = flee now
// (still seated on the second window, or out with nobody
// to shoot at).
constexpr int32_t kShootFootDecideFire = 0,
                  kShootFootDecideRetry = 1,
                  kShootFootDecideFlee = 2;
int32_t StopShootFootStage0(bool out, bool shootReady,
                            bool retried);
// Batch 2 (BF2): the walk-back machine's per-frame entry
// (PulloverTick calls it in every phase, beside the
// scenario machines — the machine outlives its stop by
// design) and the seized-vehicle wander's entry + arm
// (StopServiceHandover arms it before the coupled StopEnd
// zeroes the latched set).
void StopWalkBackTick(int32_t now);
void StopSeizeTick(int32_t now);
void StopSeizeWander(Vehicle car);
// Batch 2 (BF2, B-16): the stopped hold's seated task —
// the driver's looping idle anim (temp-action fallback
// when no anim can play). Issued from the hold refresh
// and the hard-stop arrival alike.
void StopSeatedHoldTask(Ped drv, Vehicle veh);
// Mimic catch-up (§2, EXTFIX-B6): the pure threshold decision
// of StopCpTick's catch-up — a mimicking car is relocated to
// the officer's vicinity when its separation from the officer
// vehicle exceeds PC's 45 m (Custom Pullover's follow/mimic
// loops teleport at the same bound). Strictly greater: at
// exactly 45 m the shipped mimic still owns the car.
bool MimicCatchupDue(float sep);
// FIX11 (S4-9): the pure helpers — each pinned in
// selftest.cpp's PHASE3 section; the StopCpSet* actuation
// lives in pullover.cpp.
// The walk-back arm's end predicate: the ends that release a
// man on foot (letgo, siren-off, abandoned, duty) arm it for
// an ordered-out driver; a fled / towed / lost driver never
// walks back. (The distance/custody/standoff gates stay in
// StopWalkBackApplies — this is only the end-reason half, the
// BF2 gate's first bracket, extracted so the Order Out return
// leg proves it arms from the same predicate.)
bool StopWalkBackArmEnd(int32_t why, bool orderedOut);
// Follow speed: PC's FollowMe loop — the officer's speed,
// clamped 6.5..17 m/s, and 17 m/s whenever the gap exceeds
// 21 m. (The gap is the officer vehicle <-> stop vehicle
// distance, the stop's own 2-D measure; PC uses the 3-D
// Vector3 distance — same numbers on flat ground.)
float StopFollowSpeedFor(float offSpd, float gapM);
// Mimic chase point: PC's MimicMe modifier — the suspect's
// length x 3.95, clamped 20..34 m ahead of the officer.
float StopMimicTargetDist(float lenM);
// Mimic speed: the officer's speed + 4, clamped 10..20 m/s.
float StopMimicSpeedFor(float offSpd);
// Marker done: PC's "< 1.5 m" arrival (his checkpoint is done
// when the driver is inside it).
bool StopMarkerDone(float distM);
// The follow/mimic engage gate: the stop car must exist, the
// driver must be seated in it, and it must be stopped (PC's
// four mechanical checks — IsStoppedAtTrafficLights aside,
// the stop's own latch already identifies the car, so the
// 10 m-behind / 8 m-ahead proximity checks are NOT ported
// as geometry gates: the suspect sits ~5-10 m AHEAD of the
// officer, ~20 m from the rear-10 point, so a literal port
// would refuse Follow in the normal stop geometry).
bool StopFollowSafetyOk(bool vehOk, bool driverSeated, float vehSpeed);
// LockPlayerDoors' desired state: in the car, speed > 4 m/s
// locks and < 0.2 m/s unlocks; on foot, distance > 5.2 m
// locks and < 3.5 m unlocks; between the bounds the held
// state stands. 0 = unknown held state (no write yet).
int32_t StopLockDesired(bool inVeh, float speedM, float distM,
                        int32_t held);
// The marker's D-pad step: 1 m in the officer's frame —
// dir 0 forward (Up), 1 back (Down), 2 left, 3 right.
bool StopPlaceStepOffset(int32_t dir, float fx, float fy,
                         float& ox, float& oy);
// The standoff's live predicate (the stopped hold's ped-form
// stand-still refresh stands down while it reads true — the
// standoff tick owns the driver's task) and the scenario
// machines' per-frame entry (PulloverTick calls it in every
// phase: the shoot-then-flee sequence outlives its stop by
// design, the standoff lives inside one).
bool StopStandoffActive();
void StopScenarioTick(Ped ped, bool ready, int32_t now);
// The scenario roll itself (section 15): armed at each
// arrival at Stopped, run at the walk-up (PulloverTick's
// hook, Batch 2 BF2 B-4). Returns true when the arrival was
// consumed (a flee funnel ran, or a standoff began).
bool StopScenarioRoll();
// The pure half of StopIssueTicketCore's confirmation choice
// (G-09: driven by the filing tally only — the durable counter
// is the records layer's re-sync, never this function's
// arithmetic; the self-test exercises this matrix directly).
int32_t StopTicketClassify(int32_t selectedCount, int32_t filedCount);
// G-D3: the offence table's licence-state coverage pin
// (the Revoked row detects state 5; no other row claims it).
bool StopOffencesSelfTest();
void StopIssueTicketPed();
void StopIssueTicketRow(const char*& label, StrBuf& value);
void StopOffenceCycle(int32_t dir);
void StopOffenceRow(const char*& label, StrBuf& value);
bool StopPedContext(Ped ped, bool ready);
bool StopSeatedCustodyContext(Ped ped, bool ready);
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
