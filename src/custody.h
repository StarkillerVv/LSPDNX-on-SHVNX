#pragma once
// Custody declarations (extracted from core.h, LSPDNX Phase 2
// step 6a): custody entries/booking/transport state types, the
// CustState machine enum, the custody externs and prototypes.
// Definitions: custody.cpp + core.cpp (state storage).

constexpr int32_t kCustodyCap = 4;
constexpr int32_t kCustodyPedType = 4; // dev_ng PEDTYPE_CIVMALE

bool CustodySelfTest();                     // arrests pack/unpack roundtrip
bool CustodyDropsSelfTest();                // dropoff table + nearest math
bool CustodyModelSelfTest();                // transport model choice
bool CustodyTransportSelfTest();            // transport reliability shape
bool CustodyBusSelfTest();                  // bus table + seat map + escort resolution
bool CustodyPresentSelfTest();              // presentation constants + S2 shape
bool CustodyPostureSelfTest();              // posture gate matrix + anim table
bool CustodyHolds();

struct CustodyNatives {
    bool probed = false;
    bool handcuffs = false, handsUp = false, enterVeh = false,
         warpIn = false;
    bool ragdoll = false, canRagdoll = false;
    // CF-8 (CC-F14): IS_PED_RAGDOLL — the tackle
    // completion's "when he is back up" read.
    bool isRagdoll = false;
    bool fadeOut = false, fadeIn = false, fadedOut = false;
    bool blipRoute = false, blipFlashes = false;
    bool relAdd = false, relBetween = false, relGet = false;
    bool createPed = false, vehFixed = false, vehDirt = false;
    bool freeze = false, goToEnt = false, fleeing = false,
         turnFace = false;
    bool taskActive = false, updHandsUp = false, playAnim = false,
         reqDict = false, hasDict = false, playingAnim = false;
    bool attach = false, detach = false, attachedTo = false,
         followOffset = false, createObj = false, deleteObj = false,
         pedMale = false;
    bool nodeHead = false, delPed = false;
    // Transport options 1+2 (2026-10-29): the escort walk-to-
    // coord primitive and the bus seat-count read.
    bool goToCoord = false, maxPass = false;
    // Cuffed-kneel layer (adopted 2026-11-14): STOP_ANIM_TASK,
    // the layer's removal route.
    bool stopAnim = false;
};

struct CustodyEntry {
    Ped ped;
    int32_t state;
    int32_t base; // kCustDetained or kCustArrested
    int32_t personaSlot;
    uint32_t seed;
    int32_t gender;
    Vehicle veh;
    int32_t seat;
    // Batch 2 (BF2, B-15): the walk-back's own vehicle — the
    // car the ped was in when he was claimed (never the
    // officer's car), else the live stop's car when he is
    // its driver; 0 when he had no car to walk back to.
    // walkStage walks the release's walk-back (0 walk, 1
    // enter, 2 release — the stop machine's stages, on this
    // entry's own clock).
    Vehicle originVeh;
    int32_t walkStage;
    int32_t relGroup; // captured at claim, restored at release
    Blip blip;        // the held ped's yellow flashing blip
    int32_t at;       // state deadline (entering / tackled)
    int32_t holdAt;   // hold refresh cadence
    Object cuffsProp; // the attached cuffs prop (0 = none)
    int32_t presented; // arrested package applied (S3)
    int32_t cuffed;    // the cuff DECISION (cuff round): 1 =
                       // the package is wanted on this entry.
                       // Set by every arrest claim, cleared
                       // ONLY by the Cuff/Uncuff verb (or the
                       // entry's terminal clear) — no custody
                       // transition decides it on its own
    int32_t pairAt;    // cuffing-pair start (arrest leg)
    int32_t animAt;    // arrest-leg start (dict/prop deadlines)
    int32_t pflags;    // kPres* bits
    int32_t watch;     // movement watchdog miss count
    int32_t poseFix;   // cuffed-pose repairs spent in the
                       // current loss episode (lifecycle
                       // fix, 2026-11-14): reset when the
                       // pose is seen playing, when a fresh
                       // presentation is issued, and at the
                       // claim / strip / clear resets
    // Posture (prep 7 — kneel / sit / get up orders):
    // presentation over a standing entry alone; posture is
    // kPostureStanding unless an order set it. postureStage
    // walks 0 issuing, 1 verified holding, 2 rising (get-up
    // clip issued), 3 rising (get-up dict still streaming);
    // postureAt is the current stage's deadline. Every
    // movement verb clears posture before its own task
    // issuance; CustodyToStanding clears it on every return
    // to the standing base; a seated entry is never postured
    // (Place clears before he enters, Take Out's settle
    // lands through CustodyToStanding).
    int32_t posture;
    int32_t postureAt;
    int32_t postureStage;
};

