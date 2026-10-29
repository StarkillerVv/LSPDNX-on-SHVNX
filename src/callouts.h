#pragma once
// Callouts declarations (extracted from core.h, LSPDNX Phase 2
// step 6e): the callout descriptor/scene/state types, the
// build-step enums, the store pack/unpack prototypes, the
// externs and the callout + blip-graveyard prototypes. The
// descriptor/zone DATA lives in callout_tables.h; CalloutStore
// (in-class bodies) is position-pinned and stays in core.h -
// a forward declaration lives here for its extern. Definitions:
// callouts.cpp + core.cpp (state storage).

struct CalloutStore;

constexpr uint32_t kStoreTagCallouts = 0x4C585041u; // LXP10
constexpr int32_t kCoBuildMaxSteps = 8;
constexpr int32_t kCoRoleBody = 4;    // A3 casualty (never freed)

struct CalloutDesc {
    const char* name;
    int32_t tier;      // 1 = Tier 1 launch, 2 = Tier 1.5
    int32_t arch;      // kCoArch*
    int32_t variant;   // the archetype builder's variant
    int32_t code;      // dispatch code (2 / 3) — card text
    int32_t region;    // 0 any, 1 city only, 2 county only
    int32_t weight;    // weighted pick within the eligible pool
    uint32_t flags;    // kCoFlag*
    int32_t spot;      // Tier B named-spot type: 0 none,
                       // 1 store, 2 bank (kCalloutSpots* tables)
    int32_t h0, h1;    // Tier B time window [h0, h1) local
                       // hours; h0 < 0 = no window
};

struct CalloutStoreData {
    int32_t frequency; // default Normal (1) applied at adopt
    int32_t responded;
    int32_t offered;
    int32_t code4s;
};
void CalloutPack(const CalloutStoreData& d, uint32_t* w, int32_t& n);
bool CalloutUnpack(const uint32_t* w, int32_t n, CalloutStoreData& d);

struct CalloutLockedDesc {
    const char* name;
    int32_t tier;     // roster tier: 3 or 4
    const char* lock; // the lock reason the row shows (0b)
};

struct CalloutBuildFx {
    int32_t kind;   // kCoFxNone when empty
    int32_t target; // step index whose handle the effect uses
    uint32_t uparam;
    int32_t iparam;
    float fparam;
};

struct CalloutBuildStep {
    int32_t kind; // CoStepKind
    uint32_t model;
    float x, y, z; // spawn position (seat steps: read from the
                   // target vehicle at execution, as
                   // CalloutSeatDriver did)
    float heading;
    int32_t role;      // peds: registry role
    bool engineOn;     // vehicles
    int32_t seatTarget; // seat steps: the vehicle step index
    int32_t cat;        // props: TM catalog index
    CalloutBuildFx fx[3];
};

struct CalloutScene {
    bool used;
    int32_t descIdx;
    int32_t arch;    // resolved archetype (alarm rolls land
                     // here; the descriptor stays the skin)
    int32_t variant; // resolved variant
    float ax, ay, az; // the scene spot (floats, never a
                      // Vector3 member: Vector3 has a user
                      // ctor, and a Vector3 in a global struct
                      // would emit a dynamic initializer)
    float heading;
    int32_t stage;   // builder-defined progress
    uint32_t stageAt;
    uint32_t startedAt;
    uint32_t deadline; // 12-minute hard timeout
    Blip blip;
    Ped peds[4];
    int32_t roles[4];
    Vehicle vehs[2];
    int32_t propCount; // TM placed handles in props[]
    int32_t props[8];
    // Service tow (A4): scene-local, on the section 20 pattern.
    Vehicle svcVeh;
    Ped svcPed;
    int32_t svcStage; // 0 none, 1 en route, 2 attaching,
                      // 3 departing, 4 loading (B-01)
    uint32_t svcAt;
    // Scratch (builder-defined; documented per archetype).
    float f[6];
    uint32_t dwellMs;      // A5 duty / A6 supervisor dwell
    bool overspeedSeen;    // A5 speed trap
    int32_t stopsSeen;     // A5 speed trap
    bool arrived;
    uint32_t awayAt; // abandon tracking (0 = in range)
    // Staged build state (B-01; see the plan/executor block).
    CalloutBuildStep buildSteps[kCoBuildMaxSteps];
    int32_t buildHandles[kCoBuildMaxSteps]; // per-step results
    int32_t buildCount;
    int32_t buildIdx;   // the step currently streaming in
    int32_t buildPhase; // CalloutBuildPhase
    bool buildRequested; // buildSteps[buildIdx] is requested
    uint32_t buildStepAt;   // per-model deadline (2 s)
    uint32_t buildStartAt;  // overall deadline base (20 s)
    bool buildAcceptPending; // finish the accept on completion
    bool buildTowAbort;      // tow veh step failed: no dispatch
};

