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
constexpr int32_t kRecPersonCap = 360;
constexpr int32_t kVehRecCap = 24;
constexpr int32_t kRecCaseCap = 432;
// RECCAP (2026-11-16, his order — persons 40 -> 360, cases
// scaling at the same 1.2 ratio, 48 -> 432): the SDK's
// SavedSettings record caps at 256 words, so each durable
// store is now ONE logical word array carried by
// kRecStoreChunks journaled chunk records (chunk i holds
// words [i*256, i*256+256); see PersonsStore / DocketStore
// in core.h). Chunk tags are base + chunk index, the chunk
// files are persons<i>-a/b.bin / docket<i>-a/b.bin, and the
// chunk schema is 2 — a pre-RECCAP LXP7/LXP8 record (old
// tag, old filenames, schema 1) is never opened by the new
// build, so a surviving old file is ignored whole rather
// than misread. Saves are NOT carried over (his order: he
// wipes every save for this build).
constexpr uint32_t kStoreTagPersonsBase = 0x4C585060u;
constexpr uint32_t kStoreTagDocketBase = 0x4C585070u;
constexpr int32_t kRecStoreChunks = 9;
constexpr int32_t kRecPersonWords = 2304;  // kRecStoreChunks * 256
// CFIX-SCHED (2026-11-16): the docket chain grew — a case
// record is 6 words now (the publish stamp needed its own
// word), so 432 cases no longer fit 9 chunks. The docket
// carries its own chain: 11 chunks, tags
// kStoreTagDocketBase + 0..10 (0x70..0x7A), files
// docket0..10-a/b.bin. The persons chain is untouched. A
// pre-SCHED docket (9 chunks, layout V2) does not assemble
// under the new chain and its marker is refused besides —
// the docket restarts empty on this build, the RECCAP
// precedent (his wipe order); persons are NOT affected.
constexpr int32_t kRecCaseChunks = 11;
constexpr int32_t kRecCaseWords = 2816;    // kRecCaseChunks * 256
// The seal words at the tail of each logical array:
// w[words-3] = the layout marker, w[words-2] = the CRC32 of
// w[0 .. words-2) (Pack writes both, Unpack verifies both —
// a torn or mixed chunk assembly never decodes), and for
// persons w[words-1] = the play clock.
constexpr uint32_t kPersonsLayoutV3 = 0x4C58B810u;
constexpr uint32_t kDocketLayoutV3 = 0x4C58B812u;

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
    // Licence-consequence expiry (extended scan §2, his pick
    // 2026-11-14: "Expire in play time — 1 month = 10 minutes
    // played"): a court suspension/revocation is a TERM served
    // in played time. suspExpirySec is the play-clock second
    // (g_playClockSec) at which the running term ends; 0 = no
    // stamped term (a pre-B7 record — stamped lazily at its
    // first evaluation, full term from that moment). suspPrev
    // is the licence state the term restores to on expiry,
    // captured when the consequence lands (a lazy stamp writes
    // the legacy default 3, Valid — pre-B7 records carry no
    // earlier standing to restore).
    int32_t suspPrev = 0;        // licence restored on expiry
    uint32_t suspExpirySec = 0;  // play-clock second the term ends
    int32_t timesStopped = 0;
    int32_t arrests = 0;      // bookings written by Custody
                              // (CUSTODY.md): packed into the
                              // spare byte of word 1 (bits 16-23),
                              // so the persons layout and store
                              // version are unchanged — records
                              // saved before Custody read 0
    // CF-3 (custody audit CC-F3): a booking landed while no
    // charge case existed, so Decision 1's gate did not count
    // the arrest — the count is OWED. The first later charge
    // filing (RecFileCharge) performs the deferred arrests + 1
    // and clears the marker. Packed into bit 24 of the same
    // word 1 (the byte above arrests was spare), so the layout
    // and store version are again unchanged — records saved
    // before this fix read 0 (nothing owed).
    int32_t bookedUncounted = 0;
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
    bool utcTime = false; // CFIX-SCHED: GET_UTC_TIME (the
                          // wall clock for court publication)
};

