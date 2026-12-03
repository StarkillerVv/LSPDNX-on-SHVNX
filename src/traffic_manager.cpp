// LSPDNX — Traffic Manager + DUI checkpoint.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (Traffic Manager + checkpoint sections).
#include "core.h"
#include "menu.h"
#include "pullover.h"
#include "custody.h"
#include "doorlock.h"
#include "dui_tables.h"

// ---------- Traffic Manager (main menu page 10) ------------------------------
// The scene builder (TRAFFICMANAGER.md; prep in the goal
// workspace's LSPDNX-TRAFFICMANAGER-PREP.md): a 47-prop catalog
// placed into the world through a modal placement editor, saved
// and loaded as numbered scenes, with two traffic behaviour
// layers over the placed set — obstacle braking and per-prop
// speed zones. Behaviour and data are a clean-room
// reimplementation of ChillTrafficManager v1.0.2's (BB, all
// rights reserved — no code or text copied); the speed-zone
// layer is TrafficBlock's mechanism (NightYield — licence
// permits reuse with credit; credited in TRAFFICMANAGER.md).
//
// StarkillerVv put the page in the MAIN MENU (2026-10-18:
// "Add trafficmanagrr page to main menu"), next to DLS — the
// prep's independent-context-menu placement is superseded by
// his word; the placement EDITOR stays a modal in-world state
// with its own input capture, in the Mark Position idiom.
//
// Seams, deliberately not built this pass (no rows for them):
// custom paths (the prep's TM-4) and TrafficBlock's Siren
// Traffic Stop auto-zone (TM-5's second half).

constexpr float kTmPlaceMaxDist = 30.0f; // placement reach from
                                         // the player (the
                                         // catalog's
                                         // MaxPlacementDistance)
constexpr float kTmPlaceSpeed = 6.0f;    // placement slide, m/s
constexpr int32_t kTmLoadTimeoutMs = 5000; // staged model loads
                                           // (the catalog's
                                           // ModelLoadTimeoutMs)
constexpr int32_t kTmScanMs = 175; // obstacle scan cadence
constexpr int32_t kTmVehPoolCap = 512; // GET_ALL_VEHICLES scratch

// Every native probed before first use (the Phase 2 pattern);
// each feature degrades on its own probe — no catalog native,
// no placement; no zone natives, placed props simply carry no
// zones; no temp-action, the braking layer rests.
TmNatives g_tmn;
void ProbeTmNatives() {
    if (g_tmn.probed) return;
    g_tmn.probed = true;
    g_tmn.createObj = nativeIsAvailable(0x0e536d72ab30f4c8ULL);  // CREATE_OBJECT
    g_tmn.deleteObj = nativeIsAvailable(0x4bda5afd88c085ebULL);  // DELETE_OBJECT
    g_tmn.mission = nativeIsAvailable(0x2d58a6131679d82cULL);    // SET_ENTITY_AS_MISSION_ENTITY
    g_tmn.reqModel = nativeIsAvailable(0xd69a0c3662175e68ULL);   // REQUEST_MODEL
    g_tmn.hasModel = nativeIsAvailable(0x0152aa00fa3130f1ULL);   // HAS_MODEL_LOADED
    g_tmn.modelValid = nativeIsAvailable(0x61adf697df551da6ULL); // IS_MODEL_VALID
    g_tmn.inCdImage = nativeIsAvailable(0x51046eee00e2bbdaULL);  // IS_MODEL_IN_CDIMAGE
    g_tmn.groundZ = nativeIsAvailable(0x9cd4cbf2bbe10f00ULL);    // GET_GROUND_Z_FOR_3D_COORD
    g_tmn.camCoord = nativeIsAvailable(0xcb284f809b594322ULL);   // GET_GAMEPLAY_CAM_COORD
    g_tmn.camRot = nativeIsAvailable(0x9c0ed16b4f524508ULL);     // GET_GAMEPLAY_CAM_ROT
    g_tmn.shapeStart = nativeIsAvailable(0x53dfe85fc69724bdULL); // START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE
    g_tmn.shapeResult = nativeIsAvailable(0xb2d581bd7446bbe9ULL);// GET_SHAPE_TEST_RESULT
    g_tmn.getAllVeh = nativeIsAvailable(0xa0547b659f4e7b59ULL);  // GET_ALL_VEHICLES
    g_tmn.tempAction = nativeIsAvailable(0xcd41d6f721cb9c3aULL); // TASK_VEHICLE_TEMP_ACTION
    g_tmn.tyreBurst = nativeIsAvailable(0x7517a117ea38d570ULL);  // SET_VEHICLE_TYRE_BURST
    g_tmn.tyreCheck = nativeIsAvailable(0xb4c63f21d1dc6c23ULL);  // IS_VEHICLE_TYRE_BURST
    g_tmn.driveStyle = nativeIsAvailable(0x27be5555cdf6f983ULL); // SET_DRIVE_TASK_DRIVING_STYLE
    g_tmn.missionEnt = nativeIsAvailable(0xa6a089369417736eULL); // IS_ENTITY_A_MISSION_ENTITY
    g_tmn.inCombat = nativeIsAvailable(0xced7266bab0bdc20ULL);   // IS_PED_IN_COMBAT
    g_tmn.fleeing = nativeIsAvailable(0x51b334b227ec8042ULL);    // IS_PED_FLEEING
    g_tmn.pedHuman = nativeIsAvailable(0xfd0bdfe16368a58aULL);   // IS_PED_HUMAN
    g_tmn.seatPed = nativeIsAvailable(0xab793ea186ab8daaULL);    // GET_PED_IN_VEHICLE_SEAT
    g_tmn.velocity = nativeIsAvailable(0xc35fbd95659582c4ULL);   // GET_ENTITY_VELOCITY
    g_tmn.zoneAdd = nativeIsAvailable(0xbf1778fe3ac12e6eULL);    // ADD_ROAD_NODE_SPEED_ZONE
    g_tmn.zoneRemove = nativeIsAvailable(0x11240d265de9105fULL); // REMOVE_ROAD_NODE_SPEED_ZONE
    g_tmn.nodeHead = nativeIsAvailable(0x0fbea22dbe03ac23ULL);   // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING (Close Road)
    g_tmn.freeze = nativeIsAvailable(0x5c65dddc219b3aa5ULL);      // FREEZE_ENTITY_POSITION
    g_tmn.invincible = nativeIsAvailable(0x9210f85e9cd785f1ULL); // SET_ENTITY_INVINCIBLE
    g_tmn.noBreak = nativeIsAvailable(0x9b08a23707ebc5abULL);     // SET_DISABLE_BREAKING
    g_tmn.noFrag = nativeIsAvailable(0x4133f882b7793ee5ULL);     // SET_DISABLE_FRAG_DAMAGE
    g_tmn.collision = nativeIsAvailable(0x959e1626cbc7d38aULL);  // SET_ENTITY_COLLISION
    g_tmn.alpha = nativeIsAvailable(0x8b9ad14c7d42cc13ULL);      // SET_ENTITY_ALPHA
    g_tmn.resetAlpha = nativeIsAvailable(0xeafaf9ed80db448dULL); // RESET_ENTITY_ALPHA
    g_tmn.placeGround = nativeIsAvailable(0x82af23f360c69caeULL);// PLACE_OBJECT_ON_GROUND_PROPERLY
    g_tmn.setRot = nativeIsAvailable(0x8ce3d365f064f69eULL);     // SET_ENTITY_ROTATION
    g_tmn.getRot = nativeIsAvailable(0x63a8bf5e6c2bf85cULL);     // GET_ENTITY_ROTATION
}

// One placed prop: the live object plus everything the traffic
// layers and the scene serializer need to know about it. The
// position is cached at placement (nothing moves a placed prop
// afterwards — they are frozen), and re-read live at save time.

// The whole subsystem state. Plain members, zero-initialized
// (the state rule — the Pullover struct's reasoning); the
// settings defaults (all four toggles ON, the source tools'
// defaults) are applied by TmInit, not by initializers.
TrafficMgr g_tm;
// The placement stand-down predicate forward-declared above
// DlsTick (AUDIT-I F2): exactly the two placement state reads,
// nothing else.
bool PlacementActive() { return g_place.active || g_tm.placing; }
int32_t g_tmVehBuf[kTmVehPoolCap + 1]; // GET_ALL_VEHICLES scratch
                                       // (script-array layout:
                                       // [0] = capacity)

// The page's persisted knobs, journaled like the other stores
// (tag 0x4C585036 = "LXP6", files lspdnx-tm-a.bin / -b.bin):
// w0 repeat, w1 ground snap, w2 zones, w3 braking, w4 scene
// slot, w5 selected catalog index + 1 (0 = none stored),
// w6 DUI checkpoint layout + 1 (0 = none stored), w7 spare.
TmStore* g_tmStore = nullptr;
void TmStoreSave() {
    if (g_tmStore) g_tmStore->Save();
}

// Publish the log snapshot (stations.txt's Traffic Manager
// section) from live state; called wherever the state moves.
void TmLogSync() {
    g_tmLog.placed = g_tm.placedCount;
    int32_t zones = 0;
    for (int32_t i = 0; i < g_tm.placedCount; ++i)
        if (g_tm.placed[i].zoneLive) ++zones;
    g_tmLog.zones = zones;
    g_tmLog.zonesOn = g_tm.zonesOn;
    g_tmLog.brakingOn = g_tm.brakingOn;
    for (int32_t s = 0; s < kTmSceneSlots; ++s)
        g_tmLog.slots[s] =
            g_tm.slotHas[s] ? g_tm.slotCount[s] : -1;
    g_stationLogDirty = true;
}

// Catalog validation, the source tool's own first-open check:
// IS_MODEL_VALID + IS_MODEL_IN_CDIMAGE gate the cycle. (The
// prep also named IS_MODEL_AN_OBJECT; it exists in neither
// dev_ng's headers nor the SDK's natives.h, so the operative
// second gate is the placement-time staged load — a model that
// passes here but still will not stream is dropped then, with
// the same log line. See TRAFFICMANAGER.md.)
void TmValidateCatalog() {
    if (g_tm.validated) return;
    ProbeTmNatives();
    g_tm.validated = true;
    g_tmLog.validated = true;
    g_tmLog.valNative = g_tmn.modelValid && g_tmn.inCdImage;
    StrBufT<300> dropped;
    int32_t valid = 0;
    for (int32_t i = 0; i < kTmCatalogCount; ++i) {
        bool ok = true;
        if (g_tmLog.valNative)
            ok = STREAMING::IS_MODEL_VALID(kTmCatalog[i].model) &&
                 STREAMING::IS_MODEL_IN_CDIMAGE(kTmCatalog[i].model);
        g_tm.valid[i] = ok;
        if (ok) {
            ++valid;
        } else {
            if (dropped.len) dropped.Add(", ");
            dropped.Add(kTmCatalog[i].name);
        }
    }
    g_tm.validCount = valid;
    g_tmLog.valid = valid;
    for (int32_t i = 0; i <= dropped.len && i < 300; ++i)
        g_tmLog.dropped[i] = dropped.buf[i];
    if (!g_tm.valid[g_tm.selCat]) {
        // The stored/default selection names a dropped prop:
        // walk to the first one that streams.
        for (int32_t i = 0; i < kTmCatalogCount; ++i)
            if (g_tm.valid[i]) {
                g_tm.selCat = i;
                break;
            }
    }
    g_stationLogDirty = true;
}
int32_t TmValidCount() { return g_tm.validCount; }

// One catalog step through the VALID entries only (dropped
// props are not in the cycle, the source tool's behaviour).
void TmCatStep(int32_t dir) {
    if (g_tm.validCount <= 0) return;
    int32_t c = g_tm.selCat;
    for (int32_t n = 0; n < kTmCatalogCount; ++n) {
        c = (c + dir + kTmCatalogCount) % kTmCatalogCount;
        if (g_tm.valid[c]) break;
    }
    if (c != g_tm.selCat) {
        g_tm.selCat = c;
        TmStoreSave();
    }
}

// ---------- scenes (binary format, journaled slots) --------------------------
// One file per slot would risk a torn write eating the only
// copy, so each slot is an A/B journal pair in the other
// stores' spirit: a save writes the file that does NOT hold
// the newest valid record, with the sequence bumped; a load
// takes the newest record that parses. Record = model u32 +
// position 3 x f32 + rotation 3 x f32 = 28 B; header 16 B;
// a full 250-prop scene is 7,016 B — far inside the 64 KiB
// scriptSaveFile cap (the prep's arithmetic, with paths out
// of scope). Names are flat basenames: tm-scene<slot>-a.bin.
struct TmSceneHead {
    uint32_t magic, seq, count, crc;
};
struct TmSceneRec {
    uint32_t model;
    float x, y, z, pitch, roll, yaw;
};
constexpr uint32_t kTmSceneMagic = 0x4C58544Du; // "LXTM"
uint8_t g_tmSceneBuf[sizeof(TmSceneHead) +
                     kTmMaxPlaced * sizeof(TmSceneRec)];
uint8_t g_tmSceneBuf2[sizeof(TmSceneHead) +
                      kTmMaxPlaced * sizeof(TmSceneRec)];
TmSceneRec g_tmRecs[kTmMaxPlaced]; // save/load scratch

uint32_t TmCrc32(const uint8_t* p, uint32_t n) {
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int32_t k = 0; k < 8; ++k)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return crc ^ 0xFFFFFFFFu;
}
size_t TmSceneSerialize(uint8_t* buf, const TmSceneRec* recs,
                        int32_t count, uint32_t seq) {
    TmSceneHead h;
    h.magic = kTmSceneMagic;
    h.seq = seq;
    h.count = uint32_t(count);
    h.crc = TmCrc32(reinterpret_cast<const uint8_t*>(recs),
                    uint32_t(count) * uint32_t(sizeof(TmSceneRec)));
    __builtin_memcpy(buf, &h, sizeof(h));
    __builtin_memcpy(buf + sizeof(h), recs,
                     size_t(count) * sizeof(TmSceneRec));
    return sizeof(h) + size_t(count) * sizeof(TmSceneRec);
}
bool TmSceneParse(const uint8_t* buf, size_t bytes, TmSceneRec* out,
                  int32_t& countOut, uint32_t& seqOut) {
    if (bytes < sizeof(TmSceneHead)) return false;
    TmSceneHead h;
    __builtin_memcpy(&h, buf, sizeof(h));
    if (h.magic != kTmSceneMagic) return false;
    if (h.count > uint32_t(kTmMaxPlaced)) return false;
    if (bytes < sizeof(h) + size_t(h.count) * sizeof(TmSceneRec))
        return false;
    const uint32_t crc = TmCrc32(buf + sizeof(h),
                                 h.count * uint32_t(sizeof(TmSceneRec)));
    if (crc != h.crc) return false;
    if (out)
        __builtin_memcpy(out, buf + sizeof(h),
                         size_t(h.count) * sizeof(TmSceneRec));
    countOut = int32_t(h.count);
    seqOut = h.seq;
    return true;
}
// Journal pick between two candidate files: index of the
// newest VALID one (0 = a, 1 = b), or -1 when neither parses.
int32_t TmPickNewest(bool aOk, uint32_t aSeq, bool bOk, uint32_t bSeq) {
    if (aOk && bOk) return bSeq > aSeq ? 1 : 0;
    if (bOk) return 1;
    if (aOk) return 0;
    return -1;
}
void TmSceneFileName(int32_t slot, int32_t file, StrBuf& out) {
    out.Add("tm-scene");
    out.Num(slot + 1);
    out.Add(file ? "-b.bin" : "-a.bin");
}
// Read one journal file; true when it holds a valid record.
bool TmSceneReadFile(int32_t slot, int32_t file, TmSceneRec* out,
                     int32_t& countOut, uint32_t& seqOut) {
    StrBuf fn;
    TmSceneFileName(slot, file, fn);
    size_t bytes = 0;
    if (!scriptReadFile(fn.buf, g_tmSceneBuf2, sizeof(g_tmSceneBuf2),
                        &bytes))
        return false;
    return TmSceneParse(g_tmSceneBuf2, bytes, out, countOut, seqOut);
}
void TmSlotDiscover(int32_t slot) {
    int32_t cA = 0, cB = 0;
    uint32_t sA = 0, sB = 0;
    const bool aOk = TmSceneReadFile(slot, 0, nullptr, cA, sA);
    const bool bOk = TmSceneReadFile(slot, 1, nullptr, cB, sB);
    const int32_t pick = TmPickNewest(aOk, sA, bOk, sB);
    g_tm.slotKnown[slot] = true;
    g_tm.slotHas[slot] = pick >= 0;
    g_tm.slotCount[slot] = pick == 1 ? cB : pick == 0 ? cA : 0;
    g_tm.slotSeq[slot] = pick == 1 ? sB : pick == 0 ? sA : 0;
    g_tm.slotFile[slot] = pick >= 0 ? pick : 0;
}

