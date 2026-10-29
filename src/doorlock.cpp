// LSPDNX — DoorLock V5.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (door lock section).
#include "core.h"
#include "menu.h"
#include "pullover.h"
#include "custody.h"
#include "duty.h"
#include "doorlock.h"
#include "door_models.h"

// ---------- door lock --------------------------------------------------------
// Built-in DoorLock — StarkillerVv's direction: "we'll have to add a
// doorlock mod so we can lock and unlock doors and jails." This is the
// jail-door mechanism the future Custody phase builds on, and a
// general officer tool meanwhile. The interaction design is his own
// DoorLock spec (goal: doorlock; the original doorlock script): menu-free, aim
// at a door, Right D-pad (FRONTEND_RIGHT, group 2) toggles it, and
// toggled doors are remembered per session and re-enforced while the
// player is near. Reimplemented fresh in the plugin's idiom, with the
// one upgrade the NRO allows over the original version, and one fix his
// hardware testing demanded: target acquisition on BOTH paths is
// gated to the player's own floor (|door.z - player.z| <=
// kDoorSameFloorZ) — a door one storey up or down can never be
// prompted or toggled through a ceiling. The enforcement pass is
// deliberately NOT gated: a cell locked downstairs stays locked
// while the officer is upstairs.
//
//   * Targeting aims with the GAMEPLAY CAMERA instead of the ped's
//     facing — a synchronous LOS probe (SCRIPT_INCLUDE_OBJECT) runs
//     from the camera along its look direction, and the first OBJECT
//     hit whose model is in the door catalog (src/door_models.h) and
//     that stands within kDoorInteractRange of the player is the
//     target.
//     The original script could only probe from the ped along its forward
//     vector, because its camera natives were never the issue — its
//     probe origin was. If the ray finds nothing (or the camera /
//     probe natives are unregistered), his original fallback runs
//     instead: a chunked GET_CLOSEST_OBJECT_OF_TYPE sweep over the
//     catalog picks the nearest door object within range in front of
//     the player. kDoorInteractRange is the interaction distance
//     on BOTH paths — first cut from 3 m to 1 m (StarkillerVv:
//     "3m is too far"), then raised to 1.5 m when 1 m proved too
//     short (StarkillerVv, 2026-10-17).
//
// Targeting feedback: NONE while a door is merely targeted —
// StarkillerVv: "I don't want to see the state of a door every time
// I pass in front. Only the state change." So the only display is
// the state change itself: on a toggle, one feed line over the
// minimap (via NotifyDoor) — "Door locked" / "Door
// unlocked", or "Doors locked" / "Doors unlocked" when the pair
// partner flipped too. The door line replaces itself: a new status
// removes the previous door item from the ticker before posting,
// so door messages never stack (StarkillerVv, 2026-10-17). The
// default-unlock on first acquisition and
// the pair sync stay silent. And per his earlier note ("The marker
// wasn't very good in OAI"), no world marker or sprite over the
// door either — with ONE exception he ordered later (2026-10-21):
// a tracked door whose recorded state is LOCKED carries a small
// semi-transparent white sphere at its bounding-box centre, drawn
// only while the player stands within kDoorInteractRange of it
// (the same distance at which it can be unlocked — not further,
// not closer). Unlocked doors draw nothing; see DoorSphereTick.
//
// Toggling addresses the door by model + entity coords through both
// of the port's proven patterns: SET_STATE_OF_CLOSEST_DOOR_OF_TYPE
// (the original DoorLock's native; dev_ng commands_object.sch) and
// SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE — the native the OAI helper
// OAI_SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE wraps (by-hash
// 0x82ef7f252a48dc41 in oai/natives.sc) — so streamed and unstreamed
// doors both take the state. No door-system hash is ever needed from
// this side: both patterns key on model + position, and the station
// doors the station pass opens are ordinary catalog doors here.
//
// State policy (StarkillerVv, 2026-10-17): doors are UNLOCKED BY
// DEFAULT, and a state the player sets is remembered. The first
// time a door DoorLock has never tracked is targeted, DoorLock
// applies the unlock itself (both patterns) and inserts a
// {locked=false} record; from then on the record is the truth —
// never seeded from the game's own door state. Toggling
// flips the record, and the enforcement pass re-asserts every
// recorded state (locked or unlocked) while its door is in range.
// Tracked state is session-only (cap 64), keyed by model + coords
// rounded to 0.1. On foot only, and never while the menu is open.
//
// Double doors are ONE door (his rule): toggling either leaf
// toggles both. Pairing v1-v4 all derived the pair from
// GET_CLOSEST_OBJECT_OF_TYPE sweeps (v1 sideways probes, v2
// heading-gated catalog scan, v3 geometry-only scan, v4
// orientation-free ring + reciprocal record links); v4 shipped
// in 5c103d32 and he reported the leaves STILL locking
// separately (2026-10-21). That sensor was never proven for
// door objects on this port, and its negative verdict was
// silent — a singular feed line, indistinguishable from a true
// single door. docs/DOOR-V5-PREP.md is the full post-mortem.
//
// Pairing v5 (2026-10-21, his order): no sweep, no cache, no
// stored link. At the toggle press itself, a RAYCAST FAN runs
// on the shape-test LOS probe — the sensor targeting already
// proves on this port. The targeted leaf's bounding-box centre
// (GET_MODEL_DIMENSIONS centre offset, transformed by
// GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS) is the fan origin;
// two object-flagged probes run from it along the leaf's own
// plane (+/- its right vector from GET_ENTITY_HEADING), ~2.8 m
// at centre height. A probe hit on an object whose model is in
// the door catalog is the partner — a live entity with fresh
// coords — and the new state is applied to BOTH leaves and
// recorded on both in the same tick. No hit on either side is
// a single-door toggle, exactly as before. The pair is
// re-derived at every press; the toggle log prints the fan
// verdict per side (hit model+coords / blocked / miss), so a
// pairing failure names itself in stations.txt. If the leaves'
// records ever disagree, the targeted leaf's new state re-syncs
// both. First-acquisition adoption died with the sweep: a fresh
// pair's leaves share state from the first toggle that fans.
//
// Locked-door sphere (his spec, 2026-10-21): a tracked record
// with locked=true draws a small semi-transparent WHITE sphere
// (MARKER_SPHERE) at the door's bounding-box centre while the
// player is within kDoorInteractRange of the record — the same
// distance at which the door can be unlocked, not further, not
// closer; there is no separate sphere radius. Unlocked records
// draw nothing. See DoorSphereTick.
//
constexpr uint64_t kHashDoorProbeStart = 0x53dfe85fc69724bdULL;
constexpr uint64_t kHashDoorProbeResult = 0xb2d581bd7446bbe9ULL;
constexpr uint64_t kHashDoorCamCoord = 0xcb284f809b594322ULL;
constexpr uint64_t kHashDoorCamRot = 0x9c0ed16b4f524508ULL;
constexpr uint64_t kHashDoorClosestObject = 0x87a467676bdf8c35ULL;
constexpr uint64_t kHashDoorSetClosest = 0x798e4bba7a3c56aeULL;
constexpr uint64_t kHashDoorSetUnstreamed = 0x82ef7f252a48dc41ULL;
constexpr uint64_t kHashDoorHeading = 0x82fe2343f8bdff0bULL;
constexpr uint64_t kHashDoorModelDims = 0xb38ef75835faf667ULL;
constexpr uint64_t kHashDoorOffsetWorld = 0xcacad935c0bee14fULL;
constexpr uint64_t kHashDoorDrawMarker = 0x578727d52eacada6ULL;
constexpr int32_t kDoorIncludeObject = 16; // dev_ng SCRIPT_INCLUDE_OBJECT
constexpr float kDoorRayLength = 12.0f;    // camera ray cast distance
constexpr float kDoorInteractRange = 1.5f; // player <-> door interaction
                                           // distance, both paths
                                           // (1.0 m was too short —
                                           // StarkillerVv, 2026-10-17)
