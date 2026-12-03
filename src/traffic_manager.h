#pragma once
// Traffic Manager + DUI Checkpoint declarations (extracted
// from core.h, LSPDNX Phase 2 step 6b): placed-prop and scene
// state types, the TM log state, the checkpoint op state,
// externs and prototypes. TmStore (in-class bodies) is
// position-pinned and stays in core.h. The catalog data lives
// in tm_tables.h. Definitions: traffic_manager.cpp + core.cpp.

struct TmStore;

constexpr uint32_t kStoreTagTm = 0x4C585036u;       // LXP6
constexpr int32_t kChkMaxProps = 40;   // largest template: 37
constexpr uint32_t kTmStripModel = 0x4c107cfcu; // p_stinger_03
constexpr int32_t kTmMaxPlaced = 250; // the catalog format's cap
constexpr int32_t kTmSceneSlots = 4;  // numbered scene slots

struct ChkTestOut {
    int32_t props = 0, dropped = 0;
    bool tplOk = false, anchorOk = false, incidOk = false,
         cleanOk = false, homeOk = false;
};

struct TmPlaced {
    Object obj;
    uint32_t model;
    int32_t cat;    // catalog index; -1 = not a catalog model
                    // (a scene record whose model is not ours)
    int32_t zone;   // speed-zone index (valid when zoneLive)
    bool zoneLive;
    bool callout;   // owned by an active callout scene (the
                    // Callouts section): scene saves skip these
                    // records; the callout's registry walk
                    // deletes them on every exit path
    bool pursuit;   // owned by an active pursuit (its spike
                    // strip + the section 2b roadblock
                    // composition): scene saves skip these too;
                    // the pursuit's deployment cleanup deletes
                    // them by handle on every ending
    bool chkpt;     // owned by the DUI Checkpoint (an open
                    // operation, or a preset's standing setup):
                    // scene saves skip these too; the operation's
                    // close path deletes its own by handle
    int32_t home;   // standing-setup home (DUI template index
                    // 0/1) this prop belongs to, -1 = none: the
                    // boot fixtures at the preset anchors. Clear
                    // Scene skips them and the checkpoint keeper
                    // re-places any that vanish
    float x, y, z, heading;
};

struct TrafficMgr {
    bool initDone;
    // Catalog validation (once, lazily): a model the game does
    // not carry is dropped from the cycle and logged, the source
    // tool's own behaviour.
    bool validated;
    bool valid[kTmCatalogCount];
    int32_t validCount;
    // Page state (persisted through TmStore).
    int32_t selCat;
    bool repeat;
    bool groundSnap;
    bool zonesOn;
    bool brakingOn;
    int32_t sceneSlot; // 0..3
    int32_t chkLayout; // DUI Checkpoint template selection (0..2),
                       // persisted in TmStore word w[6]
    // Placed set.
    TmPlaced placed[kTmMaxPlaced];
    int32_t placedCount;
    // Placement mode (a modal state; the menu is closed).
    bool placing;
    int32_t placeCat;
    int32_t loadStage; // 0 idle, 1 model loading, 2 preview live
    uint32_t wantModel;
    int32_t loadDeadline;
    Object preview;
    float px, py, pz, pHeading;
    bool armA, armB;
    int32_t lastMs;
    int32_t nextRotL, nextRotR; // bumper rotate repeat state
    // Scene slot journals (discovered at init).
    bool slotKnown[kTmSceneSlots];
    bool slotHas[kTmSceneSlots];
    int32_t slotCount[kTmSceneSlots];
    uint32_t slotSeq[kTmSceneSlots];
    int32_t slotFile[kTmSceneSlots]; // newest valid file: 0 a, 1 b
    // Scene load in flight (incremental, a few natives a tick).
    bool loading;
    int32_t loadTotal, loadPos, loadSpawned, loadSkipped, loadFull;
    int32_t ldStage; // 0 start record, 1 waiting on its model
    uint32_t loadWantModel;
    int32_t ldDeadline;
    // Obstacle braking state: the prep's per-vehicle table.
    int32_t scanAt;
    struct VehState {
        Vehicle veh;
        int32_t styleAt, actAt, seenAt;
    };
    VehState vehs[64];
    int32_t vehCount;
    // Spike-strip memory: the (vehicle, strip object) pairs
    // that already burst — once per vehicle per strip, never
    // a re-burst every scan.
    struct BurstPair {
        Vehicle veh;
        Object obj;
        int32_t seenAt;
    };
    BurstPair bursts[32];
    int32_t burstCount;
    // Close Road (PURSUIT-PREP 2b's TM port): a one-tap barrier
    // line at the nearest intersection ahead, tracked by handle
    // so a second tap reopens it. The props are ordinary placed
    // props (they carry their own per-prop speed zones); the
    // tracking exists only so Reopen can find them again.
    int32_t closeStage; // 0 none, 1 loading, 2 closed
    int32_t closeDeadline;
    int32_t closeCheckAt; // stage-2 reconcile cadence
    float closeX, closeY, closeZ, closeH; // the line's frame
    Object closeObjs[6];
    int32_t closeCount;
};