// The boot self-test's scene check: two synthetic records
// through serialize -> parse with every field intact, plus
// the journal pick over fabricated candidates. Pure buffer
// work — no files touched, no state moved.
bool TmSceneSelfTest() {
    TmSceneRec in[2];
    in[0].model = 0xc2339364u;
    in[0].x = 123.5f; in[0].y = -456.25f; in[0].z = 30.75f;
    in[0].pitch = 1.5f; in[0].roll = -2.5f; in[0].yaw = 179.0f;
    in[1].model = 0x3feed2e2u;
    in[1].x = -1.0f; in[1].y = 2.0f; in[1].z = 3.0f;
    in[1].pitch = 0.0f; in[1].roll = 0.0f; in[1].yaw = -90.5f;
    uint8_t buf[sizeof(TmSceneHead) + 2 * sizeof(TmSceneRec)];
    const size_t n = TmSceneSerialize(buf, in, 2, 7);
    TmSceneRec out[2];
    int32_t count = 0;
    uint32_t seq = 0;
    if (!TmSceneParse(buf, n, out, count, seq)) return false;
    if (count != 2 || seq != 7) return false;
    for (int32_t i = 0; i < 2; ++i)
        if (out[i].model != in[i].model || out[i].x != in[i].x ||
            out[i].y != in[i].y || out[i].z != in[i].z ||
            out[i].pitch != in[i].pitch || out[i].roll != in[i].roll ||
            out[i].yaw != in[i].yaw)
            return false;
    // A corrupted payload must fail the CRC, and the journal
    // pick must prefer the newer valid file either way round.
    buf[sizeof(TmSceneHead) + 3] ^= 0xFFu;
    if (TmSceneParse(buf, n, out, count, seq)) return false;
    if (TmPickNewest(true, 3, true, 9) != 1) return false;
    if (TmPickNewest(true, 9, true, 3) != 0) return false;
    if (TmPickNewest(false, 0, true, 1) != 1) return false;
    if (TmPickNewest(true, 1, false, 0) != 0) return false;
    if (TmPickNewest(false, 0, false, 0) != -1) return false;
    return true;
}

// First-touch setup: the source tools' defaults, the persisted
// knobs over them, catalog validation, scene slot discovery.
void TmInit() {
    if (g_tm.initDone) return;
    g_tm.initDone = true;
    g_tm.repeat = true;
    g_tm.groundSnap = true;
    g_tm.zonesOn = true;
    g_tm.brakingOn = true;
    if (g_tmStore) g_tmStore->Load();
    TmValidateCatalog();
    for (int32_t s = 0; s < kTmSceneSlots; ++s) TmSlotDiscover(s);
    TmLogSync();
}

// ---------- placed set -------------------------------------------------------
// A placed prop's obstacle radius (0 = not an obstacle), from
// its catalog entry; scene records of unknown models have no
// catalog entry and are never obstacles.
float TmObstacleRadius(const TmPlaced& p) {
    if (p.cat < 0 || p.cat >= kTmCatalogCount) return 0.0f;
    return float(kTmCatalog[p.cat].radius100) * 0.01f;
}
// The speed-zone radius for a placed prop: TrafficBlock's two
// values, mapped across the catalog families — 5 m for the
// Barriers family, 2 m for every other obstacle family (its
// cone value; Road Posts and Road Signs define no value of
// their own in either source), target speed 0 in both cases.
// Non-obstacles get no zone.
float TmZoneRadius(const TmPlaced& p) {
    if (TmObstacleRadius(p) <= 0.0f) return 0.0f;
    if (p.cat >= 0 && p.cat < kTmCatalogCount &&
        kTmCatalog[p.cat].family == 2)
        return 5.0f;
    return 2.0f;
}
void TmZoneCreate(TmPlaced& p) {
    if (p.zoneLive || !g_tm.zonesOn || !g_tmn.zoneAdd) return;
    const float r = TmZoneRadius(p);
    if (r <= 0.0f) return;
    const int32_t idx = VEHICLE::ADD_ROAD_NODE_SPEED_ZONE(
        MakeVec(p.x, p.y, p.z), r, 0.0f, false);
    if (idx >= 0) {
        p.zone = idx;
        p.zoneLive = true;
    }
}
void TmZoneRemove(TmPlaced& p) {
    if (!p.zoneLive) return;
    p.zoneLive = false;
    if (g_tmn.zoneRemove) VEHICLE::REMOVE_ROAD_NODE_SPEED_ZONE(p.zone);
}
// The TrafficBlock hardening, applied to every placed prop:
// frozen, invincible, unbreakable (its SET_DISABLE_BREAKING /
// SET_DISABLE_FRAG_DAMAGE pair), and a mission entity so the
// game's cleanup leaves the scene standing.
void TmHardenPlaced(Object obj) {
    if (g_tmn.mission) ENTITY::SET_ENTITY_AS_MISSION_ENTITY(obj, true, true);
    if (g_tmn.freeze) ENTITY::FREEZE_ENTITY_POSITION(obj, true);
    if (g_tmn.invincible) ENTITY::SET_ENTITY_INVINCIBLE(obj, true);
    if (g_tmn.noBreak) PHYSICS::SET_DISABLE_BREAKING(obj, true);
    if (g_tmn.noFrag) PHYSICS::SET_DISABLE_FRAG_DAMAGE(obj, true);
}
// Register a freshly spawned object as placed. The caller has
// already hardened it; this records the bookkeeping, reads the
// transform back live, and attaches the speed zone. Returns
// false when the set is full and nothing was recorded — the
// caller then owns deleting the object it created, so a
// refused registration never strands an untracked prop in the
// world (G-02, 2026-10-28 gameplay audit: the old void
// contract made refusal undetectable, and the scene loader
// and placement confirm created orphans at the cap).
bool TmRegisterPlaced(Object obj, uint32_t model, int32_t cat) {
    if (g_tm.placedCount >= kTmMaxPlaced) return false;
    TmPlaced& p = g_tm.placed[g_tm.placedCount];
    p.obj = obj;
    p.model = model;
    p.cat = cat;
    p.zone = 0;
    p.zoneLive = false;
    p.callout = false;
    p.pursuit = false;
    p.chkpt = false;
    p.home = -1;
    const Vector3 c = ENTITY::GET_ENTITY_COORDS(obj, false);
    p.x = c.x;
    p.y = c.y;
    p.z = c.z;
    p.heading = ENTITY::GET_ENTITY_HEADING(obj);
    ++g_tm.placedCount;
    TmZoneCreate(p);
    TmLogSync();
    return true;
}
void TmDeletePlacedAt(int32_t i) {
    if (i < 0 || i >= g_tm.placedCount) return;
    TmPlaced& p = g_tm.placed[i];
    TmZoneRemove(p);
    if (p.obj && ENTITY::DOES_ENTITY_EXIST(p.obj) && g_tmn.deleteObj) {
        Object o = p.obj;
        ENTITY::DELETE_OBJECT(&o); // the SDK files DELETE_OBJECT
                                   // under ENTITY (hash matches
                                   // dev_ng's commands_object)
    }
    for (int32_t j = i; j + 1 < g_tm.placedCount; ++j)
        g_tm.placed[j] = g_tm.placed[j + 1];
    --g_tm.placedCount;
    TmLogSync();
}
constexpr uint32_t kTmBarricadeModel = 0xf7752d66u; // prop_barrier_work05
void TmLoadCancel(); // below; Clear and Delete Last call it
void TmPlaceCancel(bool silent); // placement section, below
void TmClearSet(bool announce) {
    TmLoadCancel();
    // G-14 I-A: a Clear that cancels a stage-1 closure (model
    // requested, not yet loaded) releases the barricade model
    // before the stage is forgotten — the loaded path already
    // released at spawn, so stage 2 must NOT release again.
    if (g_tm.closeStage == 1)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kTmBarricadeModel);
    g_tm.closeStage = 0; // the closure's props die with the set
    g_tm.closeCount = 0;
    if (g_tm.placing) TmPlaceCancel(true);
    // The DUI standing setups are world fixtures, not scene
    // props: Clear Scene leaves them standing (their keeper
    // owns them). Everything else goes, owner-flagged or not —
    // the callout/pursuit/checkpoint sections reconcile their
    // vanished handles exactly as they always have. G-03
    // (2026-10-28 gameplay audit): the pursuit reconcile is
    // now told, not left to chance — if this clear took any
    // pursuit-owned prop, the deployment drops the handles it
    // can no longer trust before its outcome watch reads them.
    bool pursuitProps = false;
    for (int32_t i = g_tm.placedCount - 1; i >= 0; --i)
        if (g_tm.placed[i].home < 0) {
            if (g_tm.placed[i].pursuit) pursuitProps = true;
            TmDeletePlacedAt(i);
        }
    if (pursuitProps) PursuitTmPropsCleared();
    if (announce) Notify("Traffic Manager: scene cleared");
    TmLogSync();
}
void TmDeleteLast() {
    TmInit();
    TmLoadCancel();
    if (g_tm.placedCount <= 0) {
        Notify("Traffic Manager: nothing placed");
        return;
    }
    const int32_t cat = g_tm.placed[g_tm.placedCount - 1].cat;
    const bool pursuitProp =
        g_tm.placed[g_tm.placedCount - 1].pursuit;
    TmDeletePlacedAt(g_tm.placedCount - 1);
    if (pursuitProp) PursuitTmPropsCleared(); // G-03, as Clear
    StrBuf m;
    m.Add("Traffic Manager: removed ");
    m.Add(cat >= 0 && cat < kTmCatalogCount ? kTmCatalog[cat].name
                                            : "prop");
    m.Add(" (");
    m.Num(g_tm.placedCount);
    m.Add(" placed)");
    Notify(m.buf);
}
// The Zones row's flip, applied to the standing set: off
// removes every live zone, on re-creates them for the placed
// obstacles that lack one.
void TmZonesApply() {
    for (int32_t i = 0; i < g_tm.placedCount; ++i) {
        if (g_tm.zonesOn) TmZoneCreate(g_tm.placed[i]);
        else TmZoneRemove(g_tm.placed[i]);
    }
    TmLogSync();
}

// ---------- Close Road (PURSUIT-PREP section 2b, the TM port) ---------------
// AR's quick action lives on the Scene side, as the prep
// directs — not in the pursuit. One tap closes the player's
// current road at the nearest intersection: a line of Police
// Barricades across the road at the closest vehicle node ahead
// of the player (refused beyond 60 m). Each barricade carries
// its own per-prop speed zone through TmRegisterPlaced — the
// Barriers family's 5 m zone is the closure's slow zone, and
// it rides the Zones toggle like every placed prop. A second
// tap reopens (the line is deleted by handle). The props are
// NOT owner-flagged: they are the player's own scene props —
// they save into scenes, and Delete Last / Clear Scene treat
// them like any placement (Clear also drops this tracking).
// (kTmBarricadeModel is declared above TmClearSet, which
// releases it on a stage-1 cancel — G-14 I-A.)
int32_t TmCloseCatIndex() {
    for (int32_t i = 0; i < kTmCatalogCount; ++i)
        if (kTmCatalog[i].model == kTmBarricadeModel) return i;
    return -1;
}
void TmCloseRoadPress() {
    TmInit();
    ProbeTmNatives();
    if (g_tm.closeStage == 2) {
        // Reopen: delete the line by handle, then forget it.
        g_tm.closeStage = 0;
        for (int32_t i = 0; i < g_tm.closeCount; ++i) {
            for (int32_t j = 0; j < g_tm.placedCount; ++j) {
                if (g_tm.placed[j].obj == g_tm.closeObjs[i]) {
                    TmDeletePlacedAt(j);
                    break;
                }
            }
        }
        g_tm.closeCount = 0;
        Notify("Traffic Manager: road reopened");
        return;
    }
    if (g_tm.closeStage == 1) {
        Notify("Traffic Manager: closure deploying");
        return;
    }
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    if (!g_tmn.nodeHead || !g_tmn.createObj) {
        Notify("Traffic Manager: road closure unavailable");
        return;
    }
    if (g_tm.placedCount + 4 > kTmMaxPlaced) {
        Notify("Traffic Manager: scene full");
        return;
    }
    Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, true);
    const float ph = ENTITY::GET_ENTITY_HEADING(ped);
    const float rad = ph * 0.017453292f;
    Vector3 probe = MakeVec(pp.x + DoorSin(rad) * 25.0f,
                            pp.y + DoorCos(rad) * 25.0f, pp.z);
    Vector3 node;
    float nh = 0;
    if (!PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
            probe, &node, &nh, 1, 3.0f, 0.0f)) {
        Notify("Traffic Manager: no intersection in range");
        return;
    }
    const float dx = node.x - pp.x, dy = node.y - pp.y;
    if (DoorSqrt(dx * dx + dy * dy) > 60.0f) {
        Notify("Traffic Manager: no intersection in range");
        return;
    }
    g_tm.closeX = node.x;
    g_tm.closeY = node.y;
    g_tm.closeZ = node.z;
    g_tm.closeH = nh;
    g_tm.closeStage = 1;
    g_tm.closeDeadline = MISC::GET_GAME_TIMER() + 5000;
    STREAMING::REQUEST_MODEL(kTmBarricadeModel);
    Notify("Traffic Manager: closing the road ahead");
}
void TmCloseTick(int32_t now) {
    if (g_tm.closeStage == 1) {
        if (!STREAMING::HAS_MODEL_LOADED(kTmBarricadeModel)) {
            STREAMING::REQUEST_MODEL(kTmBarricadeModel);
            if (now > g_tm.closeDeadline) {
                // G-14 I-A: match the press's model request on
                // this exit too — the loaded path releases at
                // spawn; the timeout path released nowhere.
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                    kTmBarricadeModel);
                g_tm.closeStage = 0;
                Notify("Traffic Manager: barricades unavailable - "
                       "road stays open");
            }
            return;
        }
        static const float kLaterals[4] = {-4.5f, -1.5f, 1.5f,
                                           4.5f};
        const int32_t cat = TmCloseCatIndex();
        const float rad = g_tm.closeH * 0.017453292f;
        const float rx = DoorCos(rad), ry = -DoorSin(rad);
        g_tm.closeCount = 0;
        for (int32_t i = 0; i < 4; ++i) {
            Vector3 at = MakeVec(
                g_tm.closeX + rx * kLaterals[i],
                g_tm.closeY + ry * kLaterals[i], g_tm.closeZ);
            Object obj = OBJECT::CREATE_OBJECT(kTmBarricadeModel,
                                               at, false, false,
                                               false);
            if (!obj) continue;
            // Across the road, the block cars' convention.
            ENTITY::SET_ENTITY_HEADING(obj, g_tm.closeH + 90.0f);
            if (g_tmn.placeGround)
                OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
            TmHardenPlaced(obj);
            if (!TmRegisterPlaced(obj, kTmBarricadeModel, cat)) {
                // The set filled under us: do not strand an
                // untracked object in the world.
                Object o = obj;
                if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
                continue;
            }
            if (g_tm.closeCount < 6)
                g_tm.closeObjs[g_tm.closeCount++] = obj;
        }
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kTmBarricadeModel);
        if (g_tm.closeCount > 0) {
            g_tm.closeStage = 2;
            g_tm.closeCheckAt = now + 500;
            Notify("Traffic Manager: road closed");
        } else {
            g_tm.closeStage = 0;
            // G-14 I-D2: every registration was refused (the
            // set filled during the model wait) — this exit
            // used to be silent after "closing the road
            // ahead"; it now names the failure like the
            // timeout exit does.
            Notify("Traffic Manager: road closure failed "
                   "(scene full)");
        }
        return;
    }
    if (g_tm.closeStage == 2 && now >= g_tm.closeCheckAt) {
        g_tm.closeCheckAt = now + 500;
        // Reconcile: if the player removed the line by hand
        // (Delete Last / Clear), the closure no longer exists —
        // forget it quietly (their feed line already spoke).
        bool any = false;
        for (int32_t i = 0; i < g_tm.closeCount && !any; ++i)
            for (int32_t j = 0; j < g_tm.placedCount; ++j)
                if (g_tm.placed[j].obj == g_tm.closeObjs[i]) {
                    any = true;
                    break;
                }
        if (!any) {
            g_tm.closeStage = 0;
            g_tm.closeCount = 0;
        }
    }
}