constexpr float kDoorFallbackRange =
    kDoorInteractRange; // his on-foot proximity radius
constexpr float kDoorSameFloorZ = 1.6f;    // target must share player's floor
constexpr float kDoorFanLength = 2.8f; // v5 pairing fan probe length
// (The v4 pairing constants — kDoorPairMinDist / kDoorPairMaxHoriz /
// kDoorPairScanRange / kDoorPairRingOffset / kDoorPairRefreshMs —
// are gone with the sweep they sized; the fan qualifies a partner
// by a shape-test HIT on a catalog model, not by measured spacing.)
constexpr int32_t kDoorMarkerSphere = 28; // MARKER_SPHERE (dev_ng
                                          // commands_graphics.sch
                                          // MARKER_TYPE enum)
constexpr float kDoorSphereScale = 0.15f; // locked-door sphere size
constexpr float kDoorEnforceRange = 80.0f; // his DL_ENFORCE radius
constexpr int32_t kDoorMaxTracked = 64;
constexpr int32_t kDoorSweepPerTick = 48;  // catalog models probed / tick
constexpr int32_t kDoorEnforcePerTick = 8; // tracked doors re-asserted / tick

struct DoorNatives {
    bool probed = false;
    bool probe = false, result = false, cam = false;
    bool closest = false, setState = false;
    bool unstreamed = false;
    bool heading = false; // GET_ENTITY_HEADING (v5 fan plane)
    bool dims = false;    // GET_MODEL_DIMENSIONS (bbox centre)
    bool offset = false;  // GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS
    bool drawMarker = false; // DRAW_MARKER (locked-door sphere)
};
DoorNatives g_doorNatives;

void ProbeDoorNatives() {
    DoorNatives& n = g_doorNatives;
    if (n.probed) return;
    n.probed = true;
    n.probe = nativeIsAvailable(kHashDoorProbeStart);
    n.result = nativeIsAvailable(kHashDoorProbeResult);
    n.cam = nativeIsAvailable(kHashDoorCamCoord) &&
            nativeIsAvailable(kHashDoorCamRot);
    n.closest = nativeIsAvailable(kHashDoorClosestObject);
    n.setState = nativeIsAvailable(kHashDoorSetClosest);
    n.unstreamed = nativeIsAvailable(kHashDoorSetUnstreamed);
    n.heading = nativeIsAvailable(kHashDoorHeading);
    n.dims = nativeIsAvailable(kHashDoorModelDims);
    n.offset = nativeIsAvailable(kHashDoorOffsetWorld);
    n.drawMarker = nativeIsAvailable(kHashDoorDrawMarker);
}

