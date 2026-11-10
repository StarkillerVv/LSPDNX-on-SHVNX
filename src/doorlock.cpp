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
// DoorLock spec (goal: doorlock; the standalone DoorLock script): menu-free, aim
// at a door, Right D-pad (FRONTEND_RIGHT, group 2) toggles it, and
// toggled doors are remembered per session and re-enforced while the
// player is near. Reimplemented fresh in the plugin's idiom, with the
// one upgrade the NRO allows over the standalone version, and one fix his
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
//     The standalone script could only probe from the ped along its forward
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
// (the standalone DoorLock's native; dev_ng commands_object.sch) and
// SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE — the native the OAI helper
// OAI_SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE wraps (by-hash
// 0x82ef7f252a48dc41 in oai/natives.sc). No door-system hash is ever
// needed from this side: both patterns key on model + position, and
// the station doors the station pass opens are ordinary catalog
// doors here.
//
// What each pattern actually does at the engine layer (build 2699
// source pass, docs/DOORLOCK-EMS-SOURCE-PASS.md §1.3 — the earlier
// "both patterns so both kinds of door take the state" reading was
// wrong about the mechanism, and D-2 corrects the record here):
//   * SET_STATE_OF_CLOSEST_DOOR_OF_TYPE writes NO door-system
//     record at all (its ChangeDoorStateForScript runs with
//     addToLockedMap=false). Its whole effect is the immediate
//     ScriptDoorControl on whatever it finds now — or, for an
//     unstreamed door, the placement dummy's IS_FIXED flag.
//   * SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE is the record-writing
//     pattern (addToLockedMap=true): a found live door writes the
//     locked-map record from the entity's actual position; a door
//     not found at all falls back to CDoorSystem::SetLocked. But
//     a door found as its placement dummy returns SUCCESS after
//     setting only the dummy's IS_FIXED flag, so the fallback
//     never runs for it (finding D-3) — no target ratio, unsprung
//     or auto-rate record exists for an unstreamed apply.
//   * The engine never re-applies locked-map entries per frame:
//     CDoorSystem::Update iterates only the registration map
//     (ms_doorMap), which v5 never touches. So the enforcement
//     pass below is NOT redundancy on top of the natives — it is
//     v5's persistence mechanism for streamed doors, and removing
//     it would leave a streamed door's state exactly as durable
//     as the last locked-map record and nothing more (D-2).
//
// DoorLock fixes (2026-10-30, on StarkillerVv's order; report:
// docs/DOORLOCK-FIXES-REPORT.md) — v5-level remedies for the
// source pass's by-construction findings, D-4 (default-unlock
// overriding authored startsLocked) excluded as his policy:
//   D-1  the engine's locked map keys on position only (1 m x/y
//        cells, 4 m z buckets, no model), so two v5 records can
//        share one engine record. v5 now computes the engine cell
//        per record, detects the sharing at record time and logs
//        it — the records no longer silently claim independence.
//   D-3  a record tracks whether its state has ever been fully
//        applied to the LIVE door (Entry::liveApplied); applies
//        that land while the door is unstreamed write only the
//        dummy flag, and the first enforcement visit that resolves
//        the door live lands the full both-pattern apply at once,
//        not on the 1 s cadence.
//   D-5  a split pair (two pair-like records holding opposite
//        states after a fan miss) is now DETECTED over the record
//        table by the enforcement pass and logged by name, instead
//        of being maintained invisibly; the fan itself is
//        strengthened (below) so fewer splits form. Automated
//        re-sync is NOT implemented: which leaf's state should
//        win is a ruling the pass does not make.
//   D-6  v5's identity resolution and the natives' can pick
//        different doors in a dense same-model run. Enforcement
//        now resolves the record's live object first (the sphere
//        tick's pattern), verifies its key, and applies at the
//        object's LIVE coords, so the native's closest-match is
//        centred on the intended leaf; the toggle path does the
//        same with the target's live coords under the fan's own
//        identity guards. Unresolved records keep the shipped
//        coords apply (the unstreamed path D-3 tracks).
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
// Fan acceptance (2026-10-30 fix, source pass §1.4): shipped v5
// accepted ANY catalog hit on either probe as the partner. The
// game's own pairing test is stricter — an expected partner
// position derived from the leaf's own width, plus orientation
// tests — and the fan now applies a v5 analogue before a hit may
// pair: the hit leaf's bounding-box centre must sit at the
// expected partner distance for the two leaves' engine widths
// (doorWidth = max(-bboxMin.x, bboxMax.x), the engine's own
// definition; the accepted band covers both centre-authored and
// hinge-authored models), close to the fan line, at the targeted
// leaf's height, and parallel or anti-parallel to it. The probe
// length also scales with the targeted leaf's width instead of
// being fixed, so a wide partner is reachable from either side.
// A hit that fails the test is a single-door toggle whose log
// line says "rejected" with the hit's model and coords — the
// failure still names itself, it just no longer pairs. Three-or-
// more-leaf sets still pair at most two leaves per press (the
// probe stops at the first hit per side, as shipped).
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
// (floor and shipped value; the press scales it by the targeted
// leaf's engine width up to kDoorFanMaxLength — 2026-10-30 fix.)
constexpr float kDoorFanMaxLength = 5.2f; // scaled fan probe cap
// Split detection over the record table (D-5, 2026-10-30): two
// records are pair-like when their centres' horizontal distance
// sits in [kDoorSplitMinDist, kDoorSplitMaxDist] and their z
// agrees within kDoorSplitMaxDz. Detection only — it logs; it
// never writes a state.
constexpr float kDoorSplitMinDist = 0.3f;
constexpr float kDoorSplitMaxDist = 3.2f;
constexpr float kDoorSplitMaxDz = 0.35f;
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