// ---------- scene save / load ------------------------------------------------
void TmSceneSave() {
    // G-01 (2026-10-28 gameplay audit): never save while a scene
    // load is in flight. The save serializes the live registry —
    // during a load that is only the spawned-so-far subset — and
    // writes it as the slot's newest journal record, destroying
    // the complete saved scene; it also walks the shared
    // g_tmRecs scratch buffer the load tick is still reading,
    // corrupting the in-flight load itself. This guard is the
    // first statement, before TmInit / any store interaction, so
    // a refused save provably writes nothing and leaves the load
    // untouched. Wording mirrors TmPlaceStart's loading refusal.
    if (g_tm.loading) {
        Notify("Traffic Manager: a scene is still loading");
        return;
    }
    TmInit();
    ProbeTmNatives();
    const int32_t slot = g_tm.sceneSlot;
    if (g_tm.placedCount <= 0) {
        Notify("Traffic Manager: nothing placed to save");
        return;
    }
    // Callout-, pursuit- and checkpoint-owned props are
    // transient scene dressing, never part of a saved TM scene:
    // the copy compacts past them.
    int32_t w = 0;
    for (int32_t i = 0; i < g_tm.placedCount; ++i) {
        const TmPlaced& p = g_tm.placed[i];
        if (p.callout || p.pursuit || p.chkpt) continue;
        TmSceneRec& r = g_tmRecs[w++];
        r.model = p.model;
        // Serialize the LIVE transform: a prop the world moved
        // saves where it actually stands.
        if (p.obj && ENTITY::DOES_ENTITY_EXIST(p.obj)) {
            const Vector3 c = ENTITY::GET_ENTITY_COORDS(p.obj, false);
            r.x = c.x;
            r.y = c.y;
            r.z = c.z;
            if (g_tmn.getRot) {
                const Vector3 rot = ENTITY::GET_ENTITY_ROTATION(p.obj, 2);
                r.pitch = rot.x;
                r.roll = rot.y;
                r.yaw = rot.z;
            } else {
                r.pitch = 0.0f;
                r.roll = 0.0f;
                r.yaw = p.heading;
            }
        } else {
            r.x = p.x;
            r.y = p.y;
            r.z = p.z;
            r.pitch = 0.0f;
            r.roll = 0.0f;
            r.yaw = p.heading;
        }
    }
    if (w <= 0) {
        Notify("Traffic Manager: nothing placed to save");
        return;
    }
    const uint32_t seq = g_tm.slotSeq[slot] + 1;
    const size_t n = TmSceneSerialize(g_tmSceneBuf, g_tmRecs, w,
                                      seq);
    // Write the file that does NOT hold the newest valid record.
    const int32_t file = g_tm.slotHas[slot] ? (g_tm.slotFile[slot] ^ 1) : 0;
    StrBuf fn;
    TmSceneFileName(slot, file, fn);
    if (!scriptSaveFile(fn.buf, g_tmSceneBuf, n)) {
        Notify("Traffic Manager: scene save failed");
        return;
    }
    g_tm.slotKnown[slot] = true;
    g_tm.slotHas[slot] = true;
    g_tm.slotCount[slot] = w;
    g_tm.slotSeq[slot] = seq;
    g_tm.slotFile[slot] = file;
    TmLogSync();
    StrBuf m;
    m.Add("Traffic Manager: scene ");
    m.Num(slot + 1);
    m.Add(" saved (");
    m.Num(w);
    m.Add(" props)");
    Notify(m.buf);
}
void TmSceneLoad() {
    // G-03 (2026-10-28 gameplay audit): never start a load
    // while a DUI checkpoint deployment is mid-flight (stage
    // 1: its models are requested, nothing placed yet). The
    // load's TmClearSet cannot see the coming deployment, and
    // once the models land the deploy tick would place the
    // template into the half-loaded scene; stage 1 has no
    // reconcile for that (stage 2's ChkSupervise, which closes
    // on vanished props, is the one that has). ChkStart mirrors
    // this guard from the other side, so a deployment and a
    // load can never be in flight at once. First statement,
    // before TmInit / any store interaction, mirroring the
    // G-01 guard in TmSceneSave.
    if (g_chk.stage == 1) {
        Notify("Traffic Manager: a checkpoint is still deploying");
        return;
    }
    TmInit();
    ProbeTmNatives();
    const int32_t slot = g_tm.sceneSlot;
    if (!g_tm.slotHas[slot]) {
        StrBuf m;
        m.Add("Traffic Manager: scene ");
        m.Num(slot + 1);
        m.Add(" is empty");
        Notify(m.buf);
        return;
    }
    if (!g_tmn.createObj) {
        Notify("Traffic Manager: object natives unavailable");
        return;
    }
    // Newest valid record: the discovered file first, the other
    // journal file as the fallback if it was damaged since.
    int32_t count = 0;
    uint32_t seq = 0;
    bool ok = TmSceneReadFile(slot, g_tm.slotFile[slot], g_tmRecs,
                              count, seq);
    if (!ok)
        ok = TmSceneReadFile(slot, g_tm.slotFile[slot] ^ 1, g_tmRecs,
                             count, seq);
    if (!ok || count <= 0) {
        Notify("Traffic Manager: scene file unreadable");
        return;
    }
    TmClearSet(false);
    g_tm.loading = true;
    g_tm.loadTotal = count;
    g_tm.loadPos = 0;
    g_tm.loadSpawned = 0;
    g_tm.loadSkipped = 0;
    g_tm.loadFull = 0;
    g_tm.ldStage = 0;
    StrBuf m;
    m.Add("Traffic Manager: loading scene ");
    m.Num(slot + 1);
    m.Add(" (");
    m.Num(count);
    m.Add(" props)...");
    Notify(m.buf);
}
void TmLoadCancel() {
    if (!g_tm.loading) return;
    g_tm.loading = false;
    if (g_tm.loadWantModel && g_tmn.reqModel)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_tm.loadWantModel);
    g_tm.loadWantModel = 0;
}
// One record per stage transition, models staged with the
// garage discipline (REQUEST_MODEL + a 5 s deadline, never a
// blocking wait): a record whose model will not stream is
// skipped and counted, never a wedge.
void TmLoadTick(int32_t now) {
    if (!g_tm.loading) return;
    if (g_tm.loadPos >= g_tm.loadTotal) {
        g_tm.loading = false;
        StrBuf m;
        m.Add("Traffic Manager: scene loaded - ");
        m.Num(g_tm.loadSpawned);
        m.Add(" placed");
        if (g_tm.loadSkipped) {
            m.Add(", ");
            m.Num(g_tm.loadSkipped);
            m.Add(" skipped (model unavailable)");
        }
        if (g_tm.loadFull) {
            m.Add(", ");
            m.Num(g_tm.loadFull);
            m.Add(" skipped (scene full)");
        }
        Notify(m.buf);
        TmLogSync();
        return;
    }
    const TmSceneRec& r = g_tmRecs[g_tm.loadPos];
    if (g_tm.ldStage == 0) {
        if (g_tmn.hasModel && STREAMING::HAS_MODEL_LOADED(r.model)) {
            // fall through to the spawn below
        } else {
            if (g_tmn.reqModel) STREAMING::REQUEST_MODEL(r.model);
            g_tm.loadWantModel = r.model;
            g_tm.ldDeadline = now + kTmLoadTimeoutMs;
            g_tm.ldStage = 1;
            return;
        }
    } else {
        if (g_tmn.hasModel && STREAMING::HAS_MODEL_LOADED(r.model)) {
            // fall through to the spawn below
        } else if (now <= g_tm.ldDeadline) {
            return;
        } else {
            if (g_tmn.reqModel)
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(r.model);
            g_tm.loadWantModel = 0;
            ++g_tm.loadSkipped;
            ++g_tm.loadPos;
            g_tm.ldStage = 0;
            return;
        }
    }
    // Spawn the record.
    Object obj = OBJECT::CREATE_OBJECT(
        r.model, MakeVec(r.x, r.y, r.z), false, false, false);
    if (g_tmn.reqModel)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(r.model);
    g_tm.loadWantModel = 0;
    if (obj) {
        if (g_tmn.setRot)
            ENTITY::SET_ENTITY_ROTATION(
                obj, MakeVec(r.pitch, r.roll, r.yaw), 2, false);
        else
            ENTITY::SET_ENTITY_HEADING(obj, r.yaw);
        TmHardenPlaced(obj);
        int32_t cat = -1;
        for (int32_t i = 0; i < kTmCatalogCount; ++i)
            if (kTmCatalog[i].model == r.model) {
                cat = i;
                break;
            }
        if (TmRegisterPlaced(obj, r.model, cat)) {
            ++g_tm.loadSpawned;
        } else {
            // G-02: the set is full — the standing DUI home
            // fixtures hold their slots through every load, so
            // a scene saved elsewhere can exceed what is left.
            // Delete the prop rather than strand it untracked
            // in the world, count it as capacity-skipped (never
            // as placed), and keep loading: nothing shrinks the
            // set during a load, so the remaining records refuse
            // identically and are counted identically — the
            // completion line stays truthful either way.
            Object o = obj;
            if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
            ++g_tm.loadFull;
        }
    } else {
        ++g_tm.loadSkipped;
    }
    ++g_tm.loadPos;
    g_tm.ldStage = 0;
}

// ---------- placement editor -------------------------------------------------
// A modal state in the Mark Position idiom: the menu is closed,
// the preview is a real (ghosted, collisionless) object. The
// camera raycast seeds its position ONCE, at the open; after
// that the camera is free (the right stick moves the aim and
// nothing else — the look axes are not captured) and the
// preview moves ONLY on the left stick, sliding over the
// ground plane camera-relative (the camera rotation is the
// slide's direction reference, never a position source).
// LB/RB rotate it; B returns to the Scene page; A/B arm only
// after the opening press has been seen released — the menu's
// own A (the Place row) can never confirm or cancel on its
// first frame. (Seed-once + free camera + B-to-menu are his
// hardware fix list, 2026-10-18: the first cut re-seeded from
// the camera on Y and on every repeat spawn, froze the camera
// by capturing the look axes, and dropped B to the game.)
constexpr int32_t kTmIncludeMapObject = 17; // SCRIPT_INCLUDE_MAP |
                                            // SCRIPT_INCLUDE_OBJECT