// The catalog invariant DoorModelKnown's binary search depends
// on (K-03 pin, 2026-10-20): the declared count matches the
// table's real size, and the entries are strictly ascending
// (which is also uniqueness). Pure table walk, native-free.
bool DoorLockCatalogSelfTest() {
    if (kDoorModelCount != 746) return false;
    if (int32_t(sizeof(kDoorModels) / sizeof(kDoorModels[0])) !=
        kDoorModelCount)
        return false;
    for (int32_t i = 1; i < kDoorModelCount; ++i)
        if (kDoorModels[i] <= kDoorModels[i - 1]) return false;
    return true;
}
bool DoorModelKnown(uint32_t model) {
    int32_t lo = 0, hi = kDoorModelCount - 1;
    while (lo <= hi) {
        const int32_t mid = lo + (hi - lo) / 2;
        if (kDoorModels[mid] == model) return true;
        if (kDoorModels[mid] < model) lo = mid + 1;
        else hi = mid - 1;
    }
    return false;
}
float DoorRound01(float v) { return float(RoundToInt(v * 10.0f)) * 0.1f; }

// Freestanding sin/cos for the camera-ray direction: in this link
// __builtin_sinf / __builtin_cosf lower to libm calls that do not
// exist, and a 12 m aim ray needs only ~1e-3 accuracy. Range-reduce
// to [-pi/2, pi/2] and run the Taylor series through x^9 (edge error
// ~4e-6).
float DoorSin(float x) {
    const float kPi = 3.14159265f;
    while (x > kPi) x -= 2.0f * kPi;
    while (x < -kPi) x += 2.0f * kPi;
    if (x > kPi * 0.5f) x = kPi - x;
    else if (x < -kPi * 0.5f) x = -kPi - x;
    const float x2 = x * x;
    float term = x;
    float sum = x;
    term *= -x2 / 6.0f;
    sum += term;
    term *= -x2 / 20.0f;
    sum += term;
    term *= -x2 / 42.0f;
    sum += term;
    term *= -x2 / 72.0f;
    sum += term;
    return sum;
}
float DoorCos(float x) { return DoorSin(1.57079633f - x); }

struct DoorTarget {
    bool valid = false;
    int32_t ent = 0;
    uint32_t model = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f; // entity coords, rounded to 0.1
};

struct DoorLockState {
    struct Entry {
        bool used = false;
        uint32_t model = 0;
        float x = 0.0f, y = 0.0f, z = 0.0f; // rounded to 0.1
        bool locked = false;
        int32_t lastUnstreamed = 0;
        // (Pairing v5 keeps NO pair state on the record: v4's
        // hasPair/pairModel/pairX/Y/Z reciprocal link is removed
        // with the sweep that fed it. The partner is re-derived
        // by the fan at every press.)
    };
    Entry entries[kDoorMaxTracked];
    uint64_t probeHandle = 0;
    bool probePending = false;
    int32_t probeStartedAt = 0;
    DoorTarget lastRay; // aim grace across single-frame misses
    int32_t lastRayAt = 0;
    int32_t sweep = 0; // fallback sweep cursor into the catalog
    DoorTarget sweepBest;
    float sweepBestD2 = 0.0f;
    DoorTarget fallback; // committed result of the last full sweep
    int32_t fallbackAt = 0;
    DoorTarget cur; // the door the toggle acts on
    bool curLocked = false;
    int32_t enforceCursor = 0;
    // (Pairing v5 keeps NO pair state here either: v4's pair cache
    // (pairFor*/pair/pairLastNear*) and the amortized scan state
    // (pairScan*) are removed with the sweep. The fan's verdict
    // lives on the stack at the press and nowhere else.)
};
DoorLockState g_doors;

int32_t FindDoorEntry(uint32_t model, float x, float y, float z) {
    for (int32_t i = 0; i < kDoorMaxTracked; ++i) {
        const DoorLockState::Entry& e = g_doors.entries[i];
        if (e.used && e.model == model && e.x == x && e.y == y && e.z == z)
            return i;
    }
    return -1;
}

// DoorLock's claim query for other sections (declared above
// ApplyMrpdDoors in the station-access section): true when the
// session table holds a record for the door at the given
// (unrounded) position, matched by the table's own key — model +
// coords rounded to 0.1, exactly as targeting stores them. A
// claimed door is DoorLock's alone: its enforcement re-asserts
// the recorded state (locked or unlocked), so no other writer
// may assert a state over it.
bool DoorLockClaimed(uint32_t model, float x, float y, float z) {
    return FindDoorEntry(model, DoorRound01(x), DoorRound01(y),
                         DoorRound01(z)) >= 0;
}

void ApplyDoorClosest(uint32_t model, float x, float y, float z, bool locked) {
    if (!g_doorNatives.setState) return;
    OBJECT::SET_STATE_OF_CLOSEST_DOOR_OF_TYPE(model, MakeVec(x, y, z),
                                              locked, 0.0f, false);
}
void ApplyDoorUnstreamed(uint32_t model, float x, float y, float z,
                         bool locked) {
    if (!g_doorNatives.unstreamed) return;
    OBJECT::SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE(model, MakeVec(x, y, z),
                                                  locked, 0.0f, 0.0f, 0.0f);
}

// One door state, both proven patterns — what a toggle (or a pair
// sync) applies to a single leaf.
void ApplyDoorBoth(uint32_t model, float x, float y, float z, bool locked) {
    ApplyDoorClosest(model, x, y, z, locked);
    ApplyDoorUnstreamed(model, x, y, z, locked);
}