struct VehRec {
    char plate[16]{};
    uint32_t model = 0;
    uint32_t ownerSeed = 0; // the owner's identity seed: the plate
                            // hash until a driver binding moves it
                            // to the driver's persona seed (G-D1)
    // G-D1 (2026-11-14, his pick: driver is the owner, except
    // stolen cars): true once ownerSeed has been bound to a
    // driver's persona seed. A bound record never rebinds to a
    // later driver of the same plate. Session cache only, like
    // the record itself — no store format carries it.
    bool ownerDriverBound = false;
    // Borrowed (his amendment, 2026-11-14): a rare third
    // ownership state — the driver genuinely is not the
    // registered owner, but the car is NOT stolen. Rolled in
    // VehRecFillDeterministic on its own hash slice at the
    // stolen roll's rarity. A borrowed record never binds to
    // its driver and never migrates: the plate-hash stranger
    // IS the true owner, so his record keeps any ALPR owner
    // flags, the card shows him with no stolen flag, and the
    // whose-vehicle answer is the borrowing branch.
    bool borrowed = false;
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
    // CF-10 (custody audit CC-F12, identity half): the filed
    // stamp — the play-clock second (g_playClockSec) at
    // which RecCaseAdd filed this case, the one funnel every
    // filing passes. LSPDFR+'s identity is a composite that
    // includes the filing timestamp; this is the same axis
    // in the tree's own time unit: two filings of the same
    // charge are distinguishable AS filings, and the court
    // list shows the age beside the name/charge/fine.
    // Packed into the spare bits of the state word (state
    // needs 3 bits), so the docket layout and version are
    // unchanged — cases saved before this fix read 0
    // (unstamped) and show no age. 0 is also a genuine
    // stamp's neighbour (filed in the first play second);
    // the label treats 0 as unstamped.
    uint32_t filedAt = 0;
    // CFIX-SCHED (his ruling 2026-11-16: adopt PC
    // scheduling): the publication stamp — an ABSOLUTE
    // wall-clock time (epoch seconds, UTC) authored at
    // filing: citations publish 2–9 minutes after filing,
    // charges 1–3 days (LSPDFR+'s windows, CC-P4 C-5). The
    // publish poll (PlayClockTick) processes the case when
    // wall time passes the stamp. Because the stamp is
    // absolute and durable, closing the game neither loses
    // nor stalls a verdict: on the next boot, any case whose
    // time came up while the game was closed is already due
    // and publishes at the first poll. 0 = unscheduled
    // (wall time was unavailable at filing; the poll stamps
    // it when wall time appears, and the court press —
    // PC's force-hearing — can always process it manually).
    uint32_t publishAt = 0;
    bool used = false;
};

extern RecPerson g_recPersons[kRecPersonCap];
extern RecCase g_recCases[kRecCaseCap];
extern RecLogState g_recLog;
extern uint32_t g_recTouchClock;
// Store scratch (single script thread; store Load/Save and
// the boot self-tests never nest): the chunk-assembly word
// array both stores pack into / unpack from, and the
// compaction arrays the Saves pack from. Globals, not stack
// — at the RECCAP caps these are ~9-16 KB each.
extern uint32_t g_recStoreWords[kRecPersonWords];
// CFIX-SCHED: the docket's own assembly array — the two
// stores' logical arrays differ in size from this build on,
// so they can no longer share one scratch buffer.
extern uint32_t g_recCaseStoreWords[kRecCaseWords];
extern RecPerson g_recPackTmp[kRecPersonCap];
extern RecCase g_recCaseTmp[kRecCaseCap];
void RecPersonsPack(const RecPerson* arr, int32_t count,
                    uint32_t (&w)[kRecPersonWords]);
int32_t RecPersonsUnpack(const uint32_t (&w)[kRecPersonWords],
                         RecPerson* arr, int32_t cap);
void RecCasesPack(const RecCase* arr, int32_t count,
                  uint32_t (&w)[kRecCaseWords]);
int32_t RecCasesUnpack(const uint32_t (&w)[kRecCaseWords],
                       RecCase* arr, int32_t cap);

extern CpStore* g_cpStore;
extern VehRec g_vehRecs[kVehRecCap];
extern CompNatives g_cn;
extern PersonsStore* g_personsStore;
extern DocketStore* g_docketStore;

void RecPersonsSave();
int32_t RecFind(uint32_t seed);
// The play clock (Decision 2): accumulated seconds of actual
// play, advanced by PlayClockTick from the game timer (which
// freezes in pause/loading, so only played time counts),
// persisted inside the persons store words
// (w[kRecPersonWords-1], layout v3) and saved with every
// persons save plus a 60 s cadence save from the tick
// itself. 1 suspension month = 600 played seconds
// (10 minutes), his conversion.
constexpr uint32_t kSuspMonthPlaySec = 600;
extern uint32_t g_playClockSec;
void PlayClockTick();
// CFIX-SCHED: the wall clock (epoch seconds, UTC) read from
// the game's own GET_UTC_TIME native (dev_ng
// commands_clock.sch:133, hash 0x735e0c24346de543 — probed
// before use, like every native in the tree). 0 when the
// native is unavailable or its fields do not validate.
// This clock serves COURT PUBLICATION ONLY — licence
// expiry stays on the play clock above, exactly as built
// (his scope note, 2026-11-16: do not harmonize the two).
uint32_t RecWallNowSec();
// CFIX-SCHED: the publication poll — processes every
// pending case whose publish stamp has come up, and stamps
// unscheduled pending cases when wall time is available.
// Runs once per accumulated play second from PlayClockTick.
void CourtPublishPoll();
// Licence-consequence expiry (Decision 2): the pure decision
// and its applying forms. RecSuspExpiredAt is the read-time
// evaluation every licence read path shares — a record whose
// term has run out reads as restored, so no sweep can miss
// it. RecEvaluateSuspension applies it to one durable record
// (lazy-stamping an unstamped term first); the slot form also
// persists the change and mirrors a restoration into the live
// persona, the verdict writer's own pattern. True when the
// record changed.
bool RecSuspExpiredAt(const RecPerson& r, uint32_t nowSec);
int32_t RecSuspRestoredLicense(const RecPerson& r);
bool RecSuspEvaluate(RecPerson& r, uint32_t nowSec);
bool RecEvaluateSuspension(int32_t slot);
// Court memory (Decision 3, as amended — priors raise the
// odds AND the punishment): pure censuses and curves over the
// docket. A prior = one of the person's OTHER cases already
// decided against him (citation upheld, charge guilty in any
// of its three states); pending and dismissed never count.
// RecChargeCaseCountIn is Decision 1's census: the person's
// charge cases (kind 1) on file, any state — citations never
// qualify a booking.
int32_t RecPriorCountIn(const RecCase* arr, int32_t cap,
                        uint32_t seed);