void TmPlaceCapture() {
    static constexpr int32_t kTmCaptureIds[] = {
        30, 31, 32, 33, 34, 35, // INPUT_MOVE_* + one-shots
        59, 60,                 // INPUT_VEH_MOVE_LR / UD
        kCtrlAccept, kCtrlCancel, kCtrlSprint, kCtrlVehHandbrake,
        kCtrlVehCinCam, kCtrlLb, kCtrlRb, kCtrlY,
        // The bumpers' remaining aliases, mirroring
        // MenuCaptureInput's hardware-proven blocks (G-13,
        // second round, 2026-10-20): the frontend ids above
        // and the wheel family (CaptureWeaponWheelControls)
        // were disabled and RB STILL registered in-game while
        // placing — RB's on-foot action is INPUT_COVER (44),
        // which no placement set carried; LB's tap alias
        // THROW_GRENADE (58) is the same hole on the other
        // bumper. The vehicle / aircraft / parachute aliases
        // ride along on the menu capture's floor logic
        // (disabling an unbound id is a no-op). Rotation
        // reads 205/206 through the disabled-aware
        // CtrlJust/CtrlDown path and none of these ids is a
        // placement read, so the editor's input is unchanged.
        kCtrlCover,  //  44 (RB on foot)
        kCtrlVehAttack,      //  69 (RB, drive-by fire)
        kCtrlVehFlyYawRight, //  90 (RB)
        kCtrlParachuteBrakeRight, // 153 (RB)
        kCtrlThrowGrenade,   //  58 (LB tap)
        kCtrlVehAim,         //  68 (LB, drive-by aim)
        kCtrlVehFlyYawLeft,  //  89 (LB)
        kCtrlParachuteBrakeLeft,  // 152 (LB)
        // The melee set (section 25's ids): on this pad the
        // accept button IS the melee button positionally, so an
        // A press in placement would reach the game as a punch
        // (his report, 2026-10-18) — suppressed for the whole
        // placement session, the combo arm's discipline widened
        // to the editor. The canonical ids (140/141/142) and
        // their legacy aliases (263/264) both, like section 25:
        // which alias the port binds is not decidable from the
        // headers, and disabling an unbound id is a no-op.
        kCtrlMeleeLight, kCtrlMeleeHeavy, kCtrlMeleeAlternate,
        kCtrlMeleeAttack1, kCtrlMeleeAttack2,
        // D-pad Left/Right + the headlight id (AUDIT-I F2,
        // 2026-10-20): the Scene page opens in a car (LB+Up) and
        // TmPlaceStart has no on-foot gate, so this editor is
        // reachable from the driver's seat, where Left is the
        // DLS stage/mute press and Right the headlight press.
        // Same two halves as StopPlaceCapture: the classifiers
        // stand down on g_tm.placing in their own gates (they
        // sample disabled-aware — a capture alone could not
        // stand them down), and these disables keep the presses
        // from reaching the game (vanilla headlight cycle
        // included) while the editor holds the pad. Placement
        // reads none of the three (LB/RB rotate, A/B, stick).
        kCtrlLeft,         // 189 INPUT_FRONTEND_LEFT
        kCtrlRight,        // 190 INPUT_FRONTEND_RIGHT
        kCtrlVehHeadlight, //  74 INPUT_VEH_HEADLIGHT
        // INPUT_LOOK_LR / UD (1 / 2) are deliberately NOT in
        // this set (his word, 2026-10-18): the camera stays
        // free while placing — the right stick moves the aim
        // and nothing else; the preview moves only on the left
        // stick (see the placement tick).
    };
    for (int32_t id : kTmCaptureIds) {
        PAD::DISABLE_CONTROL_ACTION(0, id, true);
        PAD::DISABLE_CONTROL_ACTION(2, id, true);
    }
    CaptureReplayControls();
    CaptureWeaponWheelControls();
}
// The camera's ground target: a LOS probe from the gameplay
// camera to 30 m (the DoorLock raycast's exact shape, with the
// include set widened to the map so the probe lands on ground
// and rooftops, not only objects). Falls back to a point in
// front of the player when nothing is hit.
bool TmCamTarget(Ped ped, Vector3& out) {
    if (g_tmn.camCoord && g_tmn.camRot && g_tmn.shapeStart &&
        g_tmn.shapeResult) {
        const Vector3 cam = CAMERA::GET_GAMEPLAY_CAM_COORD();
        const Vector3 rot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
        const float pitch = rot.x * 0.017453292f;
        const float yaw = rot.z * 0.017453292f;
        const float cp = DoorCos(pitch);
        const Vector3 end =
            MakeVec(cam.x + -DoorSin(yaw) * cp * kTmPlaceMaxDist,
                    cam.y + DoorCos(yaw) * cp * kTmPlaceMaxDist,
                    cam.z + DoorSin(pitch) * kTmPlaceMaxDist);
        const Any handle =
            SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(
                cam, end, kTmIncludeMapObject, ped, kDoorProbeOptions);
        if (handle) {
            int32_t hit = 0;
            Vector3 hitPos{}, hitNorm{};
            Entity hitEnt = 0;
            const int32_t status = SHAPETEST::GET_SHAPE_TEST_RESULT(
                handle, &hit, &hitPos, &hitNorm, &hitEnt);
            if (status == 2 && hit == 1) {
                out = hitPos;
                return true;
            }
            if (status == 1) {
                // Not resolved on this tick (the DoorLock probe
                // allows 250 ms): treat as a miss this once —
                // the seed is taken once at the open, and the
                // slide starts from the fallback point either
                // way.
            }
        }
    }
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(ped);
    out = MakeVec(pp.x + fw.x * 6.0f, pp.y + fw.y * 6.0f, pp.z);
    return false;
}
void TmPlaceSeedZ() {
    if (g_tm.groundSnap && g_tmn.groundZ) {
        float gz = 0.0f;
        if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                MakeVec(g_tm.px, g_tm.py, g_tm.pz + 2.0f), &gz, false,
                false))
            g_tm.pz = gz;
    }
}
void TmPlaceStart() {
    TmInit();
    ProbeTmNatives();
    if (!g_tmn.createObj) {
        Notify("Traffic Manager: object natives unavailable");
        return;
    }
    if (g_scene.active) {
        Notify("Traffic Manager: finish the vehicle selection first");
        return;
    }
    if (g_tm.loading) {
        Notify("Traffic Manager: a scene is still loading");
        return;
    }
    if (g_tm.placedCount >= kTmMaxPlaced) {
        Notify("Traffic Manager: scene is full (250 props)");
        return;
    }
    const int32_t cat = g_tm.selCat;
    if (!g_tm.valid[cat]) {
        Notify("Traffic Manager: that prop is unavailable on this "
               "port");
        return;
    }
    g_tm.placing = true;
    g_tm.placeCat = cat;
    g_tm.wantModel = kTmCatalog[cat].model;
    g_tm.preview = 0;
    g_tm.loadStage = 1;
    if (g_tmn.reqModel) STREAMING::REQUEST_MODEL(g_tm.wantModel);
    g_tm.loadDeadline = MISC::GET_GAME_TIMER() + kTmLoadTimeoutMs;
    g_tm.armA = false;
    g_tm.armB = false;
    g_tm.lastMs = MISC::GET_GAME_TIMER();
    Ped ped = 0;
    if (PlayerReady(ped)) {
        g_tm.pHeading = ENTITY::GET_ENTITY_HEADING(ped);
        // The camera seed happens HERE, once, at the open
        // (his model, 2026-10-18): the raycast target becomes
        // the working position, and after that the preview
        // moves only on the left stick — re-aiming the camera
        // never drags it. Repeat previews inherit the last
        // confirmed position (TmPlaceConfirm leaves px/py/pz
        // standing), so a line of props starts where the last
        // one landed, not wherever the camera now points.
        Vector3 seed;
        TmCamTarget(ped, seed);
        g_tm.px = seed.x;
        g_tm.py = seed.y;
        g_tm.pz = seed.z;
        TmPlaceSeedZ();
    }
    g_menu.open = false; // placement replaces the menu (his flow)
}
void TmPlaceCancel(bool silent) {
    if (g_tm.loadStage == 1 && g_tm.wantModel && g_tmn.reqModel)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_tm.wantModel);
    if (g_tm.preview && ENTITY::DOES_ENTITY_EXIST(g_tm.preview) &&
        g_tmn.deleteObj) {
        Object o = g_tm.preview;
        ENTITY::DELETE_OBJECT(&o);
    }
    g_tm.preview = 0;
    g_tm.placing = false;
    g_tm.loadStage = 0;
    g_tm.wantModel = 0;
    if (!silent) Notify("Traffic Manager: placement cancelled");
}
// Placement's way back to the page it came from (his flow,
// 2026-10-18: "When go back after placing an object (b),
// should bring back to the menu"): B, and a confirm that ends
// the session (Repeat off, or the scene just filled), land
// back on the Scene page with the Place row selected — the
// StopPlaceTick B pattern, page 10. The silent aborts (the
// menu opened by another door, the player gone) keep going
// to the game through TmPlaceCancel; only the deliberate
// exits come through here.
void TmPlaceToMenu() {
    TmPlaceCancel(true);
    g_menu.open = true;
    g_menu.page = 10;
    g_menu.row = 1; // the Place row
    MenuCaptureInput();
}
void TmSpawnPreview(Ped ped) {
    (void)ped; // the position was seeded once at the open
               // (TmPlaceStart); spawning never re-reads the
               // camera — seed-once is the placement contract.
    TmPlaceSeedZ();
    Object obj = OBJECT::CREATE_OBJECT(
        g_tm.wantModel, MakeVec(g_tm.px, g_tm.py, g_tm.pz), false,
        false, false);
    if (!obj) {
        // The model loaded but the spawn failed: same treatment
        // as a load failure — drop the prop, log it, no wedge.
        g_tm.valid[g_tm.placeCat] = false;
        --g_tm.validCount;
        g_tmLog.valid = g_tm.validCount;
        if (g_tmLog.dropped[0]) {
            StrBufT<300> d;
            d.Add(g_tmLog.dropped);
            d.Add(", ");
            d.Add(kTmCatalog[g_tm.placeCat].name);
            for (int32_t i = 0; i <= d.len && i < 300; ++i)
                g_tmLog.dropped[i] = d.buf[i];
        } else {
            StrBufT<300> d;
            d.Add(kTmCatalog[g_tm.placeCat].name);
            for (int32_t i = 0; i <= d.len && i < 300; ++i)
                g_tmLog.dropped[i] = d.buf[i];
        }
        g_stationLogDirty = true;
        if (g_tm.selCat == g_tm.placeCat) TmCatStep(1);
        TmPlaceCancel(true);
        Notify("Traffic Manager: that prop failed to spawn - dropped");
        return;
    }
    g_tm.preview = obj;
    if (g_tmn.collision) ENTITY::SET_ENTITY_COLLISION(obj, false, false);
    if (g_tmn.alpha) ENTITY::SET_ENTITY_ALPHA(obj, 180, false);
    if (g_tmn.setRot)
        ENTITY::SET_ENTITY_ROTATION(
            obj, MakeVec(0.0f, 0.0f, g_tm.pHeading), 2, false);
    else
        ENTITY::SET_ENTITY_HEADING(obj, g_tm.pHeading);
    g_tm.loadStage = 2;
}
void TmPlaceConfirm() {
    Object obj = g_tm.preview;
    g_tm.preview = 0;
    g_tm.loadStage = 0;
    g_tm.wantModel = 0;
    if (g_tmn.resetAlpha) ENTITY::RESET_ENTITY_ALPHA(obj);
    else if (g_tmn.alpha) ENTITY::SET_ENTITY_ALPHA(obj, 255, false);
    if (g_tmn.collision) ENTITY::SET_ENTITY_COLLISION(obj, true, false);
    if (g_tm.groundSnap && g_tmn.placeGround)
        OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
    TmHardenPlaced(obj);
    if (!TmRegisterPlaced(obj, kTmCatalog[g_tm.placeCat].model,
                          g_tm.placeCat)) {
        // G-02: the set filled while the preview was live
        // (another producer registered first). Strand nothing:
        // delete the confirmed prop, refuse in TmPlaceStart's
        // own full-scene wording, and end the session back on
        // the Scene page, as a confirm that fills the set does.
        Object o = obj;
        if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
        if (g_tmn.reqModel)
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                kTmCatalog[g_tm.placeCat].model);
        Notify("Traffic Manager: scene is full (250 props)");
        TmPlaceToMenu();
        return;
    }
    if (g_tmn.reqModel)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
            kTmCatalog[g_tm.placeCat].model);
    StrBuf m;
    m.Add("Traffic Manager: placed ");
    m.Add(kTmCatalog[g_tm.placeCat].name);
    m.Add(" (");
    m.Num(g_tm.placedCount);
    m.Add("/250)");
    Notify(m.buf);
    if (g_tm.repeat && g_tm.placedCount < kTmMaxPlaced) {
        // Continuous placement (the source default): the next
        // preview of the same prop starts where this one was
        // confirmed (seed-once — px/py/pz stand), armed fresh —
        // this A press can never place it too.
        g_tm.loadStage = 1;
        g_tm.wantModel = kTmCatalog[g_tm.placeCat].model;
        if (g_tmn.reqModel) STREAMING::REQUEST_MODEL(g_tm.wantModel);
        g_tm.loadDeadline = MISC::GET_GAME_TIMER() + kTmLoadTimeoutMs;
        g_tm.armA = false;
        g_tm.armB = false;
        g_tm.lastMs = MISC::GET_GAME_TIMER();
    } else {
        // The session ends on a placed prop: back to the Scene
        // page, like B (his flow).
        TmPlaceToMenu();
    }
}
void TmPlaceTick(Ped ped, bool ready, int32_t now) {
    if (!g_tm.placing) return;
    // Abort home: the menu came back (LB+Up, a context prompt),
    // the vehicle scene opened, or the player is gone. Silent —
    // a preview leaves no trace.
    if (g_menu.open || !ready || g_scene.active) {
        TmPlaceCancel(true);
        return;
    }
    TmPlaceCapture();
    if (!CtrlDown(kCtrlAccept)) g_tm.armA = true;
    if (!CtrlDown(kCtrlCancel)) g_tm.armB = true;
    if (g_tm.armB && CtrlJust(kCtrlCancel)) {
        TmPlaceToMenu();
        return;
    }
    if (g_tm.loadStage == 1) {
        if (g_tmn.hasModel && STREAMING::HAS_MODEL_LOADED(g_tm.wantModel)) {
            TmSpawnPreview(ped);
        } else if (now > g_tm.loadDeadline) {
            // The staged load failed: the model does not stream
            // on this port — drop the prop from the catalog and
            // log it (the validation gate's second half; see
            // TmValidateCatalog).
            g_tm.valid[g_tm.placeCat] = false;
            --g_tm.validCount;
            g_tmLog.valid = g_tm.validCount;
            StrBufT<300> d;
            d.Add(g_tmLog.dropped);
            if (d.len) d.Add(", ");
            d.Add(kTmCatalog[g_tm.placeCat].name);
            for (int32_t i = 0; i <= d.len && i < 300; ++i)
                g_tmLog.dropped[i] = d.buf[i];
            g_stationLogDirty = true;
            Notify("Traffic Manager: model failed to load - prop "
                   "dropped");
            if (g_tm.selCat == g_tm.placeCat) TmCatStep(1);
            TmPlaceCancel(true);
            return;
        } else {
            return; // still loading; capture already applied
        }
    }
    if (g_tm.loadStage != 2 || !g_tm.preview) return;
    if (g_tm.armA && CtrlJust(kCtrlAccept)) {
        TmPlaceConfirm();
        return;
    }
    // Rotate: LB / RB in 5-degree steps (the repeat discipline
    // is the menu's own — NavStep).
    if (NavStep(kCtrlLb, g_tm.nextRotL)) {
        g_tm.pHeading += 5.0f;
        if (g_tm.pHeading >= 360.0f) g_tm.pHeading -= 360.0f;
    }
    if (NavStep(kCtrlRb, g_tm.nextRotR)) {
        g_tm.pHeading -= 5.0f;
        if (g_tm.pHeading < 0.0f) g_tm.pHeading += 360.0f;
    }
    // No re-aim: Y used to jump the preview to the camera's
    // current target — under seed-once that is exactly the
    // coupling he cut (the preview must not move with the
    // camera), so the behaviour is gone, not rebound.
    // Slide: left stick, camera-relative over the ground plane
    // (StopPlaceTick's exact math and axis merge).
    const float lr = StopPlaceAxis(30, 59);
    const float ud = StopPlaceAxis(31, 60);
    int32_t dt = now - g_tm.lastMs;
    g_tm.lastMs = now;
    if (dt < 0) dt = 0;
    if (dt > 100) dt = 100;
    const float kDead = 0.12f;
    const bool moveX = lr > kDead || lr < -kDead;
    const bool moveY = ud > kDead || ud < -kDead;
    if ((moveX || moveY) && dt > 0) {
        const Vector3 rot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
        const float yaw = rot.z * 0.017453292f;
        const float fx = -DoorSin(yaw), fy = DoorCos(yaw);
        const float rx = fy, ry = -fx;
        const float step = kTmPlaceSpeed * (float(dt) * 0.001f);
        if (moveX) {
            g_tm.px += rx * lr * step;
            g_tm.py += ry * lr * step;
        }
        if (moveY) {
            const float f = -ud;
            g_tm.px += fx * f * step;
            g_tm.py += fy * f * step;
        }
        const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
        float dx = g_tm.px - pp.x, dy = g_tm.py - pp.y;
        const float d2 = dx * dx + dy * dy;
        if (d2 > kTmPlaceMaxDist * kTmPlaceMaxDist) {
            const float d = DoorSqrt(d2);
            dx = dx / d * kTmPlaceMaxDist;
            dy = dy / d * kTmPlaceMaxDist;
            g_tm.px = pp.x + dx;
            g_tm.py = pp.y + dy;
        }
        TmPlaceSeedZ();
    }
    // No right-stick height either: the right stick is the
    // camera's, full stop (his model — the preview moves only
    // on the left stick). Ground Snap off now simply means the
    // preview keeps its seeded height instead of following the
    // ground; the snap-off height nudge went with the
    // decoupling.
    ENTITY::SET_ENTITY_COORDS(g_tm.preview,
                              MakeVec(g_tm.px, g_tm.py, g_tm.pz),
                              false, false, false, false);
    if (g_tmn.setRot)
        ENTITY::SET_ENTITY_ROTATION(
            g_tm.preview, MakeVec(0.0f, 0.0f, g_tm.pHeading), 2,
            false);
    else
        ENTITY::SET_ENTITY_HEADING(g_tm.preview, g_tm.pHeading);
    // The standing control line (the duty prompt's pattern —
    // a corner hint, see CornerHintPost).
    CornerHintPost("~INPUT_FRONTEND_ACCEPT~ Place   "
                   "~INPUT_FRONTEND_CANCEL~ Back   LB/RB Rotate");
}

// ---------- spike strips -------------------------------------------------------
// A placed Spike Strip (catalog model p_stinger_03, his ask,
// 2026-10-18) is NOT an obstacle: radius 0 in the catalog, so
// the braking corridor never sees it and TmZoneRadius gives
// it no zone — traffic is not meant to slow for a strip, it
// is meant to run over it. This pass rides the braking
// scan's 175 ms cadence but is its own layer: not gated on
// the Braking toggle, no temp actions. A vehicle crossing a
// strip's footprint at speed gets its four road wheels burst
// — SET_VEHICLE_TYRE_BURST with InstantBurst (dev_ng
// commands_vehicle.sch:1326; the wheel ids are its
// SC_WHEEL_LIST car set: 0/1 front, 4/5 rear). Once per
// vehicle per strip: the pair table remembers a burst, and a
// wheel already burst (IS_VEHICLE_TYRE_BURST, :1321) is not
// re-burst. No eligibility filter: mission, fleeing, and the
// player's own car all burst — he can spike himself; that is
// the documented behaviour, not a defect. Without the tyre
// native (or the vehicle census) strips are inert props.
bool TmIsStrip(const TmPlaced& p) { return p.model == kTmStripModel; }
void TmStripTick(Ped ped, int32_t now) {
    if (!g_tmn.tyreBurst) return;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    int32_t strips[kTmMaxPlaced < 32 ? kTmMaxPlaced : 32];
    int32_t stripN = 0;
    for (int32_t i = 0; i < g_tm.placedCount && stripN < 32; ++i) {
        const TmPlaced& p = g_tm.placed[i];
        if (!TmIsStrip(p)) continue;
        const float dx = p.x - pp.x, dy = p.y - pp.y;
        if (dx * dx + dy * dy <= 120.0f * 120.0f) strips[stripN++] = i;
    }
    if (!stripN) return;
    g_tmVehBuf[0] = kTmVehPoolCap;
    int32_t total = VEHICLE::GET_ALL_VEHICLES((Vehicle*)g_tmVehBuf);
    if (total < 0) total = 0;
    if (total > kTmVehPoolCap) total = kTmVehPoolCap;
    int32_t walked = 0;
    for (int32_t vi = 1; vi <= total && walked < 96; ++vi) {
        const Vehicle veh = Vehicle(g_tmVehBuf[vi]);
        if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) continue;
        // G-08 (i): a 123 m vehicle-distance gate ahead of the
        // walked budget. Every strip admitted above stands
        // within 120 m of pp, and the footprint predicate below
        // reaches at most sqrt(2.4^2 + 1.2^2) ~ 2.69 m from a
        // strip's centre, so no vehicle the footprint test
        // could pass is ever gated out; vp is reused by it.
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(veh, false);
        const float gdx = vp.x - pp.x, gdy = vp.y - pp.y;
        if (gdx * gdx + gdy * gdy > 123.0f * 123.0f) continue;
        ++walked;
        if (ENTITY::IS_ENTITY_DEAD(veh, true)) continue;
        if (ENTITY::GET_ENTITY_SPEED(veh) <= 1.0f)
            continue; // parked on a strip is not crossing it
        for (int32_t si = 0; si < stripN; ++si) {
            const TmPlaced& p = g_tm.placed[strips[si]];
            if (!p.obj) continue;
            const float rx = vp.x - p.x, ry = vp.y - p.y,
                        rz = vp.z - p.z;
            if (rz > 1.5f || rz < -1.5f) continue;
            // The strip's own frame: a ~3.7 m segment along
            // its heading. The vehicle centre within the
            // segment's reach (±2.4 m along, ±1.2 m across)
            // is over the strip.
            const float hr = p.heading * 0.017453292f;
            const float fx = -DoorSin(hr), fy = DoorCos(hr);
            const float lon = rx * fx + ry * fy;
            const float lat = rx * fy - ry * fx;
            if (lon > 2.4f || lon < -2.4f) continue;
            if (lat > 1.2f || lat < -1.2f) continue;
            // Once per vehicle per strip: find the pair, or
            // take a slot (the stalest yields when full).
            TrafficMgr::BurstPair* bp = nullptr;
            int32_t stalest = 0;
            for (int32_t bi = 0; bi < g_tm.burstCount; ++bi) {
                if (g_tm.bursts[bi].veh == veh &&
                    g_tm.bursts[bi].obj == p.obj) {
                    bp = &g_tm.bursts[bi];
                    break;
                }
                if (g_tm.bursts[bi].seenAt <
                    g_tm.bursts[stalest].seenAt)
                    stalest = bi;
            }
            if (bp) {
                bp->seenAt = now;
                continue;
            }
            static constexpr int32_t kWheels[4] = {0, 1, 4, 5};
            for (int32_t w : kWheels) {
                if (g_tmn.tyreCheck &&
                    VEHICLE::IS_VEHICLE_TYRE_BURST(veh, w, true))
                    continue;
                VEHICLE::SET_VEHICLE_TYRE_BURST(veh, w, true,
                                                1000.0f);
            }
            if (g_tm.burstCount < 32) {
                bp = &g_tm.bursts[g_tm.burstCount++];
            } else {
                bp = &g_tm.bursts[stalest];
            }
            bp->veh = veh;
            bp->obj = p.obj;
            bp->seenAt = now;
        }
    }
    // Pair hygiene: a pair leaves when either side is gone
    // (the vehicle despawned, the strip deleted) — the same
    // compaction as the braking table.
    int32_t w = 0;
    for (int32_t i = 0; i < g_tm.burstCount; ++i) {
        const TrafficMgr::BurstPair& bp = g_tm.bursts[i];
        if (bp.veh && ENTITY::DOES_ENTITY_EXIST(bp.veh) && bp.obj &&
            ENTITY::DOES_ENTITY_EXIST(bp.obj))
            g_tm.bursts[w++] = bp;
    }
    g_tm.burstCount = w;
}

