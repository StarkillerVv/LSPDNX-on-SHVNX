#pragma once
// Backup / pursuit / vehicle-services declarations (extracted
// from core.h, LSPDNX Phase 2 step 6f): the service machine
// type + stage enum, the backup/pursuit store data types and
// pack prototypes, the pursuit log state, externs and the
// Backup*/Pursuit*/Svc* prototypes. BackupStore and
// PursuitStore (in-class bodies) are position-pinned and stay
// in core.h; forward declarations live here for their externs.
// The archetype data lives in backup_tables.h. Definitions:
// backup_pursuit.cpp + core.cpp (state storage).

struct BackupStore;
struct PursuitStore;

constexpr uint32_t kSvcDriverModel = 0x59511A6Cu;  // "s_m_m_trucker_01"
constexpr uint32_t kSvcTowModel = 0xB12314E0u;    // "towtruck"
constexpr uint32_t kStoreTagBackup = 0x4C585042u;   // LXP11
constexpr uint32_t kStoreTagPursuit = 0x4C585043u;  // LXP12

struct VehicleService {
    int32_t stage;
    int32_t kind; // 1 tow, 2 insurance
    Vehicle veh;  // the responder
    Ped driver;   // its driver
    uint32_t model;
    int32_t at;
    Vehicle target; // the car being serviced: the stop car for
                    // a coupled call, the Vehicle page's bound
                    // car for a standalone one (section 20
                    // addendum) — captured at request, because
                    // the handover may outlive the context that
                    // named it
    bool coupled;   // the call belongs to the live stop: its
                    // handover ends the stop, and StopEnd's
                    // teardown owns an in-flight call. A
                    // standalone call is no stop's to tear down.
    float destX; // the handover point, behind the target car
    float destY;
    float destZ;
    float wdBest;  // watchdog: best enroute distance so far
    int32_t wdAt;  // watchdog: last material-progress time
    int32_t reloc; // watchdog: relocates used this call
                   // (kSvcMaxReloc node relocates, then one
                   // fallback placement at the car itself)
    Blip blip;     // blip variety N1 (2026-11-14): the
                   // responder's trade-icon mark, from spawn
                   // to the handover (arrival); StopServiceReset
                   // is the failsafe removal on every exit
};

enum SvcStage : int32_t {
    kSvcNone = 0,
    kSvcLoad = 1,    // models streaming in (g_svc.at = deadline)
    kSvcEnroute = 2, // driving to the car (g_svc.at = start)
    kSvcPause = 3,   // beside the car, loading (g_svc.at = start)
    kSvcDepart = 4,  // handed over; driving off (g_svc.at = start)
};

struct BackupStoreData {
    int32_t autoDispatch = 0;
    int32_t hardcore = 0;
    int32_t autoPanic = 1;
    int32_t pkgPatrol = 1;
    int32_t pkgSwat = 0;
    int32_t pkgNoose = 0;
};
void BackupPack(const BackupStoreData& d, uint32_t* w, int32_t& n);
bool BackupUnpack(const uint32_t* w, int32_t n, BackupStoreData& d);

struct PursuitStatsData {
    int32_t pursuits = 0;
    int32_t won = 0;
    int32_t lost = 0;
    int32_t pits = 0;
};

struct PursuitLogState {
    int32_t started = 0; // pursuits latched this session
    int32_t arrested = 0;
    int32_t lost = 0;
    int32_t wrecked = 0;
    int32_t dead = 0;    // PF-4: suspect deaths (own column)
    int32_t pits = 0;    // clean PIT contacts judged
    int32_t pitFx = 0;   // clean PITs that drew an effect
    int32_t blocks = 0;  // roadblock deployments started (2b)
    int32_t denied = 0;  // deployments dispatch denied / failed
    int32_t blockHit = 0;
    int32_t blockBypass = 0;
    int32_t blockSpike = 0;
    int32_t officerDown = 0; // crew deaths seen by the level watch
};

extern VehicleService g_svc;
extern BackupStore* g_backupStore;
extern PursuitStore* g_pursuitStore;
extern PursuitLogState g_pursuitLog;

void BackupOnCalloutAccepted(int32_t arch, int32_t code);
// Tier 3 callouts: dispatch the descriptor's Backup package
// anchored at the scene point (BackupRequestUnitAt pipeline);
// returns the number of police units actually dispatched.
// BackupTier3Arrived reports whether any unit from the most
// recent Tier 3 dispatch has reached its scene.
int32_t BackupTier3Dispatch(int32_t descIdx, float ax, float ay,
                            float az, float ah, Ped officer);