struct CustodyBooking {
    int32_t stage;
    int32_t mode;
    int32_t at;
    int32_t idx;
    int32_t drop;
    Ped guard;
    Ped prisoner;
    Vehicle veh;
    int32_t cleanAt;
    Ped cellPeds[4];
    int32_t cellNext;
};

struct CustodyTransport {
    int32_t stage;
    int32_t at;
    int32_t retried2; // delivery relocate used
    int32_t step;     // walkup sub-step
    Vehicle veh;
    Ped driver;
    uint32_t vehModel;
    uint32_t drvModel;
    int32_t drop;
    int32_t count;
    // Options 1+2 (2026-10-29, prep §2.6/§3.6): the machine's
    // arrays are sized 8 while the batch itself is capped by
    // the live custody registry (kCustodyCap = 4, decision
    // D1(a)) and by the bus's runtime seat read.
    int32_t idx[8];
    Ped ped[8];
    int32_t seatOf[8]; // assigned vehicle seat per prisoner
    int32_t loading;
    float destX, destY, destZ;
    Blip blip;    // the unit's map blip (spawn -> job end)
    int32_t etaDone; // the dispatch ETA line has posted
    float wdBest;    // watchdog: best enroute distance so far
    int32_t wdAt;    // watchdog: last material-progress time
    int32_t reroutes;   // watchdog: re-routes used this job
    int32_t wdFallback; // watchdog: fallback spawn used
    float spawnX, spawnY, spawnZ, spawnH; // re-route spawn point
    int32_t spawnSet;                     // spawn point stands
    // Option 1 (prison bus): kind + origin + capacity + the
    // §2.3 scene anchor (the committing prisoner's position
    // at job creation; joins are judged against it).
    int32_t bus;        // 0 = van (today), 1 = prison bus
    int32_t busStation; // index into kStationBus, -1 for a van
    int32_t seats;      // runtime passenger read (bus); 2 van
    float sceneX, sceneY; // the §2.3 anchor
    // Option 2 (escorted handoff): the bus carries a second
    // crew ped (the escort officer; 0 on a van job, where the
    // driver escorts — PtxEscort() resolves the chain's ped).
    Ped escort;
    int32_t escStep;    // escort sub-leg step
    int32_t escAt;      // escort sub-leg absolute deadline
    int32_t escSampleAt; // progress sampler: last progress time
    float escLastD;     // progress sampler: best distance so far
    int32_t escRetried; // follow re-issue spent, per prisoner
    int32_t holding;    // the escort has the prisoner (follow)
    int32_t escNext;    // next 500 ms follow-watchdog sample
    int32_t escMiss;    // consecutive still+behind samples
    int32_t escSeat;    // the bus escort's return seat
    int32_t escFromCar; // current prisoner is a §3.2 collection
    // Batch 2 (BF6, B-8): the delivery walk-out — booked
    // prisoners awaiting / on the walk from the van to the
    // dropoff point. Set at delivery (before count is
    // zeroed); > 0 also flags the re-enter legs that the
    // delivery already happened, so they enter Depart
    // instead of driving back to the dropoff. A job
    // delivers at most once.
    int32_t deliverN;
};

enum CustState : int32_t {
    kCustFree = 0,
    kCustDetained = 1,  // detained (not arrested): hands up,
                        // no cuffs, no record — release or
                        // arrest are the only ways out
    kCustArrested = 2,  // cuffed, standing
    kCustHeld = 3,      // grabbed: escorted at the officer
    kCustFollow = 4,    // walking after the officer, un-held
    kCustEntering = 5,  // walking to a car door (place)
    kCustSeated = 6,    // seated in veh/seat
    kCustTransport = 7, // owned by the transport machine
    kCustTackled = 8,   // on the ground: arrest completes
                        // when he is back up
    kCustReleasing = 9, // leaving a vehicle on release
    kCustExiting = 10,  // leaving a vehicle on take-out
                        // (custody kept: settles back to
                        // his on-foot base state)
    kCustWalkBack = 11, // Batch 2 (BF2, B-15): walking back
                        // to his own vehicle on release
                        // (the stop walk-back's loop, on
                        // this entry's clock)
};

// Posture (prep 7): the on-foot ordered-down postures. The
// rising phases are a stage, not a posture — while he rises
// the entry still names the posture he rises FROM, which is
// what picks the get-up clip.
enum CustPosture : int32_t {
    kPostureStanding = 0,
    kPostureKneel = 1,
    kPostureSit = 2,
};

// The posture gate (prep 7, pure): which refusal, if any, a
// kneel / sit / get up order meets for an entry state. The
// orders land only on the two standing states — posture is
// on-foot presentation; seated and entering name the
// vehicle refusal, transport its own, and every moving or
// transitional state the unavailable refusal.
enum CustPostureGate : int32_t {
    kPostureGateOk = 0,
    kPostureGateNoEntry = 1,
    kPostureGateVehicle = 2,
    kPostureGateTransport = 3,
    kPostureGateBusy = 4,
};
int32_t CustodyPostureGate(int32_t hasEntry, int32_t state);