// ---------- obstacle braking --------------------------------------------------
// The prep's corridor scan, on its own numbers: every 175 ms,
// placed obstacle props within 120 m of the player (cap 128)
// against world vehicles within 140 m (cap 96 walked, 16 temp
// actions per scan). A vehicle is eligible when it is ambient
// traffic: alive, a human NPC driver, not the player's car,
// not a mission entity, not fleeing or in combat, and not
// already managed (custom paths are a seam this pass, so no
// vehicle is path-managed). Per vehicle, the nearest obstacle
// inside its forward corridor (half-width 1.15 m + the prop's
// radius, 2.5 m vertical tolerance, from 0.75 m behind the
// bumper to the awareness distance) inside the braking
// distance earns a driving-style 183 re-assert (at most 1/s)
// and a TASK_VEHICLE_TEMP_ACTION — 1 for 1,200 ms at creep
// speed, 24 for 900 ms above it (at most 1 per 650 ms). This
// is a bounded nudge: cars brake and creep around the scene;
// the speed zones are what hold them stopped.
void TmTrafficTick(Ped ped, int32_t now) {
    if (now < g_tm.scanAt) return;
    g_tm.scanAt = now + kTmScanMs;
    if (!g_tmn.getAllVeh) return;
    // Spike strips ride the same cadence as their own layer
    // (not gated on the Braking toggle, no temp actions).
    TmStripTick(ped, now);
    if (!g_tm.brakingOn || !g_tmn.tempAction) return;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    int32_t obs[kTmMaxPlaced < 128 ? kTmMaxPlaced : 128];
    int32_t obsN = 0;
    for (int32_t i = 0; i < g_tm.placedCount && obsN < 128; ++i) {
        const TmPlaced& p = g_tm.placed[i];
        if (TmObstacleRadius(p) <= 0.0f) continue;
        const float dx = p.x - pp.x, dy = p.y - pp.y;
        if (dx * dx + dy * dy <= 120.0f * 120.0f) obs[obsN++] = i;
    }
    if (!obsN) return;
    g_tmVehBuf[0] = kTmVehPoolCap;
    int32_t total = VEHICLE::GET_ALL_VEHICLES((Vehicle*)g_tmVehBuf);
    if (total < 0) total = 0;
    if (total > kTmVehPoolCap) total = kTmVehPoolCap;
    int32_t interventions = 0;
    int32_t walked = 0;
    for (int32_t vi = 1; vi <= total && walked < 96; ++vi) {
        const Vehicle veh = Vehicle(g_tmVehBuf[vi]);
        if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) continue;
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(veh, false);
        const float pdx = vp.x - pp.x, pdy = vp.y - pp.y;
        if (pdx * pdx + pdy * pdy > 140.0f * 140.0f) continue;
        ++walked;
        if (ENTITY::IS_ENTITY_DEAD(veh, true)) continue;
        if (g_tmn.missionEnt && ENTITY::IS_ENTITY_A_MISSION_ENTITY(veh))
            continue;
        if (!g_tmn.seatPed) continue;
        const Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1, false);
        if (!driver || driver == ped) continue;
        if (g_tmn.pedHuman && !PED::IS_PED_HUMAN(driver)) continue;
        if (g_tmn.fleeing && PED::IS_PED_FLEEING(driver)) continue;
        if (g_tmn.inCombat && PED::IS_PED_IN_COMBAT(driver, 0)) continue;
        const float speed = ENTITY::GET_ENTITY_SPEED(veh);
        const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
        float awareness = 10.0f + speed * 1.6f;
        if (awareness < 12.0f) awareness = 12.0f;
        if (awareness > 55.0f) awareness = 55.0f;
        float brake = 4.0f + speed * 1.05f;
        if (brake < 5.0f) brake = 5.0f;
        if (brake > 30.0f) brake = 30.0f;
        float bestLon = 0.0f;
        bool found = false;
        for (int32_t oi = 0; oi < obsN; ++oi) {
            const TmPlaced& p = g_tm.placed[obs[oi]];
            const float rx = p.x - vp.x, ry = p.y - vp.y,
                        rz = p.z - vp.z;
            if (rz > 2.5f || rz < -2.5f) continue;
            const float lon = rx * fw.x + ry * fw.y;
            const float lat = rx * fw.y - ry * fw.x;
            const float halfW = 1.15f + TmObstacleRadius(p);
            if (lon < -0.75f || lon > awareness) continue;
            if (lat > halfW || lat < -halfW) continue;
            if (!found || lon < bestLon) {
                bestLon = lon;
                found = true;
            }
        }
        if (!found || bestLon > brake) continue;
        // Not reversing away: the velocity's forward component
        // must not be a real reverse.
        if (g_tmn.velocity) {
            const Vector3 v = ENTITY::GET_ENTITY_VELOCITY(veh);
            if (v.x * fw.x + v.y * fw.y < -1.0f) continue;
        }
        // Per-vehicle state: find, refresh, or take a slot
        // (the stalest entry yields when the table is full).
        TrafficMgr::VehState* st = nullptr;
        int32_t stalest = 0;
        for (int32_t i = 0; i < g_tm.vehCount; ++i) {
            if (g_tm.vehs[i].veh == veh) {
                st = &g_tm.vehs[i];
                break;
            }
            if (g_tm.vehs[i].seenAt < g_tm.vehs[stalest].seenAt)
                stalest = i;
        }
        if (!st) {
            if (g_tm.vehCount < 64) {
                st = &g_tm.vehs[g_tm.vehCount++];
            } else {
                st = &g_tm.vehs[stalest];
                st->veh = veh;
                st->styleAt = 0;
                st->actAt = 0;
            }
        }
        st->seenAt = now;
        if (g_tmn.driveStyle && now - st->styleAt >= 1000) {
            TASK::SET_DRIVE_TASK_DRIVING_STYLE(driver, 183);
            st->styleAt = now;
        }
        if (now - st->actAt >= 650 && interventions < 16) {
            const int32_t action = speed <= 1.25f ? 1 : 24;
            TASK::TASK_VEHICLE_TEMP_ACTION(driver, veh, action,
                                           action == 1 ? 1200 : 900);
            st->actAt = now;
            ++interventions;
        }
    }
    // Staleness eviction: entries unseen for 5 s leave the table.
    int32_t w = 0;
    for (int32_t i = 0; i < g_tm.vehCount; ++i)
        if (now - g_tm.vehs[i].seenAt <= 5000)
            g_tm.vehs[w++] = g_tm.vehs[i];
    g_tm.vehCount = w;
}

// The subsystem tick (Run loop): init once, then the modal
// placement, the incremental scene load, and the traffic layer.
void TrafficTick() {
    TmInit();
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    const int32_t now = MISC::GET_GAME_TIMER();
    if (g_tm.placing) TmPlaceTick(ped, ready, now);
    if (g_tm.loading) TmLoadTick(now);
    if (g_tm.closeStage != 0) TmCloseTick(now);
    if (ready) TmTrafficTick(ped, now);
}

// ---------- the page -----------------------------------------------------------
constexpr int32_t kTmMenuRows = 14;
int32_t TmMenuRowCount() { return kTmMenuRows; }
// A radius in centimetres as menu text ("1.50").
void TmRadiusText(int32_t r100, StrBuf& out) {
    out.Num(r100 / 100);
    out.Add(".");
    const int32_t f = r100 % 100;
    if (f < 10) out.Add("0");
    out.Num(f);
}
void TmMenuRow(int32_t row, const char*& label, StrBuf& value) {
    TmInit();
    switch (row) {
        case 0:
            label = "Prop";
            if (g_tm.validCount <= 0) {
                value.Add("none available");
            } else {
                value.Add(kTmCatalog[g_tm.selCat].name);
                if (!g_tm.valid[g_tm.selCat]) value.Add(" (n/a)");
            }
            break;
        case 1:
            label = "Place";
            value.Add(g_tm.placedCount >= kTmMaxPlaced ? "Scene full"
                                                       : "Start");
            break;
        case 2:
            label = "Repeat";
            value.Add(g_tm.repeat ? "On" : "Off");
            break;
        case 3:
            label = "Ground Snap";
            value.Add(g_tm.groundSnap ? "On" : "Off");
            break;
        case 4:
            label = "Placed";
            value.Num(g_tm.placedCount);
            value.Add(" / 250");
            break;
        case 5:
            label = "Delete Last";
            value.Add(g_tm.placedCount ? "Delete" : "-");
            break;
        case 6:
            label = "Clear Scene";
            value.Add(g_tm.placedCount ? "Clear" : "-");
            break;
        case 7:
            label = "Scene";
            value.Add("Slot ");
            value.Num(g_tm.sceneSlot + 1);
            if (g_tm.slotHas[g_tm.sceneSlot]) {
                value.Add(" (");
                value.Num(g_tm.slotCount[g_tm.sceneSlot]);
                value.Add(" props)");
            } else {
                value.Add(" (empty)");
            }
            break;
        case 8:
            label = "Save Scene";
            value.Add(g_tm.placedCount ? "Save" : "-");
            break;
        case 9:
            label = "Load Scene";
            value.Add(g_tm.slotHas[g_tm.sceneSlot] ? "Load" : "-");
            break;
        case 10:
            label = "Zones";
            value.Add(g_tm.zonesOn ? "On" : "Off");
            break;
        case 11:
            label = "Braking";
            value.Add(g_tm.brakingOn ? "On" : "Off");
            break;
        case 12:
            label = "Close Road";
            value.Add(g_tm.closeStage == 2   ? "Reopen"
                      : g_tm.closeStage == 1 ? "Closing"
                                               : "Close");
            break;
        case 13:
            label = "DUI Checkpoint";
            ChkMenuRowValue(value);
            break;
        default:
            break;
    }
}
void TmMenuAdjustRow(int32_t row, int32_t dir) {
    TmInit();
    switch (row) {
        case 0:
            TmCatStep(dir);
            break;
        case 2:
            g_tm.repeat = !g_tm.repeat;
            TmStoreSave();
            break;
        case 3:
            g_tm.groundSnap = !g_tm.groundSnap;
            TmStoreSave();
            break;
        case 7:
            g_tm.sceneSlot =
                (g_tm.sceneSlot + dir + kTmSceneSlots) % kTmSceneSlots;
            TmStoreSave();
            break;
        case 10:
            g_tm.zonesOn = !g_tm.zonesOn;
            TmZonesApply();
            TmStoreSave();
            break;
        case 11:
            g_tm.brakingOn = !g_tm.brakingOn;
            TmLogSync();
            TmStoreSave();
            break;
        case 13:
            ChkMenuAdjustLayout(dir);
            break;
        default:
            break;
    }
}
void TmMenuActivateRow(int32_t row) {
    switch (row) {
        case 1: TmPlaceStart(); break;
        case 5: TmDeleteLast(); break;
        case 6: TmClearSet(true); break;
        case 8: TmSceneSave(); break;
        case 9: TmSceneLoad(); break;
        case 12: TmCloseRoadPress(); break;
        case 13: ChkPress(); break;
        default: break;
    }
}
void TmMenuFooter(StrBuf& out) {
    TmInit();
    if (g_menu.row == 13) {
        ChkMenuFooter(out);
        return;
    }
    const TmPropDef& d = kTmCatalog[g_tm.selCat];
    out.Add("Scene: ");
    out.Add(kTmFamilyNames[d.family]);
    if (d.radius100 > 0) {
        out.Add(" prop, obstacle ");
        TmRadiusText(d.radius100, out);
        out.Add(" m");
    } else {
        out.Add(" prop, not an obstacle");
    }
    out.Add(" - ");
    out.Num(g_tm.placedCount);
    out.Add(" placed");
}

// ============================================================================
// DUI Checkpoint — a Scene-page operation (docs/DUI-CHECKPOINT-PREP.md;
// TRAFFICMANAGER.md "DUI Checkpoint")
// ============================================================================
// The DuiCheckpoint loop assembled entirely from shipped systems —
// no new subsystem, and (his decision, 2026-10-19) NO menu of its
// own: the Scene page's last row starts and closes the operation,
// runtime control is two contextual prompts at the inspection
// point (Detain / Release), and the driver check IS the traffic
// stop's own interaction (the walk-up's Traffic Stop menu:
// Request ID + the section 18 test cores + the section 19
// offences), so every record a checkpoint produces lands in the
// same journal, persona and CompuLite stores an ordinary stop
// writes.
//
// Layouts are TEMPLATES (src/dui_tables.h, generated from the two
// mined source scenes): only catalog props are extracted, as
// frame-local transforms, and the whole arrangement re-anchors at
// the officer's position + heading when he opens the operation —
// nothing is fixed on the map. Props deploy through the placed
// set under the chkpt owner flag (scene saves skip them; the
// close path deletes them by handle), the template props' own
// speed zones and obstacle braking funnel traffic past the point,
// and one dedicated speed zone (below) slows the approach lane
// itself. A detained car is a REAL traffic stop: StopBegin, then
// the section 22 marker send retargeted at the inspection point,
// so arrival runs the shipped supervision — stillness, the
// section 15 scenario roll (a flee adopts into Pursuit through
// the stop's own latch), the phase-2 hold — and the outcomes are
// the stop's own endings (Let Go release, Custody claim, the
// section 20 tow). The checkpoint layer only aims the stop,
// seeds its impairment truth at checkpoint incidence, reads the
// verdict off the stop's own test flags, and counts.
//
// Intoxication incidence (the prep's ~15-25%, night-weighted):
// an ordinary stop rolls impairment per section 18 (alcohol 30%
// in two bands + drugs 20%, both lazy at first use). A checkpoint
// stop instead has its impairment fields SEEDED at arrival —
// before any test can run — at 15% by day / 25% by night
// (20:00-06:00, the section 2b night window), split 70% alcohol
// / 20% drugs / 10% both, the alcohol band split evenly between
// section 18's own bands. One truth in the same fields: the
// shipped cores, the section 19 DUI offences and the verdict
// below all read it unchanged. (The PR fallibility layer the
// prep mentions is NOT in the shipped cores — it is a
// PR-OVERHAUL-PATCH revision note; the checkpoint adds none.)

                                       // (Route 68 with its
                                       // cone field, 2026-10-19)
constexpr int32_t kChkTickMs = 500;    // supervision cadence
constexpr float kChkZoneRadius = 14.0f;  // approach funnel zone
constexpr float kChkZoneSpeed = 2.0f;    // ... at a creep
constexpr float kChkPointRange = 6.0f;   // prompt range to the point
constexpr float kChkCandRadius = 16.0f;  // detain candidate radius
constexpr int32_t kChkDeployMs = 5000;   // staged-load deadline
// Standing setups + map blips (2026-10-19): both presets stand
// physically set up at their authored anchors for the whole
// session, marked by always-on home blips. The sprite is the
// police-station badge (60) — checked against the port's own
// BLIP_SPRITE data (dev_ng commands_hud.sch): no checkpoint-
// flavoured sprite exists in it, so the badge carries a
// distinct colour instead — BLIP_COLOUR_YELLOW (5), where the
// stations wear blue (3). Home blips are navigation aids but
// short-range TRUE like the stations' (the full-map exception
// was retired 2026-10-19 at his report — a checkpoint blip
// visible from anywhere on the map is noise, not navigation).
constexpr int32_t kChkBlipSprite = 570;  // TF_CHECKPOINT flag
                                         // (blip variety,
                                         // 2026-11-14: the badge
                                         // goes back to stations)
constexpr int32_t kChkBlipColour = 5;    // BLIP_COLOUR_YELLOW
constexpr float kChkHomeRange = 300.0f;  // prop materialization
                                         // radius (the sheriff-
                                         // station pattern)
constexpr float kChkAdoptRange = 60.0f;  // opening a preset this
                                         // close to its home
                                         // anchor adopts the
                                         // standing setup
constexpr int32_t kChkHomeTickMs = 2000; // keeper cadence (the
                                         // station keeper's)

// The operation state. Plain members, zero-initialized (the
// state rule): stage 0 = closed is the zero state, and the
// session counters are reset by ChkStart, not by ChkClose, so
// the Scene row and stations.txt keep the last operation's
// counts after it closes.
DuiOp g_chk;

// The standing setups' own state: the two home blips, the
// adoption-flash wants, and the keeper's cadence stamp. Plain
// members, zero-initialized (the state rule).
ChkHomeState g_chkHome;

struct ChkNatives {
    bool probed = false;
    bool clockHours = false; // GET_CLOCK_HOURS (incidence)
    bool blipRemove = false;  // REMOVE_BLIP (the live blip)
    bool blipFlashes = false; // SET_BLIP_FLASHES (ditto)
};
ChkNatives g_chkn;
void ProbeChkNatives() {
    if (g_chkn.probed) return;
    g_chkn.probed = true;
    g_chkn.clockHours =
        nativeIsAvailable(0x09fc827691dace59ULL); // GET_CLOCK_HOURS
    g_chkn.blipRemove =
        nativeIsAvailable(0xffd8eb5462b07b59ULL); // REMOVE_BLIP
    g_chkn.blipFlashes =
        nativeIsAvailable(0x9705014c37e60003ULL); // SET_BLIP_FLASHES
}

// Night-weighted incidence (build constants above): 15% by day,
// 25% across the 20:00-06:00 night window. Pure in the hour, so
// the self-test can walk the whole clock.
int32_t ChkImpairPct(int32_t hour) {
    return (hour >= 20 || hour < 6) ? 25 : 15;
}