// ----- pairing v5: the raycast fan --------------------------------
// The bounding-box centre of a live door leaf: GET_MODEL_
// DIMENSIONS' centre offset carried into the world by GET_OFFSET_
// FROM_ENTITY_IN_WORLD_COORDS (the entity's own rotation does the
// work — no heading arithmetic). Shared by the fan origin and the
// locked-door sphere. False when the natives are unregistered or
// the entity is gone.
bool DoorLeafCentre(int32_t ent, uint32_t model, Vector3& out) {
    if (!g_doorNatives.dims || !g_doorNatives.offset) return false;
    if (ent == 0 || !ENTITY::DOES_ENTITY_EXIST(ent)) return false;
    Vector3 mn, mx;
    MISC::GET_MODEL_DIMENSIONS(model, &mn, &mx);
    const Vector3 off = MakeVec((mn.x + mx.x) * 0.5f,
                                (mn.y + mx.y) * 0.5f,
                                (mn.z + mx.z) * 0.5f);
    out = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ent, off);
    return true;
}

// One side of the fan. verdict: 0 = miss (nothing hit), 1 = hit on
// a catalog door (the partner candidate; model + rounded key
// coords filled), 2 = blocked (a non-catalog object was hit —
// its model is kept for the log), 3 = not ready (the probe never
// resolved — the verdict the v2/v4 sensor hid; here it prints).
struct DoorFanSide {
    int32_t verdict = 0;
    uint32_t model = 0;
    int32_t ent = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f; // rounded key coords (verdict 1)
    float hitD2 = 0.0f; // hit distance^2 from the fan origin (verdict 1)
};

// The whole fan verdict for one press: both sides plus the chosen
// partner (valid only when a side produced a catalog hit). ran =
// the fan could run at all (sensors present, live leaf, centre
// resolved); when ran is false the toggle is a plain single and
// the log says why.
struct DoorFan {
    bool ran = false;
    DoorFanSide left;
    DoorFanSide right;
    DoorTarget partner;
};

// One fan probe: an object-flagged LOS cast on the targeting
// probe's own flags/options, the leaf itself excluded. The
// expensive synchronous probe resolves on the call that starts it
// (the contract DoorRayTick relies on); the bounded re-reads only
// cover a slow first answer, and a probe that never resolves is
// reported (verdict 3), never silently read as a miss.
void DoorFanProbe(const Vector3& from, const Vector3& to,
                  int32_t ignoreEnt, const DoorTarget& primary,
                  DoorFanSide& out) {
    const Any handle =
        SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(
            from, to, kDoorIncludeObject, ignoreEnt, kDoorProbeOptions);
    if (!handle) { out.verdict = 3; return; }
    int32_t hit = 0;
    Vector3 hitPos, hitNorm;
    Entity hitEnt = 0;
    int32_t status = 1;
    for (int32_t i = 0; i < 64 && status == 1; ++i)
        status = SHAPETEST::GET_SHAPE_TEST_RESULT(Any(handle), &hit,
                                                  &hitPos, &hitNorm,
                                                  &hitEnt);
    if (status != 2) { out.verdict = 3; return; }
    if (hit != 1 || hitEnt == 0 || int32_t(hitEnt) == ignoreEnt) {
        out.verdict = 0;
        return;
    }
    if (!ENTITY::IS_ENTITY_AN_OBJECT(hitEnt)) {
        out.verdict = 2;
        return;
    }
    out.model = ENTITY::GET_ENTITY_MODEL(hitEnt);
    if (!DoorModelKnown(out.model)) { out.verdict = 2; return; }
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(hitEnt, true);
    out.x = DoorRound01(dp.x);
    out.y = DoorRound01(dp.y);
    out.z = DoorRound01(dp.z);
    if (out.x == primary.x && out.y == primary.y && out.z == primary.z &&
        out.model == primary.model) {
        // The leaf itself re-found under another handle: not a
        // partner (the key is the identity).
        out.verdict = 0;
        out.model = 0;
        return;
    }
    out.ent = int32_t(hitEnt);
    out.hitD2 = Dist3Sq(from, hitPos.x, hitPos.y, hitPos.z);
    out.verdict = 1;
}