struct CalloutsState {
    int32_t state; // kCoIdle
    bool available; // session flag (Dispatch page row 0)
    CalloutStoreData data;  // persisted (mirrors the store)
    bool storeLoaded;
    // Pending offer.
    int32_t offerDesc;
    int32_t offerArch;    // resolved at offer time (alarm
    int32_t offerVariant; // rolls + A8 conversions)
    char offerZone[48];  // zone display at offer time
    char sceneSpotName[64]; // Tier B: the named place the
                            // accepted scene anchored at
                            // ("" when a road node served)
    // Tier B (B3): the offer card's RP detail line, prebuilt
    // at stage time; CalloutPostCard mode 0 reads it when it
    // posts the offer card.
    char offerDetail[112];
    uint32_t offerExpiresAt;
    bool offerBtnBlock; // A/B swallow latch: set while a
    // competing UI context owns A/B, cleared only once both
    // buttons are seen released with no UI up — the press that
    // closes a menu/shell must not also answer the offer
    // (the A/B response round, 2026-10-19).
    uint32_t nextOfferAt; // cadence / cooldown clock
    int32_t lastDesc;    // anti-repeat (first-frame init -1)
    // Anti-repeat ring (coherence Tier S, S11): the last 6
    // STAGED descriptor indices, newest last. CalloutPickDesc
    // excludes the ring's exact indices and cools down any
    // (arch, variant) seen in the newest 3 — the old 1-deep
    // last-index exclusion let the same scene return under a
    // rotating name.
    int32_t recentDesc[6];
    // S9: set when a live felony warrant subject is let go, so
    // the Code 4 card can say the warrant is still outstanding.
    bool cardWarrantLive;
    // The live scene.
    CalloutScene scene;
    // Menu context.
    bool pageOpen;    // the Callout page is/was wanted
    uint32_t promptAt;    // interaction prompt throttle
    uint32_t tickAt;      // the 500 ms scene-tick clock
    // Callout Manager (prep 0b): the temporary page's view
    // state — the filter (0 All, 1..5 tiers 1/1.5/2/3/4,
    // 6..13 archetypes A1..A8) and the filtered-list index of
    // the first displayed entry (the window scroll).
    int32_t mgrFilter;
    int32_t mgrFirst;
    // Probes (first frame).
    bool probed;
    bool hasMsgText;  // END_TEXT_COMMAND_THEFEED_POST_
                              // MESSAGETEXT registered
    bool hasZoneName; // GET_NAME_OF_ZONE registered
    // Panel (prebuilt by the 500 ms tick; drawn per-frame).
    char panelTitle[96];
    char panelLine[96];
    // Scene-blip burial (the lifecycle's tail, 2026-10-21):
    // the handle CalloutEndScene's one-tick burst could not
    // remove, recorded at the ending; CalloutsTick grinds it
    // with the verified sweep remove until the game agrees it
    // is gone. 0 = no burial pending.
    Blip buryBlip;
    uint32_t buryAt;
};

struct CalloutNatives {
    bool msgText;  // END_TEXT_COMMAND_THEFEED_POST_
                           // MESSAGETEXT (advanced feed card)
    bool zoneName; // GET_NAME_OF_ZONE
    bool nodeHead; // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING
    bool combat;   // TASK_COMBAT_PED
    bool flee;     // TASK_FLEE_FROM... via TASK_REACT_
                           // AND_FLEE_PED host row (g_sn.flee)
    bool hazards;  // SET_VEHICLE_INDICATOR_LIGHTS
    bool engineHealth; // SET_VEHICLE_ENGINE_HEALTH
    bool doorOpen;     // SET_VEHICLE_DOOR_OPEN
    bool combatHated;  // SET_PED_RELATIONSHIP_GROUP_HASH
    bool clockHours;   // GET_CLOCK_HOURS (Tier B time windows)
};