// Anchor-frame math, shared by the deploy path, the prompts and
// the self-test. Forward = (sin h, cos h), right = (cos h, -sin h)
// — the extraction frame in tools/gen_dui_tables.py.
void ChkFramePoint(float ax, float ay, float headingDeg, float along,
                   float across, float& ox, float& oy) {
    const float hr = headingDeg * 0.017453292f;
    const float fx = DoorSin(hr), fy = DoorCos(hr);
    ox = ax + fx * along + fy * across;
    oy = ay + fy * along - fx * across;
}
void ChkWorldToLocal(float ax, float ay, float headingDeg, float x,
                     float y, float& along, float& across) {
    const float hr = headingDeg * 0.017453292f;
    const float fx = DoorSin(hr), fy = DoorCos(hr);
    const float dx = x - ax, dy = y - ay;
    along = dx * fx + dy * fy;
    across = dx * fy - dy * fx;
}
// The placed-set matcher the close path walks (factored over an
// array so the self-test can dry-run the exact code on a scratch
// registry).
int32_t ChkFindPlacedIn(const TmPlaced* arr, int32_t n, Object obj) {
    if (!obj) return -1;
    for (int32_t i = 0; i < n; ++i)
        if (arr[i].obj == obj) return i;
    return -1;
}
// Checkpoint counts ride the TM section of stations.txt.
void ChkLogSync() {
    g_tmLog.chkState = g_chk.stage;
    g_tmLog.chkLayout = g_chk.layout;
    g_tmLog.chkDetained = g_chk.nDetained;
    g_tmLog.chkReleased = g_chk.nReleased;
    g_tmLog.chkDui = g_chk.nDui;
    g_tmLog.chkFled = g_chk.nFled;
    g_stationLogDirty = true;
}
// Ground height at a point, the TM probe's answer or the fallback.
float ChkGroundZ(float x, float y, float fallback) {
    ProbeTmNatives();
    if (g_tmn.groundZ) {
        float gz = 0.0f;
        if (MISC::GET_GROUND_Z_FOR_3D_COORD(MakeVec(x, y, fallback + 2.0f),
                                            &gz, false, false))
            return gz;
    }
    return fallback;
}

// ---------- standing setups + blips ---------------------------------------------
// A home blip's position IS its template's authored anchor,
// read from the tables at run time — no second copy of the
// numbers exists, so the marker cannot drift from the layout
// it marks (the self-test pins exactly this).
void ChkHomeBlipPos(int32_t home, float& x, float& y, float& z) {
    x = kDuiTemplates[home].srcX;
    y = kDuiTemplates[home].srcY;
    z = kDuiTemplates[home].srcZ;
}
// The preset (0/1) whose home anchor is within adoption range
// of a point, nearest first; -1 when neither is. ChkStart's
// adoption decision and the self-test share this one test.
int32_t ChkAdoptLayout(float x, float y) {
    int32_t best = -1;
    float bestD2 = kChkAdoptRange * kChkAdoptRange;
    for (int32_t i = 0; i < 2; ++i) {
        const float dx = x - kDuiTemplates[i].srcX;
        const float dy = y - kDuiTemplates[i].srcY;
        const float d2 = dx * dx + dy * dy;
        if (d2 <= bestD2) {
            bestD2 = d2;
            best = i;
        }
    }
    return best;
}
// One blip creation for homes and live operations alike: the
// checkpoint flag in checkpoint yellow, on both displays,
// short-range TRUE (the stations' rule — the full-map
// exception was retired 2026-10-19), named for the legend.
// Every setter rides the station keeper's probe set; a miss
// just leaves a barer blip. The flag's first creation carries
// the shared readback verification (blip variety, 2026-11-14).
Blip ChkMakeBlip(float x, float y, float z) {
    ProbeStationBlipNatives();
    const StationBlipNatives& bn = g_stationBlipNat;
    if (!bn.add) return 0;
    const Blip b = HUD::ADD_BLIP_FOR_COORD(MakeVec(x, y, z));
    if (b == 0) return 0;
    BlipGraveyardForget(b);
    if (bn.sprite) {
        HUD::SET_BLIP_SPRITE(b, kChkBlipSprite);
        BlipVerifySprite(b, kChkBlipSprite);
    }
    if (bn.colour) HUD::SET_BLIP_COLOUR(b, kChkBlipColour);
    if (bn.display) HUD::SET_BLIP_DISPLAY(b, kStationBlipDisplay);
    if (bn.shortRange) HUD::SET_BLIP_AS_SHORT_RANGE(b, true);
    if (bn.name) {
        HUD::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
        HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(
            "DUI Checkpoint");
        HUD::END_TEXT_COMMAND_SET_BLIP_NAME(b);
    }
    return b;
}
// The adoption flash on a home blip: recorded as a want (the
// keeper re-asserts it) and applied at once when the blip is
// already up.
void ChkSetHomeFlash(int32_t home, bool on) {
    if (home < 0 || home > 1) return;
    g_chkHome.flash[home] = on;
    ProbeChkNatives();
    const Blip h = g_chkHome.blip[home];
    if (h && g_chkn.blipFlashes) HUD::SET_BLIP_FLASHES(h, on);
}
// Make one home's standing setup whole and return how many of
// its props stand live. Stale records (props the world took)
// are purged first; missing props are re-placed from the
// template tables at their authored frame — the placed entry
// itself is never the only copy of a prop's transform, so a
// lost record heals too. Placement follows the operation
// deploy's discipline: streamed models only (an unstreamed
// one is requested and retried on a later pass), staged
// hardening + registration, and a prop created into a full
// set is deleted again rather than stranded untracked.
int32_t ChkHomeEnsure(int32_t home) {
    const DuiTemplate& t = kDuiTemplates[home];
    ProbeTmNatives();
    for (int32_t i = g_tm.placedCount - 1; i >= 0; --i) {
        const TmPlaced& e = g_tm.placed[i];
        if (e.home == home &&
            (!e.obj || !ENTITY::DOES_ENTITY_EXIST(e.obj)))
            TmDeletePlacedAt(i);
    }
    int32_t live = 0;
    for (int32_t j = 0; j < t.propCount; ++j) {
        const DuiTemplateProp& p = t.props[j];
        float wx = 0.0f, wy = 0.0f;
        ChkFramePoint(t.srcX, t.srcY, t.srcHeading,
                      p.along * 0.01f, p.across * 0.01f, wx, wy);
        bool standing = false;
        for (int32_t i = 0; i < g_tm.placedCount; ++i) {
            const TmPlaced& e = g_tm.placed[i];
            if (e.home != home || e.cat != p.cat) continue;
            if (!e.obj || !ENTITY::DOES_ENTITY_EXIST(e.obj))
                continue;
            float dx = e.x - wx, dy = e.y - wy;
            if (dx < 0.0f) dx = -dx;
            if (dy < 0.0f) dy = -dy;
            if (dx <= 1.0f && dy <= 1.0f) {
                standing = true;
                break;
            }
        }
        if (standing) {
            ++live;
            continue;
        }
        const uint32_t model = kTmCatalog[p.cat].model;
        if (!g_tmn.hasModel || !STREAMING::HAS_MODEL_LOADED(model) ||
            !g_tmn.createObj) {
            if (g_tmn.reqModel) STREAMING::REQUEST_MODEL(model);
            continue;
        }
        const float wz = ChkGroundZ(wx, wy, t.srcZ + p.dz * 0.01f);
        Object obj = OBJECT::CREATE_OBJECT(model, MakeVec(wx, wy, wz),
                                           false, false, false);
        if (!obj) continue;
        ENTITY::SET_ENTITY_HEADING(obj,
                                   t.srcHeading + p.yaw10 * 0.1f);
        if (g_tmn.placeGround)
            OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
        TmHardenPlaced(obj);
        if (!TmRegisterPlaced(obj, model, p.cat)) {
            Object o = obj;
            if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
            continue;
        }
        const int32_t idx = ChkFindPlacedIn(g_tm.placed,
                                            g_tm.placedCount, obj);
        if (idx >= 0) {
            g_tm.placed[idx].chkpt = true;
            g_tm.placed[idx].home = home;
        }
        ++live;
    }
    return live;
}
// The keeper pass, on the station keeper's 2 s cadence out of
// ChkTick: home blips exist from boot (they need no streaming)
// and are re-asserted like the stations' — a blip can survive
// with its face wiped, so existence alone is not the health
// check — and each home's props materialize once the officer
// is within materialization range, healing on later passes.
// The standing props are world fixtures: none of this is
// gated on duty or on an operation being open.
void ChkHomeTick(int32_t now) {
    // The stations' lesson: creating blips inside the
    // ON_ENTER_MP window loses them — wait the step out.
    if (!g_mrpdMpEntered) return;
    if (g_chkHome.lastTick != 0 &&
        now - g_chkHome.lastTick < kChkHomeTickMs)
        return;
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    g_chkHome.lastTick = now;
    ProbeStationBlipNatives();
    ProbeChkNatives();
    const StationBlipNatives& bn = g_stationBlipNat;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    for (int32_t i = 0; i < 2; ++i) {
        const DuiTemplate& t = kDuiTemplates[i];
        if (bn.add) {
            Blip& h = g_chkHome.blip[i];
            if (h != 0 && bn.exists && !HUD::DOES_BLIP_EXIST(h))
                h = 0;
            if (h == 0) {
                float bx = 0.0f, by = 0.0f, bz = 0.0f;
                ChkHomeBlipPos(i, bx, by, bz);
                h = ChkMakeBlip(bx, by, bz);
            } else {
                if (bn.sprite)
                    HUD::SET_BLIP_SPRITE(h, kChkBlipSprite);
                if (bn.colour)
                    HUD::SET_BLIP_COLOUR(h, kChkBlipColour);
            }
            if (h && g_chkn.blipFlashes)
                HUD::SET_BLIP_FLASHES(h, g_chkHome.flash[i]);
        }
        const float dx = pp.x - t.srcX, dy = pp.y - t.srcY;
        if (dx * dx + dy * dy <= kChkHomeRange * kChkHomeRange)
            ChkHomeEnsure(i);
    }
}

// ---------- open / deploy / close ----------------------------------------------
void ChkOpenFinish();
void ChkClose(bool silent);
// Start the operation from the Scene row. The anchor is the
// officer's own position + heading at the press: he stands where
// the checkpoint goes, facing along the traffic he wants to
// funnel, and the template wraps around that frame.
void ChkStart() {
    TmInit();
    ProbeTmNatives();
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    if (!g_core.onDuty) {
        Notify("DUI Checkpoint - on duty only");
        return;
    }
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh || PED::IS_PED_IN_ANY_VEHICLE(ped, false)) {
        Notify("DUI Checkpoint - step out to set up");
        return;
    }
    if (g_stop.phase != 0) {
        Notify("DUI Checkpoint - a traffic stop is active");
        return;
    }
    if (CalloutBusy()) {
        Notify("DUI Checkpoint - a callout is active");
        return;
    }
    if (PursuitActive()) {
        Notify("DUI Checkpoint - a pursuit is active");
        return;
    }
    if (g_tm.loading) {
        // G-03: TmSceneLoad refuses to start during stage 1;
        // this is the same wall from the other side, so a
        // deployment and a scene load are never in flight at
        // once.
        Notify("DUI Checkpoint - a scene is loading");
        return;
    }
    const int32_t layout =
        (g_tm.chkLayout >= 0 && g_tm.chkLayout < kDuiTemplateCount)
            ? g_tm.chkLayout
            : 0;
    const DuiTemplate& t = kDuiTemplates[layout];
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    // Adoption: opening a preset at its own home runs the
    // operation on the standing setup — the frame is the
    // authored one and the fixtures are already placed, so
    // there is nothing to deploy and no set room to find.
    // Anywhere else the layout deploys temporarily at the
    // officer, exactly as shipped.
    const bool adopting = ChkAdoptLayout(pp.x, pp.y) == layout;
    if (!adopting && t.propCount > 0 &&
        g_tm.placedCount + t.propCount > kTmMaxPlaced) {
        Notify("DUI Checkpoint - the scene is full");
        return;
    }
    g_chk.stage = 1;
    g_chk.layout = layout;
    g_chk.adopted = adopting;
    g_chk.blip = 0;
    g_chk.ax = adopting ? t.srcX : pp.x;
    g_chk.ay = adopting ? t.srcY : pp.y;
    g_chk.az = adopting ? t.srcZ : pp.z;
    g_chk.heading = adopting
                        ? t.srcHeading
                        : ENTITY::GET_ENTITY_HEADING(ped);
    g_chk.objCount = 0;
    g_chk.skipped = 0;
    g_chk.zone = -1;
    g_chk.zoneLive = false;
    g_chk.detainedVeh = 0;
    g_chk.detainedDriver = 0;
    g_chk.phase = 0;
    g_chk.seeded = false;
    g_chk.verdictDone = false;
    g_chk.verdictDui = false;
    g_chk.towAsked = false;
    g_chk.candVeh = 0;
    g_chk.candDriver = 0;
    g_chk.nDetained = 0;
    g_chk.nReleased = 0;
    g_chk.nDui = 0;
    g_chk.nFled = 0;
    float ix = 0.0f, iy = 0.0f;
    ChkFramePoint(g_chk.ax, g_chk.ay, g_chk.heading,
                  t.inspAlong * 0.01f, t.inspAcross * 0.01f, ix, iy);
    g_chk.inspX = ix;
    g_chk.inspY = iy;
    g_chk.inspZ = ChkGroundZ(ix, iy, g_chk.az);
    if (t.propCount <= 0) {
        // Free placement: no props to stream — the zone and the
        // point are the whole layout.
        g_chk.stage = 2;
        ChkOpenFinish();
        return;
    }
    // Staged load, the Close Road discipline: request the
    // template's distinct catalog models and let the deploy tick
    // place everything once they land (or the deadline passes).
    for (int32_t i = 0; i < t.propCount; ++i) {
        bool dup = false;
        for (int32_t j = 0; j < i; ++j)
            if (t.props[j].cat == t.props[i].cat) dup = true;
        if (!dup && g_tmn.reqModel)
            STREAMING::REQUEST_MODEL(kTmCatalog[t.props[i].cat].model);
    }
    g_chk.deployAt = MISC::GET_GAME_TIMER() + kChkDeployMs;
    ChkLogSync();
    StrBuf m;
    m.Add("Checkpoint setting up - ");
    m.Add(t.name);
    Notify(m.buf);
}
// The funnel zone + the open announcement, once the layout is
// physically out (or, for Free placement, immediately).
void ChkOpenFinish() {
    ProbeTmNatives();
    if (g_tmn.zoneAdd) {
        const int32_t idx = VEHICLE::ADD_ROAD_NODE_SPEED_ZONE(
            MakeVec(g_chk.inspX, g_chk.inspY, g_chk.inspZ),
            kChkZoneRadius, kChkZoneSpeed, false);
        if (idx >= 0) {
            g_chk.zone = idx;
            g_chk.zoneLive = true;
        }
    }
    // The live marker: an adopted operation flashes its home
    // blip; a temporary or Free deployment gets a flashing
    // blip of its own at the inspection point, removed by
    // ChkClose on every close path.
    ProbeChkNatives();
    if (g_chk.adopted) {
        ChkSetHomeFlash(g_chk.layout, true);
    } else if (g_chk.blip == 0) {
        g_chk.blip =
            ChkMakeBlip(g_chk.inspX, g_chk.inspY, g_chk.inspZ);
        if (g_chk.blip && g_chkn.blipFlashes)
            HUD::SET_BLIP_FLASHES(g_chk.blip, true);
    }
    ChkLogSync();
    StrBuf m;
    m.Add("Checkpoint open - ");
    m.Add(kDuiTemplates[g_chk.layout].name);
    if (g_chk.skipped > 0) {
        m.Add(" (");
        m.Num(g_chk.skipped);
        m.Add(" props unavailable)");
    }
    Notify(m.buf);
}
// The deploy poll (stage 1): place the template atomically once
// every distinct model has streamed, or at the deadline with
// whatever has — an unstreamed model's props drop + count, the
// TM convention. Zero placed props from a real template aborts
// the operation (a layout that isn't there isn't a checkpoint).
void ChkDeployTick(int32_t now) {
    const DuiTemplate& t = kDuiTemplates[g_chk.layout];
    ProbeTmNatives();
    bool allIn = true;
    for (int32_t i = 0; i < t.propCount; ++i) {
        bool dup = false;
        for (int32_t j = 0; j < i; ++j)
            if (t.props[j].cat == t.props[i].cat) dup = true;
        if (dup) continue;
        if (!g_tmn.hasModel ||
            !STREAMING::HAS_MODEL_LOADED(kTmCatalog[t.props[i].cat].model))
            allIn = false;
    }
    if (!allIn && now < g_chk.deployAt) return;
    if (g_chk.adopted) {
        // No deployment of our own: make the standing setup
        // whole (the officer is at the home, inside
        // materialization range by the adoption test) and
        // open on whatever stands — the same stream-or-skip
        // accounting as a temporary layout.
        const int32_t live = ChkHomeEnsure(g_chk.layout);
        for (int32_t i = 0; i < t.propCount; ++i) {
            bool dup = false;
            for (int32_t j = 0; j < i; ++j)
                if (t.props[j].cat == t.props[i].cat) dup = true;
            if (!dup && g_tmn.reqModel)
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                    kTmCatalog[t.props[i].cat].model);
        }
        if (live <= 0) {
            Notify("DUI Checkpoint - layout could not stream; "
                   "closed");
            ChkClose(true);
            return;
        }
        g_chk.skipped = t.propCount - live;
        g_chk.stage = 2;
        ChkOpenFinish();
        return;
    }
    for (int32_t i = 0; i < t.propCount; ++i) {
        const DuiTemplateProp& p = t.props[i];
        const uint32_t model = kTmCatalog[p.cat].model;
        if (!g_tmn.hasModel || !STREAMING::HAS_MODEL_LOADED(model) ||
            !g_tmn.createObj) {
            ++g_chk.skipped;
            continue;
        }
        float wx = 0.0f, wy = 0.0f;
        ChkFramePoint(g_chk.ax, g_chk.ay, g_chk.heading,
                      p.along * 0.01f, p.across * 0.01f, wx, wy);
        const float wz =
            ChkGroundZ(wx, wy, g_chk.az + p.dz * 0.01f);
        Object obj = OBJECT::CREATE_OBJECT(model, MakeVec(wx, wy, wz),
                                           false, false, false);
        if (!obj) {
            ++g_chk.skipped;
            continue;
        }
        ENTITY::SET_ENTITY_HEADING(
            obj, g_chk.heading + p.yaw10 * 0.1f);
        if (g_tmn.placeGround)
            OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
        TmHardenPlaced(obj);
        if (!TmRegisterPlaced(obj, model, p.cat)) {
            // The set filled under us: never strand an untracked
            // object in the world (the Close Road rule).
            Object o = obj;
            if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
            ++g_chk.skipped;
            continue;
        }
        const int32_t idx = ChkFindPlacedIn(g_tm.placed,
                                            g_tm.placedCount, obj);
        if (idx >= 0) g_tm.placed[idx].chkpt = true;
        if (g_chk.objCount < kChkMaxProps)
            g_chk.objs[g_chk.objCount++] = obj;
    }
    for (int32_t i = 0; i < t.propCount; ++i) {
        bool dup = false;
        for (int32_t j = 0; j < i; ++j)
            if (t.props[j].cat == t.props[i].cat) dup = true;
        if (!dup && g_tmn.reqModel)
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                kTmCatalog[t.props[i].cat].model);
    }
    if (g_chk.objCount <= 0) {
        Notify("DUI Checkpoint - layout could not stream; closed");
        ChkClose(true);
        return;
    }
    g_chk.stage = 2;
    ChkOpenFinish();
}
// Total cleanup, the standing contract: the funnel zone is
// removed, every deployed prop is deleted by handle through the
// registry, and a live detained stop is ended through the stop's
// own endings — a seated driver releases via section 24's drive
// -away (Let Go), a duty-drop close cleans up silently (Duty).
// The live blip goes here too, so every close path (row, deploy
// abort, off-duty, reconcile) removes it; an adopted operation instead
// just stops flashing its home blip — the standing props are
// fixtures and stay exactly where they stand. Safe to call from
// any state, including mid-detain and with props already gone
// (the registry matcher just misses).
void ChkClose(bool silent) {
    if (g_chk.stage == 0) return;
    if (g_chk.detainedVeh && g_stop.phase != 0 &&
        g_stop.veh == g_chk.detainedVeh)
        StopEnd(g_core.onDuty ? kStopLetGo : kStopDuty);
    ProbeTmNatives();
    if (g_chk.zoneLive) {
        g_chk.zoneLive = false;
        if (g_tmn.zoneRemove)
            VEHICLE::REMOVE_ROAD_NODE_SPEED_ZONE(g_chk.zone);
    }
    if (g_chk.blip) {
        // Verified removal (audit J-03): the same remover
        // every other blip family uses — a removal the game
        // refuses is retried and parked for the janitor
        // instead of stranding a permanent map blip with
        // the field already zeroed. StopRemoveBlip zeroes
        // the field itself.
        ProbeStopNatives();
        StopRemoveBlip(g_chk.blip);
    }
    if (g_chk.adopted) ChkSetHomeFlash(g_chk.layout, false);
    if (!g_chk.adopted) {
        for (int32_t i = 0; i < g_chk.objCount; ++i) {
            const int32_t idx = ChkFindPlacedIn(g_tm.placed,
                                                g_tm.placedCount,
                                                g_chk.objs[i]);
            if (idx >= 0) TmDeletePlacedAt(idx);
        }
    }
    // Release any models a cancelled deploy was still holding.
    if (g_chk.stage == 1 && g_tmn.reqModel) {
        const DuiTemplate& t = kDuiTemplates[g_chk.layout];
        for (int32_t i = 0; i < t.propCount; ++i) {
            bool dup = false;
            for (int32_t j = 0; j < i; ++j)
                if (t.props[j].cat == t.props[i].cat) dup = true;
            if (!dup)
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                    kTmCatalog[t.props[i].cat].model);
        }
    }
    g_chk.stage = 0;
    g_chk.objCount = 0;
    g_chk.adopted = false;
    g_chk.detainedVeh = 0;
    g_chk.detainedDriver = 0;
    g_chk.phase = 0;
    g_chk.candVeh = 0;
    g_chk.candDriver = 0;
    ChkLogSync();
    if (!silent) Notify("Checkpoint closed");
}
// The Scene row's press: open when closed, close when open.
// A press during the staged load does NOTHING (2026-10-19,
// StarkillerVv's spam report): deployment is atomic under the
// stage latch — the first press starts it, and until the
// operation is fully open or fully closed no press can start
// another. The old stage-1 branch cancelled the deployment, so
// a spam burst toggled start/cancel/start, every restart
// re-anchoring the frame at the officer's current position and
// re-running the whole deploy. The remaining close paths all
// funnel through ChkClose exactly once (its stage-0 early
// return is the single release): this row's press at stage 2,
// the deploy abort in ChkDeployTick, the duty drop in
// ChkSupervise, and the scene-cleared reconcile below.
void ChkPress() {
    if (g_chk.stage == 0) {
        ChkStart();
        return;
    }
    if (g_chk.stage == 1) return; // deploying: the press is inert
    ChkClose(false);
}