int32_t RecChargeCaseCountIn(const RecCase* arr, int32_t cap,
                             uint32_t seed);
int32_t CourtConvictPct(int32_t priors);    // 85 + 3/prior, cap 98
int32_t CourtPunishMultPct(int32_t priors); // 100 + 10/prior, cap 200
void RecSyncLog();
int32_t RecEnsure(uint32_t seed, int32_t gender);
// X-17b (extended scan, 2026-11-14): RecEnsure's eviction
// decision as a pure scan (the boot battery's shape, like
// VehRecFindIn): the least-recently-touched used record whose
// seed carries no pending case (caseSeeds) and is not held by
// a live persona (liveSeeds); when every case-free record is
// live-held, the least-recently-touched case-free record
// anyway, with tookLiveHeld set — a full store must not
// deadlock a write, but the forced eviction is never silent
// (RecEnsure logs it). -1 when every record carries a
// pending case. Ties keep the first record in array order
// (the shipped loop's strict-< discipline).
int32_t RecEvictPickIn(const RecPerson* arr, int32_t cap,
                       const uint32_t* caseSeeds,
                       int32_t nCaseSeeds,
                       const uint32_t* liveSeeds,
                       int32_t nLiveSeeds, bool& tookLiveHeld);
// X-17a (extended scan, 2026-11-14): the open computer
// vehicle card's slot defence as a pure decision — the
// record under the card's cached slot index is the card's
// car only while it is used and still carries the plate the
// card was opened on. The card read (CompVehRecord) applies
// it, plus a live plate cross-check against the card's
// vehicle handle.
bool CompVehSlotOk(const VehRec& vr, const char* plate);
uint32_t PlateHash(const char* s);
int32_t VehRecFind(const char* plate);
// G-D4 (2026-11-14): the model-aware find — a plate match
// with a DIFFERENT model is a different vehicle and does
// not match. A stored model of 0 (a record created before
// its car's model was known) matches any model and is
// completed by VehRecSlotFor; a query model of 0 degrades
// to the plate-only find. VehRecFindIn is the pure scan
// over a caller array (the boot battery's shape);
// VehRecFind / VehRecFindFor wrap it over the live cache.
int32_t VehRecFindIn(const VehRec* arr, int32_t cap,
                     const char* plate, uint32_t model);
int32_t VehRecFindFor(const char* plate, uint32_t model);
int32_t VehRecSlotFor(const char* plate, uint32_t model);
PersonaRec* RecLivePersona(uint32_t seed);
// G-D1 owner binding (2026-11-14): the owner's gender, derived
// from the owner persona itself — the live persona when the
// owner seed is a live persona seed, else the durable record,
// else the seed bit (the unbound plate-hash stranger, who has
// no persona). Every owner-name consumer reads gender here.
int32_t VehOwnerGender(const VehRec& r);
// Bind a vehicle record's owner to a driver's persona (the
// PC rule: driver is the owner, except stolen cars — a stolen
// record, a BORROWED record, an already-bound record, and an
// unready persona all refuse). migrateAlpr first moves an
// ALPR-stamped wanted / licence state from the old owner
// record onto the driver's record (and live persona), so no
// flag is orphaned by the move; it runs only when the binding
// actually changes the owner, so stolen and borrowed cars
// keep the stranger's record untouched. The migration logs
// once. False = no binding happened.
bool VehRecBindSlotPersona(int32_t slot, PersonaRec* driver,
                           bool migrateAlpr);
// The vehicle form: the driver is whoever sits in the vehicle's
// driver seat (never the player), bound through his EXISTING
// ready persona — this helper never reserves a persona, so the
// ALPR's wide scans cannot drain the 16-record pool.
bool VehRecBindSlotVehicleDriver(int32_t slot, Vehicle veh,
                                 bool migrateAlpr);
bool RecFileCharge(uint32_t seed, int32_t chargeIdx);
void RecCasesSave();