// Run the fan for a toggle press on the targeted leaf: centre
// origin, two probes along the leaf's plane (+/- its right vector
// from its heading) at centre height, kDoorFanLength long. When
// both sides find a catalog door, the nearer hit is the partner.
void DoorFanRun(const DoorTarget& primary, DoorFan& fan) {
    if (!g_doorNatives.probe || !g_doorNatives.result ||
        !g_doorNatives.dims || !g_doorNatives.offset ||
        !g_doorNatives.heading)
        return;
    if (primary.ent == 0 || !ENTITY::DOES_ENTITY_EXIST(primary.ent))
        return;
    // The handle must still BE the targeted door: a stale fallback
    // handle can be recycled by streaming, and fanning from a
    // stranger's centre would pair the wrong doors.
    if (ENTITY::GET_ENTITY_MODEL(primary.ent) != primary.model) return;
    const Vector3 lp = ENTITY::GET_ENTITY_COORDS(primary.ent, true);
    if (DoorRound01(lp.x) != primary.x || DoorRound01(lp.y) != primary.y ||
        DoorRound01(lp.z) != primary.z)
        return;
    Vector3 centre;
    if (!DoorLeafCentre(primary.ent, primary.model, centre)) return;
    fan.ran = true;
    const float h =
        ENTITY::GET_ENTITY_HEADING(primary.ent) * 0.017453292f;
    const float rx = DoorCos(h), ry = DoorSin(h); // the right vector
    DoorFanProbe(centre,
                 MakeVec(centre.x - rx * kDoorFanLength,
                         centre.y - ry * kDoorFanLength, centre.z),
                 primary.ent, primary, fan.left);
    DoorFanProbe(centre,
                 MakeVec(centre.x + rx * kDoorFanLength,
                         centre.y + ry * kDoorFanLength, centre.z),
                 primary.ent, primary, fan.right);
    const DoorFanSide* win = nullptr;
    if (fan.left.verdict == 1 && fan.right.verdict == 1)
        win = fan.left.hitD2 <= fan.right.hitD2 ? &fan.left : &fan.right;
    else if (fan.left.verdict == 1)
        win = &fan.left;
    else if (fan.right.verdict == 1)
        win = &fan.right;
    if (win) {
        fan.partner.valid = true;
        fan.partner.ent = win->ent;
        fan.partner.model = win->model;
        fan.partner.x = win->x;
        fan.partner.y = win->y;
        fan.partner.z = win->z;
    }
}

void RecordDoor(uint32_t model, float x, float y, float z, bool locked,
                const Vector3& ppos, int32_t now) {
    int32_t slot = FindDoorEntry(model, x, y, z);
    if (slot < 0)
        for (int32_t i = 0; i < kDoorMaxTracked; ++i)
            if (!g_doors.entries[i].used) { slot = i; break; }
    if (slot < 0) {
        // Table full: evict the tracked door farthest from the player.
        float best = -1.0f;
        for (int32_t i = 0; i < kDoorMaxTracked; ++i) {
            const float d2 =
                Dist3Sq(ppos, g_doors.entries[i].x, g_doors.entries[i].y,
                        g_doors.entries[i].z);
            if (d2 > best) { best = d2; slot = i; }
        }
    }
    DoorLockState::Entry& e = g_doors.entries[slot];
    e.used = true;
    e.model = model;
    e.x = x;
    e.y = y;
    e.z = z;
    e.locked = locked;
    e.lastUnstreamed = now;
}

// One tick of the camera raycast: start a probe when none is pending,
// consume results as they land (a synchronous probe normally resolves
// on the tick it starts). Fresh hits land in g_doors.lastRay; the
// caller applies a short aim grace so single-frame misses do not
// flicker the target.
void DoorRayTick(Ped ped, const Vector3& ppos, int32_t now) {
    DoorLockState& d = g_doors;
    if (!d.probePending) {
        const Vector3 cam = CAMERA::GET_GAMEPLAY_CAM_COORD();
        const Vector3 rot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
        const float pitch = rot.x * 0.017453292f;
        const float yaw = rot.z * 0.017453292f;
        const float cp = DoorCos(pitch);
        const Vector3 end =
            MakeVec(cam.x + -DoorSin(yaw) * cp * kDoorRayLength,
                    cam.y + DoorCos(yaw) * cp * kDoorRayLength,
                    cam.z + DoorSin(pitch) * kDoorRayLength);
        const Any handle =
            SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(
                cam, end, kDoorIncludeObject, ped, kDoorProbeOptions);
        if (!handle) return;
        d.probeHandle = uint64_t(handle);
        d.probePending = true;
        d.probeStartedAt = now;
    }
    int32_t hit = 0;
    Vector3 hitPos{}, hitNorm{};
    Entity hitEnt = 0;
    const int32_t status = SHAPETEST::GET_SHAPE_TEST_RESULT(
        Any(d.probeHandle), &hit, &hitPos, &hitNorm, &hitEnt);
    if (status == 1) {
        // Not ready yet: retry next tick, but never wait forever — a
        // probe the engine dropped would otherwise jam targeting.
        if (now - d.probeStartedAt > 250) d.probePending = false;
        return;
    }
    d.probePending = false; // ready or discarded: consumed either way
    if (status != 2 || hit != 1 || hitEnt == 0 || hitEnt == ped) return;
    if (!ENTITY::IS_ENTITY_AN_OBJECT(hitEnt)) return;
    const uint32_t model = ENTITY::GET_ENTITY_MODEL(hitEnt);
    if (!DoorModelKnown(model)) return;
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(hitEnt, true);
    if (Dist3Sq(ppos, dp.x, dp.y, dp.z) >
        kDoorInteractRange * kDoorInteractRange)
        return;
    // Same-floor gate (StarkillerVv): aiming through a ceiling or
    // floor at a door one storey up/down must not acquire it.
    if (__builtin_fabsf(dp.z - ppos.z) > kDoorSameFloorZ) return;
    d.lastRay.valid = true;
    d.lastRay.ent = hitEnt;
    d.lastRay.model = model;
    d.lastRay.x = DoorRound01(dp.x);
    d.lastRay.y = DoorRound01(dp.y);
    d.lastRay.z = DoorRound01(dp.z);
    d.lastRayAt = now;
}