// ---------- the detain ----------------------------------------------------------
// One candidate filter for the scan and the press revalidation.
// The driver terms mirror StopCandidate's exactly (a seated,
// living, human driver; the persona opt-out read lookup-only; an
// emergency vehicle on siren audio is never a candidate), plus
// the checkpoint's own terms: not a mission entity (callout /
// backup / service / custody vehicles are never traffic), not
// the officer's own vehicle, driver not already in custody, and
// the car roughly aligned with the checkpoint frame (either
// direction of travel — the funnel works both approaches).
bool ChkVehicleOk(Vehicle v, Ped officer, Vehicle officerVeh,
                  Ped& drvOut) {
    drvOut = 0;
    if (!v || v == officerVeh) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(v)) return false;
    if (ENTITY::IS_ENTITY_DEAD(v, true)) return false;
    if (!g_tmn.seatPed) return false;
    const Ped drv = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1, false);
    if (!drv || drv == officer) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(drv) ||
        ENTITY::IS_ENTITY_DEAD(drv, true))
        return false;
    if (g_tmn.pedHuman && !PED::IS_PED_HUMAN(drv)) return false;
    const PersonaRec* pr = FindPersona(int32_t(drv));
    if (pr && !pr->pullable) return false;
    if (g_sn.sirenAudioOn && VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(v))
        return false;
    if (g_tmn.missionEnt && ENTITY::IS_ENTITY_A_MISSION_ENTITY(v))
        return false;
    if (CustodyHasEntry(drv)) return false;
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(v);
    const float hr = g_chk.heading * 0.017453292f;
    const float fx = DoorSin(hr), fy = DoorCos(hr);
    const float dot = fw.x * fx + fw.y * fy;
    if (dot < 0.42f && dot > -0.42f) return false; // ~65 deg cone
    drvOut = drv;
    return true;
}
// The candidate scan (the TM vehicle-pool walk, consumed
// immediately): the nearest valid car to the inspection point.
// Runs on the 500 ms supervision while the operation is open
// and idle — never per frame.
void ChkScanCandidate() {
    g_chk.candVeh = 0;
    g_chk.candDriver = 0;
    ProbeTmNatives();
    if (!g_tmn.getAllVeh) return;
    Ped officer = 0;
    if (!PlayerReady(officer)) return;
    const Vehicle officerVeh = OfficerVehicle(officer);
    g_tmVehBuf[0] = kTmVehPoolCap;
    int32_t total = VEHICLE::GET_ALL_VEHICLES((Vehicle*)g_tmVehBuf);
    if (total < 0) total = 0;
    if (total > kTmVehPoolCap) total = kTmVehPoolCap;
    float bestD2 = kChkCandRadius * kChkCandRadius;
    int32_t walked = 0;
    for (int32_t vi = 1; vi <= total && walked < 96; ++vi) {
        const Vehicle v = Vehicle(g_tmVehBuf[vi]);
        if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) continue;
        // G-08 (i): the candidate-radius rejection runs ahead
        // of the walked budget and of ChkVehicleOk. `>=` mirrors
        // the selection compare against the initial bestD2: a
        // car at exactly 16 m was never selectable, and now
        // consumes no budget and no validity call; d2 is reused
        // by the selection compare below.
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
        const float dx = vp.x - g_chk.inspX, dy = vp.y - g_chk.inspY;
        const float d2 = dx * dx + dy * dy;
        if (d2 >= kChkCandRadius * kChkCandRadius) continue;
        ++walked;
        Ped drv = 0;
        if (!ChkVehicleOk(v, officer, officerVeh, drv)) continue;
        if (d2 >= bestD2) continue;
        bestD2 = d2;
        g_chk.candVeh = v;
        g_chk.candDriver = drv;
    }
}
// The Detain press: a REAL stop, begun exactly like an ordinary
// initiation and then retargeted — the section 22 marker send
// with the inspection point as the marker, so the car paths to
// the point under the shipped phase-1 supervision. The officer
// is on foot; the stop's officer-vehicle slot takes his own car
// when he has one and the detained car itself when he does not
// (its siren is off either way it matters: the armed siren-off
// cancel samples that slot, so a checkpoint stop can never be
// cancelled by the officer's cruiser state — it ends by release,
// by the check's outcomes, or by the stop's own supervision).
void ChkDetainPress() {
    Ped officer = 0;
    if (!PlayerReady(officer)) return;
    // Pullover block (2026-11-15, his order), second entry
    // point: no traffic stop may start while a dispatch
    // callout is live and unarrived. A deliberate Detain
    // press is refused outright, with a line — never queued.
    // (In practice the officer is on foot at his checkpoint
    // when he can press this, so this is belt-and-braces
    // beside the auto-pullover gate; the refusal keeps the
    // initiation surface closed whole.)
    if (CalloutEnRoute()) {
        Notify("Checkpoint - callout en route");
        return;
    }
    ProbeTmNatives();
    const Vehicle officerVeh = OfficerVehicle(officer);
    Vehicle veh = g_chk.candVeh;
    Ped drv = g_chk.candDriver;
    if (!ChkVehicleOk(veh, officer, officerVeh, drv)) {
        ChkScanCandidate();
        veh = g_chk.candVeh;
        drv = g_chk.candDriver;
    }
    if (!veh || !drv) {
        Notify("Checkpoint - no vehicle in the lane");
        return;
    }
    StopBegin(veh, drv, officerVeh ? officerVeh : veh, "checkpoint");
    if (g_stop.phase != 1 || g_stop.veh != veh) return; // refused
    g_stop.markX = g_chk.inspX;
    g_stop.markY = g_chk.inspY;
    g_stop.markZ = g_chk.inspZ;
    g_stop.markHeading = g_chk.heading;
    g_stop.cpMode = kCpModeMarker;
    StopEnterParking(kParkMarker);
    g_chk.detainedVeh = veh;
    g_chk.detainedDriver = drv;
    g_chk.phase = 1;
    g_chk.seeded = false;
    g_chk.verdictDone = false;
    g_chk.verdictDui = false;
    g_chk.towAsked = false;
    ++g_chk.nDetained;
    ChkLogSync();
    Notify("Checkpoint - vehicle detained");
}
// Checkpoint impairment seeding (see the section header):
// rewritten for X-1 (extended scan, 2026-11-14) — impairment
// lives on the persona now, so the checkpoint's incidence is
// a WRITER of forced values onto the detained driver's
// persona (the PersonaForceImpairment setter), and the
// stop's own reads pick the forced values up from there.
// Its gate is unchanged (the hour's incidence percent, the
// kind bands below); what changed is the target. Two
// deliberate consequences: a gate MISS writes nothing — the
// driver's generated truth stands (the old code pre-empted
// the stop sober, which is exactly the per-encounter lie
// X-1 removes); and a hit's values outlive the checkpoint —
// the same driver tests the same at his next stop.
void ChkSeedImpairment() {
    ProbeChkNatives();
    if (!g_sn.randomInt) return; // no roll source: no forcing
    const int32_t hour =
        g_chkn.clockHours ? CLOCK::GET_CLOCK_HOURS() : 12;
    if (MISC::GET_RANDOM_INT_IN_RANGE(0, 100) >= ChkImpairPct(hour))
        return;
    const int32_t kind = MISC::GET_RANDOM_INT_IN_RANGE(0, 100);
    int32_t bac = 0;
    bool drugs = false;
    if (kind < 70 || kind >= 90) { // alcohol (70%) or both (10%)
        bac = MISC::GET_RANDOM_INT_IN_RANGE(0, 2) == 0
                  ? 8 + MISC::GET_RANDOM_INT_IN_RANGE(0, 8)
                  : 3 + MISC::GET_RANDOM_INT_IN_RANGE(0, 5);
    }
    if (kind >= 70) drugs = true; // drugs (20%) or both
    // SF-4 (stops audit R-1): the force fence — a driver
    // whose impairment truth an encounter has already READ
    // (his persona carries the observed stamp) keeps his
    // truth; the checkpoint authors only unobserved drivers.
    // Without the fence this write could sober a known drunk
    // (the alcohol band's 3–7 leg lands under the limit) as
    // readily as it drunks up a sober man — a cross-boundary
    // re-roll of exactly the class X-1 removed, one writer
    // left standing. PersonaForceImpairment itself is
    // unchanged: the DUI callout authors its OWN driver and
    // is not part of the defect. Within a checkpoint
    // encounter the order is seed (here, at detain) → latch
    // (first test/question), so the stamp can never block
    // the checkpoint's own seeding (TS-P4 V-11).
    const PersonaRec* dp = FindPersona(int32_t(g_stop.driver));
    if (dp && dp->impairObserved) return;
    PersonaForceImpairment(int32_t(g_stop.driver), bac, drugs);
}
// The DUI verdict, read off the stop's own test flags once both
// tests have run: section 18's over-the-limit band (BAC >= 8)
// or a positive swab. The check itself is the Traffic Stop
// menu's rows — this only reads their outcome.
bool ChkVerdictDui() {
    // A refused breath attempt produced no reading, so it
    // cannot carry the alcohol leg of the verdict (the
    // refusal is its own offence, not a DUI pass).
    return (g_stop.breathDone && !g_stop.testRefused &&
            g_stop.impairBac >= 8) ||
           (g_stop.swabDone && g_stop.impairDrugs);
}

// ---------- prompts --------------------------------------------------------------
// The officer works the post on foot, near the point.
bool ChkOfficerAtPoint(Ped ped, bool ready, float range) {
    if (!ready) return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    const float dx = pp.x - g_chk.inspX, dy = pp.y - g_chk.inspY;
    return dx * dx + dy * dy <= range * range;
}
bool ChkDetainContext(Ped ped, bool ready) {
    return g_chk.stage == 2 && g_chk.phase == 0 &&
           g_stop.phase == 0 &&
           ChkOfficerAtPoint(ped, ready, kChkPointRange);
}
// Release is offered away from the driver's window (the walk-up
// context owns D-pad Right there — its menu carries the same
// release as Let Go), and never over a DUI verdict: a DUI driver
// is arrested, not waved on. (The menu's Let Go remains the
// officer's override everywhere, as on any stop.)
bool ChkReleaseContext(Ped ped, bool ready) {
    if (g_chk.stage != 2 || !g_chk.detainedVeh) return false;
    if (g_chk.phase != 1 && g_chk.phase != 2) return false;
    if (g_chk.verdictDui) return false;
    if (g_stop.phase == 0 || g_stop.veh != g_chk.detainedVeh)
        return false;
    if (!ChkOfficerAtPoint(ped, ready, kChkPointRange + 2.0f))
        return false;
    return !StopWalkupContext(ped, ready);
}
// The DoorLock yield context (the section 17 pattern): while
// either checkpoint prompt holds, DoorLock's D-pad Right
// toggle yields. The term is retained verbatim from the
// prompts' D-pad Right era — the prompts themselves read
// D-pad Left since 2026-10-19 (his main-chat decision), and
// DoorLock's gate is an untouched consumer of this term, so
// the inspection point stays a no-door-toggle zone while a
// checkpoint prompt is up.
bool ChkPromptHolds() {
    if (g_chk.stage != 2) return false;
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    return ChkDetainContext(ped, ready) ||
           ChkReleaseContext(ped, ready);
}
void ChkPromptDraw(const char* line) {
    ProbeTmNatives();
    CornerHintPost(line);
}