bool CustodyHasEntry(Ped ped);
// CF-2 (custody audit CC-F2): the last-booking stamp —
// {seed, game-timer ms} of the most recent booking that
// WROTE, written inside CustodyBookRecord (all three modes)
// and read by the F-1 Prison Transport end poll: entry-gone
// ends that scene as an arrest only when the stamp names
// the scene's prisoner at or after the scene's claim. (The
// EV_BOOKED journal entry cannot carry this: it is a
// 32-slot ring with no per-consumer cursor — a poll that
// must not miss its event cannot ride it, CC-P4 §2b.)
uint32_t CustodyLastBookedSeed();
int32_t CustodyLastBookedAt();
// The vehicle a ped's custody entry has him SEATED in
// (kCustSeated, live handle), or false — the menu-range
// measure for a seated prisoner is his car, not his seat.
bool CustodySeatedVehicle(Ped ped, Vehicle& vehOut);
int32_t CustodyMenuRowCount();

extern CustodyNatives g_cun;
extern CustodyEntry g_custody[kCustodyCap];
extern CustodyBooking g_book;
extern CustodyTransport g_ptx;
int32_t CustodyClaim(Ped ped, int32_t base);
// G-13 (2026-10-28 gameplay audit): the outcome of asking
// custody to make an EXISTING entry arrested. The claim
// sites (the callout Arrest verb, the pursuit claim and the
// pursuit tick's custody gate) may only report an arrest
// when the entry itself is arrested — a merely detained
// entry upgrades in place through CustodyArrest's own
// detained→arrested path (CustodyUpgradeArrest), an entry
// already arrested stands as-is, and an entry in the
// transport / tackled bookkeeping refuses for now.
enum CustodyArrestOutcome : int32_t {
    kCustArrestNoEntry = 0,  // no entry for the ped
    kCustArrestUpgraded = 1, // detained entry upgraded in
                             // place (EV_ARRESTED pushed)
    kCustArrestAlready = 2,  // entry already arrested;
                             // untouched, no second event
    kCustArrestBlocked = 3,  // entry in transport / tackled
                             // state; untouched
};
// The pure half of the upgrade decision (base/state only —
// the self-test exercises this matrix directly).
int32_t CustodyArrestClassify(int32_t base, int32_t state);
// Upgrade the ped's existing detained entry to arrested,
// exactly as CustodyArrest's upgrade path does (same tail:
// base, cuff decision, presentation, EV_ARRESTED, feed,
// log). Returns a CustodyArrestOutcome. No entry is created
// here — claiming stays with the claim sites.
int32_t CustodyUpgradeArrest(Ped ped, Ped officer);
// Batch 2 (BF5, B-11): the stop-side "Arrest (Contraband)"
// verb — the K9 search's contraband find files the arrest
// through the stop's own custody path (CustodyClaim /
// CustodyUpgradeArrest / CustodyApplyArrest), NOT the
// callout system's variant-22 "Arrest (Contraband)" row
// (callouts.cpp:4906), which belongs to the K9 Backup
// Required scene and stays there. The gates are the menu
// verb's own: on duty, the officer on foot within the
// custody verb range (CustodyVerbContext), the behaviour
// fix 1 A2 gate. PC side is PC-UNKNOWN (binary), so this
// is StarkillerVv's design call on LSPDNX-internal
// grounds, not a PC diff. Returns 1 landed, 0 terminal
// refusal (no subject, already arrested, gated, blocked),
// -1 retryable refusal (officer out of verb range, or the
// custody table full). `first` gates the refusal feed
// lines: the K9 retry calls with first=false so the
// return-leg retry window does not spam the feed.
int32_t CustodyArrestContraband(Ped subject, bool first);
void CustodyFeedName(const char* verb, const CustodyEntry* e, Ped ped);
void CustodyLog(const char* kind, const CustodyEntry* e, Ped ped);
void CustodyTick();
bool CustodyTransportBusy();
void ProbeCustodyNatives();
extern Blip g_custodyRouteBlip;

int32_t CustodyCellsContext(Ped officer);
// G-02: read-only exposure of the seated booking confirm's
// liveness for HeadlightTick's gate — true exactly on the
// frames CustodyTick will read a D-pad Right press as the
// dropoff hand-over confirm. A pure query over custody
// state: writes and consumes nothing.
bool CustodyBookingConfirmLive(Ped officer);
Ped CustodyHeldPed();
bool CustodyPedBusy(Ped ped);
Ped CustodySubjectPed(float range);
bool CustodyTackleContext(Ped officer, Ped& tgtOut);

void CustodyMenuActivateRow(int32_t row);
void CustodyMenuFooter(StrBuf& out);
void CustodyMenuRow(int32_t row, const char*& label, StrBuf& value);
bool CustodyPageAvailable();