// His original targeting, kept as the fallback: the nearest catalog door
// object within kDoorInteractRange in front of the player. The
// catalog is swept in
// slices — a full sweep lands every ~16 ticks — because 746 proximity
// queries in one tick would blow the frame budget; each completed
// sweep commits its best candidate as the fallback target.
void DoorFallbackTick(Ped ped, const Vector3& ppos, int32_t now) {
    DoorLockState& d = g_doors;
    const Vector3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(ped);
    for (int32_t n = 0; n < kDoorSweepPerTick; ++n) {
        const uint32_t model = kDoorModels[d.sweep];
        const Object obj = OBJECT::GET_CLOSEST_OBJECT_OF_TYPE(
            ppos, kDoorFallbackRange, model, false, false, false);
        if (obj != 0) {
            const Vector3 dp = ENTITY::GET_ENTITY_COORDS(obj, true);
            const float dx = dp.x - ppos.x, dy = dp.y - ppos.y;
            const float len2 = dx * dx + dy * dy;
            if (len2 > 0.0025f) {
                const float dot =
                    (dx * fwd.x + dy * fwd.y) / __builtin_sqrtf(len2);
                const float d2 = Dist3Sq(ppos, dp.x, dp.y, dp.z);
                // Same-floor gate, as on the raycast path: a candidate
                // on another storey is skipped, so the sweep commits
                // the nearest ELIGIBLE door instead.
                const bool sameFloor =
                    __builtin_fabsf(dp.z - ppos.z) <= kDoorSameFloorZ;
                if (dot > 0.3f && sameFloor &&
                    (!d.sweepBest.valid || d2 < d.sweepBestD2)) {
                    d.sweepBest.valid = true;
                    d.sweepBest.ent = obj;
                    d.sweepBest.model = model;
                    d.sweepBest.x = DoorRound01(dp.x);
                    d.sweepBest.y = DoorRound01(dp.y);
                    d.sweepBest.z = DoorRound01(dp.z);
                    d.sweepBestD2 = d2;
                }
            }
        }
        ++d.sweep;
        if (d.sweep >= kDoorModelCount) {
            d.sweep = 0;
            d.fallback = d.sweepBest;
            d.fallbackAt = now;
            d.sweepBest.valid = false;
            d.sweepBestD2 = 0.0f;
        }
    }
}

// Freestanding sqrt for the toggle log: __builtin_sqrtf lowers
// to a libm sqrtf call in argument position in this link (and
// there is no libm), so printed distances come from Newton
// iterations — a one-decimal log needs nothing better.
float DoorSqrt(float v) {
    if (v <= 0.0f) return 0.0f;
    float g = v > 1.0f ? v : 1.0f;
    for (int32_t i = 0; i < 8; ++i) g = 0.5f * (g + v / g);
    return g;
}

// Log formatting for the toggle line: a non-negative distance in
// metres with one decimal ("1.6"), a signed dz the same way
// ("+0.0", "-1.6").
void LogDistDec(char* buf, int& len, int cap, float dist) {
    const int32_t d10 = RoundToInt(dist * 10.0f);
    LogNum(buf, len, cap, d10 / 10);
    LogCat(buf, len, cap, ".");
    LogNum(buf, len, cap, d10 % 10);
}
void LogSignedDec(char* buf, int& len, int cap, float v) {
    int32_t t = RoundToInt(v * 10.0f);
    if (t < 0) {
        LogCat(buf, len, cap, "-");
        t = -t;
    } else {
        LogCat(buf, len, cap, "+");
    }
    LogNum(buf, len, cap, t / 10);
    LogCat(buf, len, cap, ".");
    LogNum(buf, len, cap, t % 10);
}
// One fan side's verdict for the toggle line: "L hit 0x0b11ba3d
// @(4501,-9857,308)" for a catalog hit, "L blocked 0x..." for a
// non-catalog object, "L nr" for a probe that never resolved,
// "L miss" for empty air.
void LogFanSide(char* buf, int& len, int cap, const char* side,
                const DoorFanSide& s) {
    LogCat(buf, len, cap, side);
    if (s.verdict == 1) {
        LogCat(buf, len, cap, " hit ");
        LogHex32(buf, len, cap, s.model);
        LogCat(buf, len, cap, " @(");
        LogNum(buf, len, cap, RoundToInt(s.x * 10.0f));
        LogCat(buf, len, cap, ",");
        LogNum(buf, len, cap, RoundToInt(s.y * 10.0f));
        LogCat(buf, len, cap, ",");
        LogNum(buf, len, cap, RoundToInt(s.z * 10.0f));
        LogCat(buf, len, cap, ")");
    } else if (s.verdict == 2) {
        LogCat(buf, len, cap, " blocked ");
        LogHex32(buf, len, cap, s.model);
    } else if (s.verdict == 3) {
        LogCat(buf, len, cap, " nr");
    } else {
        LogCat(buf, len, cap, " miss");
    }
}

