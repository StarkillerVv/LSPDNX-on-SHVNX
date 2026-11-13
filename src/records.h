#pragma once
// Records & Court declarations (extracted from core.h, LSPDNX
// Phase 2 step 3a). ORDER-INERT declarations only: plain types,
// prototypes, externs, constexpr scalars. The store structs
// (CpStore / PersonsStore / DocketStore) carry in-class member
// bodies and are POSITION-PINNED by the byte-identical gate:
// they stay in core.h at their exact stream positions (the
// step-3a STOP in .campaign/phase2/STEPS.md has the evidence).
// Only forward declarations of them live here, for the pointer
// externs below. Definitions: records_computelink.cpp + core.cpp.

struct CpStore;
struct PersonsStore;
struct DocketStore;

constexpr uint32_t kStoreTagCp = 0x4C585034u;       // LXP4
constexpr int32_t kRecPersonCap = 40;
constexpr int32_t kVehRecCap = 24;
constexpr int32_t kRecCaseCap = 48;
constexpr uint32_t kStoreTagPersons = 0x4C585037u;  // LXP7
constexpr uint32_t kStoreTagDocket = 0x4C585038u;   // LXP8

void RecOverlayPersona(PersonaRec& p);      // generation-time overlay
void RecMirrorStops(const PersonaRec& p);   // timesStopped sync
bool RecVehicleAdoptFor(Vehicle veh, bool& ins, bool& reg); // section
                                            // 19: read the cache
                                            // before rolling (any
                                            // vehicle — the stop's,
                                            // or a contact's)
void RecVehiclePublishFor(Vehicle veh, bool ins, bool reg); // ... and
                                            // publish after
bool VehPlateOf(Vehicle veh, char* out, int32_t cap); // the cache's
                                            // key reader: a vehicle's
                                            // plate text
bool PlateEq(const char* a, const char* b); // plate key compare
bool VehRecInsRegFor(Vehicle veh, bool& ins, bool& reg); // section
    // 20 standalone: an arbitrary vehicle's record (insurance /
    // registration), adopted from the cache or filled on first
    // contact — the plates pattern, for a car with no stop on it
bool StopQuestionVehicleOwner(char* ownerName, int32_t ownerCap,
                              bool& stolen); // section 26: the
    // Questions page's ownership truth (the stop car's plate
    // cache record: owner name + stolen flag)
bool CompShellOpen();                       // shell input gate
void ProbeCompNatives();                    // the records natives'
                                            // probe (defined with
                                            // the Records section)
bool RecordsSelfTest();                     // store roundtrip check
bool RecFileCitation(uint32_t seed, int32_t citIdx,
                     int32_t fineOverride); // section 19 files too

struct RecPerson {
    uint32_t seed = 0;
    int32_t gender = 0;       // persona gender (0 male, 1 female)
    int32_t wanted = 0;
    int32_t license = 3;      // ELicenseState (+ 5 Revoked, court)
    int32_t suspMonths = 0;   // court suspension length on record
    int32_t timesStopped = 0;
    int32_t arrests = 0;      // bookings written by Custody
                              // (CUSTODY.md): packed into the
                              // spare byte of word 1 (bits 16-23),
                              // so the LXP7 layout and store
                              // version are unchanged — records
                              // saved before Custody read 0
    uint32_t touch = 0;       // LRU clock (session-sequenced)
    bool used = false;
};

struct CompNatives {
    bool probed = false;
    bool plateText = false, closestPed = false, closestVeh = false;
    bool regHs = false, hsReady = false, hsTxd = false,
         unregHs = false;
    bool drawSprite = false, reqTxd = false, hasTxd = false,
         freeTxd = false;
};

struct VehRec {
    char plate[16]{};
    uint32_t model = 0;
    uint32_t ownerSeed = 0; // plate hash: the owner's identity seed
    bool insValid = true, regValid = true, stolen = false;
    bool used = false;
    // ALPR (RADAR-ALPR.md): the flag rolled/derived once for this
    // plate and remembered here — the vehicle cache is the one
    // truth the ALPR reads and the computer surfaces. alprSet
    // false = never consulted yet; the first consult fills both.
    int32_t alprFlag = 0; // ToolsAlprFlagText's code space
    bool alprSet = false;
    // The ALPR dedupe stamp: game timer of this plate's last
    // ALPR read (0 = the ALPR never read it — §19/the computer
    // may still have created the record). Session cache only,
    // reset with the record in VehRecSlotFor.
    int32_t alprReadAt = 0;
    // Parking ticket (VST-09): the Vehicle page ticketed this
    // car this session — the row refuses a second one. Session
    // cache only, same class as alprReadAt: reset with the
    // record in VehRecSlotFor.
    bool vehTicketed = false;
};

struct RecLogState {
    int32_t persons = 0;   // durable person records
    int32_t citations = 0; // citation cases on file (all states)
    int32_t charges = 0;   // charge cases on file (all states)
    int32_t pending = 0;   // cases awaiting court
    int32_t decided = 0;   // cases resolved
};

struct RecCase {
    uint32_t seed = 0;        // the person this case belongs to
    int32_t kind = 0;         // 0 citation, 1 charge
    int32_t idx = 0;          // compulite table index
    int32_t fine = 0;         // filed fine; the imposed fine once
                              // decided (0 when dismissed)
    int32_t state = 0;        // 0 pending, 1 upheld (citation),
                              // 2 dismissed, 3 guilty - fine,
                              // 4 guilty - probation, 5 guilty - jail
    int32_t jail = 0;         // months imposed; kRecLifeJail = life
    int32_t susp = 0;         // suspension months imposed
    bool used = false;
};

extern RecPerson g_recPersons[kRecPersonCap];
extern RecCase g_recCases[kRecCaseCap];
extern RecLogState g_recLog;
extern uint32_t g_recTouchClock;
void RecPersonsPack(const RecPerson* arr, int32_t count, uint32_t (&w)[256]);
int32_t RecPersonsUnpack(const uint32_t (&w)[256], RecPerson* arr, int32_t cap);
void RecCasesPack(const RecCase* arr, int32_t count, uint32_t (&w)[256]);
int32_t RecCasesUnpack(const uint32_t (&w)[256], RecCase* arr, int32_t cap);

extern CpStore* g_cpStore;
extern VehRec g_vehRecs[kVehRecCap];
extern CompNatives g_cn;
extern PersonsStore* g_personsStore;
extern DocketStore* g_docketStore;

void RecPersonsSave();
int32_t RecFind(uint32_t seed);
void RecSyncLog();
int32_t RecEnsure(uint32_t seed, int32_t gender);
uint32_t PlateHash(const char* s);
int32_t VehRecFind(const char* plate);
int32_t VehRecSlotFor(const char* plate, uint32_t model);
PersonaRec* RecLivePersona(uint32_t seed);
bool RecFileCharge(uint32_t seed, int32_t chargeIdx);
void RecCasesSave();