// ---------- supervision ------------------------------------------------------------
// The detained stop's bookkeeping: arrival transitions our
// phase, an ending classifies it. The stop's own machinery did
// all the driving, holding, fleeing and releasing — this only
// watches.
void ChkStopWatch() {
    if (g_chk.phase == 0) return;
    if (g_stop.phase != 0 && g_stop.veh == g_chk.detainedVeh) {
        if (g_chk.phase == 1 && g_stop.phase == 2) {
            // Complying arrival at the point (the section 15
            // roll already ran inside the stop's arrival): seed
            // the impairment truth before any test can read it.
            g_chk.phase = 2;
            if (!g_chk.seeded) {
                ChkSeedImpairment();
                g_chk.seeded = true;
            }
        }
        return;
    }
    // Our stop ended.
    if (g_chk.phase == 1) {
        // En route: a car flee latched a pursuit inside the
        // stop's own ending; a foot flee leaves the driver out
        // of the car with no pursuit. Anything else released
        // the car by the stop's own rules and counts as neither.
        bool fled = PursuitActive();
        if (!fled && g_chk.detainedDriver && g_chk.detainedVeh &&
            g_tmn.seatPed &&
            ENTITY::DOES_ENTITY_EXIST(g_chk.detainedDriver) &&
            VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_chk.detainedVeh,
                                             -1, false) !=
                g_chk.detainedDriver)
            fled = true;
        if (fled) ++g_chk.nFled;
    } else {
        // At the point: a DUI verdict the officer carried into
        // a custody claim counts DUI; a clean check the stop
        // released counts released. A DUI verdict released by
        // the officer's own Let Go counts neither (his call).
        if (g_chk.verdictDui && g_chk.detainedDriver &&
            CustodyHasEntry(g_chk.detainedDriver))
            ++g_chk.nDui;
        else if (!g_chk.verdictDui)
            ++g_chk.nReleased;
    }
    g_chk.phase = 0;
    g_chk.detainedVeh = 0;
    g_chk.detainedDriver = 0;
    g_chk.verdictDone = false;
    g_chk.verdictDui = false;
    g_chk.towAsked = false;
    g_chk.seeded = false;
    ChkLogSync();
}
// The 500 ms beat: duty drop closes the operation, a cleared
// scene closes it, the detained stop is watched, the verdict is
// read when both tests are in, a claimed DUI driver gets his
// tow, and the detain candidate stays fresh while idle.
void ChkSupervise(int32_t now) {
    (void)now;
    if (g_chk.stage == 0) return;
    if (!g_core.onDuty) {
        ChkClose(true);
        Notify("Checkpoint closed - off duty");
        return;
    }
    if (g_chk.stage != 2) return;
    // The cleared-scene reconcile reads the operation's own
    // deployed handles. An adopted operation has none by design
    // (objCount stays 0 — its props are the home's fixtures,
    // keeper-owned and the one class Clear Scene never eats),
    // so its count would read zero forever and close the
    // adoption on the first beat — the compounding half of the
    // 2026-10-19 spam report: adopt, reconcile-close, re-adopt,
    // each cycle re-running ChkHomeEnsure. The condition this
    // guards (a Clear Scene ate the layout) cannot occur for
    // fixtures, so adopted operations skip the reconcile.
    if (!g_chk.adopted &&
        kDuiTemplates[g_chk.layout].propCount > 0) {
        int32_t alive = 0;
        for (int32_t i = 0; i < g_chk.objCount; ++i)
            if (ChkFindPlacedIn(g_tm.placed, g_tm.placedCount,
                                g_chk.objs[i]) >= 0)
                ++alive;
        if (alive == 0) {
            ChkClose(true);
            Notify("Checkpoint closed - scene cleared");
            return;
        }
    }
    ChkStopWatch();
    if (g_chk.phase == 2 && g_stop.phase == 2 &&
        g_stop.veh == g_chk.detainedVeh && !g_chk.verdictDone &&
        g_stop.breathDone && g_stop.swabDone) {
        g_chk.verdictDui = ChkVerdictDui();
        g_chk.verdictDone = true;
        if (g_chk.verdictDui) {
            g_chk.phase = 3;
            Notify("Checkpoint - DUI: order the driver out and "
                   "arrest him; the car will be towed");
        } else {
            Notify("Checkpoint - driver clean");
        }
        ChkLogSync();
    }
    if (g_chk.phase == 3 && !g_chk.towAsked &&
        g_chk.detainedDriver &&
        CustodyHasEntry(g_chk.detainedDriver) && StopDriverOut() &&
        g_svc.stage == kSvcNone) {
        StopServiceRequest(1); // the section 20 tow, kind 1
        g_chk.towAsked = true;
    }
    if (g_chk.phase == 0) ChkScanCandidate();
}
// The checkpoint tick, from Run() after PulloverTick (the stop's
// state is fresh): the deploy poll, the 500 ms supervision, and
// the per-frame prompt draw — the only per-frame work, per the
// optimization contract.
void ChkTick() {
    const int32_t now = MISC::GET_GAME_TIMER();
    // The standing setups' keeper runs regardless of the
    // operation state (its own 2 s cadence gates the cost).
    ChkHomeTick(now);
    if (g_chk.stage == 1) ChkDeployTick(now);
    // Arrival fast path (every frame, two compares): ChkTick
    // runs immediately after PulloverTick in Run(), so a
    // complying arrival is seeded in the very frame it happens
    // — before any later MenuTick can present a test against
    // the stop. The supervision's watch carries the same
    // transition as its fallback.
    if (g_chk.phase == 1 && g_stop.phase == 2 &&
        g_stop.veh == g_chk.detainedVeh) {
        g_chk.phase = 2;
        if (!g_chk.seeded) {
            ChkSeedImpairment();
            g_chk.seeded = true;
        }
    }
    if (g_chk.stage != 0 && now >= g_chk.nextTick) {
        g_chk.nextTick = now + kChkTickMs;
        ChkSupervise(now);
        // Keeper-style re-assert for the live blip: if the
        // game wiped it mid-operation, put it back (an adopted
        // operation's marker is the home blip, whose own
        // keeper covers it).
        if (g_chk.stage == 2 && !g_chk.adopted && g_chk.blip) {
            ProbeStationBlipNatives();
            if (g_stationBlipNat.exists &&
                !HUD::DOES_BLIP_EXIST(g_chk.blip)) {
                g_chk.blip = ChkMakeBlip(g_chk.inspX, g_chk.inspY,
                                          g_chk.inspZ);
                ProbeChkNatives();
                if (g_chk.blip && g_chkn.blipFlashes)
                    HUD::SET_BLIP_FLASHES(g_chk.blip, true);
            }
        }
    }
    // The prompt block stands down behind every other UI state,
    // the CompuTeLink shell included — the sibling prompt ticks'
    // own term (StopWalkupTick et al.): with the tablet open at
    // the point, a D-pad Left press pages the shell and must not
    // also detain or release underneath it.
    if (g_chk.stage != 2 || g_menu.open || CompShellOpen() ||
        g_place.active)
        return;
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    if (ChkDetainContext(ped, ready)) {
        if (g_chk.candVeh) {
            ChkPromptDraw("~INPUT_FRONTEND_LEFT~ Detain vehicle");
            if (StopPadJust(kCtrlLeft)) ChkDetainPress();
        }
    } else if (ChkReleaseContext(ped, ready)) {
        ChkPromptDraw("~INPUT_FRONTEND_LEFT~ Release vehicle");
        if (StopPadJust(kCtrlLeft)) StopEnd(kStopLetGo);
    }
}

// ---------- the Scene row -----------------------------------------------------------
void ChkMenuRowValue(StrBuf& value) {
    if (g_chk.stage == 1) {
        value.Add("Setting up");
        return;
    }
    if (g_chk.stage == 2) {
        value.Add(g_chk.phase == 1   ? "Detaining"
                  : g_chk.phase == 2 ? "Checking"
                  : g_chk.phase == 3 ? "DUI - arrest"
                                     : "Open");
        value.Add(" - ");
        value.Num(g_chk.nDetained);
        value.Add(" stopped, ");
        value.Num(g_chk.nDui);
        value.Add(" DUI");
        return;
    }
    const int32_t layout =
        (g_tm.chkLayout >= 0 && g_tm.chkLayout < kDuiTemplateCount)
            ? g_tm.chkLayout
            : 0;
    value.Add(kDuiTemplates[layout].name);
}
void ChkMenuAdjustLayout(int32_t dir) {
    if (g_chk.stage != 0) return; // no layout swap under a live op
    g_tm.chkLayout =
        (g_tm.chkLayout + dir + kDuiTemplateCount) % kDuiTemplateCount;
    TmStoreSave();
}
void ChkMenuFooter(StrBuf& out) {
    out.Add("Checkpoint: ");
    if (g_chk.stage == 1) {
        out.Add("setting up");
    } else if (g_chk.stage == 2) {
        out.Num(g_chk.nDetained);
        out.Add(" detained, ");
        out.Num(g_chk.nReleased);
        out.Add(" released, ");
        out.Num(g_chk.nDui);
        out.Add(" DUI, ");
        out.Num(g_chk.nFled);
        out.Add(" fled - A closes");
    } else {
        const int32_t layout =
            (g_tm.chkLayout >= 0 &&
             g_tm.chkLayout < kDuiTemplateCount)
                ? g_tm.chkLayout
                : 0;
        out.Add(kDuiTemplates[layout].name);
        out.Add(" layout - A opens it where you stand");
    }
}

// ---------- self-test ------------------------------------------------------------------
// Counted, printed checks in the PHASE5 family: the generated
// tables' totals and per-template invariants, the re-anchor math
// (local -> world -> local on each template's own source frame
// must be identity, and the extracted spans must match the
// source scenes), the incidence function's whole clock, a
// cleanup dry-run of the close path's exact matcher over a
// scratch registry, and the standing setups' data (the two
// homes' combined prop count, the home-blip positions read
// straight off the template anchors, and the adoption test's
// answers at and away from each home).
bool ChkSelfTest(ChkTestOut& out) {
    int32_t props = 0, dropped = 0;
    bool tpl = kDuiTemplateCount == 3;
    for (int32_t i = 0; i < kDuiTemplateCount; ++i) {
        const DuiTemplate& t = kDuiTemplates[i];
        props += t.propCount;
        dropped += t.droppedProps;
        if (i < 2) {
            if (!t.props || t.propCount <= 0) tpl = false;
            for (int32_t j = 0; j < t.propCount; ++j) {
                const DuiTemplateProp& p = t.props[j];
                if (p.cat < 0 || p.cat >= kTmCatalogCount)
                    tpl = false;
            }
        } else if (t.propCount != 0 || t.props != nullptr) {
            tpl = false;
        }
    }
    tpl = tpl && props == 62 && dropped == 19 &&
          kDuiTemplates[0].droppedPeds == 19 &&
          kDuiTemplates[0].droppedVehs == 16 &&
          kDuiTemplates[1].droppedPeds == 7 &&
          kDuiTemplates[1].droppedVehs == 16 &&
          kDuiTemplates[0].inspAlong == 474 &&
          kDuiTemplates[0].inspAcross == 360 &&
          kDuiTemplates[1].inspAlong == -760 &&
          kDuiTemplates[1].inspAcross == 360 &&
          kDuiTemplates[2].inspAlong == 600 &&
          kDuiTemplates[2].inspAcross == 0;
    out.props = props;
    out.dropped = dropped;
    out.tplOk = tpl;

    bool anchor = true;
    { // Great Ocean: a 25-cone edge line — along span ~57 m,
      // across within a cone's width of the axis.
        const DuiTemplate& t = kDuiTemplates[0];
        int32_t mn = 0, mx = 0;
        for (int32_t j = 0; j < t.propCount; ++j) {
            const DuiTemplateProp& p = t.props[j];
            if (j == 0 || p.along < mn) mn = p.along;
            if (j == 0 || p.along > mx) mx = p.along;
            if (p.across > 60 || p.across < -60) anchor = false;
            if (p.cat != 0) anchor = false; // all road cones
        }
        if (mx - mn < 5500 || mx - mn > 6000) anchor = false;
    }
    { // Route 68: 37 props in two catalog entries (found by
      // model, not by baked indices) — the 3-barrier stop line
      // plus the 34-cone field (prop_mp_cone_04 joined the
      // catalog 2026-10-19, heist-update content).
        const DuiTemplate& t = kDuiTemplates[1];
        int32_t barCat = -1, coneCat = -1;
        for (int32_t i = 0; i < kTmCatalogCount; ++i) {
            if (kTmCatalog[i].model == 0xf3c33285u) barCat = i;
            if (kTmCatalog[i].model == 0x05985d75u) coneCat = i;
        }
        if (t.propCount != 37 || barCat < 0 || coneCat < 0)
            anchor = false;
        int32_t nBar = 0, nCone = 0;
        for (int32_t j = 0; j < t.propCount; ++j) {
            if (t.props[j].cat == barCat) ++nBar;
            else if (t.props[j].cat == coneCat) ++nCone;
            else anchor = false;
        }
        if (nBar != 3 || nCone != 34) anchor = false;
    }
    for (int32_t i = 0; i < 2 && anchor; ++i) {
        const DuiTemplate& t = kDuiTemplates[i];
        for (int32_t j = 0; j < t.propCount; ++j) {
            const DuiTemplateProp& p = t.props[j];
            float wx = 0.0f, wy = 0.0f, al = 0.0f, ac = 0.0f;
            ChkFramePoint(t.srcX, t.srcY, t.srcHeading,
                          p.along * 0.01f, p.across * 0.01f, wx, wy);
            ChkWorldToLocal(t.srcX, t.srcY, t.srcHeading, wx, wy,
                            al, ac);
            float da = al - p.along * 0.01f;
            float dc = ac - p.across * 0.01f;
            if (da < 0.0f) da = -da;
            if (dc < 0.0f) dc = -dc;
            if (da > 0.05f || dc > 0.05f) anchor = false;
        }
    }
    out.anchorOk = anchor;

    bool incid = true;
    for (int32_t h = 0; h < 24; ++h) {
        const bool night = h >= 20 || h < 6;
        if (ChkImpairPct(h) != (night ? 25 : 15)) incid = false;
    }
    out.incidOk = incid;

    bool clean = true;
    {
        TmPlaced scratch[40];
        for (int32_t i = 0; i < 40; ++i) {
            scratch[i].obj = Object(9000 + i); // foreign handles
            scratch[i].chkpt = false;
        }
        // 25 deployed handles spread through the registry.
        for (int32_t j = 0; j < 25; ++j) {
            const int32_t slot = (j * 7) % 40;
            scratch[slot].obj = Object(5000 + j);
            scratch[slot].chkpt = true;
        }
        int32_t found = 0;
        for (int32_t j = 0; j < 25; ++j) {
            const int32_t idx =
                ChkFindPlacedIn(scratch, 40, Object(5000 + j));
            if (idx < 0 || !scratch[idx].chkpt)
                clean = false;
            else
                ++found;
        }
        if (found != 25) clean = false;
        if (ChkFindPlacedIn(scratch, 40, Object(424242)) != -1)
            clean = false;
        if (ChkFindPlacedIn(scratch, 40, Object(0)) != -1)
            clean = false;
    }
    out.cleanOk = clean;

    bool homes = true;
    {
        // Standing setups: the two homes together field the
        // full 62 props; each home blip's position reads back
        // as its template's own anchor (the keeper takes the
        // coords from the same function — no drift possible);
        // the adoption test resolves each home at its own
        // anchor and nothing a kilometre east of it; and the
        // homes stand far enough apart that adoption can
        // never be ambiguous between them.
        if (kDuiTemplates[0].propCount +
                kDuiTemplates[1].propCount !=
            62)
            homes = false;
        for (int32_t i = 0; i < 2; ++i) {
            float bx = 0.0f, by = 0.0f, bz = 0.0f;
            ChkHomeBlipPos(i, bx, by, bz);
            if (bx != kDuiTemplates[i].srcX ||
                by != kDuiTemplates[i].srcY ||
                bz != kDuiTemplates[i].srcZ)
                homes = false;
            if (ChkAdoptLayout(kDuiTemplates[i].srcX,
                                kDuiTemplates[i].srcY) != i)
                homes = false;
            if (ChkAdoptLayout(kDuiTemplates[i].srcX + 1000.0f,
                                kDuiTemplates[i].srcY) != -1)
                homes = false;
        }
        const float hx = kDuiTemplates[0].srcX -
                         kDuiTemplates[1].srcX;
        const float hy = kDuiTemplates[0].srcY -
                         kDuiTemplates[1].srcY;
        if (hx * hx + hy * hy < 1000.0f * 1000.0f) homes = false;
    }
    out.homeOk = homes;
    return tpl && anchor && incid && clean && homes;
}