// One line per toggle into the stations.txt ring (declared with
// the log code above): the primary's model + coords, the new
// state, the partner it wrote (model, distance, dz — when the fan
// found one), and the fan's verdict per side. Pairing v5's whole
// evidence is this line: a toggle that acted on one leaf says
// exactly what both probes saw, so a failure names itself instead
// of hiding behind a singular feed text (the v1-v4 defect).
// Coords print as tenths (4466 = 446.6) and models as joaat hex,
// matching door_models.h.
void DoorLogToggle(const DoorTarget& primary, bool locked,
                   const DoorFan& fan) {
    char* line = g_doorLog[g_doorLogHead];
    g_doorLogHead = (g_doorLogHead + 1) % kDoorLogEntries;
    if (g_doorLogCount < kDoorLogEntries) ++g_doorLogCount;
    int len = 0;
    const int cap = kDoorLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "toggle ");
    LogHex32(line, len, cap, primary.model);
    LogCat(line, len, cap, " @(");
    LogNum(line, len, cap, RoundToInt(primary.x * 10.0f));
    LogCat(line, len, cap, ",");
    LogNum(line, len, cap, RoundToInt(primary.y * 10.0f));
    LogCat(line, len, cap, ",");
    LogNum(line, len, cap, RoundToInt(primary.z * 10.0f));
    LogCat(line, len, cap, ") -> ");
    LogCat(line, len, cap, locked ? "locked" : "unlocked");
    if (fan.partner.valid) {
        const DoorTarget& partner = fan.partner;
        LogCat(line, len, cap, " partner ");
        LogHex32(line, len, cap, partner.model);
        LogCat(line, len, cap, " @(");
        LogNum(line, len, cap, RoundToInt(partner.x * 10.0f));
        LogCat(line, len, cap, ",");
        LogNum(line, len, cap, RoundToInt(partner.y * 10.0f));
        LogCat(line, len, cap, ",");
        LogNum(line, len, cap, RoundToInt(partner.z * 10.0f));
        LogCat(line, len, cap, ") dist ");
        const float pdx = partner.x - primary.x;
        const float pdy = partner.y - primary.y;
        LogDistDec(line, len, cap, DoorSqrt(pdx * pdx + pdy * pdy));
        LogCat(line, len, cap, " dz ");
        LogSignedDec(line, len, cap, partner.z - primary.z);
    }
    if (!fan.ran) {
        // The fan never ran (a sensor unregistered, a stale leaf
        // handle, no centre): the toggle was a plain single and
        // the line says pairing was off, not that no partner
        // exists — the distinction v4's verdict hid.
        LogCat(line, len, cap, " fan unavailable");
    } else {
        LogCat(line, len, cap, " fan ");
        LogFanSide(line, len, cap, "L", fan.left);
        LogCat(line, len, cap, " ");
        LogFanSide(line, len, cap, "R", fan.right);
    }
    g_stationLogDirty = true;
}

// The locked-door sphere (his spec, 2026-10-21): for every
// tracked record whose state is LOCKED, while the player stands
// within kDoorInteractRange of the record — the same 3D check the
// raycast targeting path makes, i.e. exactly the distance at
// which the door can be unlocked, not further and not closer —
// draw one small semi-transparent white sphere at the door's
// bounding-box centre. There is no separate sphere radius. The
// record's object is resolved at its key coords each tick (the
// rounded key must match, so a recycled handle or a same-model
// neighbour can never wear the sphere); unresolved = no draw
// that tick, never a sphere at the raw origin. Unlocked records
// draw nothing. Draw exposure is bounded by the range itself:
// the spacing evidence (nearest separate door 3.0 m) means the
// only way two records stand within 1.5 m of the player is the
// two leaves of one locked pair he is standing between —
// worst case 2 spheres, in practice 1.
void DoorSphereTick(const Vector3& ppos) {
    if (!g_doorNatives.closest || !g_doorNatives.dims ||
        !g_doorNatives.offset || !g_doorNatives.drawMarker)
        return;
    for (int32_t i = 0; i < kDoorMaxTracked; ++i) {
        const DoorLockState::Entry& e = g_doors.entries[i];
        if (!e.used || !e.locked) continue;
        if (Dist3Sq(ppos, e.x, e.y, e.z) >
            kDoorInteractRange * kDoorInteractRange)
            continue;
        const Object obj = OBJECT::GET_CLOSEST_OBJECT_OF_TYPE(
            MakeVec(e.x, e.y, e.z), 1.0f, e.model, false, false, false);
        if (obj == 0) continue;
        const Vector3 dp = ENTITY::GET_ENTITY_COORDS(obj, true);
        if (DoorRound01(dp.x) != e.x || DoorRound01(dp.y) != e.y ||
            DoorRound01(dp.z) != e.z)
            continue;
        Vector3 centre;
        if (!DoorLeafCentre(int32_t(obj), e.model, centre)) continue;
        GRAPHICS::DRAW_MARKER(
            kDoorMarkerSphere, centre, MakeVec(0.0f, 0.0f, 0.0f),
            MakeVec(0.0f, 0.0f, 0.0f),
            MakeVec(kDoorSphereScale, kDoorSphereScale, kDoorSphereScale),
            255, 255, 255, 128, false, false, 2, false, nullptr, nullptr,
            false);
    }
}

