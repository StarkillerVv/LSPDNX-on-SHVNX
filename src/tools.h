#pragma once
// Tools declarations (extracted from core.h, LSPDNX Phase 2
// step 3b): Speed Radar + ALPR state types, the LXP9 settings
// pack/unpack prototypes, the tick/panel prototypes and the
// Tools menu-row hooks. ORDER-INERT declarations only - the
// ToolsStore struct (in-class bodies) is position-pinned and
// stays in core.h; a forward declaration lives here for the
// g_toolsStore extern. Definitions: tools.cpp + core.cpp.

struct ToolsStore;

constexpr bool kToolsDrawsOffForCr03Test = false;
constexpr uint32_t kStoreTagTools = 0x4C585039u;    // LXP9
constexpr int32_t kToolsDlsBase = 6;
constexpr int32_t kToolsCaptureCap = 4;

bool ToolsStoreSelfTest();
bool ToolsAlprSelfTest();
bool ToolsRadarSelfTest();
const char* ToolsAlprFlagText(int32_t flag);
int32_t ToolsAlprFlagFor(int32_t slot, bool existed);
bool ToolsAlprFlagIsStolen(int32_t flag);
Vehicle ToolsFlaggedVehicle();

void ToolsPack(const int32_t v[8], uint32_t (&w)[8]);
void ToolsUnpack(const uint32_t (&w)[8], int32_t v[8]);

struct ToolsRead {
    char plate[16];
    int32_t flag;
    int32_t quad;
    int32_t at;
};

struct ToolsCapture {
    Vehicle veh;
    Blip blip;
    int32_t at;    // capture time (newest = the flag mirror)
    int32_t until; // blip expiry (at + 60 s)
};

struct ToolsState {
    // poll (optimization restructure, 2026-10-19): every
    // world-entity native the Tools systems make outside an
    // event runs on this 250 ms poll; the per-frame tick keeps
    // only flag/alert housekeeping and draws the panels from
    // the state the poll cached.
    int32_t pollAt;
    bool ctxLive; // the poll's last ToolsContext verdict
    bool gunLive; // the poll's speedgun-context verdict
                  // (VST-14): the shared readout draws for
                  // the gun only while this stands, so a
                  // seated officer sees no frozen gun line
    // radar
    Vehicle targetVeh;
    int32_t targetSpeed; // display units
    int32_t targetZone;  // ToolsZoneOf space
    float patrolMps;
    bool zoneFront, zoneLeft, zoneRear; // active zones, cached
                                        // by the sweep as state
    ToolsCapture captures[kToolsCaptureCap]; // standing captures
    // Radius feedback marker (amendment, 2026-10-19): armed by
    // a Radius adjustment, anchored where it happened; the
    // ring lives 1 s and never follows the vehicle.
    float markX, markY, markZ;
    int32_t markRadius;
    int32_t markUntil; // 0 = no marker standing
    Vehicle flagVeh; // preference mirror: the NEWEST live
                     // capture (the stop link's vehicle)
    Blip flagBlip;
    int32_t flagUntil;
    // (No model mirror: the flagged car's model was cached in
    // the entry + a flagModel mirror under the CR-03 pre-audit
    // S-2 fix, so the FLAGGED hint never called a native on
    // the retained flag handle. The hint was removed in the
    // 2026-10-19 presentation rework, the cache had no reader
    // after that, and the field pair was removed as dead
    // under G-12, 2026-10-28.)
    // alpr
    int32_t silenceUntil; // hit-alert silence (INI: 30 s)
    int32_t lastScanAt;   // event-shaped scan schedule: the
    float lastScanX;      // last scan's time and place; a new
    float lastScanY;      // scan is earned by displacement or
    bool scanPosValid;    // the backstop (ToolsPoll)
    ToolsRead reads[6];
    int32_t readHead;
    int32_t readCount;
    bool alertPin;
    char alertPlate[16];
    int32_t alertFlag;
    Vehicle alertVeh;
    Blip alertBlip;
    int32_t alertUntil;
    // widgets
    bool txdAsked;
};

struct ToolsLogState {
    int32_t reads = 0;      // ALPR plate reads this session
    int32_t hits = 0;       // ALPR hits (flag != 0) this session
    int32_t overspeeds = 0; // radar overspeed locks this session
    int32_t sweeps = 0;     // radar candidate sweeps this session
    // GET_ALL_VEHICLES instrumentation (CR-03): the W-01 ABI
    // watch made measurable — every Tools enumeration records
    // the native's raw return, the post-call cap word, and
    // whether the canary past the scratch buffer survived.
    int32_t enumCalls = 0;  // ToolsEnumerate invocations
    int32_t enumMaxRaw = 0; // max raw return value seen
    int32_t enumMaxBuf0 = 0; // max post-call buf[0] seen
    int32_t enumOver = 0;   // calls whose raw return beat the cap
    int32_t enumCanary = 0; // canary violations (would convict W-01)
};

extern ToolsLogState g_toolsLog;
extern ToolsState g_tools;
extern ToolsStore* g_toolsStore;

int32_t ToolsMenuRowCount();
void ToolsRadiusMarkArm(int32_t radius);
void ToolsTick();
// Whole-mod draw census (fourth render-thread crash,
// 2026-11-15): bit 1 = the radar/speedgun readout draws
// this frame, bit 2 = the ALPR cards draw. Mirrors the
// draw site's own gates exactly (suspend included), so the
// census names what actually drew — read-only, no natives.
int32_t ToolsDrawMask();
void ToolsBeep(bool strong);
bool ToolsTxdReady();
void ToolsPanelRect(float cx, float cy, float w, float h, bool txd);
void ToolsMenuAdjustRow(int32_t row, int32_t dir);
void ToolsMenuFooter(StrBuf& out);
void ToolsMenuRow(int32_t row, const char*& label, StrBuf& value);