bool BackupTier3Arrived();
void BackupOnStopEnd(int32_t why);
bool BackupFelonyActive();
bool BackupSuggestionLive();
void BackupSuggestionAccept();
bool BackupPursuitActive();
void BackupTick();
int32_t BackupMenuRowCount();
void BackupMenuActivateRow(int32_t row);
void BackupMenuAdjustRow(int32_t row, int32_t dir);
bool BackupRowIsToggle(int32_t page, int32_t row);
bool BackupMatrixSelfTest();
bool BackupRegistrySelfTest();
bool BackupPickSelfTest();
bool BackupPanicSelfTest();
bool BackupAutoPanicSelfTest();
bool PursuitActive();
// Merged display (2026-11-15, his order: "instead of having
// callout and pursuit, when they show at the same time just
// mix them together as one"): the pursuit panel's own draw
// gates minus the menu gate — the panel would stand this
// frame if nothing merged it. While CalloutPursuitMerged()
// holds, the panel's two rows ride inside the live callout
// box as one merged block and PursuitDrawPanel draws
// nothing of its own; these accessors are how the callout
// side reads the rows it now draws.
bool PursuitPanelStanding();
const char* PursuitPanelTitleText();
const char* PursuitPanelLineText();
bool PursuitStartFromStop(Ped ped, Vehicle veh, int32_t personaSlot);
// SF-1: the unlatched booking writers — a refused latch's
// flee is booked directly (evading charge + wanted write)
// with the pursuit's own writers, no suspect slot involved.
void PursuitFileEvadingUnlatched(Ped ped, int32_t personaSlot);
void PursuitWriteWantedUnlatched(Ped ped, int32_t personaSlot);
bool PursuitStartFromCallout(Ped ped, Vehicle veh);
// Whole-mod draw census (fourth render-thread crash,
// 2026-11-15): appends the mod's live blips to the census
// list as " handle:sprite" entries and counts them — the
// tree's live-blip set exactly as BlipHandleIsLiveOther
// defines it (stations, checkpoint, custody, transport,
// tools, scene, flee, backup units, partner, pursuit
// suspects + strip/dep marks, service, duty car). A stored
// handle whose GUID no longer resolves is not listed; a
// sprite of 0 means the read was unavailable. Read-only.
void BlipLiveCensus(StrBuf& list, int32_t& count);
// The shoot outcome's car-fire hand-over (section 15's
// addition, 2026-10-30): the stop resolved its gate to the
// car branch and latched this pursuit on the fleeing pair —
// mark the adoption so the pursuit's own tick runs the
// drive-by underneath the flee drive task. Validated against
// the live adoption (the active pursuit's suspect IS this
// ped); a refused or foreign latch marks nothing.
void PursuitAdoptCarFire(Ped ped);
// True when the partner or any Backup registry crew member
// (driver or passenger) is shooting right now; outShooter
// names the first found. The standoff's first-shot watch
// (pullover.cpp) reads it — the crew set is Backup's own, so
// the scan lives here.
bool BackupCrewShooting(Ped& outShooter);
void PursuitEndFromCallout();
int32_t PursuitOutcome();
void PursuitRequestSpike();
void PursuitRequestRoadblock();
const char* PursuitPitText();
const char* PursuitSpikeText();
const char* PursuitRoadblockText();
bool PursuitLatchSelfTest();
bool PursuitMultiSelfTest();
bool PursuitPhaseSelfTest();
bool PursuitT2SelfTest();
bool PursuitLevelSelfTest();
bool PursuitDeploySelfTest();
void PursuitStatsPack(const PursuitStatsData& d, uint32_t* w, int32_t& n);
bool PursuitStatsUnpack(const uint32_t* w, int32_t n, PursuitStatsData& d);
void BackupSuggestionText(StrBuf& out);
void PursuitTick();
void BackupTick();
bool BackupPedOwned(Ped ped);
bool BackupVehOwned(Vehicle veh);
bool PursuitPedOwned(Ped ped);
bool PursuitVehOwned(Vehicle veh);
bool SvcResponderOwned(Ped ped);
void BackupMenuFooter(StrBuf& out);
void BackupMenuRow(int32_t row, const char*& label, StrBuf& value);
