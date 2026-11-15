#pragma once
// Duty / welcome / locker / garage declarations (extracted
// from core.h, LSPDNX Phase 2 step 6c): duty-point constants,
// the garage + character-look + welcome-log state types, the
// duty externs and prototypes, and the locker menu hooks. The
// FaceStore / OutfitStore / LastDutyStore structs (in-class
// bodies) are position-pinned and stay in core.h; forward
// declarations for their pointer externs live here. StationDef
// itself is defined in data_tables.h. Definitions: duty.cpp
// + core.cpp (state storage).

struct FaceStore;
struct OutfitStore;
struct LastDutyStore;

constexpr int32_t kStationBlipCheckMs = 2000;
constexpr float kDutyPointRange = 2.0f; // prompt / press / duty gate
constexpr float kDutyPointFloor = 2.5f; // |dz| floor tolerance (duty's own spec)
constexpr float kDutyFlowHold = 4.0f;   // open-flow-menu lapse radius
extern const int32_t kStationCount;
struct StationDef;

bool WelcomeSelfTest(int32_t& elemsOut, int32_t& censusOut);
extern bool g_welcomeGate;
bool DutyPointHolds();
bool GaragePromptHolds();

struct GarageState {
    Vehicle vehicle = 0; // the one tracked LSPDNX vehicle
    uint32_t model = 0;
    int32_t spawnStage = 0; // 0 idle, 1 = model loading
    uint32_t pendingModel = 0;
    int32_t pendingStation = -1;
    int32_t deadline = 0;
    // Scene preview (see GaragePreviewTick): a showroom copy of the
    // vehicle the selection scene rests on, standing frozen at the
    // station's spawn position.
    Vehicle preview = 0;        // the live preview entity (0 = none)
    uint32_t previewModel = 0;  // model of the live preview entity
    int32_t previewStation = -1;
    int32_t previewStage = 0;   // 0 idle, 1 = model loading
    uint32_t previewWantModel = 0; // highlighted row's model (0 = none)
    int32_t previewWantStation = -1;
    int32_t previewDeadline = 0;
    bool previewBlocked = false; // the wanted row gets no preview
                                 // (load failed / spawn pad occupied /
                                 // natives missing) until the highlight
                                 // changes
    bool lastOnDuty = false;     // duty edge drops the preview
};

struct CharLookState {
    int32_t uniform = -1; // -1 = Default, else kUniforms index
    int32_t v[7] = {0, 0, 0, 0, 0, 0, -1}; // kCharSlots order
    bool touched = false; // any outfit/slider adjust this session
};

struct WelcomeLogState {
    bool shown = false;
    bool dismissed = false;
    int32_t dismissWhy = -1; // census control id, or -1 = timeout
    bool failsafe = false;
    int32_t holdId = -1; // first tail id still down at the failsafe
    bool lifted = false;
    int32_t liftMs = 0; // dismiss -> gate lift, ms
};

extern OutfitStore* g_outfitStore;
extern LastDutyStore* g_lastDutyStore;
extern FaceStore* g_faceStore;
extern GarageState g_garage;
extern Blip g_stationBlips[];
extern CharLookState g_charLook;
extern uint32_t g_stationLogLastSaveAt;
extern WelcomeLogState g_welcomeLog;

bool DutyPointContext(Ped ped, bool ready, float maxDist, int32_t& stationOut);
void GarageClaimPreview();
void GarageDeletePreview();
void GarageRequestSpawn(uint32_t model, int32_t station);
void GarageSpawnPos(const StationDef& s, float& sx, float& sy, float& sz, float& hd);
bool GarageZoneStation(int32_t& stationOut);
bool StationGaragePos(const StationDef& s, float& x, float& y, float& z);
void DutyFlowTick();
void GarageSceneTick();
void LockerSceneTick();
void GarageTick();
void ApplyPendingDuty();
void DutyStageTick();
int32_t DutyLoadoutAgency();
void LastDutyCapture();

int32_t LockerMenuRowCount();
const char* LockerMenuRowDesc(int32_t row);
bool DutyFlowContextHolds();
void LockerConfirm();
void LockerMenuAdjustRow(int32_t row, int32_t dir);
void LockerMenuRow(int32_t row, const char*& label, StrBuf& value);
void DutyPhoneTick();
void DutyTaxiHailTick();
void DutyCarLockTick();
void DutyCarBlipTick();
// Blip variety N3 (2026-11-14): the duty car's own map mark —
// defined in menu.cpp beside the lock tick that tracks the
// car, declared here so BlipHandleIsLiveOther (the graveyard's
// live set) can see the handle.
extern Blip g_dutyCarBlip;