struct TmLogState {
    bool validated = false; // catalog validation has run
    bool valNative = false; // ... with the model natives present
    int32_t valid = 0;      // catalog props passing validation
    char dropped[300]{};    // dropped prop names, comma-joined
    int32_t placed = 0;     // props placed right now
    int32_t zones = 0;      // live speed zones right now
    int32_t slots[4] = {-1, -1, -1, -1}; // scene slot object
                            // counts (-1 = empty / not yet read)
    bool zonesOn = true;
    bool brakingOn = true;
    // DUI Checkpoint (published by the checkpoint section on
    // every state change): the live operation + session counts.
    int32_t chkState = 0; // 0 closed, 1 setting up, 2 open
    int32_t chkLayout = 0;
    int32_t chkDetained = 0, chkReleased = 0, chkDui = 0,
            chkFled = 0;
};

struct TmNatives {
    bool probed = false;
    bool createObj = false, deleteObj = false, mission = false;
    bool reqModel = false, hasModel = false, modelValid = false,
         inCdImage = false;
    bool groundZ = false, camCoord = false, camRot = false,
         shapeStart = false, shapeResult = false;
    bool getAllVeh = false, tempAction = false, driveStyle = false;
    bool tyreBurst = false, tyreCheck = false;
    bool missionEnt = false, inCombat = false, fleeing = false,
         pedHuman = false, seatPed = false, velocity = false;
    bool zoneAdd = false, zoneRemove = false;
    bool nodeHead = false;
    bool freeze = false, invincible = false, noBreak = false,
         noFrag = false, collision = false;
    bool alpha = false, resetAlpha = false, placeGround = false,
         setRot = false, getRot = false;
    // The help-text pair (BEGIN/END_TEXT_COMMAND_DISPLAY_HELP)
    // is GONE (2026-11-15, helptext inventory D2): the game's
    // own help bar is dead — zero call sites — and the flags
    // those probes wrote were never read anywhere.
};
extern TrafficMgr g_tm;

struct DuiOp {
    int32_t stage;   // 0 closed, 1 deploying, 2 open
    int32_t layout;  // template index in use (kDuiTemplates)
    float ax, ay, az;      // anchor: the officer's spot at open
    float heading;         // anchor heading, degrees
    float inspX, inspY, inspZ; // the inspection point (world)
    Object objs[kChkMaxProps]; // deployed prop handles
    int32_t objCount;
    int32_t skipped;       // template props dropped at deploy
    int32_t zone;          // funnel speed-zone index
    bool zoneLive;
    int32_t deployAt;      // staged-load deadline (game timer)
    Vehicle detainedVeh;   // the stop car this operation owns
    Ped detainedDriver;
    int32_t phase;   // 0 idle, 1 car driving to the point,
                     // 2 checking at the point, 3 DUI pending
    bool seeded;     // impairment seeded for the detained stop
    bool verdictDone, verdictDui, towAsked;
    Vehicle candVeh; // cached detain candidate (500 ms scan)
    Ped candDriver;
    int32_t nextTick;
    int32_t nDetained, nReleased, nDui, nFled;
    bool adopted;    // running on a preset's standing setup:
                     // the props are fixtures — close leaves
                     // them standing (objCount stays 0)
    Blip blip;       // the live-operation blip (temporary and
                     // Free deployments; an adopted operation
                     // flashes its home blip instead)
};

struct ChkHomeState {
    Blip blip[2];      // per-preset home blip, 0 = none
    bool flash[2];     // adoption flash wanted per home
    int32_t lastTick;  // keeper cadence stamp
};

extern TmLogState g_tmLog;
extern TmNatives g_tmn;
extern TmStore* g_tmStore;
extern DuiOp g_chk;
extern ChkHomeState g_chkHome;

bool ChkSelfTest(ChkTestOut& out);
bool TmSceneSelfTest();
void ChkPress();
void ChkTick();

void TmMenuActivateRow(int32_t row);
void TmMenuAdjustRow(int32_t row, int32_t dir);
void TmMenuFooter(StrBuf& out);
void TmMenuRow(int32_t row, const char*& label, StrBuf& value);
int32_t TmMenuRowCount();