// ----- 2026-10-30 fix seams (pure, native-free) -------------------
// Floor to int32 for negative-safe quantization (a plain cast
// truncates toward zero, which is a ceil for negative values).
int32_t DoorFloorInt(float v) {
    const int32_t i = int32_t(v);
    return float(i) > v ? i - 1 : i;
}

// D-1: the engine's locked-map cell for a position, replicating
// CDoorSystem::GenerateHash32's quantization (Door.cpp:5715, read
// in the source pass): x and y floor to 1 m cells, z floors into
// 4 m buckets as (floor(z + 0.5) + 200) / 4. The engine adds its
// constant world-limit offsets before flooring and packs the
// triple into one hash; v5 compares the triple itself, which is
// the same-cell relation the packed key encodes (the offsets
// shift every door's cell by the same whole-cell amount). The
// key carries NO model: two doors in one cell share one engine
// record, whichever model each record claims.
struct DoorCell {
    int32_t x = 0, y = 0, z = 0;
};
DoorCell DoorCellOf(float x, float y, float z) {
    DoorCell c;
    c.x = DoorFloorInt(x + 0.5f);
    c.y = DoorFloorInt(y + 0.5f);
    c.z = (DoorFloorInt(z + 0.5f) + 200) / 4;
    return c;
}
bool DoorSameCell(float ax, float ay, float az, float bx, float by,
                  float bz) {
    const DoorCell a = DoorCellOf(ax, ay, az);
    const DoorCell b = DoorCellOf(bx, by, bz);
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

// Fan acceptance (source pass §1.4): a fan hit may pair only if
// the hit leaf's centre geometry matches a partner's. alongAbs /
// perpAbs are the centre offset along / across the targeted
// leaf's plane, dzAbs the centre height difference, cosAbs the
// heading alignment (1 = parallel or anti-parallel), sumW the
// two leaves' engine widths (max(-bboxMin.x, bboxMax.x) each).
// The distance band [0.40, 1.25] x sumW covers the two authoring
// styles: centre-authored leaves stand (wP + wQ) / 2 apart with
// engine widths of half that each (ratio 1.0); hinge-authored
// leaves stand the same distance apart with full-width engine
// widths (ratio 0.5). A lone door down the wall (ratio ~1.4 for
// two 1 m leaves at the old 2.8 m reach) now fails, as does a
// perpendicular neighbour (cos ~ 0).
bool DoorFanAccept(float alongAbs, float perpAbs, float dzAbs,
                   float cosAbs, float sumW) {
    if (sumW <= 0.0f) return false;
    const float ratio = alongAbs / sumW;
    if (ratio < 0.40f || ratio > 1.25f) return false;
    if (perpAbs > 0.45f) return false;
    if (dzAbs > 0.35f) return false;
    if (cosAbs < 0.85f) return false;
    return true;
}

// D-5 split predicate over record geometry: two records are in a
// split when both are used, their states disagree, and their
// positions are pair-like (horizontal distance in the split
// band, z within kDoorSplitMaxDz). Pure over the record fields —
// the enforcement pass feeds it real entries, the self-test
// feeds it synthetic ones.
struct DoorRecGeom {
    bool used = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool locked = false;
};
bool DoorRecordsAreSplit(const DoorRecGeom& a, const DoorRecGeom& b) {
    if (!a.used || !b.used) return false;
    if (a.locked == b.locked) return false;
    const float dz = a.z - b.z;
    if (dz > kDoorSplitMaxDz || dz < -kDoorSplitMaxDz) return false;
    const float dx = a.x - b.x, dy = a.y - b.y;
    const float dh2 = dx * dx + dy * dy;
    return dh2 >= kDoorSplitMinDist * kDoorSplitMinDist &&
           dh2 <= kDoorSplitMaxDist * kDoorSplitMaxDist;
}

// Counted self-tests for the three seams above (one Check2 each
// in selftest.cpp; the catalog test stays its own check).
bool DoorLockCellSelfTest() {
    // Same cell: sub-metre x/y wobble, z inside one 4 m bucket.
    if (!DoorSameCell(100.2f, 200.3f, 10.0f, 100.4f, 200.1f, 11.4f))
        return false;
    // z across a bucket boundary (10.0 -> bucket 52, 12.0 -> 53).
    if (DoorSameCell(100.2f, 200.3f, 10.0f, 100.2f, 200.3f, 12.0f))
        return false;
    // x across a 1 m cell boundary (100.4 -> 100, 100.6 -> 101).
    if (DoorSameCell(100.4f, 200.3f, 10.0f, 100.6f, 200.3f, 10.0f))
        return false;
    // Negative coords floor, not truncate: -0.4 -> cell 0,
    // -0.6 -> cell -1, so the two are NOT one cell.
    if (DoorSameCell(-0.4f, 0.0f, 10.0f, -0.6f, 0.0f, 10.0f))
        return false;
    if (!DoorSameCell(-0.4f, 0.0f, 10.0f, 0.4f, 0.0f, 10.0f))
        return false;
    return true;
}
bool DoorFanAcceptSelfTest() {
    // Centre-authored pair: engine widths 0.5 + 0.5, centres
    // 1.0 m apart (ratio 1.0), on the line, level, parallel.
    if (!DoorFanAccept(1.0f, 0.05f, 0.0f, 1.0f, 1.0f)) return false;
    // Hinge-authored pair: widths 1.0 + 1.0, centres 1.0 apart
    // (ratio 0.5), anti-parallel heading.
    if (!DoorFanAccept(1.0f, 0.0f, 0.1f, 1.0f, 2.0f)) return false;
    // Slid-open partner: centres pushed to ratio 1.15 — inside.
    if (!DoorFanAccept(2.3f, 0.1f, 0.0f, 0.99f, 2.0f)) return false;
    // Lone door down the wall: ratio 1.4 — rejected.
    if (DoorFanAccept(2.8f, 0.0f, 0.0f, 1.0f, 2.0f)) return false;
    // Perpendicular neighbour (side door of the next cell).
    if (DoorFanAccept(1.0f, 0.0f, 0.0f, 0.0f, 2.0f)) return false;
    // Centre well off the fan line.
    if (DoorFanAccept(1.0f, 0.6f, 0.0f, 1.0f, 2.0f)) return false;
    // A floor up or down: centre height 0.5 off.
    if (DoorFanAccept(1.0f, 0.0f, 0.5f, 1.0f, 2.0f)) return false;
    return true;
}
bool DoorSplitDetectSelfTest() {
    const DoorRecGeom a{true, 0.0f, 0.0f, 0.0f, true};
    // Pair-like distance, opposite states: a split.
    if (!DoorRecordsAreSplit(a, DoorRecGeom{true, 1.1f, 0.0f, 0.05f,
                                            false}))
        return false;
    // Same geometry, agreeing states: not a split.
    if (DoorRecordsAreSplit(a, DoorRecGeom{true, 1.1f, 0.0f, 0.05f,
                                           true}))
        return false;
    // Too far apart to be one frontage.
    if (DoorRecordsAreSplit(a, DoorRecGeom{true, 5.0f, 0.0f, 0.0f,
                                           false}))
        return false;
    // A floor apart in z.
    if (DoorRecordsAreSplit(a, DoorRecGeom{true, 1.1f, 0.0f, 1.0f,
                                           false}))
        return false;
    // Same spot (two models, one doorway): below the min
    // distance, not a pair split.
    if (DoorRecordsAreSplit(a, DoorRecGeom{true, 0.0f, 0.0f, 0.0f,
                                           false}))
        return false;
    // An unused record never splits.
    if (DoorRecordsAreSplit(a, DoorRecGeom{false, 1.1f, 0.0f, 0.0f,
                                           false}))
        return false;
    return true;
}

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
        // 2026-10-30 fix bookkeeping — none of it is pair state
        // and none of it ever writes a door state:
        // liveApplied (D-3): this record's state has been fully
        // applied to the LIVE door at least once since the door
        // was last seen unstreamed. Applies while unstreamed land
        // on the placement dummy's IS_FIXED flag only; the flag
        // clears then, and the next live resolution completes the
        // full apply (see the enforcement pass).
        bool liveApplied = true;
        // cellPeer (D-1): slot of another record sharing this
        // record's engine locked-map cell, or -1. Awareness only:
        // it gates the one-time alias log line at record time.
        int32_t cellPeer = -1;
        // splitPeer / splitPeerLocked (D-5): the slot this record
        // was last logged in a split with, and that record's
        // state at the time — the episode key that keeps the
        // split log to one line per split, not one per tick.
        int32_t splitPeer = -1;
        bool splitPeerLocked = false;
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

// The engine's doorWidth for a model: max(-bboxMin.x, bboxMax.x)
// (Door.cpp's own definition, used by its pairing derivation and
// its script search radius). Zero when the dims native is
// unregistered — callers treat that as "cannot judge".
float DoorModelWidthEng(uint32_t model) {
    if (!g_doorNatives.dims) return 0.0f;
    Vector3 mn, mx;
    MISC::GET_MODEL_DIMENSIONS(model, &mn, &mx);
    return -mn.x > mx.x ? -mn.x : mx.x;
}

// D-6: the position an apply for a targeted door should pass to
// the natives. The natives resolve independently of v5 — whole-
// metre-rounded search position, exact model, closest door at its
// CURRENT transform — so the position that centres their search
// on the intended leaf is the leaf's own live position, not the
// record key (the leaf may have moved since the key was taken,
// a slid-open slider most of all). Falls back to the target's
// key coords unless the live handle still verifies as the same
// door (the fan's own identity guards: model and rounded coords
// must still match the key).
void DoorLiveApplyPos(const DoorTarget& t, float& x, float& y,
                      float& z) {
    x = t.x;
    y = t.y;
    z = t.z;
    if (t.ent == 0 || !ENTITY::DOES_ENTITY_EXIST(t.ent)) return;
    if (ENTITY::GET_ENTITY_MODEL(t.ent) != t.model) return;
    const Vector3 lp = ENTITY::GET_ENTITY_COORDS(t.ent, true);
    if (DoorRound01(lp.x) != t.x || DoorRound01(lp.y) != t.y ||
        DoorRound01(lp.z) != t.z)
        return;
    x = lp.x;
    y = lp.y;
    z = lp.z;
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
// a catalog door that PASSED the acceptance test (the partner
// candidate; model + rounded key coords filled), 2 = blocked
// (a non-catalog object was hit — its model is kept for the
// log), 3 = not ready (the probe never resolved — the verdict
// the v2/v4 sensor hid; here it prints), 4 = rejected (a catalog
// door was hit but failed the §1.4 acceptance test — model +
// coords kept for the log; the toggle is a single).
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

// Judge one fan side's catalog hit against the §1.4 acceptance
// test: the hit leaf's bounding-box centre must sit where a
// partner's centre sits — the expected distance for the two
// leaves' engine widths along the targeted leaf's plane, close
// to the fan line, at its height, parallel or anti-parallel to
// it. A hit that fails becomes verdict 4 (rejected): the probe
// DID find a door, and the log says which and where, but the
// toggle stays a single. A hit whose centre cannot be resolved
// is rejected too — acceptance is verified, never assumed.
void DoorFanJudge(const Vector3& centre, float rx, float ry,
                  float primHeading, float wP, DoorFanSide& s) {
    if (s.verdict != 1) return;
    Vector3 qc;
    if (!DoorLeafCentre(s.ent, s.model, qc)) { s.verdict = 4; return; }
    const float wQ = DoorModelWidthEng(s.model);
    const float dx = qc.x - centre.x, dy = qc.y - centre.y;
    const float along = dx * rx + dy * ry;
    const float perp = dx * -ry + dy * rx;
    const float dz = qc.z - centre.z;
    const float hq =
        ENTITY::GET_ENTITY_HEADING(s.ent) * 0.017453292f;
    const float cosD = DoorCos(hq - primHeading);
    if (!DoorFanAccept(__builtin_fabsf(along), __builtin_fabsf(perp),
                       __builtin_fabsf(dz), __builtin_fabsf(cosD),
                       wP + wQ))
        s.verdict = 4;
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
    // Probe length scales with the targeted leaf's engine width
    // (§1.4's asymmetric-pair case: the fixed 2.8 m did not scale
    // at all), floored at the shipped length. The acceptance test
    // below, not the ray's reach, decides what may pair — a
    // longer ray only gives the judge more to reject, by name.
    const float wP = DoorModelWidthEng(primary.model);
    float fanLen = wP + 2.2f;
    if (fanLen < kDoorFanLength) fanLen = kDoorFanLength;
    if (fanLen > kDoorFanMaxLength) fanLen = kDoorFanMaxLength;
    DoorFanProbe(centre,
                 MakeVec(centre.x - rx * fanLen, centre.y - ry * fanLen,
                         centre.z),
                 primary.ent, primary, fan.left);
    DoorFanProbe(centre,
                 MakeVec(centre.x + rx * fanLen, centre.y + ry * fanLen,
                         centre.z),
                 primary.ent, primary, fan.right);
    DoorFanJudge(centre, rx, ry, h, wP, fan.left);
    DoorFanJudge(centre, rx, ry, h, wP, fan.right);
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

// One ring line naming two records (the door log's stations.txt
// evidence for the 2026-10-30 findings): the tag, then each
// record's model, key coords in tenths and state. Shared by the
// D-1 cell-alias line and the D-5 split line.
void LogDoorPairLine(const char* tag,
                     const DoorLockState::Entry& a,
                     const DoorLockState::Entry& b) {
    char* line = g_doorLog[g_doorLogHead];
    g_doorLogHead = (g_doorLogHead + 1) % kDoorLogEntries;
    if (g_doorLogCount < kDoorLogEntries) ++g_doorLogCount;
    int len = 0;
    const int cap = kDoorLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, tag);
    const DoorLockState::Entry* rs[2] = {&a, &b};
    for (int32_t i = 0; i < 2; ++i) {
        const DoorLockState::Entry& e = *rs[i];
        if (i) LogCat(line, len, cap, " <-> ");
        LogHex32(line, len, cap, e.model);
        LogCat(line, len, cap, " @(");
        LogNum(line, len, cap, RoundToInt(e.x * 10.0f));
        LogCat(line, len, cap, ",");
        LogNum(line, len, cap, RoundToInt(e.y * 10.0f));
        LogCat(line, len, cap, ",");
        LogNum(line, len, cap, RoundToInt(e.z * 10.0f));
        LogCat(line, len, cap, ") ");
        LogCat(line, len, cap, e.locked ? "locked" : "unlocked");
    }
    g_stationLogDirty = true;
}

void RecordDoor(uint32_t model, float x, float y, float z, bool locked,
                const Vector3& ppos, int32_t now) {
    int32_t slot = FindDoorEntry(model, x, y, z);
    bool fresh = slot < 0;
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
    // RecordDoor's only callers are the live targeting paths
    // (first acquisition, the toggle, the fan partner), so the
    // state being recorded was just applied to a live door.
    e.liveApplied = true;
    if (fresh) {
        // A new or evicted slot starts with clean fix markers —
        // it must not inherit the previous door's episodes.
        e.cellPeer = -1;
        e.splitPeer = -1;
        e.splitPeerLocked = false;
    }
    // D-1: does another record share this record's engine cell?
    // The locked map holds ONE record per cell (position only,
    // no model), so a same-cell pair is backed by a single engine
    // record, last write wins, whatever v5's two records claim.
    // v5 cannot change the engine's key; what it can do is know —
    // detect the sharing here, mark both records, and log the
    // pair once (the cellPeer transition), so the aliasing is
    // observable instead of silent.
    int32_t peer = -1;
    for (int32_t j = 0; j < kDoorMaxTracked; ++j) {
        if (j == slot) continue;
        const DoorLockState::Entry& o = g_doors.entries[j];
        if (o.used && DoorSameCell(e.x, e.y, e.z, o.x, o.y, o.z)) {
            peer = j;
            break;
        }
    }
    if (peer >= 0 && e.cellPeer < 0)
        LogDoorPairLine("cellalias ", e, g_doors.entries[peer]);
    e.cellPeer = peer;
    if (peer >= 0) g_doors.entries[peer].cellPeer = slot;
}

// D-5 split scan for one record, run by the enforcement pass:
// if another record is pair-like (DoorRecordsAreSplit) and holds
// the opposite state, this record is in a split — the fan missed
// at some press and enforcement has been maintaining the
// disagreement ever since. Log the pair once per episode (the
// splitPeer/splitPeerLocked key); the states themselves are
// NEVER written here — which leaf should win is a ruling, not a
// mechanism (see the report). No pair-like disagreement closes
// the episode (splitPeer back to -1), so a later split between
// the same records logs again.
void DoorSplitScan(int32_t idx) {
    DoorLockState::Entry& e = g_doors.entries[idx];
    const DoorRecGeom a{e.used, e.x, e.y, e.z, e.locked};
    for (int32_t j = 0; j < kDoorMaxTracked; ++j) {
        if (j == idx) continue;
        const DoorLockState::Entry& o = g_doors.entries[j];
        const DoorRecGeom b{o.used, o.x, o.y, o.z, o.locked};
        if (!DoorRecordsAreSplit(a, b)) continue;
        if (e.splitPeer != j || e.splitPeerLocked != o.locked) {
            LogDoorPairLine("split ", e, o);
            e.splitPeer = j;
            e.splitPeerLocked = o.locked;
        }
        return;
    }
    e.splitPeer = -1;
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

// His standalone targeting, kept as the fallback: the nearest catalog door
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
// "L miss" for empty air, "L rejected 0x... @(...)" for a catalog
// hit the acceptance test turned away (2026-10-30).
void LogFanSide(char* buf, int& len, int cap, const char* side,
                const DoorFanSide& s) {
    LogCat(buf, len, cap, side);
    if (s.verdict == 1 || s.verdict == 4) {
        LogCat(buf, len, cap, s.verdict == 1 ? " hit " : " rejected ");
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

// One ring line naming a single record and its state (the D-3
// completing-apply line): tag + model + key coords + state.
void LogDoorOneLine(const char* tag, const DoorLockState::Entry& e) {
    char* line = g_doorLog[g_doorLogHead];
    g_doorLogHead = (g_doorLogHead + 1) % kDoorLogEntries;
    if (g_doorLogCount < kDoorLogEntries) ++g_doorLogCount;
    int len = 0;
    const int cap = kDoorLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, tag);
    LogHex32(line, len, cap, e.model);
    LogCat(line, len, cap, " @(");
    LogNum(line, len, cap, RoundToInt(e.x * 10.0f));
    LogCat(line, len, cap, ",");
    LogNum(line, len, cap, RoundToInt(e.y * 10.0f));
    LogCat(line, len, cap, ",");
    LogNum(line, len, cap, RoundToInt(e.z * 10.0f));
    LogCat(line, len, cap, ") ");
    LogCat(line, len, cap, e.locked ? "locked" : "unlocked");
    g_stationLogDirty = true;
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
            // (D-6: applied at the target's live coords, so the
            // natives' own closest-match search centres on the
            // leaf the player is actually looking at.)
            float ax, ay, az;
            DoorLiveApplyPos(found, ax, ay, az);
            ApplyDoorClosest(found.model, ax, ay, az, false);
            ApplyDoorUnstreamed(found.model, ax, ay, az, false);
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
            // (D-6: both leaves are applied at their LIVE coords,
            // not the record keys — see DoorLiveApplyPos. The
            // records themselves keep the targeting keys, exactly
            // as shipped: the key is the identity, the live
            // position is only where the apply is aimed.)
            float ax, ay, az;
            DoorLiveApplyPos(found, ax, ay, az);
            ApplyDoorBoth(found.model, ax, ay, az, next);
            RecordDoor(found.model, found.x, found.y, found.z, next, ppos,
                       now);
            const bool paired = fan.partner.valid;
            if (paired) {
                // A double door is one lock: the new state lands
                // on BOTH leaves in the game and on both records
                // in this same tick, from either leaf.
                float px, py, pz;
                DoorLiveApplyPos(fan.partner, px, py, pz);
                ApplyDoorBoth(fan.partner.model, px, py, pz, next);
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
    // (D-2: this pass is the persistence mechanism, not a backup
    // for one — the engine never re-applies locked-map entries per
    // frame, and SET_STATE writes no record at all.)
    for (int32_t n = 0; n < kDoorEnforcePerTick; ++n) {
        int32_t idx = -1;
        for (int32_t k = 0; k < kDoorMaxTracked; ++k) {
            const int32_t cand = (d.enforceCursor + k) % kDoorMaxTracked;
            if (d.entries[cand].used) { idx = cand; break; }
        }
        if (idx < 0) break;
        d.enforceCursor = (idx + 1) % kDoorMaxTracked;
        DoorLockState::Entry& e = d.entries[idx];
        // D-5: split detection rides the round-robin (records are
        // session truth, in or out of enforcement range): a pair-
        // like record holding the opposite state is logged once
        // per episode. Detection only — no state is written here.
        DoorSplitScan(idx);
        if (Dist3Sq(ppos, e.x, e.y, e.z) >
            kDoorEnforceRange * kDoorEnforceRange)
            continue;
        // D-6: resolve the record's live object first (the sphere
        // tick's pattern: closest object of the record's model at
        // its key coords, key-verified). When it resolves, the
        // apply is aimed at the object's LIVE coords, so the
        // natives' closest-match search centres on the intended
        // leaf even in a dense same-model run. When it does not
        // resolve (door unstreamed, or displaced past the key —
        // a slid-open slider), the shipped key-coords apply runs
        // as before.
        bool live = false;
        float ax = e.x, ay = e.y, az = e.z;
        if (g_doorNatives.closest) {
            const Object obj = OBJECT::GET_CLOSEST_OBJECT_OF_TYPE(
                MakeVec(e.x, e.y, e.z), 1.0f, e.model, false, false,
                false);
            if (obj != 0) {
                const Vector3 dp =
                    ENTITY::GET_ENTITY_COORDS(obj, true);
                if (DoorRound01(dp.x) == e.x &&
                    DoorRound01(dp.y) == e.y &&
                    DoorRound01(dp.z) == e.z) {
                    live = true;
                    ax = dp.x;
                    ay = dp.y;
                    az = dp.z;
                }
            }
        }
        if (live) {
            ApplyDoorClosest(e.model, ax, ay, az, e.locked);
            if (!e.liveApplied) {
                // D-3 completing apply: while this door was
                // unstreamed, its applies wrote only the dummy's
                // IS_FIXED flag (the locked-map fallback never
                // runs on the dummy path). Now that the door is
                // live, land the FULL apply at once — the
                // unstreamed pattern included, not waiting for
                // the 1 s cadence — so a real locked-map record
                // exists from this visit on.
                ApplyDoorUnstreamed(e.model, ax, ay, az, e.locked);
                e.lastUnstreamed = now;
                e.liveApplied = true;
                LogDoorOneLine("liveapply ", e);
            } else if (now - e.lastUnstreamed >= 1000) {
                ApplyDoorUnstreamed(e.model, ax, ay, az, e.locked);
                e.lastUnstreamed = now;
            }
        } else {
            // Not resolved live: whatever this visit's applies
            // write, they write it on the dummy path at best
            // (D-3) — the record says so until a live visit
            // completes the apply.
            e.liveApplied = false;
            ApplyDoorClosest(e.model, e.x, e.y, e.z, e.locked);
            if (now - e.lastUnstreamed >= 1000) {
                ApplyDoorUnstreamed(e.model, e.x, e.y, e.z, e.locked);
                e.lastUnstreamed = now;
            }
        }
    }

    // Locked-door spheres for the records in unlock range (his
    // 2026-10-21 spec) — drawn last, on top of the tick's work.
    DoorSphereTick(ppos);
}