struct CalloutLogState {
    int32_t offered;  // dispatch cards posted this session
    int32_t accepted; // offers taken (Y) this session
    int32_t code4;    // scenes resolved to Code 4 this session
    int32_t arrested; // scenes ending in a custody claim
};

enum CalloutState : int32_t {
    kCoIdle = 0,  // no offer pending, no scene
    kCoOffer = 1, // the dispatch card is up (~30 s window)
    kCoActive = 2 // a scene is live
};

enum CalloutBuildPhase : int32_t {
    kCoBuildNone = 0,  // no staged build in flight
    kCoBuildScene = 1, // the archetype scene build
    kCoBuildProps = 2, // the A5 duty props
    kCoBuildTow = 3    // the scene tow (veh + driver)
};

enum CoStepKind : int32_t {
    kCoStepPed = 0,    // scene ped (registered, role)
    kCoStepVeh = 1,    // scene vehicle (registered)
    kCoStepSeat = 2,   // ped seated into a vehicle step's handle
    kCoStepProp = 3,   // TM duty prop (registered placed + scene)
    kCoStepTowVeh = 4, // tow truck (svcVeh on completion)
    kCoStepTowPed = 5  // tow driver (unregistered, seated)
};

enum CoFxKind : int32_t {
    kCoFxNone = 0,
    kCoFxWeapon = 1,       // GIVE_WEAPON_TO_PED(target, uparam)
    kCoFxArmour = 2,       // SET_PED_ARMOUR(target, iparam)
    kCoFxHealth = 3,       // SET_ENTITY_HEALTH(target, iparam)
    kCoFxEngineHealth = 4, // SET_VEHICLE_ENGINE_HEALTH (con-gated)
    kCoFxTyreBurst = 5,    // SET_VEHICLE_TYRE_BURST front (tmn-gated)
    kCoFxDoorOpen = 6,     // SET_VEHICLE_DOOR_OPEN hood (con-gated)
    kCoFxHazards = 7,      // both indicator calls (con-gated)
    kCoFxPersonaF0 = 8,    // s.f[0] = PersonaEnsureSlot(target)
    kCoFxFlagStolen = 9,   // CalloutFlagStolen(target veh)
    kCoFxHandsUp = 10,     // TASK_HANDS_UP(target, 60 s, officer)
    kCoFxWander21 = 11,    // TASK_VEHICLE_DRIVE_WANDER + stage 21
    kCoFxLightsOff = 12    // SET_VEHICLE_LIGHTS FORCE_OFF (the
                           // headlight system's probed pair)
};

extern CalloutStore* g_calloutStore;
extern CalloutsState g_co;
extern CalloutNatives g_con;
extern CalloutLogState g_calloutLog;

bool CalloutBusy();
void CalloutNoteOverspeed(float x, float y);
bool CalloutHolds();
bool CalloutPageAvailable();
int32_t CalloutMenuRowCount();
void CalloutMenuActivateRow(int32_t row);
int32_t CalloutMgrMenuRowCount();
void CalloutMgrMenuTick();
bool CalloutsTableSelfTest();
bool CalloutsStoreSelfTest();
bool CalloutsMachineSelfTest();
bool CalloutMgrSelfTest();
void BlipGraveyardForget(Blip h);
void CalloutsTick();
void CalloutStrCpy(char* dst, int32_t cap, const char* src);
int32_t CalloutRand(int32_t lo, int32_t hi);
Ped CalloutRolePed(int32_t role);
bool CalloutNameHas(const char* name, const char* needle);
bool CalloutPedOwned(Ped ped);
bool CalloutVehOwned(Vehicle veh);
void BlipGraveyardTick();
void CalloutMenuFooter(StrBuf& out);
void CalloutMenuRow(int32_t row, const char*& label, StrBuf& value);
void CalloutMgrMenuFooter(StrBuf& out);
void CalloutMgrMenuRow(int32_t row, const char*& label, StrBuf& value);