void DoorLockTick() {
    DoorLockState& d = g_doors;
    if (g_menu.open) {
        d.cur.valid = false;
        d.probePending = false; // never fight the menu
        return;
    }
    Ped ped = 0;
    if (!PlayerReady(ped)) { d.cur.valid = false; return; }
    ProbeDoorNatives();
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) {
        d.cur.valid = false;
        d.probePending = false;
        return; // v1 is on foot only, per his on-foot spec
    }
    const Vector3 ppos = ENTITY::GET_ENTITY_COORDS(ped, true);
    const int32_t now = MISC::GET_GAME_TIMER();

    // Targeting: the camera raycast first, the proximity fallback
    // behind it (also the only path when a probe/camera native is
    // unregistered — DoorRayTick is simply never entered then).
    DoorTarget found;
    if (g_doorNatives.probe && g_doorNatives.result && g_doorNatives.cam) {
        DoorRayTick(ped, ppos, now);
        if (d.lastRay.valid && now - d.lastRayAt <= 150) found = d.lastRay;
    }
    if (!found.valid && g_doorNatives.closest) {
        DoorFallbackTick(ped, ppos, now);
        if (d.fallback.valid && now - d.fallbackAt <= 700 &&
            ENTITY::DOES_ENTITY_EXIST(d.fallback.ent))
            found = d.fallback;
    }

    if (found.valid) {
        d.cur = found;
        int32_t ei = FindDoorEntry(found.model, found.x, found.y, found.z);
        if (ei < 0) {
            // First acquisition of an untracked door (StarkillerVv's
            // policy: doors are unlocked by default): apply the
            // unlock — both patterns, exactly as a toggle to open —
            // and record {locked=false}. From here the record is the
            // truth — never seeded from the game's own door state.
            // Silent: passing in front of a door shows nothing.
            ApplyDoorClosest(found.model, found.x, found.y, found.z,
                             false);
            ApplyDoorUnstreamed(found.model, found.x, found.y, found.z,
                                false);
            RecordDoor(found.model, found.x, found.y, found.z, false,
                       ppos, now);
            ei = FindDoorEntry(found.model, found.x, found.y, found.z);
        }
        // Tracked state wins thereafter. (RecordDoor always lands a
        // slot, so ei is valid here; the false fallback only covers
        // the theoretical miss.)
        d.curLocked = ei >= 0 ? d.entries[ei].locked : false;
        // No standing display while a door is targeted (see section
        // header): the only feedback is the state change itself,
        // posted once from the toggle below.
        // Walk-up precedence (section 17): while the officer stands
        // at a stopped driver's window, D-pad Right belongs to the
        // traffic stop (it opens the Traffic Stop menu) and the door
        // toggle yields — one press must never do both. The Stop
        // The Ped context (section 18: the driver out of the car)
        // owns the same press the same way, so the yield extends
        // to it. Everywhere else the toggle behaves exactly as
        // before.
        if (CtrlJust(kCtrlRight) && !CtrlDown(kCtrlLb) &&
            !StopWalkupHolds() &&
            !StopPedHolds() && !StopRightArmHolds() &&
            !DutyPointHolds() && !GaragePromptHolds() &&
            !CustodyHolds() && !CalloutHolds() &&
            !ChkPromptHolds()) {
            // Pairing v5: the fan runs NOW, on the press — two
            // shape-test probes along the targeted leaf's plane
            // from its bounding-box centre. A catalog hit is the
            // partner; no hit is a single door. Nothing is cached
            // and nothing is linked: the next press fans again.
            DoorFan fan;
            DoorFanRun(found, fan);
            // The targeted leaf's state decides the pair's new state;
            // if the leaves' records ever disagree, this re-syncs
            // both to it.
            const bool next = !d.curLocked;
            ApplyDoorBoth(found.model, found.x, found.y, found.z, next);
            RecordDoor(found.model, found.x, found.y, found.z, next, ppos,
                       now);
            const bool paired = fan.partner.valid;
            if (paired) {
                // A double door is one lock: the new state lands
                // on BOTH leaves in the game and on both records
                // in this same tick, from either leaf.
                ApplyDoorBoth(fan.partner.model, fan.partner.x,
                              fan.partner.y, fan.partner.z, next);
                RecordDoor(fan.partner.model, fan.partner.x,
                           fan.partner.y, fan.partner.z, next, ppos,
                           now);
            }
            d.curLocked = next;
            // One feed line over the minimap, on the change only —
            // and it replaces the previous door line, never stacks.
            NotifyDoor(paired ? (next ? "Doors locked" : "Doors unlocked")
                              : (next ? "Door locked" : "Door unlocked"));
            DoorLogToggle(found, next, fan);
        }
    } else {
        d.cur.valid = false;
    }

    // Re-enforce tracked doors near the player (his DL_ENFORCE): the
    // game re-opens script-set door states as interiors stream, so a
    // locked jail door has to be re-asserted, not set once. Round-
    // robin over the table, a few entries per tick: the closest-door
    // pattern every pass, the unstreamed pattern once a second each.
    for (int32_t n = 0; n < kDoorEnforcePerTick; ++n) {
        int32_t idx = -1;
        for (int32_t k = 0; k < kDoorMaxTracked; ++k) {
            const int32_t cand = (d.enforceCursor + k) % kDoorMaxTracked;
            if (d.entries[cand].used) { idx = cand; break; }
        }
        if (idx < 0) break;
        d.enforceCursor = (idx + 1) % kDoorMaxTracked;
        DoorLockState::Entry& e = d.entries[idx];
        if (Dist3Sq(ppos, e.x, e.y, e.z) >
            kDoorEnforceRange * kDoorEnforceRange)
            continue;
        ApplyDoorClosest(e.model, e.x, e.y, e.z, e.locked);
        if (now - e.lastUnstreamed >= 1000) {
            ApplyDoorUnstreamed(e.model, e.x, e.y, e.z, e.locked);
            e.lastUnstreamed = now;
        }
    }

    // Locked-door spheres for the records in unlock range (his
    // 2026-10-21 spec) — drawn last, on top of the tick's work.
    DoorSphereTick(ppos);
}


